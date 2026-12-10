# Third-party notices / Licencias de terceros

JuyaDocScan is distributed under the MIT license (see `LICENSE`). It uses the libraries
below, each under its own license. The full license texts travel with every package
(see "Where the texts are"). / JuyaDocScan se distribuye con licencia MIT y usa estas
bibliotecas, cada una con su propia licencia. Los textos completos viajan con cada paquete.

This software is based in part on the work of the Independent JPEG Group.

## Libraries / Bibliotecas

| Library | Used for | License | Platforms | Source |
|---|---|---|---|---|
| [OpenCV](https://opencv.org) (core, imgproc, imgcodecs; OpenCV 5 also geometry) | Image decoding, document detection, perspective correction, filters, JPEG encoding | Apache 2.0 | Windows, Linux | https://github.com/opencv/opencv |
| [qpdf](https://qpdf.sourceforge.io) | Writing the PDF file | Apache 2.0 (see qpdf `NOTICE.md`: AES code in the public domain, SHA-2 code from sphlib under an MIT-style license) | Windows, Linux | https://github.com/qpdf/qpdf |
| [libjpeg-turbo](https://libjpeg-turbo.org) | JPEG support in qpdf and OpenCV | IJG + BSD-3-Clause + zlib | Windows package | https://github.com/libjpeg-turbo/libjpeg-turbo |
| [zlib](https://zlib.net) | Compression in qpdf | zlib | Windows package | https://github.com/madler/zlib |
| GCC runtime (`libgcc_s`, `libstdc++`) and winpthreads | C++ runtime on Windows | GPL 3 with the GCC Runtime Library Exception; winpthreads MIT/BSD | Windows package | https://gcc.gnu.org, https://www.mingw-w64.org |
| [GTK 3](https://gtk.org), GLib, Cairo, Pango, GdkPixbuf, HarfBuzz, FreeType, Fontconfig, pixman, libpng and their other dependencies | Desktop user interface | Mostly LGPL 2.1 or later; the rest MIT, BSD, FreeType License or similar (exact list in `licenses/paquetes.txt`) | Windows, Linux | https://gitlab.gnome.org/GNOME/gtk |
| [Adwaita icon theme](https://gitlab.gnome.org/GNOME/adwaita-icon-theme) | Toolbar icons on Windows | CC BY-SA 3.0 or LGPL 3 | Windows package | https://gitlab.gnome.org/GNOME/adwaita-icon-theme |

## LGPL libraries / Bibliotecas LGPL

GTK and the other LGPL libraries are used **unmodified** and **dynamically linked**
(separate DLL or `.so` files), so they can be replaced by any compatible version. In the
Windows package, `licenses/FUENTES.txt` gives the exact source package of every bundled
library (MSYS2 source tarball, with the original source and the build recipe), and
`empaquetar_windows.sh --fuentes` downloads them so they can be published next to the
installer. / Se usan sin modificar y enlazadas dinámicamente; el código fuente exacto de
cada una está indicado en `licenses/FUENTES.txt` y se descarga con `--fuentes`.

## Where the texts are / Dónde están los textos

- **Windows:** `licenses/` next to `bin/` in the installed program: one folder per MSYS2
  package with its license and notice files, `paquetes.txt` (package, version, license,
  project) and `FUENTES.txt` (source code). The About window shows this path.
  `PC/empaquetar_windows.sh` builds that folder from the package database and prints a
  warning when a package has no license file, when qpdf's `NOTICE.md` is missing or when a
  library is GPL without an exception. Review the warnings for every release.
- **Linux (Debian/Launchpad):** every library is a system package (`libopencv-*`,
  `libqpdf`, `libgtk-3-0`…); nothing is bundled. `LICENSE` and this file are installed in
  `/usr/share/doc/juyadocscan/`. A Debian package will also need `debian/copyright`.

## JuyaDocScan's own material / Material propio

- The source code, icons and images of JuyaDocScan are original works distributed under
  the MIT license. They do not copy third-party artwork.
- The DonatellaTech mission and vision texts belong to DonatellaTech.
- The name *Juya* is used as a respectful homage to Wayuu culture (see `README.md`).
