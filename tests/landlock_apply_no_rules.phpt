--TEST--
landlock - applying with no rules throws LandlockException
--FILE--
<?php
try {
    landlock();
    echo "ERROR: no exception\n";
} catch (LandlockException $e) {
    echo "LandlockException: " . $e->getMessage() . "\n";
}
?>
--EXPECT--
LandlockException: No landlock rules have been added
