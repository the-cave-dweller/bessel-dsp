# JamesDSP for Linux phones

[Español](README.es.md)

System-wide sound effects for phones and tablets that run Debian (Mobian and the like), with a touch
interface. It is a fork of [JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux) that keeps the
effects of [JamesDSP](https://github.com/james34602/JamesDSPManager) and replaces the desktop program
with one made for a small screen and a battery.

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
- **A touch interface** that follows the one of
  [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP), the Android app. It comes twice,
  with the same screens and the same settings: in GTK 4 and libadwaita for Phosh and GNOME, and in
  Qt 6 Quick for Plasma Mobile and Plasma. Both adapt to a desktop window.
- **In your language:** it follows the language of the system, with the translations of the Android
  app, and you can pick another one in the settings.
- **Presets and backups** in the format of the Android app: they go from one to the other.
- **Your settings from JamesDSP for Linux:** its `audio.conf` and its `.conf` presets come in from
  Settings → Backup or from the presets of the library, with their impulse responses, DDC files and
  scripts, and are kept as presets of this program.
- **Choose which apps are processed:** all but the ones you leave out, or only the ones you pick, as in
  the PipeWire version of JDSP4Linux. Notification sounds stay out unless you want them in.
- **AutoEQ:** pick your headphones from the measurements of [AutoEq](https://github.com/jaakkopasanen/AutoEq)
  or load your own, choose a target curve (Harman, diffuse field, your own CSV or TXT…), and apply the
  correction with one button. Save it by name or export it as a `.vdc` file.
- **Magma bass and Aurora clarity:** two effects of this project next to the ones of JamesDSP. Bass in
  three characters, Velvet, Granite and Abyss; clarity in three more, Edge, Breeze and Prism.
- **Easy on the battery:** it stops processing while nothing plays, redraws nothing while nothing
  changes, and `jamesdsp-mobile --benchmark` tells you what the effects cost on your processor.

It talks the PulseAudio protocol, so it works the same on PulseAudio and on PipeWire (through
`pipewire-pulse`); there is nothing to choose.

## Install

Debian 13 (trixie) or newer, or a system based on it, on a phone or a computer. GitHub Actions builds
the packages on every change: open the latest run of *Build* under *Actions*, download
`jamesdsp-mobile-arm64` (phones) or `jamesdsp-mobile-amd64`, unpack it, and let the script pick the
interface that suits your desktop:

```sh
sh install.sh
```

Or choose it yourself. The two packages replace each other and keep your settings:

| Package | Interface | For |
| --- | --- | --- |
| `jamesdsp-mobile-gtk` | GTK 4, libadwaita | Phosh, GNOME |
| `jamesdsp-mobile-qt` | Qt 6 Quick | Plasma Mobile, Plasma |

```sh
sudo apt install ./jamesdsp-mobile-gtk_*.deb
```

No version has been released yet. To build both packages yourself:

```sh
sudo apt install devscripts equivs
sudo mk-build-deps --install --remove debian/control
dpkg-buildpackage -us -uc -b
```

On other distributions (meson, libpulse, and GTK ≥ 4.12 with libadwaita ≥ 1.5 and libsoup 3, or
Qt ≥ 6.8 with its Quick, Controls and SVG modules):

```sh
meson setup build -Dui=gtk    # or -Dui=qt
ninja -C build && sudo ninja -C build install
```

## Use

Open **JamesDSP** and turn it on. From a terminal or a script:

```sh
jamesdsp-mobile --power toggle        # on | off | toggle
jamesdsp-mobile --load-preset Rock
jamesdsp-mobile --status
jamesdsp-mobile --hidden              # start without the window
```

Your settings are in `~/.config/jamesdsp-mobile`, and the library (presets, impulse responses, `.vdc`
files, scripts) in `~/.local/share/jamesdsp-mobile`.

## State

Tested on an x86-64 computer with PipeWire, and by the automatic builds on arm64 and amd64 with a real
PulseAudio. **It has not been tried on a phone yet**: reports from real devices are very welcome.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Contributions must be written by people: this project does not
take pull requests made with generative AI.

## Credits and licence

GNU GPL version 3, see [LICENSE](LICENSE).

- [JamesDSP](https://github.com/james34602/JamesDSPManager) by James Fung: the DSP library.
- [JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux) by Tim Schneeberger (ThePBone) and
  contributors: the program this is a fork of.
- [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP) by Tim Schneeberger: the interface
  this one follows, and its translations.
- [AutoEq](https://github.com/jaakkopasanen/AutoEq) by Jaakko Pasanen (MIT): measurements and targets,
  downloaded when you ask for them.
- Icons from [Material Design Icons](https://pictogrammers.com/library/mdi/) (Apache 2.0).
