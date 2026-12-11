--TEST--
reflection - verify functions and constants
--FILE--
<?php
$rf = new ReflectionFunction('seccomp');
echo $rf->getName() . "\n";
echo $rf->getNumberOfParameters() . "\n";
echo $rf->getNumberOfRequiredParameters() . "\n";

$rf = new ReflectionFunction('landlock');
echo $rf->getName() . "\n";
echo $rf->getNumberOfParameters() . "\n";
echo $rf->getNumberOfRequiredParameters() . "\n";

echo defined('SECCOMP_ACT_KILL') ? "SECCOMP_ACT_KILL defined\n" : "missing\n";
echo defined('SECCOMP_ACT_KILL_PROCESS') ? "SECCOMP_ACT_KILL_PROCESS defined\n" : "missing\n";
echo defined('SECCOMP_ACT_TRAP') ? "SECCOMP_ACT_TRAP defined\n" : "missing\n";
echo defined('SECCOMP_ACT_ERRNO') ? "SECCOMP_ACT_ERRNO defined\n" : "missing\n";
echo defined('SECCOMP_ACT_LOG') ? "SECCOMP_ACT_LOG defined\n" : "missing\n";
echo defined('SECCOMP_ACT_ALLOW') ? "SECCOMP_ACT_ALLOW defined\n" : "missing\n";
?>
--EXPECT--
seccomp
2
2
landlock
2
0
SECCOMP_ACT_KILL defined
SECCOMP_ACT_KILL_PROCESS defined
SECCOMP_ACT_TRAP defined
SECCOMP_ACT_ERRNO defined
SECCOMP_ACT_LOG defined
SECCOMP_ACT_ALLOW defined
