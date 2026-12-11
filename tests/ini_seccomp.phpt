--TEST--
INI linux.seccomp_allow activates seccomp restrictions
--INI--
linux.seccomp_action=errno
linux.seccomp_allow=read,write,close,fstat,mmap,mprotect,munmap,brk,rt_sigaction,rt_sigprocmask,rt_sigreturn,exit_group,openat,newfstatat,ioctl,lseek,fcntl,futex,getpid,sysinfo
error_reporting=E_ALL & ~E_NOTICE
--FILE--
<?php
$f = @file_get_contents(__FILE__);
if ($f !== false) {
    echo "read ok\n";
} else {
    echo "ERROR: could not read file\n";
}
$s = @fsockopen("127.0.0.1", 80);
if ($s === false) {
    echo "socket blocked\n";
} else {
    fclose($s);
    echo "ERROR: socket should be blocked\n";
}
?>
--EXPECT--
read ok
socket blocked
