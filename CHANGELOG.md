# Changelog

All notable changes to this fork of KGB Archiver 2 are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the version numbers follow the releases on
[GitHub](https://github.com/awatarpc123/kgb-archiver-modernized/releases).

*Po polsku:* lista zmian w kolejnych wydaniach (po angielsku). Windows: wydania 2.2.0 i 2.3.1 (instalatory MSI); Linux: 2.2.1 (konsola),
2.3.0 (interfejs graficzny, AppImage) i 2.3.2 (poprawki). Wydania 2.3.0 nie ma w wersji dla Windows: użytkownicy Windows korzystają z 2.3.1.

This is an unofficial fork, not affiliated with the author of the original program (Tomasz Pawlak). The baseline is
"KGB Archiver 2 beta 2" (2008); its own history is in [`src/changelog.txt`](src/changelog.txt). No releases between that beta and
2.2.0 were made by this fork, so there are no entries for versions 2.1.x or earlier.

## [Unreleased]

## [2.3.2] - 2026-12-20

Linux packages (command line, graphical interface, AppImage). Windows users stay on [2.3.1](#231---2026-12-20).

### Fixed
- Zstandard uses all the threads the free memory allows (the fix of 2.3.1, now in the Linux packages).

### Added
- A warning before compressing when the files are larger than the free space on the destination disk: a question in the
  graphical interface, a printed warning on the command line.

## [2.3.1] - 2026-12-20

Windows installers. The Zstandard thread fix is in the source for Linux too; the Linux packages are still 2.3.0.

### Fixed
- Zstandard used a single thread on many computers: the memory per thread was estimated for 64 MiB blocks (642 MB at the
  highest mode) instead of the real block size (66 MB with the default 4 MiB blocks).
- Windows: minimizing the progress window hid it in the notification area. It now stays on the taskbar (except in the
  "run in background" mode).

### Added
- Windows: a question before compressing when the files are larger than the free space on the destination disk, or when a
  self extracting archive could exceed 4 GB (the console prints a warning). A self extracting KGB3 archive that reaches
  4 GB is stopped and deleted, because Windows could not start it.
- The x64 installer does not contain `stub0.exe` (self extracting archives of algorithm 0, "no compression"): Microsoft
  Defender flagged the freshly built file, so it was left out. The x86 installer has it.
- Documentation: screenshots (Polish and English), a reproducible benchmark ([`doc/benchmark`](doc/benchmark)), this changelog,
  GitHub issue and pull request templates, a rewritten README.

## [2.3.0] - 2026-12-13

Linux graphical interface. Windows binaries are unchanged: Windows users stay on [2.2.0](#220---2026-12-07).

### Added
- **`kgb-archiver`**, a Qt 6 graphical interface for Linux: file manager with a directory tree, address bar, grouped file list,
  drag and drop; opens and browses KGB2 and KGB3 archives; "New archive" window (PAQ0-PAQ8, Zstandard, threads, block size,
  AES-256-GCM password, memory estimate); extract and test; progress window with cancel and priority; options; light and dark
  theme; Polish and English translations.
- Desktop integration: menu entry, MIME type `application/x-kgb-archive` and file association, context menu entries
  ("Compress to a KGB archive...", "Extract here", "Extract to...") for Dolphin (KDE) and GNOME Files (`python3-nautilus`).
- Hidden `--kgb-screenshots` switch and QtTest functional tests of the GUI (they run without a display, Qt "offscreen").
- Man pages `kgb(1)` and `kgb-archiver(1)`.
- **AppImage** `KGB_Archiver-2.3.0-x86_64.AppImage` attached to the release: one file for most x86-64 distributions
  (`chmod +x`, then run it; `--cli` starts the command-line version).
- Split packages: Debian `kgb-archiver-cli` (command line, no Qt) and `kgb-archiver` (graphical interface); split AUR
  `PKGBUILD` in [`packaging/aur`](packaging/aur) (not published in the AUR yet).

### Changed
- The command-line package is now called **`kgb-archiver-cli`**. It has `Conflicts: kgb` and `Replaces: kgb`, so `apt` replaces
  both our earlier `kgb` 2.2.1 package and the distribution's old `kgb` 1.0b4 (which owns the same `/usr/bin/kgb`).
- The Linux build produces a shared codec library used by both programs.

## [2.2.1] - 2026-12-07

Linux console version.

### Added
- **`kgb`** command for Linux x86-64 with the same options as `kgb2_console` on Windows. It reads and writes KGB2 (algorithms 0-6,
  and 7 with `-c`) and KGB3 (7 PAQ7, 8 PAQ8, 9 Zstandard) archives, interchangeable with the Windows version (cross-tested both
  ways, including AES-256-GCM encrypted archives).
- Safe extraction: absolute paths, drive letters and `..` in an archive are rejected; a symbolic link in the destination is
  never followed.
- Man page `man kgb`; Debian package `kgb_2.2.1-1_amd64.deb` (Ubuntu 24.04+, Debian 13+) and an Arch Linux `PKGBUILD`.
- Test suite: round trips, security checks, tamper detection, and cross-platform tests with the Windows executable.

## [2.2.0] - 2026-12-07

First release of the modernized fork, for Windows.

### Added
- **MSI installer** (WiX 5) for x64 and x86: no more error 1721 on Windows 11, clean uninstall, checks for the .NET 10 Desktop
  Runtime and the Visual C++ Redistributable. Not code-signed (SmartScreen may warn).
- **KGB3**, a new multithreaded archive format: the data is cut into blocks compressed in parallel (about 4x faster on 8 threads);
  the thread count adapts to the CPU and the free RAM. Specification: [`doc/FORMAT-v3.md`](doc/FORMAT-v3.md).
- New algorithms: **PAQ8** (paq8l, strongest and slowest) and **Zstandard** (very fast; modes 0-9 map to zstd levels 1-22).
- **AES-256-GCM** encryption with a PBKDF2-HMAC-SHA256 key (600,000 iterations) in KGB3: file names are encrypted too and
  modifications are detected. The old AES-ECB scheme remains only in the old format.
- Console: `-a8`, `-a9`, `-c` (compatibility), `-tN` (threads), `-bN` (block size), full-length Unicode passwords.
- Windows 11 look: light and dark theme following the system, new icons; thread, block-size and compatibility controls, memory
  estimates, v3 archive information, Polish strings; self-extracting stubs for KGB3.
- Windows 11 context menu sources (`src/shell`, sparse package; needs your own signing certificate, see
  [`installer/README.md`](installer/README.md)). The public MSI is built with `-NoModernMenu`; the classic Explorer extension works.
- Hidden `--kgb-screenshots` switch of the GUI programs (used for documentation).

### Changed
- Native 64-bit build with Visual Studio 2026 (v145 toolset), user interface on .NET 10. The x86 and x64 builds produce
  identical archives; old-format archives are byte-identical to those of the 2008 program (apart from bytes that were
  uninitialised memory in the original).
- Algorithms 0-6, and 7 with compatibility mode (`-c`), still write the old formats byte for byte, readable by the original 2008
  program. KGB3 archives (7, 8, 9) can be read only by this version.
- The help and the About window link to this fork instead of the original author's e-mail address; the GPL text is included.

### Fixed
- Crash of `kgb2compressor` (0xC0000409) on very large inputs.

[Unreleased]: https://github.com/awatarpc123/kgb-archiver-modernized/compare/v2.3.2...HEAD
[2.3.2]: https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.3.2
[2.3.1]: https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.3.1
[2.3.0]: https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.3.0
[2.2.1]: https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.2.1
[2.2.0]: https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.2.0
