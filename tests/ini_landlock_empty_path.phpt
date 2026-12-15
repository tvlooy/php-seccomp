--TEST--
INI linux.landlock - empty path before colon is fatal
--INI--
linux.landlock=:r
--FILE--
<?php
echo "ERROR: should not reach here\n";
?>
--EXPECTF--
Fatal error: Missing permissions for path ":r" (expected path:rwxc) in Unknown on line 0
Could not startup.
