# PHP seccomp

A PHP extension that adds support for Linux
[seccomp-bpf](https://man7.org/linux/man-pages/man2/seccomp.2.html) and
[landlock](https://man7.org/linux/man-pages/man7/landlock.7.html).

seccomp restricts which system calls a process can perform. landlock restricts
which parts of the filesystem a process can access. Both restrictions are
permanent: once applied, they can only be made stricter, never relaxed.

## Requirements

- Linux >= 5.13 (for landlock)
- libseccomp >= 2.5
- PHP >= 7.0

## INI activation

The extension overrides `sapi_module.pre_request_init` (PHP >= 8.5) to apply
INI-based seccomp/landlock once, before the SAPI processes the request. This
runs before POST data, cookies, and file uploads are read. On older PHP
versions, INI activation falls back to RINIT.

The `seccomp()` and `landlock()` PHP functions always work on any PHP version.

## INI directives

| Directive | Description |
|---|---|
| `linux.seccomp_action` | Default action for blocked syscalls: `kill` (default), `errno`, `log`, `trap` |
| `linux.seccomp_allow` | Comma-separated list of allowed syscall names |
| `linux.landlock` | Comma-separated `path:permissions` pairs |

The landlock directive format is `path:permissions[,path:permissions,...]`.
Valid permissions are `r` (read), `w` (write), `x` (execute), and `c` (create).
End with `null:null` to apply the ruleset:

```ini
linux.landlock = /:r,/tmp:rwc,/var/cache:rwc,null:null
```

These can be set in `php.ini`, in PHP-FPM pool configuration with
`php_admin_value`, or on the command line with `-d`:

```sh
php -dlinux.landlock='/:r,/tmp:rwc,null:null' script.php
```

## seccomp usage

seccomp restricts which system calls the process can make. The first argument
is the default action for syscalls not in the allow list. The second argument
is an array of allowed syscall names (or numbers).

```php
// Allow only basic I/O syscalls, kill on anything else
seccomp(SECCOMP_ACT_KILL, [
    'read', 'write', 'close', 'fstat', 'mmap', 'mprotect', 'munmap',
    'brk', 'rt_sigaction', 'rt_sigprocmask', 'rt_sigreturn',
    'exit_group', 'openat', 'newfstatat',
]);
```

Return `ENOSYS` instead of killing (useful for debugging):

```php
seccomp(SECCOMP_ACT_ERRNO, [
    'read', 'write', 'close', 'exit_group', ...
]);
```

Available action constants:

| Constant | Description |
|---|---|
| `SECCOMP_ACT_KILL` | Kill the process (SIGSYS) |
| `SECCOMP_ACT_KILL_PROCESS` | Same as `SECCOMP_ACT_KILL` |
| `SECCOMP_ACT_TRAP` | Send SIGSYS signal |
| `SECCOMP_ACT_ERRNO` | Return ENOSYS to caller |
| `SECCOMP_ACT_LOG` | Allow but log the syscall |
| `SECCOMP_ACT_ALLOW` | Allow the syscall |

Seccomp filters are cumulative: each `seccomp()` call adds another filter
layer. A syscall must pass all filters.

If the call fails, a `SeccompException` (extends `RuntimeException`) is thrown.

### Debugging violations

Seccomp violations with `SECCOMP_ACT_KILL` are logged by the kernel:

```sh
dmesg | grep audit
grep audit /var/log/kern.log
```

A typical message:

```
audit: type=1326 audit(1234567890.123:456): auid=1000 uid=33 gid=33 ses=1
subj=unconfined pid=12345 comm="php-fpm" exe="/usr/sbin/php-fpm8.3"
sig=31 arch=c000003e syscall=41 compat=0 ip=0x7f... code=0x80000000
```

The `syscall=41` can be resolved with `ausyscall 41` (shows `socket`).

## landlock usage

landlock restricts filesystem access. Add rules for allowed paths, then
call `landlock()` with no arguments to apply the restrictions.

```php
// Allow read access to /var/www
landlock('/var/www', 'r');

// Allow read/write/create in /tmp
landlock('/tmp', 'rwc');

// Apply the ruleset — paths not listed are now blocked
landlock();

// Works: /var/www was allowed for reading
print_r(scandir('/var/www'));

// Fails with EACCES: /etc was not listed
print_r(@scandir('/etc'));
```

**Important:** Landlock rules do not take effect until `landlock()` is called
with no arguments to apply the ruleset.

Permissions:

| Permission | Description |
|---|---|
| `r` | Read files and list directories |
| `w` | Write, remove files and directories, truncate (ABI v3+) |
| `x` | Execute files |
| `c` | Create files, directories, symlinks, sockets, pipes, devices; move (ABI v2+) |

After applying, you can create a new set of rules and apply again to further
restrict. Each application can only narrow access, never widen it.

If the call fails, a `LandlockException` (extends `RuntimeException`) is thrown.

## PHP-FPM configuration

Set restrictions per pool in your PHP-FPM config:

```ini
[www]
user = www-data
group = www-data

pm = dynamic
pm.max_children = 5
pm.start_servers = 2
pm.min_spare_servers = 1
pm.max_spare_servers = 3
pm.max_requests = 1

listen = /run/php/php-fpm.sock
php_admin_value[linux.landlock] = /:r,/tmp:rwc,/var/log/app:rwc,/var/cache/app:rwc,null:null
```

## Tips

- **Apply landlock.** Always end the INI directive with `null:null` or call
  `landlock()` with no arguments from PHP code. Without applying, the rules
  have no effect.

- **Set `pm.max_requests = 1`** in PHP-FPM. If a script calls `seccomp()` or
  `landlock()` to tighten restrictions beyond the INI defaults, those
  restrictions are permanent — the worker cannot handle a subsequent request
  that needs broader access.

- **Landlock ABI versioning.** Landlock gains new capabilities with each kernel
  version. The extension detects the ABI version at runtime and uses only
  supported access rights. Older kernels provide less granular restrictions
  but don't fail.

- **seccomp is architecture-specific.** Syscall names and numbers vary between
  architectures (x86_64, aarch64, etc.). The extension uses libseccomp to
  resolve names portably.

## Installation

Install dependencies:

```sh
# Debian/Ubuntu
apt install libseccomp-dev php-dev

# Fedora/RHEL
dnf install libseccomp-devel php-devel
```

Build from source:

```sh
git clone https://github.com/tvlooy/php-seccomp
cd php-seccomp
phpize
./configure
make
sudo make install
```

Enable the extension:

```sh
echo 'extension=seccomp' > /etc/php/8.3/mods-available/seccomp.ini
phpenmod seccomp
php -m | grep seccomp
```

Run the tests:

```sh
NO_INTERACTION=1 make test
```
