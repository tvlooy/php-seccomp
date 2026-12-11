--TEST--
landlock - after applying, unlisted paths are blocked
--FILE--
<?php
$before = @file_get_contents('/etc/hostname');
if ($before !== false) {
    echo "read before: ok\n";
} else {
    echo "read before: failed\n";
}
landlock(__DIR__, 'r');
landlock();
$after = @file_get_contents('/etc/hostname');
if ($after === false) {
    echo "read after: blocked\n";
} else {
    echo "ERROR: /etc should be blocked\n";
}
?>
--EXPECT--
read before: ok
read after: blocked
