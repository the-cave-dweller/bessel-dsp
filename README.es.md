<p align="center"><img src="data/icons/icon.png" width="96" alt=""></p>

# BesselDSP

[English](README.md)

Efectos de sonido para todo el sistema en teléfonos y escritorios con Linux, con una interfaz táctil
hecha con GTK 4 y libadwaita, y la misma en Qt 6. Usa el motor de
[JamesDSP](https://github.com/james34602/JamesDSPManager) de James Fung, continúa
[JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux), y cambia el programa de escritorio por uno
hecho para una pantalla chica y una batería.

<p>
  <img src="docs/img/es/main.png" width="24%" alt="Página principal">
  <img src="docs/img/es/enhance.png" width="24%" alt="Bajo y claridad">
  <img src="docs/img/es/autoeq.png" width="24%" alt="AutoEQ">
  <img src="docs/img/es/equalizer.png" width="24%" alt="Ecualizador">
</p>

Las mismas pantallas en Qt, para Plasma Mobile y Plasma:

<p>
  <img src="docs/img/es/qt-main.png" width="24%" alt="Página principal, interfaz Qt">
  <img src="docs/img/es/qt-equalizer.png" width="24%" alt="Ecualizador, interfaz Qt">
</p>

## Qué hace

- **Todos los efectos de JamesDSP:** limitador, compresor de rango dinámico, refuerzo de bajo dinámico,
  ecualizadores multimodal, paramétrico y de respuestas arbitrarias, ViPER-DDC, convolucionador, scripts
  de Liveprog con editor, modelado analógico, amplitud de la escena sonora, crossfeed y reverberación.
- **Hecho para un teléfono:** interfaz táctil que sigue la de
  [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP), la app de Android. Viene dos
  veces, con las mismas pantallas y los mismos ajustes: en GTK 4 y libadwaita para Phosh y GNOME, y en
  Qt 6 Quick para Plasma Mobile y Plasma. Las dos se acomodan a una ventana de escritorio.
- **Sus propios colores:** los temas Bessel, Magma y Aurora, junto a los de la app de Android y al
  color de acento del sistema, en claro y en oscuro.
- **En tu idioma:** sigue el idioma del sistema, con las traducciones de la app de Android, y puedes
  elegir otro en los ajustes.
- **Preajustes y copias de seguridad** en el formato de la app de Android: pasan de una a la otra.
- **Tus ajustes de JamesDSP para Linux:** su `audio.conf` y sus preajustes `.conf` entran desde
  Ajustes → Copia de seguridad o desde los preajustes de la biblioteca, con sus respuestas de impulso,
  archivos DDC y scripts, y quedan guardados como preajustes de este programa.
- **Elegir qué apps se procesan:** todas menos las que dejes fuera, o solo las que elijas, como en la
  versión de PipeWire de JDSP4Linux. Los sonidos de notificación quedan fuera salvo que los quieras dentro.
- **AutoEQ:** elige tus audífonos entre las mediciones de [AutoEq](https://github.com/jaakkopasanen/AutoEq)
  o carga la tuya, elige una curva objetivo (Harman, campo difuso, tu propio CSV o TXT…) y aplica la
  corrección con un botón. Guárdala con nombre o expórtala como archivo `.vdc`.
- **Bajo Magma y Claridad Aurora:** dos efectos de este proyecto junto a los de JamesDSP. El bajo en
  tres caracteres, Terciopelo, Granito y Abismo; la claridad en otros tres, Filo, Brisa y Prisma.
- **Cuida la batería:** deja de procesar cuando nada suena, no redibuja si nada cambia, y
  `bessel-dsp --benchmark` dice cuánto cuestan los efectos en tu procesador.

Habla el protocolo de PulseAudio, así que funciona igual con PulseAudio y con PipeWire (por
`pipewire-pulse`); no hay nada que elegir.

## Instalar

Debian 13 (trixie) o más nuevo, o un sistema basado en él, en un teléfono o en una computadora. GitHub
Actions compila los paquetes con cada cambio: abre la última ejecución de *Build* en *Actions*,
descarga `bessel-dsp-arm64` (teléfonos) o `bessel-dsp-amd64`, descomprímelo, y deja que el
guion elija la interfaz que va con tu escritorio:

```sh
sh install.sh
```

O elígela tú. Los dos paquetes se reemplazan entre sí y conservan tus ajustes:

| Paquete | Interfaz | Para |
| --- | --- | --- |
| `bessel-dsp-gtk` | GTK 4, libadwaita | Phosh, GNOME |
| `bessel-dsp-qt` | Qt 6 Quick | Plasma Mobile, Plasma |

```sh
sudo apt install ./bessel-dsp-gtk_*.deb
```

Todavía no hay ninguna versión publicada. Para compilar los dos paquetes tú mismo:

```sh
sudo apt install devscripts equivs
sudo mk-build-deps --install --remove debian/control
dpkg-buildpackage -us -uc -b
```

En otras distribuciones (meson, libpulse, y GTK ≥ 4.12 con libadwaita ≥ 1.5 y libsoup 3, o Qt ≥ 6.8
con sus módulos Quick, Controls y SVG):

```sh
meson setup build -Dui=gtk    # o -Dui=qt
ninja -C build && sudo ninja -C build install
```

## Uso

Abre **BesselDSP** y enciéndelo. Desde una terminal o un script:

```sh
bessel-dsp --power toggle        # on | off | toggle
bessel-dsp --load-preset Rock
bessel-dsp --status
bessel-dsp --hidden              # arrancar sin la ventana
```

Tus ajustes están en `~/.config/bessel-dsp`, y la biblioteca (preajustes, respuestas de impulso,
archivos `.vdc`, scripts) en `~/.local/share/bessel-dsp`.

## Estado

Probado en una computadora x86-64 con PipeWire, y por las compilaciones automáticas en arm64 y amd64
contra un PulseAudio real y un PipeWire real. **Todavía no se ha probado en un teléfono**: los reportes
desde equipos reales son muy bienvenidos.

## Contribuir

Lee [CONTRIBUTING.md](CONTRIBUTING.md). Las contribuciones tienen que estar escritas por personas: este
proyecto no recibe pull requests hechos con IA generativa.

## Créditos y licencia

GNU GPL versión 3, ver [LICENSE](LICENSE). BesselDSP se apoya en el trabajo de otros:

- [JamesDSP](https://github.com/james34602/JamesDSPManager) de James Fung (james34602): el motor de
  sonido, con todos sus efectos. Está en `libjamesdsp/`, con su nombre y su licencia.
- [JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux) de Tim Schneeberger (ThePBone) y sus
  colaboradores: el programa que este continúa.
- [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP) de Tim Schneeberger: la interfaz
  que esta sigue, y sus traductores, cuyos textos usa.
- [AutoEq](https://github.com/jaakkopasanen/AutoEq) de Jaakko Pasanen (MIT) y quienes midieron los
  audífonos: mediciones y objetivos, que se descargan cuando los pides.
- Dentro del motor: [EEL2](https://www.cockos.com/EEL2/) de Cockos, y código de Erik de Castro Lopo,
  David Reid, Ivano Primi, Daniel A. Atkinson y otros, como dice cada archivo.
- Iconos de Material Icons de Google y de [Material Design Icons](https://pictogrammers.com/library/mdi/)
  de Pictogrammers (Apache 2.0).
- [GTK y libadwaita](https://www.gnome.org/) de GNOME, y [Qt](https://www.qt.io/).

El nombre es el del filtro de Bessel, el que conserva la forma de una onda.
