--TEST--
landlock - invalid permissions throws LandlockException
--FILE--
<?php
try {
    landlock('/tmp', 'z');
    echo "no exception\n";
} catch (LandlockException $e) {
    echo "LandlockException: " . $e->getMessage() . "\n";
}
?>
--EXPECT--
LandlockException: Invalid permissions: "z"
