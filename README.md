# KGB Archiver 2 — Modernized

**[Polski](#polski) · [English](#english)**

> **Nieoficjalny fork / Unofficial fork.** Ten projekt nie jest powiązany z autorem oryginalnego KGB Archivera,
> Tomaszem Pawlakiem, ani przez niego wspierany. / This project is not affiliated with or endorsed by
> Tomasz Pawlak, the author of the original KGB Archiver.

---

## Polski

KGB Archiver 2 to archiwizator z 2005–2008 roku znany z bardzo wysokiego stopnia kompresji (algorytmy PAQ).
Oryginał ([SourceForge](https://sourceforge.net/projects/kgbarchiver/)) jest od lat nierozwijany i na Windows 11
sprawia problemy, np. jego instalator kończy się błędem 1721. To repozytorium zawiera jego unowocześnioną wersję,
opartą na kodzie źródłowym udostępnionym na licencji GNU GPL.

### Co nowego

| | |
|---|---|
| **Instalator** | Nowy instalator MSI (WiX 5) dla x64 i x86, bez błędu 1721, z czystą deinstalacją. |
| **64 bity i .NET 10** | Program zbudowany w Visual Studio 2026 jako natywne x64 (i x86), interfejs na .NET 10. |
| **Wielowątkowość** | Nowy format archiwum **KGB3**: dane dzielone na bloki kompresowane równolegle. Około 4× szybciej na 8 wątkach. Liczba wątków jest dobierana automatycznie do procesora i wolnej pamięci RAM. |
| **Nowe algorytmy** | **PAQ8** (paq8l), najmocniejsza i najwolniejsza kompresja, oraz **Zstandard**, bardzo szybki. Do tego dotychczasowe PAQ1–PAQ7. |
| **Szyfrowanie** | W KGB3: AES-256-GCM z kluczem z PBKDF2-HMAC-SHA256 (600 000 iteracji) zamiast starego AES-ECB. Wykrywa też modyfikację archiwum. |
| **Wygląd** | Odświeżony interfejs w stylu Windows 11, motyw jasny i ciemny (zgodny z systemem), nowe ikony. |
| **Menu kontekstowe** | Klasyczne rozszerzenie Eksploratora działa. Źródła menu w nowym stylu Windows 11 są w `src/shell` (wymaga własnego podpisu, patrz [installer/README.md](installer/README.md)). |
| **Poprawki** | M.in. awaria kompresora przy bardzo dużych plikach (setki GB). |

**Zgodność wstecz:** program otwiera i rozpakowuje stare archiwa `.kgb`. Algorytmy 0–6 oraz 7 w trybie zgodności
(`-c` w konsoli, opcja w GUI) nadal zapisują stary format, czytelny dla oryginalnego programu z 2008 roku.
Archiwa KGB3 (algorytmy 7, 8, 9) odczyta tylko ta wersja. Specyfikacja: [doc/FORMAT-v3.md](doc/FORMAT-v3.md).

### Instalacja

1. Pobierz `KGB Archiver 2 (x64).msi` (lub `x86`) z zakładki [Releases](../../releases).
2. Wymagane: [.NET 10 Desktop Runtime](https://dotnet.microsoft.com/download/dotnet/10.0) oraz
   [Visual C++ Redistributable 2015–2022](https://aka.ms/vs/17/release/vc_redist.x64.exe). Instalator sprawdza oba
   i podaje link, jeśli czegoś brakuje.
3. Stary KGB Archiver 2.0.x trzeba wcześniej odinstalować ręcznie.

Instalatory nie są podpisane cyfrowo, więc Windows SmartScreen może wyświetlić ostrzeżenie („Więcej informacji →
Uruchom mimo to”).

### Który algorytm wybrać?

* **Zstandard (9)**: szybki, dobry do dużych folderów (gry, kopie zapasowe). Zalecany na co dzień.
* **PAQ7 (7)**: dużo mocniejszy, ale wolny.
* **PAQ8 (8)**: najlepsza kompresja, bardzo wolny i pamięciożerny (tryb 9: ok. 1,5–1,7 GB RAM na wątek). Nadaje się do
  mniejszych zbiorów danych. Na setkach GB może pracować tygodniami.

### Wiersz poleceń

```
kgb2_console [-ax] [-my] [-c] [-tN] [-bN] [-s] [-p | -Ppassword] archiwum plik_lub_katalog ...   (kompresja)
kgb2_console [-tN] [-p | -Ppassword] [-dkatalog] archiwum                                       (rozpakowanie)
kgb2_console -l archiwum    (lista)        kgb2_console -v archiwum    (test)
```

`-a` algorytm 0–9, `-m` tryb 0–9, `-t` wątki (0 = auto), `-b` rozmiar bloku w MiB, `-c` stary format,
`-s` archiwum samorozpakowujące. Przykład: `kgb2_console -a9 -m5 kopia.kgb "C:\Moje dokumenty\"`.

### Linux

Na Linuksie (x86-64) działają dwa programy: konsolowy `kgb` (te same opcje co `kgb2_console`) i **interfejs graficzny
`kgb-archiver`** (Qt 6) w stylu menedżera plików: drzewo katalogów, lista z grupami (katalogi, archiwa, pliki),
pasek adresu, przeciąganie plików, okna „Nowe archiwum”, „Rozpakuj”, postępu i opcji, motyw jasny i ciemny, język
polski i angielski. Oba czytają i zapisują archiwa KGB2 (algorytmy 0–6, 7 z `-c`) i KGB3 (7, 8, 9) zgodne z wersją
dla Windows. Archiwa samorozpakowujące (`-s`), ZIP, wymazywanie plików i wyłączenie komputera po operacji istnieją
tylko na Windows; `kgb -s` kończy się komunikatem o błędzie.

![kgb-archiver, motyw jasny](doc/screenshots/linux-light.png)
![kgb-archiver, motyw ciemny](doc/screenshots/linux-dark.png)

* **Debian, Ubuntu:** z zakładki [Releases](../../releases) pobierz `kgb-archiver-cli_2.3.0-1_amd64.deb` (wiersz poleceń, bez Qt)
  i/lub `kgb-archiver_2.3.0-1_amd64.deb` (interfejs graficzny z integracją z pulpitem) i zainstaluj oba:
  `sudo apt install ./kgb-archiver-cli_2.3.0-1_amd64.deb ./kgb-archiver_2.3.0-1_amd64.deb`. Paczki są dla Ubuntu 24.04+ i Debiana 13+; na starszych
  systemach zbuduj program ze źródeł. Uwaga: w Debianie i Ubuntu istnieje już inny pakiet o nazwie `kgb`
  (stary KGB Archiver 1.0b4, też z `/usr/bin/kgb`) i nasz wcześniejszy pakiet `kgb` 2.2.1; `kgb-archiver-cli` ma
  `Conflicts: kgb` i `Replaces: kgb`, więc `apt` je zastąpi.
* **Arch Linux:** `packaging/aur/PKGBUILD` (pakiety `kgb-archiver-cli` i `kgb-archiver`; jeszcze nie ma ich w AUR):
  skopiuj katalog `packaging/aur` i uruchom w nim `makepkg -si`.
* **Ze źródeł:** potrzebne są CMake, kompilator C++17 i nagłówki OpenSSL (`libssl-dev`). Trzeba mieć procesor x86-64.
  Interfejs graficzny wymaga jeszcze Qt 6 (Widgets, Svg, DBus, narzędzia Linguist; w Ubuntu: `qt6-base-dev
  libqt6svg6-dev qt6-tools-dev qt6-l10n-tools`). Gdy Qt 6 nie ma, budowany jest tylko `kgb`; `-DKGB_BUILD_GUI=OFF`
  wyłącza interfejs, `-DKGB_BUILD_GUI=ON` wymusza go.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build                # /usr/local/bin/kgb i kgb-archiver, man, ikony, menu
bash linux/tests/run.sh build/linux/kgb    # testy wiersza poleceń (potrzebny python3)
ctest --test-dir build                     # testy wiersza poleceń i interfejsu graficznego (bez okien: Qt "offscreen")
```

Interfejs graficzny: `kgb-archiver [archiwum.kgb | katalog]`, `kgb-archiver --compress pliki...` (okno „Nowe
archiwum”), `--extract-here archiwum`, `--extract-to archiwum`. Pliki `.kgb` są skojarzone z programem (typ MIME
`application/x-kgb-archive`), a menu kontekstowe Dolphina (KDE) i Plików GNOME (z `python3-nautilus`) ma pozycje „Spakuj do
archiwum KGB…”, „Rozpakuj tutaj” i „Rozpakuj do…”. Jedna operacja naraz; priorytet w oknie postępu to wartość
`nice` wątków roboczych (wyższy niż normalny wymaga uprawnień). Ustawienia: `~/.config/kgb-archiver/`. Zmienna
`KGB_THEME=light|dark` wymusza motyw. Nie ma przeciągania zawartości archiwum na zewnątrz okna (rozpakuj, a potem
przeciągnij pliki).

```sh
kgb -a9 -m3 kopia.kgb Dokumenty/ zdjecie.jpg    # kompresja (Zstandard); katalogi są pakowane rekurencyjnie
kgb -a7 -p tajne.kgb notatki/                   # PAQ7, hasło wpisywane bez echa (KGB3: AES-256-GCM)
kgb -l kopia.kgb                                # lista
kgb -v kopia.kgb                                # test
kgb -ddocelowy kopia.kgb                        # rozpakowanie do katalogu "docelowy"
```

Różnice w stosunku do Windows: nazwy plików są w UTF-8, w archiwum zapisywane jako UTF-16 ze znakiem `\`
jako separatorem, jak w programie dla Windows. Prawa dostępu (poza flagą tylko do odczytu), właściciele i dowiązania
symboliczne nie są zapisywane; dowiązania napotkane w katalogu są pomijane z ostrzeżeniem, podobnie nazwy, których
nie da się zapisać (np. zawierające `:` albo `\`). Przy rozpakowaniu ścieżki bezwzględne, litery dysków i
`..` w archiwum są odrzucane, a istniejące dowiązanie w katalogu docelowym nigdy nie jest wykonywane. Stary format
KGB2 nie przechowuje katalogów, a hasło ze znakami spoza ASCII zapisuje inaczej niż Windows (tam strona kodowa ANSI),
więc takie archiwum KGB2 trzeba rozpakować hasłem ASCII albo użyć KGB3.

### Budowanie ze źródeł

Wymagane: Visual Studio 2026 (v18) z C++ i C++/CLI (.NET), Windows SDK 10.0.26100.

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" "src\KGB Archiver 2.sln" /restore /p:Configuration=Release /p:Platform=x64
.\installer\build.ps1 -NoModernMenu      # MSI do installer\bin (WiX 5 w tools\wix, szczegóły w installer\README.md)
```

Wyniki trafiają do `out\x64\Release` (lub `out\Win32\Release` dla `/p:Platform=Win32`).

### Licencja i autorzy

Program jest rozpowszechniany na licencji **GNU General Public License v2** (lub późniejszej), tak jak oryginał. Treść
licencji jest w pliku [LICENSE](LICENSE). **Program jest dostarczany bez jakiejkolwiek gwarancji.** Rób kopie zapasowe
ważnych danych i sprawdzaj archiwa (`-v` / „Testuj”) przed usunięciem oryginałów.

* KGB Archiver 2: © 2005–2008 Tomasz Pawlak (GPL)
* PAQ1–PAQ8: Matt Mahoney i współautorzy (GPL)
* Zstandard: © Meta Platforms, Inc. (BSD, [third_party/zstd](third_party/zstd))
* AES: Chris Lomont
* ZipArchive: Tadeusz Dracz, Artpol Software (GPL)
* Ikony interfejsu: Segoe Fluent Icons (czcionka systemowa Windows, nie jest dołączona)

---

## English

KGB Archiver 2 is a 2005–2008 archiver known for very high compression ratios (PAQ algorithms). The original
([SourceForge](https://sourceforge.net/projects/kgbarchiver/)) has not been developed for years and has problems on
Windows 11 (for example its installer fails with error 1721). This repository is a modernized version of it, based on
the source code released under the GNU GPL.

### What's new

| | |
|---|---|
| **Installer** | New MSI installer (WiX 5) for x64 and x86, no error 1721, clean uninstall. |
| **64-bit and .NET 10** | Built with Visual Studio 2026 as native x64 (and x86), UI on .NET 10. |
| **Multithreading** | New **KGB3** archive format: data is split into blocks compressed in parallel. About 4× faster on 8 threads. The thread count adapts to the CPU and free RAM. |
| **New algorithms** | **PAQ8** (paq8l), the strongest and slowest compression, and **Zstandard**, which is very fast. Plus the existing PAQ1–PAQ7. |
| **Encryption** | KGB3 uses AES-256-GCM with a PBKDF2-HMAC-SHA256 key (600,000 iterations) instead of the old AES-ECB, and detects tampering. |
| **Look** | Refreshed Windows 11-style UI, light and dark theme (follows the system), new icons. |
| **Context menu** | The classic Explorer extension works. Source for a Windows 11-style menu is in `src/shell` (needs your own signing, see [installer/README.md](installer/README.md)). |
| **Fixes** | Including a compressor crash on very large inputs (hundreds of GB). |

**Backward compatibility:** old `.kgb` archives open and extract. Algorithms 0–6, and 7 in compatibility mode (`-c` in
the console, an option in the GUI), still write the old format readable by the original 2008 program. KGB3 archives
(algorithms 7, 8, 9) can only be read by this version. Specification: [doc/FORMAT-v3.md](doc/FORMAT-v3.md).

### Installation

1. Download `KGB Archiver 2 (x64).msi` (or `x86`) from [Releases](../../releases).
2. Requires [.NET 10 Desktop Runtime](https://dotnet.microsoft.com/download/dotnet/10.0) and the
   [Visual C++ Redistributable 2015–2022](https://aka.ms/vs/17/release/vc_redist.x64.exe). The installer checks for
   both and shows a link if one is missing.
3. Uninstall an old KGB Archiver 2.0.x manually first.

The installers are not code-signed, so Windows SmartScreen may warn ("More info → Run anyway").

### Which algorithm?

* **Zstandard (9)**: fast, good for big folders (games, backups). Recommended for everyday use.
* **PAQ7 (7)**: much stronger but slow.
* **PAQ8 (8)**: best ratio, very slow and memory hungry (mode 9: about 1.5–1.7 GB RAM per thread). Best for smaller
  data sets; on hundreds of GB it can run for weeks.

### Command line

```
kgb2_console [-ax] [-my] [-c] [-tN] [-bN] [-s] [-p | -Ppassword] archive file_or_directory ...   (compress)
kgb2_console [-tN] [-p | -Ppassword] [-ddestination] archive                                    (extract)
kgb2_console -l archive     (list)         kgb2_console -v archive     (test)
```

`-a` algorithm 0–9, `-m` mode 0–9, `-t` threads (0 = auto), `-b` block size in MiB, `-c` old format,
`-s` self-extracting archive. Example: `kgb2_console -a9 -m5 backup.kgb "C:\My documents\"`.

### Linux

On Linux (x86-64) there are two programs: the console version `kgb` (same options as `kgb2_console`) and the
**graphical interface `kgb-archiver`** (Qt 6), a file manager with a built-in archiver: directory tree, a list with
groups (directories, archives, files), address bar, drag and drop, the "New archive", "Extract", progress and options
windows, light and dark theme, Polish and English. Both read and write KGB2 (algorithms 0–6, and 7 with `-c`) and KGB3
(7, 8, 9) archives compatible with the Windows version. Self-extracting archives (`-s`), ZIP, wiping files and
shutting the computer down after an operation exist only on Windows; `kgb -s` stops with an error message.

![kgb-archiver, light theme](doc/screenshots/linux-light.png)
![kgb-archiver, dark theme](doc/screenshots/linux-dark.png)

* **Debian, Ubuntu:** download `kgb-archiver-cli_2.3.0-1_amd64.deb` (command line, no Qt) and/or
  `kgb-archiver_2.3.0-1_amd64.deb` (graphical interface with the desktop integration) from
  [Releases](../../releases) and install both:
  `sudo apt install ./kgb-archiver-cli_2.3.0-1_amd64.deb ./kgb-archiver_2.3.0-1_amd64.deb`. The packages are for Ubuntu 24.04+ and Debian 13+; on older
  systems build from source. Note: Debian and Ubuntu already have another package called `kgb` (the old
  KGB Archiver 1.0b4, which also owns `/usr/bin/kgb`), and so did our earlier 2.2.1 package; `kgb-archiver-cli` has
  `Conflicts: kgb` and `Replaces: kgb`, so `apt` replaces them.
* **Arch Linux:** `packaging/aur/PKGBUILD` (packages `kgb-archiver-cli` and `kgb-archiver`, not in the AUR yet): copy
  `packaging/aur` and run `makepkg -si` in it.
* **From source:** needs CMake, a C++17 compiler and the OpenSSL headers (`libssl-dev`). The CPU must be x86-64.
  The graphical interface also needs Qt 6 (Widgets, Svg, DBus, Linguist tools; on Ubuntu: `qt6-base-dev
  libqt6svg6-dev qt6-tools-dev qt6-l10n-tools`). Without Qt 6 only `kgb` is built; `-DKGB_BUILD_GUI=OFF` skips the
  interface, `-DKGB_BUILD_GUI=ON` makes it mandatory.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build                # /usr/local/bin/kgb and kgb-archiver, man pages, icons, menu entry
bash linux/tests/run.sh build/linux/kgb    # command line tests (needs python3)
ctest --test-dir build                     # command line and GUI tests (no windows: Qt "offscreen")
```

The graphical interface: `kgb-archiver [archive.kgb | directory]`, `kgb-archiver --compress files...` (the "New
archive" window), `--extract-here archive`, `--extract-to archive`. `.kgb` files are associated with the program (MIME
type `application/x-kgb-archive`), and the context menus of Dolphin (KDE) and GNOME Files (with `python3-nautilus`) get
"Compress to a KGB archive...", "Extract here" and "Extract to...". One operation at a time; the priority in the progress
window is the `nice` value of the worker threads (higher than normal needs privileges). Settings are in
`~/.config/kgb-archiver/`. `KGB_THEME=light|dark` forces the theme. The contents of an archive cannot be dragged out of
the window (extract, then drag the files).

```sh
kgb -a9 -m3 backup.kgb Documents/ photo.jpg     # compress (Zstandard); directories are archived recursively
kgb -a7 -p secret.kgb notes/                    # PAQ7, password typed without echo (KGB3: AES-256-GCM)
kgb -l backup.kgb                               # list
kgb -v backup.kgb                               # test
kgb -ddestination backup.kgb                    # extract into the directory "destination"
```

Differences from Windows: file names are UTF-8 on disk and stored as UTF-16 with `\` as the separator, as in
the Windows program. Permissions (except the read-only flag), owners and symbolic links are not stored; symbolic links
found inside a directory are skipped with a warning, and so are names that cannot be stored (for example with `:` or
`\`). On extraction, absolute paths, drive letters and `..` in the archive are rejected, and an existing
symbolic link in the destination is never followed. The old KGB2 format has no directories, and it encodes a
password with non-ASCII characters differently than Windows does (ANSI code page), so such a KGB2 archive has to be
extracted with an ASCII password, or use KGB3.

### Building from source

Requires Visual Studio 2026 (v18) with C++ and C++/CLI (.NET) workloads, Windows SDK 10.0.26100.

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" "src\KGB Archiver 2.sln" /restore /p:Configuration=Release /p:Platform=x64
.\installer\build.ps1 -NoModernMenu      # MSI into installer\bin (WiX 5 in tools\wix, see installer\README.md)
```

Binaries go to `out\x64\Release` (or `out\Win32\Release` with `/p:Platform=Win32`).

### License and credits

Distributed under the **GNU General Public License v2** (or later), like the original; see [LICENSE](LICENSE).
**This program comes with absolutely no warranty.** Keep backups of important data and test archives (`-v` / "Test")
before deleting the originals.

* KGB Archiver 2: © 2005–2008 Tomasz Pawlak (GPL)
* PAQ1–PAQ8: Matt Mahoney and contributors (GPL)
* Zstandard: © Meta Platforms, Inc. (BSD, [third_party/zstd](third_party/zstd))
* AES: Chris Lomont
* ZipArchive: Tadeusz Dracz, Artpol Software (GPL)
* UI icons: Segoe Fluent Icons (Windows system font, not bundled)
