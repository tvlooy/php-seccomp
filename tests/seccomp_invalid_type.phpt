--TEST--
seccomp - invalid syscall type throws SeccompException
--FILE--
<?php
try {
    seccomp(SECCOMP_ACT_KILL, ['read', 3.14]);
    echo "ERROR: no exception\n";
} catch (SeccompException $e) {
    echo "SeccompException: " . $e->getMessage() . "\n";
}
try {
    seccomp(SECCOMP_ACT_KILL, ['read', []]);
    echo "ERROR: no exception\n";
} catch (SeccompException $e) {
    echo "SeccompException: " . $e->getMessage() . "\n";
}
?>
--EXPECT--
SeccompException: Syscall must be a string name or integer number
SeccompException: Syscall must be a string name or integer number
