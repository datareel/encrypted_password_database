#!/bin/bash
# 11/27/2026: Makes the RHEL RPMs of the Encrypted Password Database from
# an unpacked Linux binaries package (the rhel8, rhel8_openssl35, rhel9
# and rhel10 folders, common/, docs/ and smartcard_list.sh); nothing is
# compiled. Run on any RHEL host with rpm-build installed:
#
#   gui/linux/rpm/make_rpms.sh <unpacked package folder> [output folder]
#
# It makes, for each build folder the package has:
#   encrypted-password-database-<v>-1.el10.x86_64.rpm       rhel10
#   encrypted-password-database-<v>-1.el9.x86_64.rpm        rhel9
#   encrypted-password-database-<v>-1.el8.x86_64.rpm        rhel8_openssl35 (OpenSSL 3.5 built in)
#   encrypted-password-database-fips-<v>-1.el8.x86_64.rpm   rhel8 (FIPS mode hosts, system OpenSSL 1.1.1k)
# docs/LICENSE must be in the package (the EPDB license). The payload is
# xz compressed, so the RHEL 8 rpm reads the packages made on RHEL 10.

set -e
SPEC=$(cd $(dirname $0) && pwd)/encrypted-password-database.spec
PKG=$(cd "${1:?usage: $0 <unpacked package folder> [output folder]}" && pwd)
OUT=$(mkdir -p "${2:-.}" && cd "${2:-.}" && pwd)
VERSION=$(sed -n 's/^Encrypted Password Database \([0-9.]*\).*/\1/p' $PKG/README.txt | head -1)
if [ -z "${VERSION}" ]; then VERSION=$(sed -n 's/^Release \([0-9.]*\).*/\1/p' $PKG/docs/README.txt | head -1); fi
[ -n "${VERSION}" ] || { echo "ERROR: cannot read the version from $PKG/README.txt"; exit 1; }
[ -f $PKG/docs/LICENSE ] || { echo "ERROR: $PKG/docs/LICENSE is missing"; exit 1; }
[ -d $PKG/docs/help ] || { echo "ERROR: $PKG/docs/help is missing"; exit 1; }
command -v rpmbuild >/dev/null || { echo "ERROR: rpmbuild not found: sudo dnf install rpm-build"; exit 1; }
TOP=$(mktemp -d)
trap 'rm -rf $TOP' EXIT
made=0
for b in rhel10:el10:0 rhel9:el9:0 rhel8_openssl35:el8:0 rhel8:el8:1; do
  build=${b%%:*}; rest=${b#*:}; dist=${rest%%:*}; fips=${rest#*:}
  [ -f $PKG/$build/encrypted_password_database ] || continue
  (cd $PKG/$build && sha256sum -c --quiet sha256sum.txt) || { echo "ERROR: sha256 check of $PKG/$build failed"; exit 1; }
  extra=()
  [ -f $PKG/$build/fcrypt ] && extra=(--define "epdb_has_fcrypt 1")
  rpmbuild -bb --quiet --define "_topdir $TOP" --define "dist .$dist" --define "pkgdir $PKG" \
    --define "epdb_build $build" --define "epdb_version $VERSION" --define "epdb_fips $fips" "${extra[@]}" $SPEC
  made=$((made+1))
done
find $TOP/RPMS -name '*.rpm' -exec cp -v {} $OUT/ \;
(cd $OUT && for r in *.rpm; do sha256sum $r > $r.sha256sum; done)
echo "Made $made RPMs of $VERSION in $OUT"
