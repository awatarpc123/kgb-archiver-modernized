#!/bin/sh
# Builds two Debian packages from this source tree (Debian, Ubuntu and derivatives; amd64 only):
#
#   kgb-archiver-cli_<version>-<revision>_amd64.deb   the command line program "kgb" (no Qt needed); it replaces the
#                                                    packages called kgb (the old 1.0b4 of Debian and Ubuntu, our 2.2.1)
#   kgb-archiver_<version>-<revision>_amd64.deb   the graphical interface "kgb-archiver" with the desktop integration
#
#   packaging/deb/build-deb.sh [output-directory]       (default: the current directory)
#
# Needs: cmake, ninja-build or make, g++, libssl-dev, gzip, dpkg-dev (dpkg-deb, dpkg-shlibdeps, dpkg-buildflags) and
# binutils (strip). For the graphical package also qt6-base-dev, libqt6svg6-dev and qt6-tools-dev (lrelease); when Qt 6
# is not found only the "kgb" package is built (KGB_DEB_GUI=0 forces that, KGB_DEB_GUI=1 makes Qt mandatory).
# Run lintian on the results: lintian kgb-archiver-cli_*.deb kgb-archiver_*.deb
#
# Environment:
#   KGB_DEB_REVISION     Debian revision (default 1)
#   KGB_DEB_MAINTAINER   the Maintainer field (default: a generic address; set your own for a package you publish)
#   KGB_DEB_GUI          0 = only the command line package, 1 = both (an error without Qt), unset = both when Qt is found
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
GUI=${KGB_DEB_GUI:-auto}

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
BUILD=$TMP/build
mkdir -p "$BUILD"

# the Debian build flags (hardening, fortify, relro, ...) as the normal packages get them
export DEB_BUILD_MAINT_OPTIONS="hardening=+all"
eval "$(dpkg-buildflags --export=sh)"
GEN=
command -v ninja >/dev/null 2>&1 && GEN="-G Ninja"
case $GUI in 0) GUIOPT=-DKGB_BUILD_GUI=OFF ;; 1) GUIOPT=-DKGB_BUILD_GUI=ON ;; *) GUIOPT= ;; esac
# shellcheck disable=SC2086
cmake -S "$ROOT" -B "$BUILD" $GEN -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
	-DCMAKE_INSTALL_DOCDIR=share/doc/kgb-archiver-cli -DCMAKE_SKIP_RPATH=ON $GUIOPT
cmake --build "$BUILD" -j "$(nproc)"
HAVE_GUI=0
[ -x "$BUILD/linux/gui/kgb-archiver" ] && HAVE_GUI=1

