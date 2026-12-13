#!/bin/bash
# Builds KGB_Archiver-<version>-x86_64.AppImage (+ .zsync): the Qt 6 graphical interface "kgb-archiver" and the command
# line program "kgb" in one portable file for x86-64 Linux.
#
#   sudo packaging/appimage/make-chroot.sh /srv/kgb-bullseye              (once: the Debian 11 build environment)
#   sudo packaging/appimage/build-appimage.sh --chroot /srv/kgb-bullseye   (the working tree; output in out/appimage)
#   sudo packaging/appimage/build-appimage.sh --chroot /srv/kgb-bullseye --tag v2.3.0
#
# Options:
#   --chroot DIR   run the build inside this chroot (made by make-chroot.sh; needs root). Without it the build runs on
#                  this system, which must have an OLD glibc (the AppImage needs at least the glibc it was built with);
#                  the glibc check at the end fails the build when a file needs more than KGB_MAX_GLIBC.
#   --tag TAG      build the source of this git tag (git archive) instead of the working tree. The helper files of the
#                  AppImage (AppRun, this script) always come from the working tree.
#   --cache DIR    downloaded tools and Qt (default: ~/.cache/kgb-appimage); verified by SHA-256 / by aqtinstall
#   --out DIR      where the AppImage and the .zsync file go (default: <repository>/out/appimage)
#
# How the portability is obtained: the AppImage is built on Debian 11 (glibc 2.31, GCC 10), the Qt 6 libraries are the
# official binaries of the Qt Company (built on RHEL 8.4, glibc 2.28; fetched with aqtinstall), and everything else
# the program needs (xcb libraries, xkbcommon, OpenSSL libcrypto, ...) is taken from the same Debian 11 and bundled.
# The AppImage therefore runs on every distribution with glibc 2.31 or newer; libc, libstdc++, OpenGL and fontconfig
# come from the host (linuxdeploy's exclude list).
#
# Environment: KGB_QT_VERSION (6.5.3), KGB_QT_MIRROR (https://download.qt.io), KGB_MAX_GLIBC (2.31).
set -euo pipefail

