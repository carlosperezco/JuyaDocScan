# Changelog

All notable changes to this project are documented in this file.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.0.2] - 2026-12-10

### Added
- "Automatic" page size: each page takes the size of its image at the chosen resolution
  (also `--page auto` on the command line).
- *Language* menu in the main menu bar; the window switches language at once, keeping the
  loaded pages.
- New icon: the document sheet is the shell of a turtle (the DonatellaTech identity) and
  its four corners are the turtle's feet.
- About window: list of third-party libraries and path of their license texts.
- Windows package: license and notice files of every bundled library, data files
  included (`licenses/`), `licenses/FUENTES.txt` with the source package of each library,
  `--fuentes` option to download them, and warnings for missing licenses.
- README note about the name *Juya*.
- Official page https://donatellatech.com/JuyaDocScan in About, the installer, the
  executable properties, the AppStream file and the README.

### Changed
- Final name **JuyaDocScan** (was the working name Doc2PDF): executable `juyadocscan`,
  settings folder `DonatellaTech/JuyaDocScan` (Windows) and `donatellatech/juyadocscan`
  (Linux).
- The language option moved from Preferences to the new *Language* menu.

### Fixed
- The filter and page size lists open completely below the selector (they were cut off
  at the top of the screen).
- Build with OpenCV 5 (MSYS2): 2D geometry functions now come from the `geometry` module.

## [0.0.1] - 2026-12-10

### Added
- C++17 core: image loading (EXIF orientation), lightweight automatic document detection,
  perspective correction, rotation, filters as self-registering modules (original,
  enhanced, grayscale, black and white), PDF writing with qpdf (JPEG pages inserted
  without re-encoding, black-and-white pages as 1-bit images), A4 and Letter pages,
  atomic "never overwrite" file creation, parallel page processing.
- GTK 3 application for Windows and Linux: open several images or drop them on the
  window, drag the four corners with a magnifier, live preview, page list (reorder,
  remove), preferences (JPEG quality, resolution), English, Spanish and Italian.
- Command-line mode (`--version`, `--list-filters`, `-o`, `--page`, `--filter`).
- Windows package script and NSIS installer; Linux `.desktop` and AppStream files.

