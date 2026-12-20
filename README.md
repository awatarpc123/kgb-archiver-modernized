# KGB Archiver 2 — Modernized

**Archiver with very strong compression (PAQ7, PAQ8) and fast Zstandard, now multithreaded, for Windows 10/11 and Linux.**
*Archiwizator z bardzo mocną kompresją (PAQ7, PAQ8) i szybkim Zstandardem, teraz wielowątkowy, dla Windows 10/11 i Linuksa.*

[![Latest release](https://img.shields.io/github/v/release/awatarpc123/kgb-archiver-modernized?label=release)](https://github.com/awatarpc123/kgb-archiver-modernized/releases/latest)
[![License: GPL-2.0-or-later](https://img.shields.io/badge/license-GPL--2.0--or--later-blue)](LICENSE)
[![Downloads](https://img.shields.io/github/downloads/awatarpc123/kgb-archiver-modernized/total?label=downloads)](https://github.com/awatarpc123/kgb-archiver-modernized/releases)
[![Platforms: Windows | Linux](https://img.shields.io/badge/platform-Windows%20%7C%20Linux-informational)](#download)

<p align="center">
  <img src="doc/screenshots/en/win-main-light.png" alt="KGB Archiver 2 on Windows 11, light theme" width="49%">
  <img src="doc/screenshots/en/linux-main-dark.png" alt="kgb-archiver on Linux (Qt 6), dark theme" width="49%">
</p>

**Quick links / Skróty:** [Download](#download) · [Pobieranie](#pobieranie) · [Benchmark](#benchmark) · [Wyniki testów](#wyniki-testów) · [FAQ](#faq) ·
[Najczęstsze pytania](#najczęstsze-pytania) · [Changelog](CHANGELOG.md) · [Format KGB3](doc/FORMAT-v3.md) · [Issues](https://github.com/awatarpc123/kgb-archiver-modernized/issues)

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

Spis treści: [Pobieranie](#pobieranie) · [Funkcje](#funkcje) · [Zrzuty ekranu](#zrzuty-ekranu) · [Algorytmy](#algorytmy) ·
[Wyniki testów](#wyniki-testów) · [Wiersz poleceń](#wiersz-poleceń) · [Linux: szczegóły](#linux-szczegóły) ·
[Budowanie ze źródeł](#budowanie-ze-źródeł) · [Najczęstsze pytania](#najczęstsze-pytania) · [Licencja i autorzy](#licencja-i-autorzy)

### Pobieranie

Najnowsze wydanie: [releases/latest](https://github.com/awatarpc123/kgb-archiver-modernized/releases/latest).
Wydania dla Windows i Linuksa mają osobne numery (patrz [CHANGELOG.md](CHANGELOG.md)).

| System | Plik | Uwagi |
|---|---|---|
| **Windows 10/11, 64-bitowy** | [`KGB-Archiver-2.3.1-x64.msi`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.1/KGB-Archiver-2.3.1-x64.msi) | [wydanie v2.3.1](https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.3.1) (x64 bez modułu samorozpakowującego algorytmu 0, patrz opis wydania); wymaga [.NET 10 Desktop Runtime](https://dotnet.microsoft.com/download/dotnet/10.0) i [VC++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe) |
| Windows, 32-bitowy | [`KGB-Archiver-2.3.1-x86.msi`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.1/KGB-Archiver-2.3.1-x86.msi) | jak wyżej, wersje x86 obu składników |
| **Linux, dowolna dystrybucja (x86-64)** | [`KGB_Archiver-2.3.0-x86_64.AppImage`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.0/KGB_Archiver-2.3.0-x86_64.AppImage) | jeden plik, bez instalacji: `chmod +x KGB_Archiver-2.3.0-x86_64.AppImage`, potem `./KGB_Archiver-2.3.0-x86_64.AppImage`; wiersz poleceń: `--cli`. Działa na dystrybucjach z glibc 2.30+ (Ubuntu 20.04+, Debian 11+, Fedora 36+, openSUSE Leap 15.5+) |
| Ubuntu 24.04+, Debian 13+ | [`kgb-archiver-cli_2.3.0-1_amd64.deb`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.0/kgb-archiver-cli_2.3.0-1_amd64.deb) i [`kgb-archiver_2.3.0-1_amd64.deb`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.0/kgb-archiver_2.3.0-1_amd64.deb) | [wydanie v2.3.0](https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.3.0); `sudo apt install ./kgb-archiver-cli_2.3.0-1_amd64.deb ./kgb-archiver_2.3.0-1_amd64.deb` |
| Arch Linux | [`packaging/aur/PKGBUILD`](packaging/aur/PKGBUILD) | `makepkg -si` w skopiowanym katalogu (jeszcze nie ma w AUR) |
| Ze źródeł | [Budowanie ze źródeł](#budowanie-ze-źródeł) | Windows (Visual Studio 2026) lub Linux (CMake) |

Sumy kontrolne SHA-256 są w pliku `SHA256SUMS.txt` w każdym wydaniu. Instalatory Windows nie są podpisane cyfrowo
(patrz [FAQ](#najczęstsze-pytania)). Szczegóły instalacji na Windows: .NET 10 i VC++ instalator sprawdza i podaje link, jeśli
czegoś brakuje; starego KGB Archivera 2.0.x trzeba wcześniej odinstalować ręcznie.

### Funkcje

| | |
|---|---|
| **Instalator** | Nowy instalator MSI (WiX 5) dla x64 i x86, bez błędu 1721, z czystą deinstalacją. |
| **64 bity i .NET 10** | Program zbudowany w Visual Studio 2026 jako natywne x64 (i x86), interfejs na .NET 10. |
| **Wielowątkowość** | Nowy format archiwum **KGB3**: dane dzielone na bloki kompresowane równolegle. Około 4× szybciej na 8 wątkach. Liczba wątków jest dobierana automatycznie do procesora i wolnej pamięci RAM. |
| **Nowe algorytmy** | **PAQ8** (paq8l), najmocniejsza i najwolniejsza kompresja, oraz **Zstandard**, bardzo szybki. Do tego dotychczasowe PAQ1–PAQ7. |
| **Szyfrowanie** | W KGB3: AES-256-GCM z kluczem z PBKDF2-HMAC-SHA256 (600 000 iteracji) zamiast starego AES-ECB. Wykrywa też modyfikację archiwum. |
| **Wygląd** | Odświeżony interfejs w stylu Windows 11, motyw jasny i ciemny (zgodny z systemem), nowe ikony. |
| **Linux** | Program konsolowy `kgb` i graficzny `kgb-archiver` (Qt 6) z integracją z pulpitem; archiwa wymienne z wersją dla Windows. |
| **Menu kontekstowe** | Klasyczne rozszerzenie Eksploratora działa. Źródła menu w nowym stylu Windows 11 są w `src/shell` (wymaga własnego podpisu, patrz [installer/README.md](installer/README.md)). |
| **Poprawki** | M.in. awaria kompresora przy bardzo dużych plikach (setki GB). |

**Zgodność wstecz:** program otwiera i rozpakowuje stare archiwa `.kgb`. Algorytmy 0–6 oraz 7 w trybie zgodności
(`-c` w konsoli, opcja w GUI) nadal zapisują stary format, czytelny dla oryginalnego programu z 2008 roku.
Archiwa KGB3 (algorytmy 7, 8, 9) odczyta tylko ta wersja. Specyfikacja: [doc/FORMAT-v3.md](doc/FORMAT-v3.md).

### Zrzuty ekranu

<p align="center">
  <img src="doc/screenshots/pl/win-main-light.png" alt="Okno główne na Windows, motyw jasny" width="49%">
  <img src="doc/screenshots/pl/linux-main-light.png" alt="Okno główne na Linuksie, motyw jasny" width="49%">
</p>

<details>
<summary><b>Wszystkie zrzuty: Windows i Linux, motyw jasny i ciemny, okna dialogowe</b></summary>

**Windows**

| | |
|---|---|
| ![Okno główne, motyw ciemny](doc/screenshots/pl/win-main-dark.png) | ![Nowe archiwum](doc/screenshots/pl/win-new-archive.png) |
| Okno główne, motyw ciemny | Okno „Nowe archiwum” (PAQ8) |
| ![Postęp kompresji](doc/screenshots/pl/win-progress.png) | ![O programie](doc/screenshots/pl/win-about.png) |
| Postęp kompresji | O programie |

**Linux (Qt 6)**

| | |
|---|---|
| ![kgb-archiver, motyw ciemny](doc/screenshots/pl/linux-main-dark.png) | ![Otwarte archiwum](doc/screenshots/pl/linux-archive.png) |
| Okno główne, motyw ciemny | Otwarte archiwum KGB3 |
| ![Nowe archiwum](doc/screenshots/pl/linux-new-archive.png) | ![Postęp kompresji](doc/screenshots/pl/linux-progress.png) |
| Okno „Nowe archiwum” | Postęp kompresji |

Zrzuty powstały wbudowanym przełącznikiem `--kgb-screenshots` (na przykładowych danych, bez okien na ekranie).

</details>

### Algorytmy

* **Zstandard (9)**: szybki, dobry do dużych folderów (gry, kopie zapasowe). Zalecany na co dzień.
* **PAQ7 (7)**: dużo mocniejszy, ale wolny.
* **PAQ8 (8)**: najlepsza kompresja, bardzo wolny i pamięciożerny (tryb 9: ok. 1,5–1,7 GB RAM na wątek). Nadaje się do
  mniejszych zbiorów danych. Na setkach GB może pracować tygodniami.
* **PAQ1–PAQ6 (1–6)** i **PAQ7 z `-c`**: stary format KGB2, potrzebny tylko wtedy, gdy archiwum ma odczytać oryginalny program z 2008 roku.

### Wyniki testów

Porównanie z popularnymi programami na dwóch publicznych zbiorach: Canterbury Corpus (`cantrbry`, 11 plików, 2,8 MB) i Large
Canterbury Corpus (`large`: genom E. coli, Biblia Króla Jakuba, CIA World Factbook, 11,2 MB). Mniejszy współczynnik jest lepszy
(rozmiar archiwum / rozmiar danych). Każdy program pracował na **jednym wątku** (wyjątek: wiersz `-t2`), a po każdej kompresji archiwum
zostało rozpakowane i porównane skrótem SHA-256 z oryginałem (wszystkie wiersze: zgodne).

| Program | Współczynnik (cantrbry) | Współczynnik (large) | Kompresja, s (large) | Rozpakowanie, s (large) |
|---|---:|---:|---:|---:|
| `kgb -a3 (PAQ3)` | 15,0% | 19,6% | 52,8 | 32,9 |
| `kgb -a7 -m3 (PAQ7)` | 12,1% | 19,7% | 191,2 | 212,3 |
| `kgb -a7 -m5 (PAQ7)` | 11,7% | 19,1% | 205,5 | 224,3 |
| `kgb -a8 -m4 -t1 (PAQ8 level 5)` | 11,4% | 18,4% | 588,1 | 585,0 |
| `kgb -a8 -m4 -t2 -b4 (PAQ8 level 5, 4 MiB blocks)` | 11,4% | 18,5% | 341,6 | 311,8 |
| `kgb -a9 -m3 (Zstandard 7)` | 21,1% | 26,6% | 4,0 | 0,8 |
| `kgb -a9 -m9 (Zstandard 22)` | 18,1% | 22,9% | 8,3 | 0,7 |
| `zip -9` | 26,1% | 28,7% | 3,5 | 0,1 |
| `gzip -9 (tar.gz)` | 26,1% | 28,7% | 3,6 | 0,1 |
| `xz -9 (tar.xz)` | 17,4% | 22,9% | 8,9 | 0,2 |
| `zstd -19 (tar.zst)` | 18,1% | 23,3% | 8,8 | 0,1 |
| `7z -mx9 (LZMA2)` | 17,2% | 22,9% | 7,7 | 0,1 |

* **PAQ8** (poziom 5) daje najmniejsze archiwa: o ok. jedną trzecią mniejsze niż `xz -9` na `cantrbry` i o ok. jedną piątą na `large`,
  ale na `large` pracuje ok. 65 razy dłużej (588 s wobec 8,9 s) i tyle samo trwa rozpakowanie. To cena za kompresję „PAQ”.
* **Zstandard 22** w `kgb` (`-a9 -m9`) jest w tej samej klasie co `zstd -19`, `xz -9` i `7z -mx9`, a rozpakowanie trwa poniżej sekundy;
  tryb 3 (zstd 7) jest dużo szybszy kosztem rozmiaru.
* **PAQ7** na tych danych nie jest wyraźnie lepszy od starszego **PAQ3** (na `large` 19,1–19,7% wobec 19,6%), za to jest ok. 4 razy
  wolniejszy; na tekstach (`cantrbry`) PAQ7 wypada wyraźnie lepiej (11,7–12,1% wobec 15,0%).
* Drugi wątek: PAQ8 z `-t2 -b4` skrócił czas na `large` z 588 s do 342 s (ok. 1,7 razy) kosztem archiwum większego o 0,2%; `cantrbry`
  mieści się w jednym bloku, więc tam drugi wątek nic nie daje.

Wyniki zależą od danych i komputera (laptop, WSL2, jedna seria pomiarów, zakłócenia rzędu 20%); pełna tabela z pamięcią RAM, wersjami
programów i opisem metody: [doc/benchmark/RESULTS.md](doc/benchmark/RESULTS.md). Powtórzysz pomiar skryptem
[doc/benchmark/run.sh](doc/benchmark/run.sh) (`bash doc/benchmark/run.sh`, pobiera zbiory i sprawdza ich sumy SHA-256).

### Wiersz poleceń

```
kgb2_console [-ax] [-my] [-c] [-tN] [-bN] [-s] [-p | -Ppassword] archiwum plik_lub_katalog ...   (kompresja)
kgb2_console [-tN] [-p | -Ppassword] [-dkatalog] archiwum                                       (rozpakowanie)
kgb2_console -l archiwum    (lista)        kgb2_console -v archiwum    (test)
```

`-a` algorytm 0–9, `-m` tryb 0–9, `-t` wątki (0 = auto), `-b` rozmiar bloku w MiB, `-c` stary format,
`-s` archiwum samorozpakowujące. Przykład: `kgb2_console -a9 -m5 kopia.kgb "C:\Moje dokumenty\"`.
Na Linuksie polecenie nazywa się `kgb` (z AppImage: `--cli`) i ma te same opcje poza `-s`.

### Linux: szczegóły

Na Linuksie (x86-64) działają dwa programy: konsolowy `kgb` (te same opcje co `kgb2_console`) i **interfejs graficzny
`kgb-archiver`** (Qt 6) w stylu menedżera plików: drzewo katalogów, lista z grupami (katalogi, archiwa, pliki),
pasek adresu, przeciąganie plików, okna „Nowe archiwum”, „Rozpakuj”, postępu i opcji, motyw jasny i ciemny, język
polski i angielski. Oba czytają i zapisują archiwa KGB2 (algorytmy 0–6, 7 z `-c`) i KGB3 (7, 8, 9) zgodne z wersją
dla Windows. Archiwa samorozpakowujące (`-s`), ZIP, wymazywanie plików i wyłączenie komputera po operacji istnieją
tylko na Windows; `kgb -s` kończy się komunikatem o błędzie.

* **AppImage:** jeden plik dla większości dystrybucji x86-64: pobierz, `chmod +x`, uruchom. Jeśli system nie ma FUSE,
  uruchom z opcją `--appimage-extract-and-run`. Wiersz poleceń: `./KGB_Archiver-2.3.0-x86_64.AppImage --cli ...`.
* **Debian, Ubuntu:** z zakładki [Releases](https://github.com/awatarpc123/kgb-archiver-modernized/releases) pobierz `kgb-archiver-cli_2.3.0-1_amd64.deb` (wiersz poleceń, bez Qt)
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

**Windows.** Wymagane: Visual Studio 2026 (v18) z C++ i C++/CLI (.NET), Windows SDK 10.0.26100.

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" "src\KGB Archiver 2.sln" /restore /p:Configuration=Release /p:Platform=x64
.\installer\build.ps1 -NoModernMenu      # MSI do installer\bin (WiX 5 w tools\wix, szczegóły w installer\README.md)
```

Wyniki trafiają do `out\x64\Release` (lub `out\Win32\Release` dla `/p:Platform=Win32`).

**Linux.** Patrz [Linux: szczegóły](#linux-szczegóły) (CMake, `libssl-dev`, opcjonalnie Qt 6).

### Najczęstsze pytania

<details>
<summary><b>Windows SmartScreen ostrzega przy uruchomieniu instalatora.</b></summary>

Instalatory MSI nie są podpisane cyfrowo (certyfikat kosztuje, a projekt jest hobbystyczny), więc SmartScreen wyświetla
„Windows ochronił ten komputer”. Kliknij „Więcej informacji”, potem „Uruchom mimo to”. Jeśli wolisz sprawdzić plik, porównaj jego
sumę SHA-256 z `SHA256SUMS.txt` z wydania (`Get-FileHash plik.msi`) albo zbuduj program samodzielnie ze źródeł.
</details>

<details>
<summary><b>Czy otworzę stare archiwa (KGB Archiver 2.0.x, beta 2)?</b></summary>

Tak, stare archiwa `.kgb` otwierają się i rozpakowują. Starego programu 2.0.x nie da się zainstalować obok: odinstaluj go
ręcznie przed instalacją tej wersji. Archiwa zapisane algorytmami 0–6 (i 7 w trybie zgodności) czyta też oryginalny program z 2008 roku.
</details>

<details>
<summary><b>KGB2 czy KGB3? Który format dostanę?</b></summary>

Algorytmy 0–6 i PAQ7 z opcją zgodności (`-c`) zapisują stary format **KGB2** (jedna nitka, czytelny dla oryginału).
PAQ7 bez `-c`, PAQ8 i Zstandard zapisują nowy format **KGB3**: wielowątkowy, z szyfrowaniem AES-256-GCM i wykrywaniem
modyfikacji, ale odczytywany tylko przez tę wersję ([specyfikacja](doc/FORMAT-v3.md)). Wybierz KGB2, jeśli archiwum ma otworzyć
oryginalny program; w pozostałych przypadkach KGB3 jest lepszy.
</details>

<details>
<summary><b>Ile pamięci RAM zużywa program? Co z wątkami?</b></summary>

Pamięć rośnie z trybem kompresji i jest liczona **na wątek**: PAQ7 od 22 MB (tryb 0) do 940 MB (tryb 9), PAQ8 od ok. 170 MB do ok. 1,5 GB,
Zstandard od 1 MB do ok. 1 GB, PAQ6 do 1,6 GB (pojedynczy wątek), PAQ1–PAQ5 od 49 do 358 MB. Program sam dobiera liczbę wątków do procesora i wolnej pamięci (`-t0`), a okno „Nowe archiwum” pokazuje
szacunek („Użycie pamięci”). Przy braku pamięci zmniejsz tryb (`-m`) lub liczbę wątków (`-t`). Dane dzielone są na bloki (`-b`,
domyślnie 16 MiB, dla Zstandard 4 MiB): pliki mniejsze od jednego bloku nie skorzystają z drugiego wątku.
</details>

<details>
<summary><b>Dlaczego archiwum KGB2 z polskim hasłem nie rozpakowuje się na innym systemie?</b></summary>

W starym formacie KGB2 hasło ze znakami spoza ASCII (np. „ą”, „ł”) jest zapisywane w stronie kodowej ANSI Windows, a Linux używa UTF-8,
więc ten sam tekst daje inny klucz. Użyj hasła z samych znaków ASCII albo formatu KGB3 (hasło w pełnym Unicode).
</details>

<details>
<summary><b>Dlaczego „nieoficjalny”? Co z oryginalnym autorem?</b></summary>

Oryginalny program napisał Tomasz Pawlak (2005–2008) i udostępnił go na licencji GPL. Ten fork nie ma jego poparcia ani z nim
nic wspólnego poza kodem źródłowym; nazwa „KGB Archiver 2” zostaje, bo to ten sam program rozwijany dalej, a słowo „Modernized”
i oznaczenie „nieoficjalny” mają to wyraźnie odróżniać. Błędy tej wersji zgłaszaj
[tutaj](https://github.com/awatarpc123/kgb-archiver-modernized/issues), nie do autora oryginału.
</details>

<details>
<summary><b>AppImage nie startuje.</b></summary>

AppImage używa statycznego środowiska uruchomieniowego, więc nie potrzebuje biblioteki `libfuse2`, ale system musi obsługiwać FUSE
(`/dev/fuse` i `fusermount`; brak tego bywa w kontenerach). Bez FUSE uruchom
`./KGB_Archiver-2.3.0-x86_64.AppImage --appimage-extract-and-run`. Plik musi mieć uprawnienie do wykonywania (`chmod +x`).
</details>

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

Zgłaszanie błędów i pomysłów: [Issues](https://github.com/awatarpc123/kgb-archiver-modernized/issues) (szablony po polsku i angielsku).
Lista zmian: [CHANGELOG.md](CHANGELOG.md).

---

## English

KGB Archiver 2 is a 2005–2008 archiver known for very high compression ratios (PAQ algorithms). The original
([SourceForge](https://sourceforge.net/projects/kgbarchiver/)) has not been developed for years and has problems on
Windows 11 (for example its installer fails with error 1721). This repository is a modernized version of it, based on
the source code released under the GNU GPL.

Contents: [Download](#download) · [Features](#features) · [Screenshots](#screenshots) · [Which algorithm?](#which-algorithm) ·
[Benchmark](#benchmark) · [Command line](#command-line) · [Linux details](#linux-details) ·
[Building from source](#building-from-source) · [FAQ](#faq) · [License and credits](#license-and-credits)

### Download

Latest release: [releases/latest](https://github.com/awatarpc123/kgb-archiver-modernized/releases/latest).
Windows and Linux releases have separate version numbers (see [CHANGELOG.md](CHANGELOG.md)).

| System | File | Notes |
|---|---|---|
| **Windows 10/11, 64-bit** | [`KGB-Archiver-2.3.1-x64.msi`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.1/KGB-Archiver-2.3.1-x64.msi) | [release v2.3.1](https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.3.1) (x64 lacks the self-extracting module of algorithm 0, see the release notes); needs the [.NET 10 Desktop Runtime](https://dotnet.microsoft.com/download/dotnet/10.0) and the [VC++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe) |
| Windows, 32-bit | [`KGB-Archiver-2.3.1-x86.msi`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.1/KGB-Archiver-2.3.1-x86.msi) | same, x86 versions of both components |
| **Linux, any distribution (x86-64)** | [`KGB_Archiver-2.3.0-x86_64.AppImage`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.0/KGB_Archiver-2.3.0-x86_64.AppImage) | one file, no installation: `chmod +x KGB_Archiver-2.3.0-x86_64.AppImage`, then `./KGB_Archiver-2.3.0-x86_64.AppImage`; command line: `--cli`. Runs on distributions with glibc 2.30+ (Ubuntu 20.04+, Debian 11+, Fedora 36+, openSUSE Leap 15.5+) |
| Ubuntu 24.04+, Debian 13+ | [`kgb-archiver-cli_2.3.0-1_amd64.deb`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.0/kgb-archiver-cli_2.3.0-1_amd64.deb) and [`kgb-archiver_2.3.0-1_amd64.deb`](https://github.com/awatarpc123/kgb-archiver-modernized/releases/download/v2.3.0/kgb-archiver_2.3.0-1_amd64.deb) | [release v2.3.0](https://github.com/awatarpc123/kgb-archiver-modernized/releases/tag/v2.3.0); `sudo apt install ./kgb-archiver-cli_2.3.0-1_amd64.deb ./kgb-archiver_2.3.0-1_amd64.deb` |
| Arch Linux | [`packaging/aur/PKGBUILD`](packaging/aur/PKGBUILD) | `makepkg -si` in a copy of the directory (not in the AUR yet) |
| From source | [Building from source](#building-from-source) | Windows (Visual Studio 2026) or Linux (CMake) |

SHA-256 checksums are in `SHA256SUMS.txt` attached to each release. The Windows installers are not code-signed
(see the [FAQ](#faq)). On Windows the installer checks for .NET 10 and the VC++ runtime and shows a link when one is
missing; an old KGB Archiver 2.0.x has to be uninstalled manually first.

### Features

| | |
|---|---|
| **Installer** | New MSI installer (WiX 5) for x64 and x86, no error 1721, clean uninstall. |
| **64-bit and .NET 10** | Built with Visual Studio 2026 as native x64 (and x86), UI on .NET 10. |
| **Multithreading** | New **KGB3** archive format: data is split into blocks compressed in parallel. About 4× faster on 8 threads. The thread count adapts to the CPU and free RAM. |
| **New algorithms** | **PAQ8** (paq8l), the strongest and slowest compression, and **Zstandard**, which is very fast. Plus the existing PAQ1–PAQ7. |
| **Encryption** | KGB3 uses AES-256-GCM with a PBKDF2-HMAC-SHA256 key (600,000 iterations) instead of the old AES-ECB, and detects tampering. |
| **Look** | Refreshed Windows 11-style UI, light and dark theme (follows the system), new icons. |
| **Linux** | Console program `kgb` and graphical `kgb-archiver` (Qt 6) with desktop integration; archives are interchangeable with the Windows version. |
| **Context menu** | The classic Explorer extension works. Source for a Windows 11-style menu is in `src/shell` (needs your own signing, see [installer/README.md](installer/README.md)). |
| **Fixes** | Including a compressor crash on very large inputs (hundreds of GB). |

**Backward compatibility:** old `.kgb` archives open and extract. Algorithms 0–6, and 7 in compatibility mode (`-c` in
the console, an option in the GUI), still write the old format readable by the original 2008 program. KGB3 archives
(algorithms 7, 8, 9) can only be read by this version. Specification: [doc/FORMAT-v3.md](doc/FORMAT-v3.md).

### Screenshots

<p align="center">
  <img src="doc/screenshots/en/win-main-light.png" alt="Main window on Windows, light theme" width="49%">
  <img src="doc/screenshots/en/linux-main-light.png" alt="Main window on Linux, light theme" width="49%">
</p>

<details>
<summary><b>All screenshots: Windows and Linux, light and dark theme, dialogs</b></summary>

**Windows**

| | |
|---|---|
| ![Main window, dark theme](doc/screenshots/en/win-main-dark.png) | ![New archive](doc/screenshots/en/win-new-archive.png) |
| Main window, dark theme | "New archive" window (PAQ8) |
| ![Compression progress](doc/screenshots/en/win-progress.png) | ![About](doc/screenshots/en/win-about.png) |
| Compression progress | About |

**Linux (Qt 6)**

| | |
|---|---|
| ![kgb-archiver, dark theme](doc/screenshots/en/linux-main-dark.png) | ![Archive opened](doc/screenshots/en/linux-archive.png) |
| Main window, dark theme | A KGB3 archive opened |
| ![New archive](doc/screenshots/en/linux-new-archive.png) | ![Compression progress](doc/screenshots/en/linux-progress.png) |
| "New archive" window | Compression progress |

The screenshots were made with the built-in `--kgb-screenshots` switch (sample data, nothing appears on the screen).
The sample files in the screenshots are empty placeholders. The Polish set is in `doc/screenshots/pl`.

</details>

### Which algorithm?

* **Zstandard (9)**: fast, good for big folders (games, backups). Recommended for everyday use.
* **PAQ7 (7)**: much stronger but slow.
* **PAQ8 (8)**: best ratio, very slow and memory hungry (mode 9: about 1.5–1.7 GB RAM per thread). Best for smaller
  data sets; on hundreds of GB it can run for weeks.
* **PAQ1–PAQ6 (1–6)** and **PAQ7 with `-c`**: the old KGB2 format, needed only when the original 2008 program has to read the archive.

### Benchmark

A comparison with common tools on two public data sets: the Canterbury Corpus (`cantrbry`, 11 files, 2.8 MB) and the Large Canterbury
Corpus (`large`: E. coli genome, King James Bible, CIA World Factbook, 11.2 MB). A smaller ratio is better (archive size / data size).
Every program ran on **one thread** (exception: the `-t2` row), and after every compression the archive was extracted and compared with
the original by SHA-256 (all rows: identical).

| Program | Ratio (cantrbry) | Ratio (large) | Compress, s (large) | Decompress, s (large) |
|---|---:|---:|---:|---:|
| `kgb -a3 (PAQ3)` | 15.0% | 19.6% | 52.8 | 32.9 |
| `kgb -a7 -m3 (PAQ7)` | 12.1% | 19.7% | 191.2 | 212.3 |
| `kgb -a7 -m5 (PAQ7)` | 11.7% | 19.1% | 205.5 | 224.3 |
| `kgb -a8 -m4 -t1 (PAQ8 level 5)` | 11.4% | 18.4% | 588.1 | 585.0 |
| `kgb -a8 -m4 -t2 -b4 (PAQ8 level 5, 4 MiB blocks)` | 11.4% | 18.5% | 341.6 | 311.8 |
| `kgb -a9 -m3 (Zstandard 7)` | 21.1% | 26.6% | 4.0 | 0.8 |
| `kgb -a9 -m9 (Zstandard 22)` | 18.1% | 22.9% | 8.3 | 0.7 |
| `zip -9` | 26.1% | 28.7% | 3.5 | 0.1 |
| `gzip -9 (tar.gz)` | 26.1% | 28.7% | 3.6 | 0.1 |
| `xz -9 (tar.xz)` | 17.4% | 22.9% | 8.9 | 0.2 |
| `zstd -19 (tar.zst)` | 18.1% | 23.3% | 8.8 | 0.1 |
| `7z -mx9 (LZMA2)` | 17.2% | 22.9% | 7.7 | 0.1 |

* **PAQ8** (level 5) gives the smallest archives: about a third smaller than `xz -9` on `cantrbry` and about a fifth smaller on `large`,
  but on `large` it takes about 65 times longer (588 s against 8.9 s), and extraction takes as long. That is the price of "PAQ" compression.
* **Zstandard 22** in `kgb` (`-a9 -m9`) is in the same class as `zstd -19`, `xz -9` and `7z -mx9`, and extraction takes under a second;
  mode 3 (zstd 7) is much faster at the cost of size.
* **PAQ7** is not clearly better than the older **PAQ3** on these data (on `large` 19.1-19.7% against 19.6%) and is about 4 times slower;
  on text (`cantrbry`) PAQ7 is clearly better (11.7-12.1% against 15.0%).
* Second thread: PAQ8 with `-t2 -b4` cut the time on `large` from 588 s to 342 s (about 1.7 times) for an archive 0.2% larger;
  `cantrbry` fits in one block, so a second thread does nothing there.

The results depend on the data and the computer (a laptop, WSL2, a single series of runs, noise around 20%); the full table with RAM use,
program versions and the method: [doc/benchmark/RESULTS.md](doc/benchmark/RESULTS.md). You can repeat the measurement with
[doc/benchmark/run.sh](doc/benchmark/run.sh) (`bash doc/benchmark/run.sh`; it downloads the corpora and checks their SHA-256 sums).

### Command line

```
kgb2_console [-ax] [-my] [-c] [-tN] [-bN] [-s] [-p | -Ppassword] archive file_or_directory ...   (compress)
kgb2_console [-tN] [-p | -Ppassword] [-ddestination] archive                                    (extract)
kgb2_console -l archive     (list)         kgb2_console -v archive     (test)
```

`-a` algorithm 0–9, `-m` mode 0–9, `-t` threads (0 = auto), `-b` block size in MiB, `-c` old format,
`-s` self-extracting archive. Example: `kgb2_console -a9 -m5 backup.kgb "C:\My documents\"`.
On Linux the command is called `kgb` (from the AppImage: `--cli`) and has the same options except `-s`.

### Linux details

On Linux (x86-64) there are two programs: the console version `kgb` (same options as `kgb2_console`) and the
**graphical interface `kgb-archiver`** (Qt 6), a file manager with a built-in archiver: directory tree, a list with
groups (directories, archives, files), address bar, drag and drop, the "New archive", "Extract", progress and options
windows, light and dark theme, Polish and English. Both read and write KGB2 (algorithms 0–6, and 7 with `-c`) and KGB3
(7, 8, 9) archives compatible with the Windows version. Self-extracting archives (`-s`), ZIP, wiping files and
shutting the computer down after an operation exist only on Windows; `kgb -s` stops with an error message.

* **AppImage:** one file for most x86-64 distributions: download, `chmod +x`, run. If the system has no FUSE, run it
  with `--appimage-extract-and-run`. Command line: `./KGB_Archiver-2.3.0-x86_64.AppImage --cli ...`.
* **Debian, Ubuntu:** download `kgb-archiver-cli_2.3.0-1_amd64.deb` (command line, no Qt) and/or
  `kgb-archiver_2.3.0-1_amd64.deb` (graphical interface with the desktop integration) from
  [Releases](https://github.com/awatarpc123/kgb-archiver-modernized/releases) and install both:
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

**Windows.** Requires Visual Studio 2026 (v18) with C++ and C++/CLI (.NET) workloads, Windows SDK 10.0.26100.

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" "src\KGB Archiver 2.sln" /restore /p:Configuration=Release /p:Platform=x64
.\installer\build.ps1 -NoModernMenu      # MSI into installer\bin (WiX 5 in tools\wix, see installer\README.md)
```

Binaries go to `out\x64\Release` (or `out\Win32\Release` with `/p:Platform=Win32`).

**Linux.** See [Linux details](#linux-details) (CMake, `libssl-dev`, optionally Qt 6).

### FAQ

<details>
<summary><b>Windows SmartScreen warns when I run the installer.</b></summary>

The MSI installers are not code-signed (a certificate costs money and this is a hobby project), so SmartScreen shows
"Windows protected your PC". Click "More info", then "Run anyway". To check the file, compare its SHA-256 with
`SHA256SUMS.txt` from the release (`Get-FileHash file.msi`), or build the program yourself from the sources.
</details>

<details>
<summary><b>Can I open old archives (KGB Archiver 2.0.x, beta 2)?</b></summary>

Yes, old `.kgb` archives open and extract. The old 2.0.x program cannot be installed next to this one: uninstall it manually
before installing this version. Archives written with algorithms 0–6 (and 7 in compatibility mode) can also be read by the
original 2008 program.
</details>

<details>
<summary><b>KGB2 or KGB3? Which format do I get?</b></summary>

Algorithms 0–6 and PAQ7 with the compatibility option (`-c`) write the old **KGB2** format (single thread, readable by the
original). PAQ7 without `-c`, PAQ8 and Zstandard write the new **KGB3** format: multithreaded, with AES-256-GCM encryption and
tamper detection, but readable only by this version ([specification](doc/FORMAT-v3.md)). Choose KGB2 when the original program
has to open the archive; otherwise KGB3 is better.
</details>

<details>
<summary><b>How much RAM does it need? What about threads?</b></summary>

Memory grows with the compression mode and is counted **per thread**: PAQ7 from 22 MB (mode 0) to 940 MB (mode 9), PAQ8 from about 170 MB to about
1.5 GB, Zstandard from 1 MB to about 1 GB, PAQ6 up to 1.6 GB (one thread), PAQ1–PAQ5 from 49 to 358 MB. The program picks the number of threads from the CPU and the free
memory by itself (`-t0`), and the "New archive" window shows an estimate ("Memory usage"). If you run out of memory, lower the
mode (`-m`) or the thread count (`-t`). Data is cut into blocks (`-b`, default 16 MiB, 4 MiB for Zstandard): data smaller than one
block cannot use a second thread.
</details>

<details>
<summary><b>Why does a KGB2 archive with a Polish password not extract on another system?</b></summary>

The old KGB2 format encodes a password with non-ASCII characters (for example "ą", "ł") in the Windows ANSI code page, while Linux
uses UTF-8, so the same text gives a different key. Use a password of ASCII characters only, or the KGB3 format (full Unicode
passwords).
</details>

<details>
<summary><b>Why "unofficial"? What about the original author?</b></summary>

The original program was written by Tomasz Pawlak (2005–2008) and released under the GPL. This fork is neither endorsed by nor
connected to him except through the source code; the name "KGB Archiver 2" stays because it is the same program developed
further, and the word "Modernized" and the "unofficial" label are there to tell the two apart. Report problems of this version
[here](https://github.com/awatarpc123/kgb-archiver-modernized/issues), not to the original author.
</details>

<details>
<summary><b>The AppImage does not start.</b></summary>

The AppImage uses the static runtime, so it does not need the `libfuse2` library, but the system must support FUSE
(`/dev/fuse` and `fusermount`; often missing in containers). Without FUSE run
`./KGB_Archiver-2.3.0-x86_64.AppImage --appimage-extract-and-run`. The file must be executable (`chmod +x`).
</details>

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

Bugs and ideas: [Issues](https://github.com/awatarpc123/kgb-archiver-modernized/issues) (templates in Polish and English).
Release history: [CHANGELOG.md](CHANGELOG.md).
