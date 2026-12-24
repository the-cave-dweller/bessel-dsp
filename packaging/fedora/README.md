# Fedora packages

From the top folder of a checkout, with `rpm-build` installed, once for each interface (`ui gtk` or `ui qt`):

```sh
sudo dnf builddep --define 'ui gtk' packaging/fedora/bessel-dsp.spec
rpmbuild -bb --build-in-place --define 'ui gtk' packaging/fedora/bessel-dsp.spec
```

- GNOME, Phosh: `sudo dnf install --allowerasing ./bessel-dsp-gtk-*.rpm`
- Plasma, Plasma Mobile and other Qt desktops: `sudo dnf install --allowerasing ./bessel-dsp-qt-*.rpm`

The packages end up in `~/rpmbuild/RPMS/`. The two replace each other, which is what `--allowerasing` permits, and share the same settings.
They need a sound server that speaks the PulseAudio protocol: `pipewire-pulseaudio`, the one of Fedora, or `pulseaudio`.
