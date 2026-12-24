# Alpine Linux and postmarketOS packages

From a checkout, on Alpine or postmarketOS, as a normal user of the group `abuild` with a key (`abuild-keygen -a -i`):
`cd packaging/alpine && abuild -r`. The packages end up in `~/packages/packaging/ARCH/`.

- Phosh, GNOME: `apk add --allow-untrusted ./jamesdsp-mobile-gtk-*.apk`
- Plasma Mobile, Plasma and other Qt desktops: `apk add --allow-untrusted ./jamesdsp-mobile-qt-*.apk`

The packages built by the CI are signed with a throwaway key, hence `--allow-untrusted`.
The two packages take the place of each other and share the same settings. `apk` does not replace by itself what was installed by
name: run `apk del jamesdsp-mobile-gtk` (or `-qt`) before installing the other.
They need a sound server that speaks the PulseAudio protocol: `pulseaudio` or `pipewire-pulse`. File dialogs use `xdg-desktop-portal` if it is there.
