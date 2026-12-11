--TEST--
INI linux.landlock restricts filesystem visibility
--INI--
linux.landlock={PWD}:r,/tmp:r,null:null
error_reporting=E_ALL & ~E_NOTICE
--FILE--
<?php
$f = @file_get_contents(__FILE__);
if ($f !== false) {
    echo "test dir access ok\n";
} else {
    echo "ERROR: test dir should be readable\n";
}
$f = @file_get_contents("/etc/passwd");
if ($f === false) {
    echo "etc blocked\n";
} else {
    echo "ERROR: /etc should not be visible\n";
}
?>
--EXPECT--
test dir access ok
etc blocked
