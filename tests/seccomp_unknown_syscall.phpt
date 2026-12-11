--TEST--
seccomp - unknown syscall name throws SeccompException
--FILE--
<?php
try {
    seccomp(SECCOMP_ACT_KILL, ['read', 'write', 'nonexistent_syscall_xyz']);
    echo "no exception\n";
} catch (SeccompException $e) {
    echo "SeccompException: " . $e->getMessage() . "\n";
}
?>
--EXPECT--
SeccompException: Unknown syscall: "nonexistent_syscall_xyz"
