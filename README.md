<p align="center"><img src="data/icons/icon.png" width="96" alt=""></p>

# BesselDSP

[Español](README.es.md)

System-wide sound effects for Linux phones and desktops, with a touch interface made with GTK 4 and
libadwaita, and the same one in Qt 6. It runs on the engine of
[JamesDSP](https://github.com/james34602/JamesDSPManager) by James Fung, continues
[JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux), and trades the desktop program for one made
for a small screen and a battery.

<p>
  <img src="docs/img/en/main.png" width="24%" alt="Main page">
  <img src="docs/img/en/enhance.png" width="24%" alt="Bass and clarity">
  <img src="docs/img/en/autoeq.png" width="24%" alt="AutoEQ">
  <img src="docs/img/en/equalizer.png" width="24%" alt="Equalizer">
</p>

The same screens in Qt, for Plasma Mobile and Plasma:

<p>
  <img src="docs/img/en/qt-main.png" width="24%" alt="Main page, Qt interface">
  <img src="docs/img/en/qt-equalizer.png" width="24%" alt="Equalizer, Qt interface">
</p>

## What it does

- **Every effect of JamesDSP:** limiter, dynamic range compander, dynamic bass boost, multimodal,
  parametric and arbitrary-response equalizers, ViPER-DDC, convolver, Liveprog scripts with an editor,
  analog modelling, sound stage widening, crossfeed and reverb.
- **Made for a phone:** a touch interface that follows the one of
  [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP), the Android app. It comes twice,
  with the same screens and the same settings: in GTK 4 and libadwaita for Phosh and GNOME, and in
  Qt 6 Quick for Plasma Mobile and Plasma. Both adapt to a desktop window.
- **Its own colours:** the themes Bessel, Magma and Aurora, next to the ones of the Android app and
  the accent colour of the system, in light and dark.
- **In your language:** it follows the language of the system, with the translations of the Android
  app, and you can pick another one in the settings.
- **Presets and backups** in the format of the Android app: they go from one to the other.
- **Your settings from JamesDSP for Linux:** its `audio.conf` and its `.conf` presets come in from
  Settings → Backup or from the presets of the library, with their impulse responses, DDC files and
  scripts, and are kept as presets of this program.
- **Choose which apps are processed:** all but the ones you leave out, or only the ones you pick, as in
  the PipeWire version of JDSP4Linux. Notification sounds stay out unless you want them in.
- **Bluetooth** in Settings → Audio remembers a codec for each A2DP device on each sound server.
  Choose Follow system to clear the preference. Switching may pause playback. PulseAudio lists codecs
  and PipeWire exposes the available music profiles. Calls keep their own profile.
- **Horizon** adjusts stereo width, center and depth. **Cove** blends bass between headphones
  at three strengths. It does not measure sound exposure or limit listening levels.
- **AutoEQ:** pick your headphones from the measurements of [AutoEq](https://github.com/jaakkopasanen/AutoEq)
  or load your own, choose a target curve (Harman, diffuse field, your own CSV or TXT…), and apply the
  correction with one button. Save it by name or export it as a `.vdc` file.
- **Magma bass and Aurora clarity:** two effects of this project next to the ones of JamesDSP. Bass in
  three characters, Velvet, Granite and Abyss; clarity in three more, Edge, Breeze and Prism.
- **Easy on the battery:** it stops processing while nothing plays, redraws nothing while nothing
  changes, and `bessel-dsp --benchmark` tells you what the effects cost on your processor.

It talks the PulseAudio protocol, so it works the same on PulseAudio and on PipeWire (through
`pipewire-pulse`); there is nothing to choose.

## Install

GitHub Actions builds the packages on every change, for ARM64 (phones) and x86-64. No version has been
released yet: open the latest run of the workflow under *Actions* and download the one for your system.

| System | Workflow and download | Install |
| --- | --- | --- |
| Debian 13 (trixie) or newer, and systems based on it | *Build*: `bessel-dsp-arm64`, `bessel-dsp-amd64` | `sh install.sh` |
| Alpine 3.25, postmarketOS | *Distributions*: `bessel-dsp-alpine-aarch64`, `-x86_64` | `apk add --allow-untrusted ./bessel-dsp-gtk-*.apk` |
| Fedora 45 | *Distributions*: `bessel-dsp-fedora-aarch64`, `-x86_64` | `sudo dnf install ./bessel-dsp-gtk-*.rpm` |
| Arch Linux | *Distributions*: `bessel-dsp-arch-x86_64` | `sudo pacman -U bessel-dsp-gtk-*.pkg.tar.zst` |

Each download has two packages, which replace each other and keep your settings: `-gtk` (GTK 4 and
libadwaita, for Phosh and GNOME) and `-qt` (Qt 6 Quick, for Plasma Mobile and Plasma). On Debian,
`install.sh` picks the one that suits your desktop; to choose it yourself:

```sh
sudo apt install ./bessel-dsp-gtk_*.deb
```

That line in a terminal is also the way on a phone whose software centre does not install package
files. The notes of each distribution are in [`packaging/`](packaging).

To build the Debian packages yourself:

```sh
sudo apt install devscripts equivs
sudo mk-build-deps --install --remove debian/control
dpkg-buildpackage -us -uc -b
```

Anywhere else (meson, libpulse ≥ 15, and GTK ≥ 4.12 with libadwaita ≥ 1.5 and libsoup 3, or Qt ≥ 6.8 with
its Quick, Controls and SVG modules):

```sh
meson setup build -Dui=gtk    # or -Dui=qt
ninja -C build && sudo ninja -C build install
```

## Use

Open **BesselDSP** and turn it on. From a terminal or a script:

```sh
bessel-dsp --power toggle        # on | off | toggle
bessel-dsp --load-preset Rock
bessel-dsp --status
bessel-dsp --hidden              # start without the window
```

Your settings are in `~/.config/bessel-dsp`, and the library (presets, impulse responses, `.vdc`
files, scripts) in `~/.local/share/bessel-dsp`.

## State

Tested on an x86-64 computer with PipeWire, and by the automatic builds on arm64 and amd64 (Debian,
Alpine and Fedora on both, Arch on amd64) against a real PulseAudio and, on Debian, a real PipeWire too.
**It has not been tried on a phone yet**: reports from real devices are very welcome.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Contributions must be written by people: this project does not
take pull requests made with generative AI.

## Credits and licence

GNU GPL version 3, see [LICENSE](LICENSE). BesselDSP stands on the work of others:

- [JamesDSP](https://github.com/james34602/JamesDSPManager) by James Fung (james34602): the sound
  engine, every effect it has. It is in `libjamesdsp/`, with its name and its licence.
- [JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux) by Tim Schneeberger (ThePBone) and its
  contributors: the program this one continues.
- [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP) by Tim Schneeberger: the interface
  this one follows, and its translators, whose texts it uses.
- [AutoEq](https://github.com/jaakkopasanen/AutoEq) by Jaakko Pasanen (MIT) and the people who measured
  the headphones: measurements and targets, downloaded when you ask for them.
- Inside the engine: [EEL2](https://www.cockos.com/EEL2/) by Cockos, and code by Erik de Castro Lopo,
  David Reid, Ivano Primi, Daniel A. Atkinson and others, as each file says.
- Icons from Material Icons by Google and [Material Design Icons](https://pictogrammers.com/library/mdi/)
  by Pictogrammers (Apache 2.0).
- [GTK and libadwaita](https://www.gnome.org/) by GNOME, and [Qt](https://www.qt.io/).

The name is the one of the Bessel filter, the one that keeps the shape of a wave.
