# Contributing

Bug reports, fixes, translations and tests on real phones are welcome.

## Contributions must be written by people

This project does not accept contributions produced with generative AI.

- **What it covers:** anything meant to be merged — code, build files, documentation, translations, icons and
  artwork — and the text of pull requests and reviews. Output of chat assistants, coding agents and
  whole-block AI completion counts, and so does your own work after an AI "rewrite" or "clean-up".
- **What it does not cover:** spell checkers, formatters, linters, compilers, static analysers, search
  engines, and translation software used only to talk to us in an issue.
- **What you state by opening a pull request:** that you wrote it yourself, that you understand every line
  of it, and that you have the right to submit it under the licence of the project. Sign your commits
  off (`git commit -s`) to say so.
- **What happens otherwise:** a pull request that turns out to be machine-generated is closed without
  review. Doing it again gets the account blocked from the repository.

Why: nobody can tell where generated code comes from or under which licence, reviewing it costs more than
writing it, and a small audio project on phones cannot afford code that its author cannot explain.

This is a rule about what the project merges. It is not an extra licence term: the code is under the
GNU GPL version 3 (see `LICENSE`), with all the freedoms that licence gives, forks included.

## Building

Debian trixie, or anything with GCC ≥ 11 and the libraries of the interface you build: GTK ≥ 4.12 with
libadwaita ≥ 1.5, or Qt ≥ 6.8.

```sh
sudo apt install build-essential meson ninja-build pkgconf libpulse-dev \
  libgtk-4-dev libadwaita-1-dev libsoup-3.0-dev \
  qt6-base-dev qt6-declarative-dev qt6-svg-dev
meson setup build -Dui=gtk         # or -Dui=qt, in a folder of its own
ninja -C build
JAMESDSP_ASSETS=$PWD/data/assets build/src/gtk/jamesdsp-mobile
```

Both Debian packages: `dpkg-buildpackage -us -uc -b`.

## Tests

```sh
build/engine/engine_test data/assets     # the effects
build/engine/drift_test                  # clock drift between the two streams
build/engine/enhance_test                # bass and clarity enhancers
build/tests/archive_test data/assets     # presets and backups of the Android app
build/tests/correction_test              # AutoEQ: curves, fit, .vdc
tests/pulse_bench.sh build               # the audio service on a private PulseAudio
tests/ui_smoke.sh gtk                    # every screen of the installed program opens (or qt)
python3 tools/check_strings.py           # every text the program asks for exists
```

`tests/pulse_bench.sh` starts a PulseAudio of its own with null sinks; it does not touch the sound of
the machine. On a phone, `jamesdsp-mobile --benchmark` prints the processor time the effects take.

## Code

- C++17. The core in `src/app` knows nothing of the interface. `src/gtk` uses the C API of GTK 4 and
  libadwaita, nothing newer than GTK 4.12 and libadwaita 1.5; `src/qt` uses Qt Quick, nothing newer than
  Qt 6.8, and `src/qt/README.md` tells how it is put together.
- A change to a screen goes into both interfaces: they have the same screens, texts and settings.
- Names, comments, log messages and commit messages in English. Comments say why, not what.
- Texts of the interface: the keys of RootlessJamesDSP live in `data/lang/*.json` and are not edited
  here, except the name of the DDC effect; the texts of this version go in `data/lang/own.json`, in
  English and Spanish, with keys that start with `x_`. The program follows the language of the system:
  no text is written in the code.
- Touch first: targets of at least 44 px, nothing that needs hover, a right click or a keyboard.
- It runs on a phone battery. Nothing polls while the window is closed, nothing redraws while nothing
  changes, and the audio thread neither allocates nor waits.
- `libjamesdsp/` is the DSP library of JamesDSPManager with the few fixes listed in
  `libjamesdsp/FORK.md`. Anything else for the library goes upstream first.
