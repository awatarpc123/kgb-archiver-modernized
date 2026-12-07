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
