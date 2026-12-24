#!/bin/sh
# Builds the Arch packages and proves them. Runs as root in a container of
# Arch: docker run --rm -v "$PWD":/src -w /src archlinux:base-devel sh packaging/arch/ci.sh
distro=arch
. /src/packaging/ci-lib.sh

step "Tools"
# The image leaves the languages out; the test of the decimal comma needs one.
sed -i '/^NoExtract/d' /etc/pacman.conf
needed=$(cd "$src/packaging/arch" && bash -c '. ./PKGBUILD && echo "${makedepends[@]}"')
# shellcheck disable=SC2086
pacman -Syu --noconfirm --needed xorg-server-xvfb xorg-xauth ttf-dejavu $needed > /dev/null
pacman -S --noconfirm glibc > /dev/null
localedef -i de_DE -f UTF-8 de_DE.UTF-8

useradd -m "$user"
copy_tree

step "Build"
mkdir -p "$home/build" "$home/packages"
chown "$user" "$home/build" "$home/packages"
as_user "cd packaging/arch && BUILDDIR=$home/build PKGDEST=$home/packages makepkg -f"
cp "$home"/packages/*.pkg.tar.zst "$out/"

list_packages
for file in "$out"/*.pkg.tar.zst; do
    echo "--- ${file##*/}"
    LC_ALL=C pacman -Qip "$file" | grep -E '^(Name|Version|Arch|Provides|Depends|Optional|Conflicts|Replaces|Installed)'
    pacman -Qlpq "$file" | grep -v /assets/
done

step "Remove what the build needed"
# shellcheck disable=SC2086
pacman -D --asdeps $needed > /dev/null
while orphans=$(pacman -Qdtq); do
    # shellcheck disable=SC2086
    pacman -Rns --noconfirm $orphans > /dev/null
done
no_toolkits

# "yes": pacman asks before it replaces a package, and --noconfirm says no.
install_file() { yes | LC_ALL=C pacman -U "$1"; }

step "Install the GTK package"
install_file "$out"/jamesdsp-mobile-gtk-*.pkg.tar.zst
pacman -Q gtk4 libadwaita libsoup3 librsvg glibc gcc
pacman -Qq | grep -x -e pulseaudio -e pipewire-pulse
try "Program (GTK)" check_program
try "Screens of the GTK interface" as_user "sh tests/ui_smoke.sh gtk"

# Takes the place of pipewire-pulse, which came with the package through the
# empty package pulse-native-provider; both sound servers provide that name.
pacman -R --noconfirm pulse-native-provider
yes | LC_ALL=C pacman -S --needed pulseaudio
try "Audio service on PulseAudio" as_user "sh tests/pulse_bench.sh $home/build/jamesdsp-mobile/src/build-gtk"

step "Install the Qt package"
install_file "$out"/jamesdsp-mobile-qt-*.pkg.tar.zst
if pacman -Q jamesdsp-mobile-gtk 2>/dev/null; then echo "FAIL the GTK package is still installed"; exit 1; fi
pacman -Q | grep -E '^qt6-'
ls /usr/lib/qt6/plugins/platforms /usr/lib/qt6/plugins/tls /usr/lib/qt6/plugins/imageformats
jamesdsp-mobile --version
try "Screens of the Qt interface" as_user "sh tests/ui_smoke.sh qt"

finish
