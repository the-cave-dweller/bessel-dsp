#!/bin/sh
# Builds the Fedora packages and proves them. Runs as root in a container of
# Fedora: docker run --rm -v "$PWD":/src -w /src fedora:45 sh packaging/fedora/ci.sh
distro=fedora
. /src/packaging/ci-lib.sh
spec=packaging/fedora/jamesdsp-mobile.spec

step "Tools"
cat /etc/fedora-release
dnf -y -q upgrade --refresh
# The German language is for the test that files are read right with a decimal comma.
dnf -y -q install rpm-build util-linux findutils glibc-langpack-de \
    xorg-x11-server-Xvfb xorg-x11-xauth dbus-daemon dejavu-sans-fonts
cd "$src"
for ui in gtk qt; do
    # shellcheck disable=SC2046
    rpmspec -q --buildrequires --define "ui $ui" "$spec" | sed 's/^/"/; s/$/"/' | xargs dnf -y -q install
done

useradd -m "$user"
copy_tree

step "Build"
for ui in gtk qt; do
    as_user "rpmbuild -bb --build-in-place --define 'ui $ui' $spec"
done
cp "$home"/rpmbuild/RPMS/*/*.rpm "$out/"

list_packages
for file in "$out"/*.rpm; do
    echo "--- ${file##*/}"
    for what in requires recommends provides conflicts; do
        echo "$what:"
        rpm -qp --$what "$file" | sed 's/^/    /'
    done
    rpm -qlp "$file" | grep -v /assets/
done

step "Remove what the build needed"
# The libraries go with them: they were installed as dependencies.
dnf -y -q remove '*-devel' > /dev/null
no_toolkits

step "Install the GTK package"
dnf -y install "$out"/jamesdsp-mobile-gtk-*.rpm
rpm -qa | grep -E '^(gtk4|libadwaita|libsoup3|pulseaudio|pipewire-pulseaudio|glycin|librsvg2|glibc|gcc)-[0-9l]' | sort
try "Program (GTK)" check_program
try "Screens of the GTK interface" as_user "sh tests/ui_smoke.sh gtk"

# Takes the place of pipewire-pulseaudio if that came with the package.
dnf -y -q install --allowerasing pulseaudio pulseaudio-utils
rpm -q pulseaudio jamesdsp-mobile-gtk
try "Audio service on PulseAudio" as_user "sh tests/pulse_bench.sh build-rpm-gtk"

step "Install the Qt package"
dnf -y install --allowerasing "$out"/jamesdsp-mobile-qt-*.rpm
if rpm -q jamesdsp-mobile-gtk; then echo "FAIL the GTK package is still installed"; exit 1; fi
rpm -qa | grep -E '^qt6-' | sort
ls /usr/lib64/qt6/plugins/platforms /usr/lib64/qt6/plugins/tls /usr/lib64/qt6/plugins/imageformats
jamesdsp-mobile --version
try "Screens of the Qt interface" as_user "sh tests/ui_smoke.sh qt"

finish
