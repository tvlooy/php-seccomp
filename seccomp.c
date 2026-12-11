/* seccomp.c */

#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <linux/landlock.h>
#include <seccomp.h>

#include "php.h"
#include "SAPI.h"
#include "ext/standard/info.h"
#include "ext/spl/spl_exceptions.h"
#include "Zend/zend_exceptions.h"

#include "php_seccomp.h"

/* Landlock access flags for newer ABI versions */
#ifndef LANDLOCK_ACCESS_FS_REFER
#define LANDLOCK_ACCESS_FS_REFER (1ULL << 13)
#endif
#ifndef LANDLOCK_ACCESS_FS_TRUNCATE
#define LANDLOCK_ACCESS_FS_TRUNCATE (1ULL << 14)
#endif
#ifndef LANDLOCK_ACCESS_FS_IOCTL_DEV
#define LANDLOCK_ACCESS_FS_IOCTL_DEV (1ULL << 15)
#endif
#ifndef LANDLOCK_CREATE_RULESET_VERSION
#define LANDLOCK_CREATE_RULESET_VERSION (1U << 0)
#endif

/* Landlock syscall numbers for older headers */
#ifndef __NR_landlock_create_ruleset
#if defined(__x86_64__) || defined(__aarch64__)
#define __NR_landlock_create_ruleset 444
#define __NR_landlock_add_rule 445
#define __NR_landlock_restrict_self 446
#else
#error "Define __NR_landlock_* for this architecture"
#endif
#endif

static zend_class_entry *seccomp_exception_ce;
static zend_class_entry *landlock_exception_ce;

#if PHP_VERSION_ID >= 80500 && PHP_VERSION_ID < 80700
static int (*orig_pre_request_init)(void) = NULL;
#endif
static int ini_activated = 0;

static int landlock_abi = -1;
static int landlock_ruleset_fd = -1;
static __u64 landlock_handled_access = 0;

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_seccomp, 0, 2, _IS_BOOL, 0)
    ZEND_ARG_TYPE_INFO(0, default_action, IS_LONG, 0)
    ZEND_ARG_TYPE_INFO(0, allowed_syscalls, IS_ARRAY, 0)
ZEND_END_ARG_INFO();

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_landlock, 0, 0, _IS_BOOL, 0)
    ZEND_ARG_TYPE_INFO(0, path, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, permissions, IS_STRING, 1)
ZEND_END_ARG_INFO();

const zend_function_entry seccomp_functions[] = {
    PHP_FE(seccomp, arginfo_seccomp)
    PHP_FE(landlock, arginfo_landlock)
    PHP_FE_END
};

PHP_INI_BEGIN()
    PHP_INI_ENTRY("linux.seccomp_action", NULL, PHP_INI_SYSTEM, NULL)
    PHP_INI_ENTRY("linux.seccomp_allow", NULL, PHP_INI_SYSTEM, NULL)
    PHP_INI_ENTRY("linux.landlock", "", PHP_INI_SYSTEM, NULL)
PHP_INI_END()

static void init_exceptions(void) {
    zend_class_entry ce_se;
    INIT_CLASS_ENTRY(ce_se, "SeccompException", NULL);
    seccomp_exception_ce = zend_register_internal_class_ex(&ce_se, spl_ce_RuntimeException);

    zend_class_entry ce_le;
    INIT_CLASS_ENTRY(ce_le, "LandlockException", NULL);
    landlock_exception_ce = zend_register_internal_class_ex(&ce_le, spl_ce_RuntimeException);
}

static int detect_landlock_abi(void) {
    int abi = syscall(__NR_landlock_create_ruleset, NULL, 0, LANDLOCK_CREATE_RULESET_VERSION);
    if (abi < 0) {
        return 0;
    }
    return abi;
}

static __u64 landlock_fs_access_all(int abi) {
    __u64 access =
        LANDLOCK_ACCESS_FS_EXECUTE |
        LANDLOCK_ACCESS_FS_WRITE_FILE |
        LANDLOCK_ACCESS_FS_READ_FILE |
        LANDLOCK_ACCESS_FS_READ_DIR |
        LANDLOCK_ACCESS_FS_REMOVE_DIR |
        LANDLOCK_ACCESS_FS_REMOVE_FILE |
        LANDLOCK_ACCESS_FS_MAKE_CHAR |
        LANDLOCK_ACCESS_FS_MAKE_DIR |
        LANDLOCK_ACCESS_FS_MAKE_REG |
        LANDLOCK_ACCESS_FS_MAKE_SOCK |
        LANDLOCK_ACCESS_FS_MAKE_FIFO |
        LANDLOCK_ACCESS_FS_MAKE_BLOCK |
        LANDLOCK_ACCESS_FS_MAKE_SYM;

    if (abi >= 2) access |= LANDLOCK_ACCESS_FS_REFER;
    if (abi >= 3) access |= LANDLOCK_ACCESS_FS_TRUNCATE;
    if (abi >= 5) access |= LANDLOCK_ACCESS_FS_IOCTL_DEV;

    return access;
}

