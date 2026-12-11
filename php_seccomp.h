/* php_seccomp.h */

#define PHP_SECCOMP_EXTNAME "seccomp"
#define PHP_SECCOMP_VERSION "1.0.0"

extern zend_module_entry seccomp_module_entry;
#define phpext_seccomp_ptr &seccomp_module_entry

PHP_FUNCTION(seccomp);
PHP_FUNCTION(landlock);
