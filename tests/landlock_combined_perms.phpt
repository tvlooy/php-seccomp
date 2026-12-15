--TEST--
landlock - combined rwxc permissions are accepted
--FILE--
<?php
landlock('/tmp', 'rwxc');
echo "rwxc ok\n";
landlock(__DIR__, 'rx');
echo "rx ok\n";
landlock();
echo "applied\n";
?>
--EXPECT--
rwxc ok
rx ok
applied
