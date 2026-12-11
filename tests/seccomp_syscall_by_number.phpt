--TEST--
seccomp - allow syscalls by number
--FILE--
<?php
// Mix of string names and integer syscall numbers
seccomp(SECCOMP_ACT_ERRNO, [
    'read', 'write', 1,
    'close', 'fstat', 'mmap', 'mprotect', 'munmap',
    'brk', 'rt_sigaction', 'rt_sigprocmask', 'rt_sigreturn',
    'exit_group', 'openat', 'newfstatat', 'ioctl', 'lseek',
    'fcntl', 'futex', 'getpid', 'sysinfo',
]);
echo "mixed names and numbers: ok\n";
?>
--EXPECT--
mixed names and numbers: ok
