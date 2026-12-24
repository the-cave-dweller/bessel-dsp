#!/bin/sh
# Builds the Alpine packages and proves them. Runs as root in a container of
# Alpine: docker run --rm -v "$PWD":/src -w /src alpine:3.25 sh packaging/alpine/ci.sh
distro=alpine
. /src/packaging/ci-lib.sh

step "Tools"
cat /etc/alpine-release
apk upgrade --no-cache
apk add --no-cache alpine-sdk xvfb-run dbus font-dejavu adwaita-icon-theme
# shellcheck disable=SC2046
apk add --no-cache $(cd "$src/packaging/alpine" && . ./APKBUILD && echo $makedepends)

adduser -D "$user"
addgroup "$user" abuild
copy_tree

step "Build"
# A throwaway key: abuild signs what it makes, and its index with it.
as_user "abuild-keygen -a -n"
cp "$home"/.abuild/*.rsa.pub /etc/apk/keys/
# -d: the dependencies are installed above. -K: the build tree has the audio test.
as_user "cd packaging/alpine && REPODEST=$home/packages abuild -d -K"
cp "$home"/packages/packaging/*/*.apk "$out/"
# From here on as on the machine of someone else, who does not have the key.
for key in "$home"/.abuild/*.rsa.pub; do rm "/etc/apk/keys/${key##*/}"; done

list_packages
for file in "$out"/*.apk; do
    echo "--- ${file##*/}"
    tar -xzOf "$file" .PKGINFO 2>/dev/null | grep -v '^#'
    tar -tzf "$file" 2>/dev/null | grep -v -e /assets/ -e '^\.'
done

step "Install the GTK package"
apk add --no-cache --allow-untrusted "$out"/jamesdsp-mobile-gtk-*.apk
apk list --installed 2>/dev/null | grep -E '^(gtk4.0|libadwaita|libsoup3|pulseaudio|pipewire-pulse|glycin-svg|librsvg|musl|gcc)-[0-9]'
try "Program (GTK)" check_program
try "Screens of the GTK interface" as_user "sh tests/ui_smoke.sh gtk"

apk add --no-cache pulseaudio pulseaudio-utils
try "Audio service on PulseAudio" as_user "sh tests/pulse_bench.sh packaging/alpine/src/build-gtk"

step "Install the Qt package"
# apk never removes what was asked for by name: it refuses the second package,
# and the first has to be named for removal.
if apk add --no-cache --allow-untrusted "$out"/jamesdsp-mobile-qt-*.apk; then
    echo "FAIL both packages were accepted"; exit 1
fi
apk add --no-cache --allow-untrusted "$out"/jamesdsp-mobile-qt-*.apk '!jamesdsp-mobile-gtk'
if apk info -e jamesdsp-mobile-gtk; then echo "FAIL the GTK package is still installed"; exit 1; fi
apk list --installed 2>/dev/null | grep -E '^qt6-'
ls /usr/lib/qt6/plugins/platforms /usr/lib/qt6/plugins/tls /usr/lib/qt6/plugins/imageformats
jamesdsp-mobile --version
try "Screens of the Qt interface" as_user "sh tests/ui_smoke.sh qt"

# musl gives threads the stack the program was linked with, 128 KiB if none.
step "Largest stack frames"
as_user "CFLAGS='-O2 -fstack-usage' CXXFLAGS='-O2 -fstack-usage' meson setup /var/tmp/su . --buildtype=plain -Dui=gtk >/dev/null && meson compile -C /var/tmp/su >/dev/null && find /var/tmp/su -name '*.su' -exec cat {} + | sort -t '	' -k2,2nr | head -40"

finish
