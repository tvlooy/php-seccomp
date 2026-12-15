--TEST--
INI linux.landlock - null:null with no prior rules is fatal
--INI--
linux.landlock=null:null
--FILE--
<?php
echo "ERROR: should not reach here\n";
?>
--EXPECTF--
Fatal error: No landlock rules to apply in Unknown on line 0
Could not startup.