static __u64 parse_landlock_permissions(const char *perms, int abi) {
    __u64 access = 0;

    for (const char *p = perms; *p; p++) {
        switch (*p) {
            case 'r':
                access |= LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR;
                break;
            case 'w':
                access |= LANDLOCK_ACCESS_FS_WRITE_FILE |
                           LANDLOCK_ACCESS_FS_REMOVE_DIR |
                           LANDLOCK_ACCESS_FS_REMOVE_FILE;
                if (abi >= 3) access |= LANDLOCK_ACCESS_FS_TRUNCATE;
                break;
            case 'x':
                access |= LANDLOCK_ACCESS_FS_EXECUTE;
                break;
            case 'c':
                access |= LANDLOCK_ACCESS_FS_MAKE_CHAR |
                           LANDLOCK_ACCESS_FS_MAKE_DIR |
                           LANDLOCK_ACCESS_FS_MAKE_REG |
                           LANDLOCK_ACCESS_FS_MAKE_SOCK |
                           LANDLOCK_ACCESS_FS_MAKE_FIFO |
                           LANDLOCK_ACCESS_FS_MAKE_BLOCK |
                           LANDLOCK_ACCESS_FS_MAKE_SYM;
                if (abi >= 2) access |= LANDLOCK_ACCESS_FS_REFER;
                break;
            default:
                return 0;
        }
    }

    return access;
}

static int ensure_landlock_ruleset(void) {
    if (landlock_ruleset_fd >= 0) {
        return 0;
    }

    if (landlock_abi < 0) {
        landlock_abi = detect_landlock_abi();
    }

    if (landlock_abi == 0) {
        return -1;
    }

    landlock_handled_access = landlock_fs_access_all(landlock_abi);

    struct landlock_ruleset_attr attr = {
        .handled_access_fs = landlock_handled_access,
    };

    landlock_ruleset_fd = syscall(__NR_landlock_create_ruleset, &attr, sizeof(attr), 0);
    if (landlock_ruleset_fd < 0) {
        return -1;
    }

    return 0;
}

static int init_landlock_ini(void) {
    const char *landlock_ini;
    char *copy;
    char *saveptr;
    char *directive;

    landlock_ini = zend_ini_string_literal("linux.landlock");

    if (landlock_ini == NULL || landlock_ini[0] == '\0') {
        return 0;
    }

    copy = strdup(landlock_ini);
    if (copy == NULL) {
        zend_error(E_ERROR, "Failed to allocate memory for landlock configuration");
        return 1;
    }

    directive = strtok_r(copy, ",", &saveptr);

    while (directive != NULL) {
        char *colon = strchr(directive, ':');

        if (colon == NULL || colon == directive) {
            zend_error(E_ERROR, "Error parsing landlock directive: \"%s\"", directive);
            free(copy);
            return 1;
        }

        *colon = '\0';
        char *path = directive;
        char *permissions = colon + 1;

        if (strcmp(path, "null") == 0 && strcmp(permissions, "null") == 0) {
            free(copy);

            if (landlock_ruleset_fd < 0) {
                zend_error(E_ERROR, "No landlock rules to apply");
                return 1;
            }

            if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
                zend_error(E_ERROR, "Failed to set no_new_privs: %s", strerror(errno));
                return 1;
            }

            if (syscall(__NR_landlock_restrict_self, landlock_ruleset_fd, 0) != 0) {
                zend_error(E_ERROR, "Failed to apply landlock ruleset: %s", strerror(errno));
                return 1;
            }

            close(landlock_ruleset_fd);
            landlock_ruleset_fd = -1;

            return 0;
        }

        if (landlock_abi < 0) {
            landlock_abi = detect_landlock_abi();
        }

        __u64 access = parse_landlock_permissions(permissions, landlock_abi);
        if (access == 0) {
            zend_error(E_ERROR, "Invalid landlock permissions: \"%s\"", permissions);
            free(copy);
            return 1;
        }

        if (ensure_landlock_ruleset() != 0) {
            zend_error(E_ERROR, "Failed to create landlock ruleset: %s", strerror(errno));
            free(copy);
            return 1;
        }

        access &= landlock_handled_access;

        int fd = open(path, O_PATH | O_CLOEXEC);
        if (fd < 0) {
            int err = errno;
            free(copy);

            switch (err) {
                case ENOENT:
                    zend_error(E_ERROR, "A directory in path did not exist");
                    break;
                case EACCES:
                    zend_error(E_ERROR, "Permission denied for path \"%s\"", path);
                    break;
                default:
                    zend_error(E_ERROR, "Failed to open path \"%s\": %s", path, strerror(err));
            }

            return 1;
        }

        struct landlock_path_beneath_attr path_attr = {
            .allowed_access = access,
            .parent_fd = fd,
        };

        int ret = syscall(__NR_landlock_add_rule, landlock_ruleset_fd,
                          LANDLOCK_RULE_PATH_BENEATH, &path_attr, 0);
        close(fd);

        if (ret != 0) {
            int err = errno;
            free(copy);
            zend_error(E_ERROR, "Failed to add landlock rule for \"%s\": %s", path, strerror(err));
            return 1;
        }

        directive = strtok_r(NULL, ",", &saveptr);
    }

    free(copy);

    return 0;
}

