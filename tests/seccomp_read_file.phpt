--TEST--
seccomp - allow reading files after applying filter
--FILE--
<?php
$before = file_get_contents(__FILE__);
echo "read before: ok\n";
seccomp(SECCOMP_ACT_ERRNO, [
    'read', 'write', 'close', 'fstat', 'mmap', 'mprotect', 'munmap',
    'brk', 'rt_sigaction', 'rt_sigprocmask', 'rt_sigreturn',
    'exit_group', 'openat', 'newfstatat', 'ioctl', 'lseek',
    'fcntl', 'futex', 'getpid', 'sysinfo',
]);
$after = file_get_contents(__FILE__);
echo "read after: ok\n";
var_dump($before === $after);
?>
--EXPECT--
read before: ok
read after: ok
bool(true)
