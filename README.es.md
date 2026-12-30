<p align="center"><img src="data/icons/icon.png" width="96" alt=""></p>

# BesselDSP

[English](README.md) · **[Descargar la última versión](https://github.com/the-cave-dweller/bessel-dsp/releases/latest)**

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

## Novedades de 0.2.0

GTK y Qt incorporan búsqueda de efectos, controles compactos, bancos temporales A/B y una gráfica de respuesta.
Pulsa **EQ** en el teléfono para abrirla. En el escritorio se muestra en el panel lateral.

Los perfiles anteriores conservan **FIR 0.1.1**. Para probar los filtros directos, elige **Automático** en el
ecualizador paramétrico. La primera edición guarda una copia del archivo anterior. Los respaldos completos
incluyen los perfiles por dispositivo y su índice.

[Mejoras, pruebas en el FLX1s y funciones experimentales](docs/releases/0.2.0.md#novedades-de-la-versión-020)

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
- **Bluetooth** en Ajustes → Audio recuerda el códec de cada dispositivo A2DP por servidor.
  Elige «Usar el del sistema» para borrar la preferencia. El cambio puede pausar la reproducción.
  PulseAudio ofrece códecs y PipeWire muestra los perfiles de música disponibles. Las llamadas conservan su perfil.
- **Horizon** ajusta la amplitud estéreo, el centro y la profundidad. **Cove** mezcla los graves
  entre los auriculares con tres intensidades. No mide la exposición sonora ni limita el volumen.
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

En [GitHub Releases](https://github.com/the-cave-dweller/bessel-dsp/releases/latest), abre **Assets** y descarga **un paquete** para tu sistema,
arquitectura e interfaz. Elige `bessel-dsp-gtk` para Phosh o GNOME (GTK 4 y libadwaita)
o `bessel-dsp-qt` para Plasma Mobile o Plasma (Qt 6 Quick). Al cambiar de interfaz conservas tus ajustes.

La versión 0.2.0 ofrece 14 paquetes individuales. Los cuatro archivos `dbgsym` adicionales son
opcionales y sirven para depurar en Debian. Para verificar tus descargas, guarda `SHA256SUMS` en
la misma carpeta y compara el resultado de `sha256sum` de cada archivo con el valor de la lista.

| Sistema | Arquitecturas | Instalar la variante GTK |
| --- | --- | --- |
| Debian 13 (trixie) o posterior y derivados | `arm64`, `amd64` | `sh install.sh gtk` |
| Alpine 3.25 y postmarketOS compatible | `aarch64`, `x86_64` | `apk add --allow-untrusted ./bessel-dsp-gtk-*.apk` |
| Fedora 45 | `aarch64`, `x86_64` | `sudo dnf install ./bessel-dsp-gtk-*.rpm` |
| Arch Linux | `x86_64` | `sudo pacman -U ./bessel-dsp-gtk-*.pkg.tar.zst` |

Para Qt, cambia `gtk` por `qt` en el comando. En Debian, descarga también `install.sh` y guárdalo
junto al archivo `.deb` elegido. Por ejemplo, para Phosh en ARM64 usa `bessel-dsp-gtk_0.2.0_arm64.deb`.
También puedes instalarlo directamente con `sudo apt install ./bessel-dsp-gtk_*.deb`.
Consulta las notas de cada distribución en [`packaging/`](packaging).

GitHub Actions publica automáticamente la versión indicada en [`VERSION`](VERSION) cuando las siete
compilaciones nativas de `main` pasan sus pruebas y esa versión aún no se ha publicado.

Para compilar tú mismo los paquetes de Debian:

```sh
sudo apt install devscripts equivs
sudo mk-build-deps --install --remove debian/control
dpkg-buildpackage -us -uc -b
```

En cualquier otro sistema (meson, libpulse ≥ 15, y GTK ≥ 4.12 con libadwaita ≥ 1.5 y libsoup 3, o Qt ≥ 6.8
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
(Debian, Alpine y Fedora en las dos, Arch en amd64) contra un PulseAudio real y, en Debian, también
contra un PipeWire real. Se probaron ambas interfaces y el motor en un FuriPhone FLX1s con FuriOS.
Las pruebas de CPU se hicieron con audio de prueba aislado y el cargador conectado.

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
