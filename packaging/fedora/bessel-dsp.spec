# One interface per run, chosen with --define "ui gtk" or --define "ui qt":
# both packages have the same paths, and one run of rpmbuild has one build root.
%{!?ui: %global ui gtk}

# Two files to hand out, no debug packages. No LTO, as in the Debian build.
%global debug_package %{nil}
%global _lto_cflags %{nil}
# Apart from the build folders of who works in this checkout.
%global _vpath_builddir build-rpm-%{ui}

Name:           bessel-dsp-%{ui}
# The file meson.build takes the version from: rpmbuild runs in the checkout.
Version:        %(cat VERSION)
Release:        1%{?dist}
License:        GPL-3.0-only
URL:            https://github.com/the-cave-dweller/bessel-dsp
# No Source: the repository is private, so the checkout is what is built, with
# rpmbuild --build-in-place.

BuildRequires:  gcc
BuildRequires:  gcc-c++
BuildRequires:  meson >= 1.0
BuildRequires:  pkgconfig(gio-unix-2.0) >= 2.66
BuildRequires:  pkgconfig(libpulse) >= 12
%if "%{ui}" == "gtk"
Summary:        Sound effects for Linux phones and desktops (libadwaita interface)
BuildRequires:  pkgconfig(gtk4) >= 4.12
BuildRequires:  pkgconfig(libadwaita-1) >= 1.5
BuildRequires:  pkgconfig(libsoup-3.0)
Conflicts:      bessel-dsp-qt
%else
Summary:        Sound effects for Linux phones and desktops (Qt 6 interface)
BuildRequires:  cmake(Qt6Core) >= 6.8
BuildRequires:  cmake(Qt6Quick) >= 6.8
BuildRequires:  cmake(Qt6QuickControls2) >= 6.8
BuildRequires:  cmake(Qt6Svg) >= 6.8
# What is loaded at run time and no linked library brings: the QML modules,
# the SVG image plugin, and the Wayland platform plugin, which is in
# qt6-qtbase-gui.
Requires:       ca-certificates
Requires:       qt6-qtbase-gui%{?_isa} >= 6.8
Requires:       qt6-qtdeclarative%{?_isa} >= 6.8
Requires:       qt6-qtsvg%{?_isa} >= 6.8
Conflicts:      bessel-dsp-gtk
%endif
Requires:       hicolor-icon-theme
# Provided by both pipewire-pulseaudio and pulseaudio.
Requires:       pulseaudio-daemon
Recommends:     xdg-desktop-portal
Provides:       bessel-dsp = %{version}-%{release}

%description
BesselDSP processes the sound of every application: equalizers, bass boost,
convolver, ViPER-DDC, reverb, stereo widening, crossfeed, a dynamic range
compander and scripted effects.

It is built on the engine of JamesDSP and continues JDSP4Linux, for phones and
desktops. It works on PulseAudio and on PipeWire, pauses itself while nothing
plays, and has a touch interface that follows the one of RootlessJamesDSP, the
Android app. Presets and backups can be exchanged with it.

%if "%{ui}" == "gtk"
This package has the interface made with GTK 4 and libadwaita, for Phosh and
GNOME. Install bessel-dsp-qt instead on Plasma and other Qt desktops.
%else
This package has the interface made with Qt 6 Quick, for Plasma Mobile, Plasma
and other Qt desktops. Install bessel-dsp-gtk instead on Phosh and GNOME.
Both keep the same settings.
%endif

%prep

%build
# The %%meson macro has the buildtype "plain": the flags of Fedora decide.
%if "%{ui}" == "gtk"
# The AutoEq search must not vanish without libsoup.
%meson -Dui=gtk -Dautoeq=enabled
%else
%meson -Dui=qt
%endif
%meson_build

%install
%meson_install

%check
# The tests cover the engine and the core, the same in both packages. Some are
# slow on small boards.
%if "%{ui}" == "gtk"
%meson_test --timeout-multiplier 4
%endif

%files
%license LICENSE
%{_bindir}/bessel-dsp
%{_datadir}/bessel-dsp/
%{_datadir}/applications/io.github.the_cave_dweller.BesselDSP.desktop
%{_datadir}/metainfo/io.github.the_cave_dweller.BesselDSP.metainfo.xml
%{_datadir}/icons/hicolor/scalable/apps/io.github.the_cave_dweller.BesselDSP.svg
%{_datadir}/icons/hicolor/symbolic/apps/io.github.the_cave_dweller.BesselDSP-symbolic.svg
