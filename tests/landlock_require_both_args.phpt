--TEST--
landlock - path without permissions throws LandlockException
--FILE--
<?php
try {
    landlock('/tmp', null);
    echo "ERROR: no exception\n";
} catch (LandlockException $e) {
    echo "LandlockException: " . $e->getMessage() . "\n";
}
try {
    landlock(null, 'r');
    echo "ERROR: no exception\n";
} catch (LandlockException $e) {
    echo "LandlockException: " . $e->getMessage() . "\n";
}
?>
--EXPECT--
LandlockException: Both path and permissions are required, or call with no arguments to apply
LandlockException: Both path and permissions are required, or call with no arguments to apply
