#!/bin/bash
# Creates the build environment of the AppImage: a Debian 11 "bullseye" chroot (glibc 2.31, GCC 10) with the packages
# the build needs. The AppImage is built against this old glibc so that it runs on every distribution with glibc 2.31
# or newer (see README of the AppImage in the main README).
#
#   sudo packaging/appimage/make-chroot.sh /srv/kgb-bullseye
#
# Needs root and debootstrap (Debian, Ubuntu: apt install debootstrap). Then:
#   sudo packaging/appimage/build-appimage.sh --chroot /srv/kgb-bullseye
set -euo pipefail
DIR=${1:?usage: make-chroot.sh DIRECTORY}
SUITE=${KGB_CHROOT_SUITE:-bullseye}
MIRROR=${KGB_CHROOT_MIRROR:-http://deb.debian.org/debian}
[ "$(id -u)" = 0 ] || { echo "make-chroot.sh needs root" >&2; exit 1; }
command -v debootstrap >/dev/null || { echo "debootstrap is not installed" >&2; exit 1; }

if [ ! -x "$DIR/bin/bash" ]; then
	mkdir -p "$DIR"
	debootstrap --variant=minbase "$SUITE" "$DIR" "$MIRROR"
fi

# the packages: compiler and CMake, OpenSSL (libcrypto), Python (aqtinstall downloads the official Qt binaries) and
# the libraries the official Qt 6 binaries and their platform plugins need (they are bundled into the AppImage)
cat >"$DIR/tmp/kgb-chroot-setup.sh" <<'EOF'
set -e
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential cmake ninja-build libssl-dev ca-certificates curl \
	git file patchelf zsync binutils desktop-file-utils appstream xz-utils gzip tar python3 python3-venv python3-pip \
	libgl1-mesa-dev libglu1-mesa-dev libegl1-mesa-dev libxkbcommon-dev libxkbcommon-x11-0 libfontconfig1 libfreetype6 \
	libdbus-1-3 libglib2.0-0 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0 \
	libxcb-render-util0 libxcb-shape0 libxcb-xfixes0 libxcb-xinerama0 libxcb-xkb1 libxcb-sync1 libxcb-shm0 \
	libx11-xcb1 libxrender1 libsm6 libice6 libwayland-client0 libwayland-cursor0 libwayland-egl1 libpng16-16 \
	libjpeg62-turbo libharfbuzz0b zlib1g
EOF
mount --bind /dev "$DIR/dev" 2>/dev/null || true
mount -t proc proc "$DIR/proc" 2>/dev/null || true
cp /etc/resolv.conf "$DIR/etc/resolv.conf"
trap 'umount -l "$DIR/proc" 2>/dev/null || true; umount -l "$DIR/dev" 2>/dev/null || true' EXIT
chroot "$DIR" /bin/bash /tmp/kgb-chroot-setup.sh
rm -f "$DIR/tmp/kgb-chroot-setup.sh"
echo "chroot ready: $DIR ($(chroot "$DIR" ldd --version | head -1))"
