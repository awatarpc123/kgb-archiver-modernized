#!/bin/sh
# Builds kgb_<version>-<revision>_amd64.deb from this source tree (Debian, Ubuntu and derivatives; amd64 only).
#
#   packaging/deb/build-deb.sh [output-directory]       (default: the current directory)
#
# Needs: cmake, ninja-build or make, g++, libssl-dev, gzip, dpkg-dev (dpkg-deb, dpkg-shlibdeps,
# dpkg-buildflags) and binutils (strip). Run lintian on the result: lintian kgb_*.deb
#
# Environment:
#   KGB_DEB_REVISION     Debian revision (default 1)
#   KGB_DEB_MAINTAINER   the Maintainer field (default: a generic address; set your own for a package you publish)
#   SOURCE_DATE_EPOCH    time stamp of the changelog entry and of the files (default: the last commit, or now)
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUTDIR=$(cd "${1:-.}" && pwd)
VERSION=$(sed -n 's/^project(kgb VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")
[ -n "$VERSION" ] || { echo "cannot read the version from CMakeLists.txt" >&2; exit 1; }
REVISION=${KGB_DEB_REVISION:-1}
MAINTAINER=${KGB_DEB_MAINTAINER:-KGB Archiver packagers <noreply@example.org>}
ARCH=$(dpkg --print-architecture)
[ "$ARCH" = amd64 ] || { echo "only amd64 is supported (the codecs need x86-64 SSE2), this is $ARCH" >&2; exit 1; }
if [ -z "${SOURCE_DATE_EPOCH:-}" ]; then
	SOURCE_DATE_EPOCH=$(git -C "$ROOT" log -1 --format=%ct 2>/dev/null || date +%s)
fi
export SOURCE_DATE_EPOCH

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
STAGE=$TMP/stage
BUILD=$TMP/build
mkdir -p "$STAGE" "$BUILD"

# the Debian build flags (hardening, fortify, relro, ...) as the normal packages get them
export DEB_BUILD_MAINT_OPTIONS="hardening=+all"
eval "$(dpkg-buildflags --export=sh)"
GEN=
command -v ninja >/dev/null 2>&1 && GEN="-G Ninja"
# shellcheck disable=SC2086
cmake -S "$ROOT" -B "$BUILD" $GEN -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
	-DCMAKE_INSTALL_DOCDIR=share/doc/kgb -DCMAKE_SKIP_RPATH=ON
cmake --build "$BUILD" -j "$(nproc)"
DESTDIR=$STAGE cmake --install "$BUILD"
strip --strip-unneeded --remove-section=.comment "$STAGE/usr/bin/kgb"

# documentation: the changelog (required by the policy) and the copyright file (installed by cmake)
DOC=$STAGE/usr/share/doc/kgb
mkdir -p "$DOC"
DATE=$(date -R -u -d "@$SOURCE_DATE_EPOCH")
{
	echo "kgb ($VERSION-$REVISION) unstable; urgency=low"
	echo
	echo "  * Command line program of KGB Archiver 2 - Modernized $VERSION."
	echo "  * Reads and writes KGB2 and KGB3, compatible with the Windows version."
	echo
	echo " -- $MAINTAINER  $DATE"
} | gzip -9n > "$DOC/changelog.Debian.gz"
[ -f "$DOC/copyright" ] || { echo "copyright file is missing from the installation" >&2; exit 1; }

# Depends from the libraries the binary really uses
mkdir -p "$TMP/debian"
printf 'Source: kgb\n\nPackage: kgb\nArchitecture: any\n' > "$TMP/debian/control"
DEPS=$(cd "$TMP" && dpkg-shlibdeps -O -e "$STAGE/usr/bin/kgb" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')
[ -n "$DEPS" ] || { echo "dpkg-shlibdeps found nothing" >&2; exit 1; }

SIZE=$(du -sk --apparent-size "$STAGE" | cut -f1)
mkdir -p "$STAGE/DEBIAN"
cat > "$STAGE/DEBIAN/control" <<EOF
Package: kgb
Version: $VERSION-$REVISION
Architecture: $ARCH
Maintainer: $MAINTAINER
Installed-Size: $SIZE
Depends: $DEPS
Section: utils
Priority: optional
Homepage: https://github.com/awatarpc123/kgb-archiver-modernized
Description: command line archiver with PAQ and Zstandard compression
 KGB Archiver 2 - Modernized, the command line version. It creates and extracts
 KGB2 archives (PAQ0 to PAQ8 compressors) and the newer KGB3 archives (PAQ7,
 PAQ8 and Zstandard, block based, multi-threaded), optionally encrypted with
 AES-256-GCM. The archives are interchangeable with the Windows version.
 .
 The PAQ7 and PAQ8 modes are slow and need a lot of memory (see the manual
 page). The self-extracting archives and the graphical user interface exist
 only for Windows.
EOF
# md5sums of the installed files
(cd "$STAGE" && find usr -type f -print0 | LC_ALL=C sort -z | xargs -0 md5sum > DEBIAN/md5sums)

# normal modes and time stamps, reproducible archive
find "$STAGE" -type d -exec chmod 755 {} +
find "$STAGE" -type f ! -perm /111 -exec chmod 644 {} +
chmod 755 "$STAGE/usr/bin/kgb"
find "$STAGE" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +

OUT=$OUTDIR/kgb_${VERSION}-${REVISION}_${ARCH}.deb
dpkg-deb --root-owner-group -Zxz --build "$STAGE" "$OUT"
echo "built $OUT"
dpkg-deb --info "$OUT" | sed -n '/Package:/,/Description:/p'
