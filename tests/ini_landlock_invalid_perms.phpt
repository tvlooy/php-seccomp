--TEST--
INI linux.landlock - invalid permission character is fatal
--INI--
linux.landlock=/tmp:rz
--FILE--
<?php
echo "ERROR: should not reach here\n";
?>
--EXPECTF--
Fatal error: Invalid landlock permissions: "rz" in Unknown on line 0
Could not startup.