# ---- pinned tools (everything is verified by SHA-256 before it is used) ----
LINUXDEPLOY_URL=https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage
LINUXDEPLOY_SHA256=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
LINUXDEPLOY_QT_URL=https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage
LINUXDEPLOY_QT_SHA256=15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724
APPIMAGETOOL_URL=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
APPIMAGETOOL_SHA256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
RUNTIME_URL=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
RUNTIME_SHA256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
AQTINSTALL_VERSION=3.3.0
QT_VERSION=${KGB_QT_VERSION:-6.5.3}
QT_MIRROR=${KGB_QT_MIRROR:-https://download.qt.io}
MAX_GLIBC=${KGB_MAX_GLIBC:-2.31}
UPDATE_INFO='gh-releases-zsync|awatarpc123|kgb-archiver-modernized|latest|KGB_Archiver-*x86_64.AppImage.zsync'
SOURCES="CMakeLists.txt LICENSE linux src third_party"

die() { echo "build-appimage: $*" >&2; exit 1; }

# =====================================================================================================================
# inner part: runs in the build environment (the chroot, or this system)
# =====================================================================================================================
inner() {
	local W=$KGB_WORK C=$KGB_CACHE O=$KGB_OUT
	export APPIMAGE_EXTRACT_AND_RUN=1 NO_STRIP=1 ARCH=x86_64
	unset DISPLAY WAYLAND_DISPLAY
	mkdir -p "$C/tools" "$C/qt" "$O"

	fetch() { # url sha256 file
		local f=$C/tools/$3
		if [ ! -x "$f" ] || [ "$(sha256sum "$f" | cut -d' ' -f1)" != "$2" ]; then
			echo "== downloading $3"
			curl -fL --retry 3 -o "$f.part" "$1"
			[ "$(sha256sum "$f.part" | cut -d' ' -f1)" = "$2" ] || die "SHA-256 of $3 differs from the pinned value"
			mv "$f.part" "$f"
			chmod +x "$f"
		fi
	}
	fetch "$LINUXDEPLOY_URL" "$LINUXDEPLOY_SHA256" linuxdeploy-x86_64.AppImage
	fetch "$LINUXDEPLOY_QT_URL" "$LINUXDEPLOY_QT_SHA256" linuxdeploy-plugin-qt-x86_64.AppImage
	fetch "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA256" appimagetool-x86_64.AppImage
	fetch "$RUNTIME_URL" "$RUNTIME_SHA256" runtime-x86_64

	# ---- Qt 6: the official binaries (aqtinstall checks them against the checksums of download.qt.io) ----
	local QT=$C/qt/$QT_VERSION/gcc_64
	if [ ! -f "$QT/.kgb-complete" ]; then
		echo "== Qt $QT_VERSION"
		python3 -m venv "$C/aqt-venv"
		"$C/aqt-venv/bin/pip" install -q "aqtinstall==$AQTINSTALL_VERSION"
		local try
		for try in 1 2 3; do
			"$C/aqt-venv/bin/aqt" install-qt linux desktop "$QT_VERSION" gcc_64 -b "$QT_MIRROR" -O "$C/qt" \
				--archives qtbase qtsvg qttools qttranslations qtwayland icu && break
			[ "$try" -lt 3 ] || die "downloading Qt failed (try another mirror: KGB_QT_MIRROR=https://ftp.fau.de/qtproject)"
		done
		[ -f "$QT/lib/cmake/Qt6LinguistTools/Qt6LinguistToolsConfig.cmake" ] && [ -x "$QT/bin/qmake" ] || die "the Qt installation is incomplete"
		touch "$QT/.kgb-complete"
	fi

	# ---- build ----
	echo "== source and build"
	rm -rf "$W/src" "$W/build" "$W/AppDir"
	mkdir -p "$W/src" "$W/AppDir"
	tar -C "$W/src" -xf "$W/src.tar"
	local VERSION
	VERSION=$(sed -n 's/^project(kgb VERSION \([0-9.]*\).*/\1/p' "$W/src/CMakeLists.txt")
	[ -n "$VERSION" ] || die "cannot read the version from CMakeLists.txt"
	cmake -S "$W/src" -B "$W/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
		-DKGB_BUILD_GUI=ON -DCMAKE_PREFIX_PATH="$QT" -DCMAKE_SKIP_INSTALL_RPATH=ON >"$W/cmake.log" 2>&1 || { tail -30 "$W/cmake.log"; die "cmake failed"; }
	cmake --build "$W/build" -j "$(nproc)" >"$W/make.log" 2>&1 || { tail -40 "$W/make.log"; die "build failed"; }
	DESTDIR="$W/AppDir" cmake --install "$W/build" --component cli >/dev/null
	DESTDIR="$W/AppDir" cmake --install "$W/build" --component gui >/dev/null
	local AD=$W/AppDir
	# the file manager integration (KDE service menus, Nautilus extension, MIME database) belongs to a system package
	rm -rf "$AD/usr/share/kio" "$AD/usr/share/nautilus-python" "$AD/usr/share/mime"

	# ---- bundle the libraries and Qt plugins ----
	echo "== linuxdeploy"
	cp "$C/tools/linuxdeploy-plugin-qt-x86_64.AppImage" "$W/linuxdeploy-plugin-qt"
	cp "$C/tools/linuxdeploy-x86_64.AppImage" "$W/linuxdeploy"
	export PATH="$W:$PATH"
	export QMAKE="$QT/bin/qmake"
	export LD_LIBRARY_PATH="$QT/lib"
	export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so;libqwayland-generic.so;libqwayland-egl.so"
	export EXTRA_QT_PLUGINS="iconengines;imageformats;platformthemes;wayland-decoration-client;wayland-graphics-integration-client;wayland-shell-integration"
	"$W/linuxdeploy" --appdir "$AD" --plugin qt \
		--executable "$AD/usr/bin/kgb-archiver" --executable "$AD/usr/bin/kgb" \
		--desktop-file "$AD/usr/share/applications/kgb-archiver.desktop" \
		--icon-file "$AD/usr/share/icons/hicolor/256x256/apps/kgb-archiver.png" \
		>"$W/linuxdeploy.log" 2>&1 || { tail -40 "$W/linuxdeploy.log"; die "linuxdeploy failed"; }
	unset LD_LIBRARY_PATH

	# our own AppRun (a plain sh script) instead of the generated one; the Qt environment is set by usr/bin/qt.conf
	install -m755 "$W/helpers/AppRun" "$AD/AppRun"
	rm -rf "$AD/AppRun.wrapped" "$AD/apprun-hooks"
	# Qt's own translations of the standard buttons and dialogs (the GUI loads qtbase_<lang>.qm)
	[ -f "$AD/usr/translations/qtbase_pl.qm" ] || die "linuxdeploy did not bundle the Qt translations"
	# the platform plugins that make no sense in a desktop AppImage
	rm -f "$AD"/usr/plugins/platforms/libqeglfs*.so "$AD"/usr/plugins/platforms/libqlinuxfb.so "$AD"/usr/plugins/platforms/libqvnc.so
	rm -rf "$AD"/usr/plugins/egldeviceintegrations
	find "$AD/usr/plugins" -type d -empty -delete

	# AppStream metadata and licences of the bundled libraries
	install -Dm644 "$W/src/linux/gui/data/io.github.awatarpc123.kgb-archiver.metainfo.xml" \
		"$AD/usr/share/metainfo/io.github.awatarpc123.kgb-archiver.metainfo.xml"
	bundled_notice "$AD" "$QT" "$VERSION"

	# ---- checks: desktop file, AppStream, glibc ----
	desktop-file-validate "$AD/usr/share/applications/kgb-archiver.desktop" || die "desktop file invalid"
	if command -v appstreamcli >/dev/null; then
		# the appstreamcli of an old build environment (Debian 11: 0.14) is stricter about newer tags; the outer script validates again
		appstreamcli validate --no-net "$AD/usr/share/metainfo/io.github.awatarpc123.kgb-archiver.metainfo.xml" || echo "build-appimage: warning: appstreamcli of the build environment reports problems (see above)"
	fi
	glibc_report "$AD" "$O/KGB_Archiver-$VERSION-x86_64.AppImage.glibc.txt"

	# ---- the AppImage ----
	echo "== appimagetool"
	local OUTFILE=$O/KGB_Archiver-$VERSION-x86_64.AppImage
	rm -f "$OUTFILE" "$OUTFILE.zsync"
	( cd "$O" && "$C/tools/appimagetool-x86_64.AppImage" --runtime-file "$C/tools/runtime-x86_64" --comp zstd \
		--mksquashfs-opt -Xcompression-level --mksquashfs-opt 19 -u "$UPDATE_INFO" "$AD" "$OUTFILE" ) >"$W/appimagetool.log" 2>&1 \
		|| { tail -30 "$W/appimagetool.log"; die "appimagetool failed"; }
	ls -l "$O"/KGB_Archiver-"$VERSION"-x86_64.AppImage*
	( cd "$O" && sha256sum KGB_Archiver-"$VERSION"-x86_64.AppImage KGB_Archiver-"$VERSION"-x86_64.AppImage.zsync | tee SHA256SUMS-appimage.txt )
}

# the highest GLIBC_ / GLIBCXX_ / CXXABI_ version every ELF file of the AppDir needs; fails above KGB_MAX_GLIBC
glibc_report() { # appdir report-file
	local ad=$1 rep=$2 f g gx cx overall=0.0 line
	: >"$rep"
	while IFS= read -r -d '' f; do
		file -b "$f" | grep -q '^ELF' || continue
		g=$(objdump -T "$f" 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -Vu | tail -1 || true)
		gx=$(objdump -T "$f" 2>/dev/null | grep -o 'GLIBCXX_[0-9.]*' | sed 's/GLIBCXX_//' | sort -Vu | tail -1 || true)
		cx=$(objdump -T "$f" 2>/dev/null | grep -o 'CXXABI_[0-9.]*' | sed 's/CXXABI_//' | sort -Vu | tail -1 || true)
		printf '%-8s %-9s %-8s %s\n' "${g:--}" "${gx:--}" "${cx:--}" "${f#"$ad"/}" >>"$rep"
		if [ -n "$g" ] && [ "$(printf '%s\n%s\n' "$g" "$overall" | sort -V | tail -1)" != "$overall" ]; then overall=$g; fi
	done < <(find "$ad" -type f -print0)
	sort -V -o "$rep" "$rep"
	line="highest GLIBC symbol version needed by any file: $overall (limit $MAX_GLIBC)"
	{ echo; echo "GLIBC    GLIBCXX   CXXABI   file (columns: highest version needed)"; echo "$line"; } >>"$rep"
	echo "== $line"
	tail -12 "$rep" | head -10
	[ "$(printf '%s\n%s\n' "$overall" "$MAX_GLIBC" | sort -V | tail -1)" = "$MAX_GLIBC" ] || die "a file needs glibc $overall, more than the allowed $MAX_GLIBC"
}

# usr/share/doc: the licence texts (GPL-2 of the program, LGPL-3 and GPL-3 for Qt, the Debian copyright files of the
# bundled libraries) and the notice about the bundled libraries, with the way to replace Qt
bundled_notice() { # appdir qtdir version
	local ad=$1 qt=$2 version=$3 f pkg real seen=" " d=$1/usr/share/doc/kgb-archiver
	mkdir -p "$d/licenses"
	install -m644 "$W/src/LICENSE" "$d/licenses/GPL-2.0.txt"
	for f in LGPL-3 GPL-3; do
		[ -f "/usr/share/common-licenses/$f" ] || die "/usr/share/common-licenses/$f is missing in the build environment"
		install -m644 "/usr/share/common-licenses/$f" "$d/licenses/$f.0.txt"
	done
	{
		echo "KGB Archiver $version - bundled libraries and licences"
		echo
		echo "KGB Archiver itself is free software under the GNU General Public License, version 2 or (at your option) any later"
		echo "version: licenses/GPL-2.0.txt (the copyright file of the program is usr/share/doc/kgb-archiver/copyright)."
		echo "The source code of this version: https://github.com/awatarpc123/kgb-archiver-modernized (tag v$version)."
		echo
		echo "This AppImage also contains these libraries (all as ordinary shared libraries, usr/lib/*.so*):"
		echo
		echo "- Qt $QT_VERSION: QtCore, QtGui, QtWidgets, QtSvg, QtDBus, QtWaylandClient, QtXcbQpa, QtOpenGL and the Qt plugins"
		echo "  (usr/plugins). The official binaries of The Qt Company, used under the GNU Lesser General Public License,"
		echo "  version 3: licenses/LGPL-3.0.txt, which refers to the GNU General Public License, version 3: licenses/GPL-3.0.txt."
		echo "  Qt is copyright (C) The Qt Company Ltd. and other contributors; see https://www.qt.io/licensing/"
		echo "  Corresponding source code of Qt $QT_VERSION: https://download.qt.io/archive/qt/${QT_VERSION%.*}/$QT_VERSION/single/"
		echo "  (the official binaries were built from it by The Qt Company; they are not modified here)."
		echo "- ICU 56 (the libicu* libraries shipped with Qt): Unicode License, https://www.unicode.org/license.txt"
		echo "- the Debian 11 libraries listed below (OpenSSL libcrypto, xcb, xkbcommon, glib, libpng, ...), unmodified, each with its"
		echo "  copyright file in usr/share/doc/<package>/copyright."
		echo
		echo "Replacing Qt (LGPL-3.0 section 4): the Qt libraries are plain files, they are not linked statically into the programs."
		echo "Extract the AppImage:        ./KGB_Archiver-$version-x86_64.AppImage --appimage-extract"
		echo "Replace libQt6*.so.6 in squashfs-root/usr/lib and the plugins in squashfs-root/usr/plugins with your own build of"
		echo "Qt ${QT_VERSION%.*} (the same minor version, binary compatible), then run squashfs-root/AppRun, or make a new AppImage"
		echo "with appimagetool squashfs-root. The programs find the libraries through their RUNPATH (\$ORIGIN/../lib)."
		echo "Rebuilding the whole AppImage: packaging/appimage/build-appimage.sh in the source repository."
		echo
		echo "Debian packages bundled:"
	} >"$d/BUNDLED-LIBRARIES.txt"
	while IFS= read -r -d '' f; do
		real=$(readlink -f "/usr/lib/x86_64-linux-gnu/$(basename "$f")" 2>/dev/null || true)
		[ -e "$real" ] || continue
		pkg=$(dpkg -S "$real" 2>/dev/null | head -1 | cut -d: -f1 || true)
		[ -n "$pkg" ] || continue
		case "$seen" in *" $pkg "*) continue ;; esac
		seen="$seen$pkg "
		echo "  $pkg $(dpkg-query -W -f='${Version}' "$pkg")" >>"$d/BUNDLED-LIBRARIES.txt"
		if [ -f "/usr/share/doc/$pkg/copyright" ]; then
			install -Dm644 "/usr/share/doc/$pkg/copyright" "$ad/usr/share/doc/$pkg/copyright"
		fi
	done < <(find "$ad/usr/lib" -maxdepth 1 -name '*.so*' -print0)
}
# =====================================================================================================================
# outer part: prepares the source and starts the inner part (in the chroot)
# =====================================================================================================================
if [ "${1:-}" = "--inner" ]; then
	inner
	exit 0
