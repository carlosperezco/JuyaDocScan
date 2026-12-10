# JuyaDocScan

*[Leer en español](README.es.md)*

Website: https://donatellatech.com/JuyaDocScan · Source code: https://github.com/carlosperezco/JuyaDocScan

Turn photos of documents into PDF on Windows and Linux. Load photos of sheets, adjust their
four corners, and JuyaDocScan straightens the perspective, cleans up the image and joins all
the pages into a single PDF.

JuyaDocScan is part of **DonatellaTech**. It works completely offline, keeps nothing after
you finish, and never overwrites a file.

### About the name

*Juya* comes from the Wayuu people of the La Guajira peninsula, where Juya is the male
deity of rain and hunting. The name is a respectful homage to Wayuu culture. JuyaDocScan
does not represent the Wayuu people, does not speak for them, and does not claim any part
of their culture as its own.

## Screenshots

| | |
|---|---|
| ![Start window](screenshots/01-start.png) | ![Adjusting the four corners](screenshots/02-corners.png) |
| Start window | Adjusting the four corners |
| ![Corrected page preview](screenshots/03-preview.png) | ![Choosing a filter](screenshots/04-filter.png) |
| Corrected page preview | Choosing a filter |

## Features

- **Windows and Linux (GTK 3):** open several images (JPEG, PNG, WebP, TIFF, BMP) or drop
  them on the window, drag the corners (with a magnifier), rotate, choose a filter,
  preview, reorder pages, save as PDF.
- **Command line mode** for scripts and batches.
- **Automatic corner detection:** one lightweight OpenCV pass (a few milliseconds); you
  can always adjust the corners by hand.
- **Filters:** original, enhanced (white paper, no shadows), grayscale, black and white.
- **Page size:** A4, Letter or Automatic. With A4 and Letter each photo is fitted and
  centred on its page; with Automatic each page takes the size of its image
  (pixels / resolution).
- **Language:** English, Spanish or Italian, chosen from the *Language* menu; the window
  changes at once.
- **Fast:** JPEG pages are inserted into the PDF without re-encoding; black-and-white
  pages are stored as 1-bit images; pages are processed in parallel.
- **Never overwrites:** if the file exists, `name (2).pdf` is created instead (atomic
  creation, no race).

## Repository layout

```
core/                 C++17 core (no user interface): libjuyadocscancore
  include/juyadocscancore/  Public API
  src/                  Loading, detection, perspective, PDF, files, parallel batch
  modules/              Filters, one file each; they register themselves
PC/                   Desktop application (GTK 3), CMake project with the version
  app/                  Entry point, command line mode, version header, Windows resource
  gui/                  libjuyadocscangui: window, corner editor, translations, settings
  config/ lang/ assets/ Configuration, translations (key = value), icons
  linux/                .desktop and AppStream files
  empaquetar_windows.sh Windows package and NSIS installer
```

The interface never contains processing code: it only calls the core, which can be
reused by other interfaces.

## Building

### Linux (Debian/Ubuntu)

```bash
sudo apt install build-essential cmake ninja-build pkg-config \
     libgtk-3-dev libopencv-dev libqpdf-dev
cmake -S PC -B PC/build && cmake --build PC/build -j
./PC/build/bin/juyadocscan
```

### Windows (MSYS2, UCRT64 terminal)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,gtk3,opencv,qpdf,nsis,adwaita-icon-theme}
cmake -S PC -B PC/build -G Ninja && cmake --build PC/build
./PC/build/bin/juyadocscan.exe
# Package (dist/) and installer (instalador/):
cd PC && ./empaquetar_windows.sh --instalador
```

## Usage (command line)

```bash
juyadocscan -o document.pdf --page letter --filter enhanced photo1.jpg photo2.jpg
juyadocscan --list-filters
juyadocscan --version
```

## Adding a filter

Create one file in `core/modules/`, for example `filter_sepia.cpp`:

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

Then add the translation `filter.sepia` to `PC/lang/*.lang`. No other change is needed:
the interface lists the filters from the core.

## Versions

Semantic versioning. The version is defined only in `project(JuyaDocScan VERSION x.y.z)` in
`PC/CMakeLists.txt`. See [CHANGELOG.md](CHANGELOG.md).

## Support

JuyaDocScan is free. If it is useful to you, you can support it with a donation at
https://buymeacoffee.com/carlosnperezm (also under *Help* in the program). A donation does
not give a right to support or priority and is not a subscription.

## License

MIT — Copyright (c) 2026 Carlos N. Perez-Montenegro (DonatellaTech). See [LICENSE](LICENSE)
and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Contact: contacto@donatellatech.com