static int init_seccomp_ini(void) {
    const char *action_str;
    const char *allow_ini;
    uint32_t default_action;
    scmp_filter_ctx ctx;
    char *copy;
    char *saveptr;
    char *syscall_name;

    allow_ini = zend_ini_string_literal("linux.seccomp_allow");

    if (allow_ini == NULL || allow_ini[0] == '\0') {
        return 0;
    }

    action_str = zend_ini_string_literal("linux.seccomp_action");

    if (action_str == NULL || strcmp(action_str, "kill") == 0) {
        default_action = SCMP_ACT_KILL_PROCESS;
    } else if (strcmp(action_str, "errno") == 0) {
        default_action = SCMP_ACT_ERRNO(ENOSYS);
    } else if (strcmp(action_str, "log") == 0) {
        default_action = SCMP_ACT_LOG;
    } else if (strcmp(action_str, "trap") == 0) {
        default_action = SCMP_ACT_TRAP;
    } else {
        zend_error(E_ERROR, "Invalid seccomp action: \"%s\" (use kill, errno, log, or trap)", action_str);
        return 1;
    }

    ctx = seccomp_init(default_action);
    if (ctx == NULL) {
        zend_error(E_ERROR, "Failed to initialize seccomp filter");
        return 1;
    }

    copy = strdup(allow_ini);
    if (copy == NULL) {
        seccomp_release(ctx);
        zend_error(E_ERROR, "Failed to allocate memory for seccomp configuration");
        return 1;
    }

    syscall_name = strtok_r(copy, ",", &saveptr);

    while (syscall_name != NULL) {
        int num;

        while (*syscall_name == ' ' || *syscall_name == '\t') syscall_name++;
        char *end = syscall_name + strlen(syscall_name) - 1;
        while (end > syscall_name && (*end == ' ' || *end == '\t')) *end-- = '\0';

        if (*syscall_name != '\0') {
            num = seccomp_syscall_resolve_name(syscall_name);
            if (num == __NR_SCMP_ERROR) {
                zend_error(E_ERROR, "Unknown syscall: \"%s\"", syscall_name);
                free(copy);
                seccomp_release(ctx);
                return 1;
            }

            if (seccomp_rule_add(ctx, SCMP_ACT_ALLOW, num, 0) != 0) {
                zend_error(E_ERROR, "Failed to add seccomp rule for \"%s\"", syscall_name);
                free(copy);
                seccomp_release(ctx);
                return 1;
            }
        }

        syscall_name = strtok_r(NULL, ",", &saveptr);
    }

    free(copy);

    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
        zend_error(E_ERROR, "Failed to set no_new_privs: %s", strerror(errno));
        seccomp_release(ctx);
        return 1;
    }

    if (seccomp_load(ctx) != 0) {
        zend_error(E_ERROR, "Failed to load seccomp filter: %s", strerror(errno));
        seccomp_release(ctx);
        return 1;
    }

    seccomp_release(ctx);

    return 0;
}

#if PHP_VERSION_ID >= 80500 && PHP_VERSION_ID < 80700
static int seccomp_pre_request_init(void) {
    if (!ini_activated) {
        if (init_landlock_ini() != 0) {
            return FAILURE;
        }
        if (init_seccomp_ini() != 0) {
            return FAILURE;
        }
        ini_activated = 1;
    }

    if (orig_pre_request_init) {
        return orig_pre_request_init();
    }

    return SUCCESS;
}
#elif PHP_VERSION_ID >= 80700
PHP_CINIT_FUNCTION(seccomp) {
    init_landlock_ini();
    init_seccomp_ini();
    ini_activated = 1;
}
#endif

