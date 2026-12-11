--TEST--
landlock - read only permissions block writes
--FILE--
<?php
landlock(__DIR__, 'r');
landlock('/tmp', 'r');
landlock();
var_dump(is_readable(__DIR__));
$result = @file_put_contents('/tmp/landlock_test_' . getmypid(), 'test');
if ($result === false) {
    echo "write blocked\n";
} else {
    echo "ERROR: write should be blocked\n";
}
?>
--EXPECT--
bool(true)
write blocked
