--TEST--
landlock - nonexistent path throws LandlockException
--FILE--
<?php
try {
    landlock('/nonexistent/path/that/does/not/exist', 'r');
    echo "no exception\n";
} catch (LandlockException $e) {
    echo "LandlockException: " . $e->getMessage() . "\n";
}
?>
--EXPECT--
LandlockException: A directory in path did not exist