PHP_RINIT_FUNCTION(seccomp) {
    if (!ini_activated) {
        if (init_landlock_ini() != 0) {
            return FAILURE;
        }
        if (init_seccomp_ini() != 0) {
            return FAILURE;
        }
        ini_activated = 1;
    }

    return SUCCESS;
}

PHP_MINIT_FUNCTION(seccomp) {
    REGISTER_INI_ENTRIES();

    init_exceptions();

    REGISTER_LONG_CONSTANT("SECCOMP_ACT_KILL", SCMP_ACT_KILL_PROCESS, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("SECCOMP_ACT_KILL_PROCESS", SCMP_ACT_KILL_PROCESS, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("SECCOMP_ACT_TRAP", SCMP_ACT_TRAP, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("SECCOMP_ACT_ERRNO", SCMP_ACT_ERRNO(ENOSYS), CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("SECCOMP_ACT_LOG", SCMP_ACT_LOG, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("SECCOMP_ACT_ALLOW", SCMP_ACT_ALLOW, CONST_CS | CONST_PERSISTENT);

#if PHP_VERSION_ID >= 80500 && PHP_VERSION_ID < 80700
    orig_pre_request_init = sapi_module.pre_request_init;
    sapi_module.pre_request_init = seccomp_pre_request_init;
#endif

    return SUCCESS;
}

PHP_MINFO_FUNCTION(seccomp) {
    char abi_str[8];

    php_info_print_table_start();
    php_info_print_table_row(2, "Linux seccomp/landlock support", "enabled");
    php_info_print_table_row(2, "Version", PHP_SECCOMP_VERSION);

    if (landlock_abi < 0) {
        landlock_abi = detect_landlock_abi();
    }
    snprintf(abi_str, sizeof(abi_str), "%d", landlock_abi);
    php_info_print_table_row(2, "Landlock ABI version", landlock_abi > 0 ? abi_str : "not supported");

    php_info_print_table_end();

    DISPLAY_INI_ENTRIES();
}

PHP_MSHUTDOWN_FUNCTION(seccomp) {
    UNREGISTER_INI_ENTRIES();

    return SUCCESS;
}

zend_module_entry seccomp_module_entry = {
    STANDARD_MODULE_HEADER,
    PHP_SECCOMP_EXTNAME,
    seccomp_functions,
    PHP_MINIT(seccomp),
    PHP_MSHUTDOWN(seccomp),
    PHP_RINIT(seccomp),
    NULL,
    PHP_MINFO(seccomp),
    PHP_SECCOMP_VERSION,
    STANDARD_MODULE_PROPERTIES
#if PHP_VERSION_ID >= 80700
    , .child_init_func = PHP_CINIT(seccomp)
#endif
};

ZEND_GET_MODULE(seccomp)

/* function seccomp(int $default_action, array $allowed_syscalls): bool */
PHP_FUNCTION(seccomp) {
    zend_long default_action;
    zval *rules_array;
    scmp_filter_ctx ctx;
    zval *entry;

    ZEND_PARSE_PARAMETERS_START(2, 2)
        Z_PARAM_LONG(default_action)
        Z_PARAM_ARRAY(rules_array)
    ZEND_PARSE_PARAMETERS_END();

    ctx = seccomp_init((uint32_t)default_action);
    if (ctx == NULL) {
        zend_throw_exception(seccomp_exception_ce, "Failed to initialize seccomp filter", errno);
        RETURN_FALSE;
    }

    ZEND_HASH_FOREACH_VAL(Z_ARRVAL_P(rules_array), entry) {
        int syscall_num;

        if (Z_TYPE_P(entry) == IS_STRING) {
            syscall_num = seccomp_syscall_resolve_name(Z_STRVAL_P(entry));
            if (syscall_num == __NR_SCMP_ERROR) {
                seccomp_release(ctx);
                zend_throw_exception_ex(seccomp_exception_ce, EINVAL,
                    "Unknown syscall: \"%s\"", Z_STRVAL_P(entry));
                RETURN_FALSE;
            }
        } else if (Z_TYPE_P(entry) == IS_LONG) {
            syscall_num = (int)Z_LVAL_P(entry);
        } else {
            seccomp_release(ctx);
            zend_throw_exception(seccomp_exception_ce,
                "Syscall must be a string name or integer number", EINVAL);
            RETURN_FALSE;
        }

        if (seccomp_rule_add(ctx, SCMP_ACT_ALLOW, syscall_num, 0) != 0) {
            int err = errno;
            seccomp_release(ctx);
            zend_throw_exception_ex(seccomp_exception_ce, err,
                "Failed to add seccomp rule: %s", strerror(err));
            RETURN_FALSE;
        }
    } ZEND_HASH_FOREACH_END();

    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
        int err = errno;
        seccomp_release(ctx);
        zend_throw_exception_ex(seccomp_exception_ce, err,
            "Failed to set no_new_privs: %s", strerror(err));
        RETURN_FALSE;
    }

    if (seccomp_load(ctx) != 0) {
        int err = errno;
        seccomp_release(ctx);
        zend_throw_exception_ex(seccomp_exception_ce, err,
            "Failed to load seccomp filter: %s", strerror(err));
        RETURN_FALSE;
    }

    seccomp_release(ctx);
    RETURN_TRUE;
}

/* function landlock(?string $path = null, ?string $permissions = null): bool */
PHP_FUNCTION(landlock) {
    char *path = NULL;
    size_t path_len = 0;
    char *permissions = NULL;
    size_t permissions_len = 0;
    __u64 access;
    int fd;
    int ret;
    struct landlock_path_beneath_attr path_attr;

    ZEND_PARSE_PARAMETERS_START(0, 2)
        Z_PARAM_OPTIONAL
        Z_PARAM_STRING_EX(path, path_len, 1, 0)
        Z_PARAM_STRING_EX(permissions, permissions_len, 1, 0)
    ZEND_PARSE_PARAMETERS_END();

    if (path == NULL && permissions == NULL) {
        if (landlock_ruleset_fd < 0) {
            zend_throw_exception(landlock_exception_ce,
                "No landlock rules have been added", 0);
            RETURN_FALSE;
        }

        if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
            zend_throw_exception_ex(landlock_exception_ce, errno,
                "Failed to set no_new_privs: %s", strerror(errno));
            RETURN_FALSE;
        }

        if (syscall(__NR_landlock_restrict_self, landlock_ruleset_fd, 0) != 0) {
            int err = errno;
            zend_throw_exception_ex(landlock_exception_ce, err,
                "Failed to apply landlock ruleset: %s", strerror(err));
            RETURN_FALSE;
        }

        close(landlock_ruleset_fd);
        landlock_ruleset_fd = -1;
        RETURN_TRUE;
    }

    if (path == NULL || permissions == NULL) {
        zend_throw_exception(landlock_exception_ce,
            "Both path and permissions are required, or call with no arguments to apply",
            EINVAL);
        RETURN_FALSE;
    }

    if (landlock_abi < 0) {
        landlock_abi = detect_landlock_abi();
    }

    if (landlock_abi == 0) {
        zend_throw_exception(landlock_exception_ce,
            "Landlock is not supported on this kernel", ENOSYS);
        RETURN_FALSE;
    }

    access = parse_landlock_permissions(permissions, landlock_abi);
    if (access == 0) {
        zend_throw_exception_ex(landlock_exception_ce, EINVAL,
            "Invalid permissions: \"%s\"", permissions);
        RETURN_FALSE;
    }

    if (ensure_landlock_ruleset() != 0) {
        zend_throw_exception_ex(landlock_exception_ce, errno,
            "Failed to create landlock ruleset: %s", strerror(errno));
        RETURN_FALSE;
    }

    access &= landlock_handled_access;

    fd = open(path, O_PATH | O_CLOEXEC);
    if (fd < 0) {
        int err = errno;

        switch (err) {
            case ENOENT:
                zend_throw_exception(landlock_exception_ce,
                    "A directory in path did not exist", err);
                break;
            case EACCES:
                zend_throw_exception_ex(landlock_exception_ce, err,
                    "Permission denied for path \"%s\"", path);
                break;
            default:
                zend_throw_exception_ex(landlock_exception_ce, err,
                    "Failed to open path \"%s\": %s", path, strerror(err));
        }

        RETURN_FALSE;
    }

    path_attr.allowed_access = access;
    path_attr.parent_fd = fd;

    ret = syscall(__NR_landlock_add_rule, landlock_ruleset_fd,
                  LANDLOCK_RULE_PATH_BENEATH, &path_attr, 0);
    close(fd);

    if (ret != 0) {
        int err = errno;
        zend_throw_exception_ex(landlock_exception_ce, err,
            "Failed to add landlock rule for \"%s\": %s", path, strerror(err));
        RETURN_FALSE;
    }

    RETURN_TRUE;
}