fi

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
HELPERS=$ROOT/packaging/appimage
TAG= CHROOT= CACHE=${XDG_CACHE_HOME:-$HOME/.cache}/kgb-appimage OUT=$ROOT/out/appimage
while [ $# -gt 0 ]; do
	case $1 in
		--tag) TAG=${2:?}; shift 2 ;;
		--chroot) CHROOT=${2:?}; shift 2 ;;
		--cache) CACHE=${2:?}; shift 2 ;;
		--out) OUT=${2:?}; shift 2 ;;
		-h | --help) sed -n '2,/^set -euo/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; exit 0 ;;
		*) die "unknown option $1 (see --help)" ;;
	esac
done
[ "$(uname -m)" = x86_64 ] || die "x86-64 only"
mkdir -p "$CACHE" "$OUT"
CACHE=$(cd "$CACHE" && pwd)
OUT=$(cd "$OUT" && pwd)
WORK=$(mktemp -d "${TMPDIR:-/tmp}/kgb-appimage.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

# the source: a git tag (git archive), or the working tree (tracked files and files not ignored by git)
if [ -n "$TAG" ]; then
	git -C "$ROOT" rev-parse -q --verify "$TAG^{commit}" >/dev/null || die "no such tag: $TAG"
	git -C "$ROOT" archive --format=tar "$TAG" $SOURCES >"$WORK/src.tar"
	SOURCE_DATE_EPOCH=$(git -C "$ROOT" log -1 --format=%ct "$TAG")
elif git -C "$ROOT" rev-parse --git-dir >/dev/null 2>&1; then
	( cd "$ROOT" && git ls-files -z --cached --others --exclude-standard -- $SOURCES | tar --null -T - -cf "$WORK/src.tar" )
	SOURCE_DATE_EPOCH=$(git -C "$ROOT" log -1 --format=%ct)
else
	( cd "$ROOT" && tar -cf "$WORK/src.tar" $SOURCES )
	SOURCE_DATE_EPOCH=$(date +%s)
fi
export SOURCE_DATE_EPOCH
mkdir -p "$WORK/helpers"
cp "$HELPERS/AppRun" "$HELPERS/build-appimage.sh" "$WORK/helpers/"

if [ -n "$CHROOT" ]; then
	[ "$(id -u)" = 0 ] || die "--chroot needs root"
	[ -x "$CHROOT/bin/bash" ] || die "$CHROOT is not a chroot (make one with make-chroot.sh)"
	mounted=()
	bind() { mkdir -p "$CHROOT$2"; mount --bind "$1" "$CHROOT$2"; mounted+=("$CHROOT$2"); }
	cleanup() { local i; for ((i=${#mounted[@]}-1; i>=0; i--)); do umount -l "${mounted[$i]}" || true; done; rm -rf "$WORK"; }
	trap cleanup EXIT
	bind "$WORK" /kgb-build
	bind "$CACHE" /kgb-cache
	bind "$OUT" /kgb-out
	bind /dev /dev
	mount -t proc proc "$CHROOT/proc"; mounted+=("$CHROOT/proc")
	cp /etc/resolv.conf "$CHROOT/etc/resolv.conf"
	env -i HOME=/root PATH=/usr/sbin:/usr/bin:/sbin:/bin LANG=C.UTF-8 TERM=dumb SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH" \
		KGB_WORK=/kgb-build KGB_CACHE=/kgb-cache KGB_OUT=/kgb-out KGB_QT_VERSION="$QT_VERSION" KGB_QT_MIRROR="$QT_MIRROR" KGB_MAX_GLIBC="$MAX_GLIBC" \
		chroot "$CHROOT" /bin/bash /kgb-build/helpers/build-appimage.sh --inner
else
	echo "build-appimage: no --chroot: building on this system ($(ldd --version | head -1)); the AppImage needs at least this glibc"
	KGB_WORK=$WORK KGB_CACHE=$CACHE KGB_OUT=$OUT bash "$WORK/helpers/build-appimage.sh" --inner
fi
# AppStream: validate the metadata with the appstreamcli of this (the outer) system, when there is one
if command -v appstreamcli >/dev/null 2>&1; then
	echo "== appstreamcli validate --no-net"
	appstreamcli validate --no-net "$ROOT/linux/gui/data/io.github.awatarpc123.kgb-archiver.metainfo.xml"
fi