# make_package <package> <cmake component> <binary> <doc directory> <changelog text> <section>
#              <extra Depends> <Recommends> <Suggests> <Conflicts and Replaces>      (the Description field comes on the standard input)
make_package() {
	PKG=$1 COMP=$2 BIN=$3 DOCNAME=$4 CHANGES=$5 SECTION=$6 EXTRA=$7 RECOMMENDS=$8 SUGGESTS=$9 CONFLICTS=${10:-}
	STAGE=$TMP/stage-$PKG
	mkdir -p "$STAGE"
	DESTDIR=$STAGE cmake --install "$BUILD" --component "$COMP"
	strip --strip-unneeded --remove-section=.comment "$STAGE/usr/bin/$BIN"

	# documentation: the changelog (required by the policy) and the copyright file (installed by cmake)
	DOC=$STAGE/usr/share/doc/$DOCNAME
	mkdir -p "$DOC"
	DATE=$(date -R -u -d "@$SOURCE_DATE_EPOCH")
	{
		echo "$PKG ($VERSION-$REVISION) unstable; urgency=low"
		echo
		printf '%s\n' "$CHANGES"
		echo
		echo " -- $MAINTAINER  $DATE"
	} | gzip -9n > "$DOC/changelog.Debian.gz"
	[ -f "$DOC/copyright" ] || { echo "copyright file of $PKG is missing from the installation" >&2; exit 1; }

	# Depends from the libraries the binary really uses
	mkdir -p "$TMP/debian"
	printf 'Source: %s\n\nPackage: %s\nArchitecture: any\n' "$PKG" "$PKG" > "$TMP/debian/control"
	DEPS=$(cd "$TMP" && dpkg-shlibdeps -O -e "$STAGE/usr/bin/$BIN" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')
	[ -n "$DEPS" ] || { echo "dpkg-shlibdeps found nothing for $PKG" >&2; exit 1; }
	[ -z "$EXTRA" ] || DEPS="$DEPS, $EXTRA"

	SIZE=$(du -sk --apparent-size "$STAGE" | cut -f1)
	mkdir -p "$STAGE/DEBIAN"
	{
		echo "Package: $PKG"
		echo "Version: $VERSION-$REVISION"
		echo "Architecture: $ARCH"
		echo "Maintainer: $MAINTAINER"
		echo "Installed-Size: $SIZE"
		echo "Depends: $DEPS"
		[ -z "$RECOMMENDS" ] || echo "Recommends: $RECOMMENDS"
		[ -z "$SUGGESTS" ] || echo "Suggests: $SUGGESTS"
		[ -z "$CONFLICTS" ] || { echo "Conflicts: $CONFLICTS"; echo "Replaces: $CONFLICTS"; }
		echo "Section: $SECTION"
		echo "Priority: optional"
		echo "Homepage: https://github.com/awatarpc123/kgb-archiver-modernized"
		cat
	} > "$STAGE/DEBIAN/control"
	# md5sums of the installed files
	(cd "$STAGE" && find usr -type f -print0 | LC_ALL=C sort -z | xargs -0 md5sum > DEBIAN/md5sums)

	# normal modes and time stamps, reproducible archive
	find "$STAGE" -type d -exec chmod 755 {} +
	find "$STAGE" -type f ! -perm /111 -exec chmod 644 {} +
	chmod 755 "$STAGE/usr/bin/$BIN"
	find "$STAGE" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +

	OUT=$OUTDIR/${PKG}_${VERSION}-${REVISION}_${ARCH}.deb
	dpkg-deb --root-owner-group -Zxz --build "$STAGE" "$OUT"
	echo "built $OUT"
	dpkg-deb --info "$OUT" | sed -n '/Package:/,/Description:/p'
}

make_package kgb-archiver-cli cli kgb kgb-archiver-cli \
	"  * Command line program of KGB Archiver 2 - Modernized $VERSION.
  * Reads and writes KGB2 and KGB3, compatible with the Windows version." \
	utils "" "" "kgb-archiver" "kgb" <<'DESC'
Description: command line archiver with PAQ and Zstandard compression
 KGB Archiver 2 - Modernized, the command line version (the program kgb). It
 creates and extracts KGB2 archives (PAQ0 to PAQ8 compressors) and the newer
 KGB3 archives (PAQ7, PAQ8 and Zstandard, block based, multi-threaded),
 optionally encrypted with AES-256-GCM. The archives are interchangeable with
 the Windows version.
 .
 This package replaces the package kgb (the old KGB Archiver 1.0).
 .
 The PAQ7 and PAQ8 modes are slow and need a lot of memory (see the manual
 page). The graphical interface is in the package kgb-archiver; the
 self-extracting archives exist only for Windows.
DESC

if [ "$HAVE_GUI" = 1 ]; then
	make_package kgb-archiver gui kgb-archiver kgb-archiver \
		"  * Graphical interface of KGB Archiver 2 - Modernized $VERSION (Qt 6):
    file manager, archive window, progress window, Polish and English.
  * Desktop integration: menu entry, MIME type, Dolphin and GNOME Files menus." \
		utils "hicolor-icon-theme, shared-mime-info" "kgb-archiver-cli, qt6-translations-l10n" "python3-nautilus" <<'DESC'
Description: graphical archiver and file manager for KGB archives
 KGB Archiver 2 - Modernized with a Qt 6 graphical interface: a file manager
 with a directory tree and an address bar that also opens, tests and extracts
 KGB archives, and a window for creating new ones (PAQ1 to PAQ8 and Zstandard
 compression, KGB2 and multi-threaded KGB3 formats, AES-256-GCM encryption).
 .
 The package adds the .kgb file type, the entry in the application menu and
 the context menu entries of Dolphin (KDE) and, with python3-nautilus, of GNOME
 Files. The interface is available in Polish and English, with a light and a
 dark theme. It contains the archive engine itself; the command line program
 is in the package kgb-archiver-cli.
DESC
else
	echo "Qt 6 was not found: the package kgb-archiver was not built" >&2
fi
