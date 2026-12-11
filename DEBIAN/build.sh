#!/bin/sh
set -e

PHP_VERSION="$1"
PKG_VERSION="$2"
DISTRO="$3"
ARCH=$(dpkg --print-architecture)
PKG_NAME="php${PHP_VERSION}-seccomp"

apt-get update -qq
apt-get install -y -qq --no-install-recommends \
    ca-certificates curl gnupg > /dev/null 2>&1

curl -sSL https://packages.sury.org/php/apt.gpg \
    | gpg --dearmor -o /usr/share/keyrings/sury-php.gpg
echo "deb [signed-by=/usr/share/keyrings/sury-php.gpg] https://packages.sury.org/php/ $(. /etc/os-release && echo "$VERSION_CODENAME") main" \
    > /etc/apt/sources.list.d/sury-php.list

apt-get update -qq
apt-get install -y -qq --no-install-recommends \
    php${PHP_VERSION}-dev libseccomp-dev make gcc > /dev/null 2>&1

ACTUAL_VERSION=$(php-config${PHP_VERSION} --version | cut -d. -f1,2)
if [ "$ACTUAL_VERSION" != "$PHP_VERSION" ]; then
    echo "ERROR: requested PHP ${PHP_VERSION} but got ${ACTUAL_VERSION}" >&2
    exit 1
fi

mkdir -p /tmp/build/tests /tmp/build/DEBIAN
cp /src/seccomp.c /src/php_seccomp.h /src/config.m4 /tmp/build/
cp /src/tests/*.phpt /tmp/build/tests/
cp /src/DEBIAN/control /tmp/build/DEBIAN/
cd /tmp/build
phpize${PHP_VERSION}
./configure --with-php-config=php-config${PHP_VERSION}
make -j"$(nproc)"

PHP_EXECUTABLE=$(php-config${PHP_VERSION} --php-binary)
NO_INTERACTION=1 TEST_PHP_EXECUTABLE="${PHP_EXECUTABLE}" \
    "${PHP_EXECUTABLE}" run-tests.php -n \
    -d "zend_extension=$(pwd)/modules/seccomp.so" \
    -d "extension_dir=$(pwd)/modules/" tests/

PHP_API=$(php-config${PHP_VERSION} --phpapi)
EXT_DIR="/usr/lib/php/${PHP_API}"
MODS_DIR="/etc/php/${PHP_VERSION}/mods-available"
PKG="${PKG_NAME}_${PKG_VERSION}~${DISTRO}_${ARCH}"
ROOT="/tmp/${PKG}"

mkdir -p "${ROOT}${EXT_DIR}" "${ROOT}${MODS_DIR}" "${ROOT}/DEBIAN"
cp modules/seccomp.so "${ROOT}${EXT_DIR}/"
cat > "${ROOT}${MODS_DIR}/seccomp.ini" <<EOF
; priority=50
zend_extension=seccomp.so
EOF

sed -e "s/##VERSION##/${PKG_VERSION}~${DISTRO}/" \
    -e "s/##ARCH##/${ARCH}/" \
    -e "s/^Package: php-seccomp/Package: ${PKG_NAME}/" \
    -e "s/##PHP_DEPENDS##/phpapi-${PHP_API}/" \
    /src/DEBIAN/control > "${ROOT}/DEBIAN/control"

sed "s/__PHP_VERSION__/${PHP_VERSION}/g" \
    /src/DEBIAN/postinst > "${ROOT}/DEBIAN/postinst"
sed "s/__PHP_VERSION__/${PHP_VERSION}/g" \
    /src/DEBIAN/postrm > "${ROOT}/DEBIAN/postrm"
chmod 755 "${ROOT}/DEBIAN/postinst" "${ROOT}/DEBIAN/postrm"

dpkg-deb --build "${ROOT}" /dist/
