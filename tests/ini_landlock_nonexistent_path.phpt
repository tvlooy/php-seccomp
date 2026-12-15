--TEST--
INI linux.landlock - nonexistent path is fatal
--INI--
linux.landlock=/nonexistent/path/that/does/not/exist:r
--FILE--
<?php
echo "ERROR: should not reach here\n";
?>
--EXPECTF--
Fatal error: A directory in path did not exist in Unknown on line 0
Could not startup.
