# JuyaDocScan

*[Read in English](README.md)*

Página oficial: https://donatellatech.com/JuyaDocScan · Código fuente: https://github.com/carlosperezco/JuyaDocScan

Convierte fotos de documentos en PDF en Windows y Linux. Carga las fotos de las hojas,
ajusta sus cuatro esquinas y JuyaDocScan corrige la perspectiva, limpia la imagen y une todas
las páginas en un solo PDF.

JuyaDocScan forma parte de **DonatellaTech**. Funciona sin conexión, no conserva nada al
terminar y nunca sobrescribe un archivo.

### Sobre el nombre

*Juya* viene del pueblo wayuu de la península de La Guajira, donde Juya es la deidad
masculina de la lluvia y la cacería. El nombre es un homenaje respetuoso a la cultura
wayuu. JuyaDocScan no representa al pueblo wayuu, no habla en su nombre y no se apropia de
ninguna parte de su cultura.

## Capturas

| | |
|---|---|
| ![Ventana de inicio](screenshots/01-start.png) | ![Ajuste de las cuatro esquinas](screenshots/02-corners.png) |
| Ventana de inicio | Ajuste de las cuatro esquinas |
| ![Vista previa de la página corregida](screenshots/03-preview.png) | ![Elección de filtro](screenshots/04-filter.png) |
| Vista previa de la página corregida | Elección de filtro |

## Funciones

- **Windows y Linux (GTK 3):** abrir varias imágenes (JPEG, PNG, WebP, TIFF, BMP) o
  arrastrarlas a la ventana, mover las esquinas (con lupa), girar, elegir filtro, vista
  previa, ordenar páginas y guardar en PDF.
- **Modo de línea de órdenes** para scripts y lotes.
- **Detección automática de esquinas:** una sola pasada ligera de OpenCV (unos pocos
  milisegundos); las esquinas siempre se pueden ajustar a mano.
- **Filtros:** original, mejorado (papel blanco, sin sombras), escala de grises, blanco y
  negro.
- **Tamaño de página:** A4, Carta o Automático. Con A4 y Carta cada foto se ajusta y se
  centra en su página; con Automático cada página toma el tamaño de su imagen
  (píxeles / resolución).
- **Idioma:** inglés, español o italiano, desde el menú *Idioma*; la ventana cambia al
  momento.
- **Rápido:** las páginas JPEG se insertan en el PDF sin volver a codificarlas; las de
  blanco y negro se guardan con 1 bit por píxel; las páginas se procesan en paralelo.
- **Nunca sobrescribe:** si el archivo existe, se crea `nombre (2).pdf` (creación atómica,
  sin carreras).

## Estructura

```
core/                 Núcleo C++17 (sin interfaz): libjuyadocscancore
  include/juyadocscancore/  API pública
  src/                  Carga, detección, perspectiva, PDF, archivos, lote en paralelo
  modules/              Filtros, uno por archivo; se registran solos
PC/                   Aplicación de escritorio (GTK 3), proyecto CMake con la versión
  app/                  Entrada, modo línea de órdenes, versión, recurso de Windows
  gui/                  libjuyadocscangui: ventana, editor de esquinas, idiomas, ajustes
  config/ lang/ assets/ Configuración, traducciones (clave = valor), iconos
  linux/                Archivos .desktop y AppStream
  empaquetar_windows.sh Paquete e instalador NSIS para Windows
```

La interfaz no contiene procesado: solo llama al núcleo, que puede reutilizarse en otras
interfaces.

## Compilar

### Linux (Debian/Ubuntu)

```bash
sudo apt install build-essential cmake ninja-build pkg-config \
     libgtk-3-dev libopencv-dev libqpdf-dev
cmake -S PC -B PC/build && cmake --build PC/build -j
./PC/build/bin/juyadocscan
```

### Windows (MSYS2, terminal UCRT64)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,gtk3,opencv,qpdf,nsis,adwaita-icon-theme}
cmake -S PC -B PC/build -G Ninja && cmake --build PC/build
./PC/build/bin/juyadocscan.exe
# Paquete (dist/) e instalador (instalador/):
cd PC && ./empaquetar_windows.sh --instalador
```

## Uso (línea de órdenes)

```bash
juyadocscan -o documento.pdf --page letter --filter enhanced foto1.jpg foto2.jpg
juyadocscan --list-filters
juyadocscan --version
```

## Añadir un filtro

Cree un archivo en `core/modules/`, por ejemplo `filter_sepia.cpp`:

```cpp
#include "juyadocscancore/filter.h"
#include <opencv2/imgproc.hpp>

namespace {
class SepiaFilter final : public juyadocscan::Filter {
  public:
    const char* id() const override { return "sepia"; }
    int order() const override { return 40; }
    void apply(cv::Mat& img) const override { /* ... */ }
};
}
JUYADOCSCAN_REGISTER_FILTER(SepiaFilter);
```

Después añada la traducción `filter.sepia` en `PC/lang/*.lang`. No hace falta nada más: la
interfaz lee la lista de filtros del núcleo.

## Versiones

Versionado semántico. La versión se define solo en `project(JuyaDocScan VERSION x.y.z)` de
`PC/CMakeLists.txt`. Ver [CHANGELOG.md](CHANGELOG.md).

## Apoyo

JuyaDocScan es gratuito. Si le resulta útil, puede apoyarlo con una donación en
https://buymeacoffee.com/carlosnperezm (también en *Ayuda* dentro del programa). La donación
no da derecho a soporte ni prioridad y no es una suscripción.

## Licencia

MIT — Copyright (c) 2026 Carlos N. Perez-Montenegro (DonatellaTech). Ver [LICENSE](LICENSE)
y [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Contacto: contacto@donatellatech.com
