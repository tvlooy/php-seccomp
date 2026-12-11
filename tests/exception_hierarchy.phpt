--TEST--
SeccompException and LandlockException extend RuntimeException
--FILE--
<?php
$seccomp = new ReflectionClass('SeccompException');
$landlock = new ReflectionClass('LandlockException');
var_dump($seccomp->getParentClass()->getName());
var_dump($landlock->getParentClass()->getName());
?>
--EXPECT--
string(16) "RuntimeException"
string(16) "RuntimeException"
