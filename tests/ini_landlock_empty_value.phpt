--TEST--
INI linux.landlock - empty value is a no-op
--INI--
linux.landlock=
--FILE--
<?php
echo "ok\n";
?>
--EXPECT--
ok
