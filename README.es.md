# JamesDSP para teléfonos con Linux

[English](README.md)

Efectos de sonido para todo el sistema en teléfonos y tabletas con Debian (Mobian y parecidos), con
interfaz táctil. Es un fork de [JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux) que conserva los
efectos de [JamesDSP](https://github.com/james34602/JamesDSPManager) y cambia el programa de escritorio
por uno hecho para una pantalla chica y una batería.

<p>
  <img src="docs/img/es/main.png" width="24%" alt="Página principal">
  <img src="docs/img/es/enhance.png" width="24%" alt="Bajo y claridad">
  <img src="docs/img/es/autoeq.png" width="24%" alt="AutoEQ">
  <img src="docs/img/es/equalizer.png" width="24%" alt="Ecualizador">
</p>

## Qué hace

- **Todos los efectos de JamesDSP:** limitador, compresor de rango dinámico, refuerzo de bajo dinámico,
  ecualizadores multimodal, paramétrico y de respuestas arbitrarias, ViPER-DDC, convolucionador, scripts
  de Liveprog con editor, modelado analógico, amplitud de la escena sonora, crossfeed y reverberación.
- **Interfaz táctil** que sigue la de
  [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP), la app de Android, hecha con GTK 4
  y libadwaita. También se acomoda a una ventana de escritorio.
- **Preajustes y copias de seguridad** en el formato de la app de Android: pasan de una a la otra.
- **Elegir qué apps se procesan:** todas menos las que dejes fuera, o solo las que elijas, como en la
  versión de PipeWire de JDSP4Linux. Los sonidos de notificación quedan fuera salvo que los quieras dentro.
- **AutoEQ:** elige tus audífonos entre las mediciones de [AutoEq](https://github.com/jaakkopasanen/AutoEq)
  o carga la tuya, elige una curva objetivo (Harman, campo difuso, tu propio CSV o TXT…) y aplica la
  corrección con un botón. Guárdala con nombre o expórtala como `.vdc` para ViPER4Android.
- **Bajo y claridad al estilo de ViPER4Android:** Natural Bass, Pure Bass+ y Subwoofer; Natural, OZone+
  y XHiFi. Escritos desde cero para este proyecto, así que no son idénticos bit a bit a los de ViPER.
- **Cuida la batería:** deja de procesar cuando nada suena, no redibuja si nada cambia, y
  `jamesdsp-mobile --benchmark` dice cuánto cuestan los efectos en tu procesador.

Habla el protocolo de PulseAudio, así que funciona igual con PulseAudio y con PipeWire (por
`pipewire-pulse`); no hay nada que elegir.

## Instalar

Debian 13 (trixie) o más nuevo, o un sistema basado en él. GitHub Actions compila paquetes para
**arm64** y **amd64** con cada cambio: abre la última ejecución de *Build* en *Actions*, descarga
`jamesdsp-mobile-arm64` (teléfonos) o `jamesdsp-mobile-amd64`, descomprímelo, y:

```sh
sudo apt install ./jamesdsp-mobile-gtk_*.deb
```

Todavía no hay ninguna versión publicada. Para compilar el paquete tú mismo:

```sh
sudo apt install devscripts equivs
sudo mk-build-deps --install --remove debian/control
dpkg-buildpackage -us -uc -b
sudo apt install ../jamesdsp-mobile-gtk_*.deb
```

En otras distribuciones (GTK ≥ 4.12, libadwaita ≥ 1.5, libpulse, libsoup 3, meson):

```sh
meson setup build && ninja -C build && sudo ninja -C build install
```

## Uso

Abre **JamesDSP** y enciéndelo. Desde una terminal o un script:

```sh
jamesdsp-mobile --power toggle        # on | off | toggle
jamesdsp-mobile --load-preset Rock
jamesdsp-mobile --status
jamesdsp-mobile --hidden              # arrancar sin la ventana
```

Tus ajustes están en `~/.config/jamesdsp-mobile`, y la biblioteca (preajustes, respuestas de impulso,
archivos `.vdc`, scripts) en `~/.local/share/jamesdsp-mobile`.

## Estado

Probado en una computadora x86-64 con PipeWire, y por las compilaciones automáticas en arm64 y amd64 con
un PulseAudio real. **Todavía no se ha probado en un teléfono**: los reportes desde equipos reales son
muy bienvenidos.

## Contribuir

Lee [CONTRIBUTING.md](CONTRIBUTING.md). Las contribuciones tienen que estar escritas por personas: este
proyecto no recibe pull requests hechos con IA generativa.

## Créditos y licencia

GNU GPL versión 3, ver [LICENSE](LICENSE).

- [JamesDSP](https://github.com/james34602/JamesDSPManager) de James Fung: la biblioteca de DSP.
- [JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux) de Tim Schneeberger (ThePBone) y
  colaboradores: el programa del que este es un fork.
- [RootlessJamesDSP](https://github.com/timschneeb/RootlessJamesDSP) de Tim Schneeberger: la interfaz
  que esta sigue, y sus traducciones.
- [AutoEq](https://github.com/jaakkopasanen/AutoEq) de Jaakko Pasanen (MIT): mediciones y objetivos,
  que se descargan cuando los pides.
- Iconos de [Material Design Icons](https://pictogrammers.com/library/mdi/) (Apache 2.0).

ViPER4Android es obra de sus autores; este proyecto no contiene código suyo.
