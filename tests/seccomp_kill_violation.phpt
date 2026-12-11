--TEST--
seccomp - SECCOMP_ACT_KILL terminates process on blocked syscall
--FILE--
<?php
seccomp(SECCOMP_ACT_KILL, [
    'read', 'write', 'close', 'fstat', 'mmap', 'mprotect', 'munmap',
    'brk', 'rt_sigaction', 'rt_sigprocmask', 'rt_sigreturn',
    'exit_group', 'openat', 'newfstatat', 'ioctl', 'lseek',
    'fcntl', 'futex', 'getpid',
]);
echo "before violation\n";
exec('ls');
echo "ERROR: should not reach here\n";
?>
--EXPECTF--
before violation
%ATermsig=%d
