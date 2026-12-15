--TEST--
INI linux.landlock - missing colon in directive is fatal
--INI--
linux.landlock=tmp
--FILE--
<?php
echo "ERROR: should not reach here\n";
?>
--EXPECTF--
Fatal error: Missing permissions for path "tmp" (expected path:rwxc) in Unknown on line 0
Could not startup.
