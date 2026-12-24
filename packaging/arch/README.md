# Arch Linux packages

From a checkout, build both packages with `cd packaging/arch && makepkg -s`.

- Plasma Mobile, Plasma and other Qt desktops: `sudo pacman -U jamesdsp-mobile-qt-*.pkg.tar.zst`
- Phosh, GNOME: `sudo pacman -U jamesdsp-mobile-gtk-*.pkg.tar.zst`

The two packages replace each other and share the same settings. They need a sound server that speaks the PulseAudio protocol: `pipewire-pulse` or `pulseaudio`.
The same PKGBUILD builds on Arch Linux ARM (aarch64).
