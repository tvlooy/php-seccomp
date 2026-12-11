PHP_ARG_ENABLE(seccomp, activate support for seccomp/landlock,
[  --enable-seccomp  Enable seccomp/landlock])

if test "$PHP_SECCOMP" != "no"; then
    AC_CHECK_HEADER(seccomp.h, [], AC_MSG_ERROR([seccomp.h not found. Install libseccomp-dev.]))
    AC_CHECK_LIB(seccomp, seccomp_init, [], AC_MSG_ERROR([libseccomp not found. Install libseccomp-dev.]))
    AC_CHECK_HEADER(linux/landlock.h, [], AC_MSG_ERROR([linux/landlock.h not found. Requires Linux >= 5.13 headers.]))
    AC_CHECK_HEADER(sys/prctl.h, [], AC_MSG_ERROR([sys/prctl.h not found.]))

    PHP_ADD_LIBRARY(seccomp, 1, SECCOMP_SHARED_LIBADD)
    PHP_SUBST(SECCOMP_SHARED_LIBADD)
    PHP_NEW_EXTENSION(seccomp, seccomp.c, $ext_shared,,,, yes)
fi
