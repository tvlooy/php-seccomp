--TEST--
seccomp - SECCOMP_ACT_ERRNO returns error instead of killing
--FILE--
<?php
seccomp(SECCOMP_ACT_ERRNO, [
    'read', 'write', 'close', 'fstat', 'mmap', 'mprotect', 'munmap',
    'brk', 'rt_sigaction', 'rt_sigprocmask', 'rt_sigreturn',
    'exit_group', 'openat', 'newfstatat', 'ioctl', 'lseek',
    'fcntl', 'futex', 'getpid', 'sysinfo',
]);
$result = @file_get_contents('/no/such/file');
echo "still alive\n";
var_dump($result);
?>
--EXPECT--
still alive
bool(false)
