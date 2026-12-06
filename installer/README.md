# Instalator KGB Archiver 2 (WiX v5, MSI) i menu kontekstowe Windows 11

Etap B modernizacji. Ten katalog zawiera:

| Plik / katalog | Do czego służy |
|---|---|
| `KGB.wxs` | Definicja pakietu MSI (WiX v5): pliki, skróty, skojarzenie `.kgb`, klasyczne rozszerzenie powłoki, warunki uruchomienia, UI `WixUI_InstallDir` z licencją GPL. |
| `Harvest.ps1` | Przy każdym buildzie generuje fragment WiX z **całą zawartością** `out\<Platforma>\Release` (z podkatalogami językowymi). Nowe DLL-e dodane później przez inny etap prac (np. `paq8.dll`, `kgbzstd.dll`) trafiają do MSI bez edycji instalatora. Pomijane są `*.pdb *.ilk *.lib *.exp *.obj *.tlog blocktest.exe kgbshell_test* *.msix *.msi`. |
| `build.ps1` | Cały łańcuch: `kgbshell.dll` -> logotypy -> certyfikat deweloperski -> paczka sparse `.msix` (makeappx + signtool) -> harvest -> `wix build` -> MSI. |
| `sparse\AppxManifest.xml` | Manifest paczki sparse (tożsamość pakietu dla `kgbshell.dll`). |
| `sparse\Assets\*.png` | Logotypy wygenerowane z `src\ico\kgb.ico` przez `New-Assets.ps1`. |
| `scripts\Register-ModernMenu.ps1`, `Unregister-ModernMenu.ps1` | Skrypty dla użytkownika (trafiają do `<katalog instalacji>\modern-menu\`). |
| `Dump-Msi.ps1` | Tylko-do-odczytu zrzut tabel MSI (kontrola jakości). |
| `..\src\shell\kgbshell\` | Źródła `kgbshell.dll` (IExplorerCommand), osobny `..\src\shell\shell.sln` (nie dotyka `KGB Archiver 2.sln`). |
| `..\src\shell\test\` | Program testowy ładujący DLL bez rejestracji. |

Wyniki trafiają do `installer\bin\` (katalog ignorowany przez git):
`KGB Archiver 2 (x64).msi`, `KGB Archiver 2 (x86).msi`, `KGBArchiver2-modernmenu.msix`, `KGBArchiver2-dev.cer`.

## 1. Budowanie

Wymagania (nic nie jest instalowane globalnie):

* WiX lokalnie w `tools\wix` i rozszerzenia w `tools\wix-ext` (katalog `tools\` jest w `.gitignore`):
  ```powershell
  dotnet tool install wix --version 5.0.2 --tool-path tools\wix
  # w katalogu tools\ jest NuGet.Config ze źródłem nuget.org (globalny config na tej maszynie ma puste źródła)
  $env:WIX_EXTENSIONS = "$PWD\tools\wix-ext"
  cd tools; .\wix\wix.exe extension add -g WixToolset.UI.wixext/5.0.2; .\wix\wix.exe extension add -g WixToolset.Util.wixext/5.0.2
  ```
* Zbudowany program: `MSBuild "src\KGB Archiver 2.sln" /restore /p:Configuration=Release /p:Platform=x64` (i/lub `Win32`).
* Windows SDK 10.0.26100 (`makeappx.exe`, `signtool.exe`) – tylko dla menu Windows 11 (x64).

Budowa:

```powershell
.\installer\build.ps1                 # x64 i x86
.\installer\build.ps1 -Arch x64       # tylko x64
.\installer\build.ps1 -SkipShell -SkipSparse -Arch x64   # tylko MSI (szybko, po zmianie plików w out\)
```

Walidacja (ICE) i zrzut tabel:

```powershell
$env:WIX_EXTENSIONS = "$PWD\tools\wix-ext"
.\tools\wix\wix.exe msi validate ".\installer\bin\KGB Archiver 2 (x64).msi"
.\installer\Dump-Msi.ps1 ".\installer\bin\KGB Archiver 2 (x64).msi" -Table CustomAction,LaunchCondition,Registry
```

Znane, zamierzone ostrzeżenia ICE: **ICE61** (`AllowSameVersionUpgrades` – pozwala nadpisać ten sam numer wersji przy
kolejnych buildach deweloperskich oraz zamienić x64 na x86 i odwrotnie) oraz **ICE69** (polecenie `open` skojarzenia
`.kgb` wskazuje plik `KGB Archiver 2 .net.exe` z innego komponentu tej samej funkcji).

## 2. Co robi MSI

* Instalacja per-machine do `C:\Program Files\KGB Archiver 2` (x64) lub `C:\Program Files (x86)\KGB Archiver 2` (x86),
  skrót w menu Start (`KGB Archiver 2`, `KGB Archiver 2 Readme`), wpis w „Aplikacje i funkcje” z ikoną, okno licencji GPL
  (`src\gpl.rtf`), wybór katalogu. Nazwa produktu `KGB Archiver 2`, wersja `2.1.0`, `UpgradeCode`
  `{946708D7-6CD3-4507-A10A-BEAD327E4DB3}` (stały), `MajorUpgrade`.
* Dodatkowe pliki spoza `out\`: `gpl.rtf`, `donations.htm` (okno About), `loading.gif`, `readme.htm`, `kgb.ico`, `zip.ico`
  (GUI używa ich jako `DefaultIcon` skojarzeń).
* **Brak jakichkolwiek akcji niestandardowych uruchamiających EXE.** Nie ma NGEN-a (na .NET 10 jest zbędny – to on
  powodował błąd 1721 na Windows 11) ani `regsvr32`. Jedyne akcje w tabeli `CustomAction` to dwie standardowe akcje DLL
  interfejsu `WixUI_InstallDir` (`ValidatePath`, `PrintEula`).
* Skojarzenie `.kgb`: ProgId `KGBArchiver2_kgb` (dokładnie ta nazwa, której oczekuje GUI w `Form1.h`), `open` =
  `"…\KGB Archiver 2 .net.exe" "%1"`, ikona `kgb.ico`. **`.zip` NIE jest skojarzone** (nie przejmujemy ZIP-ów).
  Wyłączenie: `msiexec /i "KGB Archiver 2 (x64).msi" ASSOCIATE_KGB=0`.
* Klasyczne rozszerzenie powłoki (`shellext64.dll` / `shellext.dll`, menu „Pokaż więcej opcji” na Windows 11) –
  klucze COM są w tabeli `Registry`, więc odinstalowanie je usuwa. To dokładnie klucze z `DllRegisterServer`
  (`*\ShellEx\ContextMenuHandlers\KGBShellEx64`, `Directory\ShellEx\ContextMenuHandlers\KGBShellEx64`,
  `CLSID\{3E1433DE-…}\InProcServer32`, `…\Shell Extensions\Approved`), z jedną różnicą: oryginał używał `RegSetValue` z
  nazwą podklucza, przez co `ThreadingModel` i wpis `Approved` powstawały jako *podklucze*; w MSI są to prawdziwe
  *wartości* (`ThreadingModel=Apartment`). Wyłączenie: `CLASSIC_MENU=0`.
* Wymagania wstępne (warunki uruchomienia z komunikatem i adresem pobrania):
  * **.NET 10 Desktop Runtime** (zgodna architektura) – szukany plik `PresentationFramework.dll` >= 10.0 w
    `<dotnet>\shared\Microsoft.WindowsDesktop.App\<wersja>\` (rejestr `InstalledVersions` nie nadaje się, bo nie da się
    wyliczyć nazw wartości, a część instalacji go nie wypełnia). Adres: https://dotnet.microsoft.com/download/dotnet/10.0
  * **Visual C++ 2015-2022 Redistributable** >= 14.40 (programy są budowane z `/MD`):
    https://aka.ms/vs/17/release/vc_redist.x64.exe (x86: `vc_redist.x86.exe`).
  * Pominięcie sprawdzenia: `SKIP_PREREQS=1` (np. .NET w niestandardowym miejscu `DOTNET_ROOT`).
* x64 i x86 mają ten sam `UpgradeCode`: zainstalowanie jednego zastępuje drugi.
* Stary instalator 2.0.2 (inny `UpgradeCode`, `setupNGEN.exe`) nie jest usuwany automatycznie – odinstaluj go ręcznie
  (jego własne akcje odinstalowania mogą na Windows 11 zgłaszać błąd 1721 – to usterka starego instalatora).

## 3. Menu kontekstowe Windows 11 (najwyższy poziom)

Windows 11 pokazuje klasyczne `IContextMenu` wyłącznie pod „Pokaż więcej opcji”. Do głównego menu trzeba
`IExplorerCommand` zadeklarowanego w pakiecie **z tożsamością**. Zrobiono to jako *sparse package* („package with external
location”): w paczce `.msix` jest tylko manifest i logotypy, a pliki programu (w tym `kgbshell.dll`) pozostają w katalogu
instalacji, który podaje się przez `-ExternalLocation`.

`kgbshell.dll` (C++, czysty COM, eksportuje tylko `DllGetClassObject` i `DllCanUnloadNow`) dodaje wpis **KGB Archiver 2**
z podmenu (polskie napisy przy polskim języku interfejsu Windows):

| Pozycja | Kiedy widoczna | Polecenie (jak w klasycznym `CtxMenu.Cpp`) |
|---|---|---|
| `Compress to <nazwa>.kgb` | pliki/foldery; ukryta, gdy zaznaczony jest dokładnie jeden `.kgb`/`.zip` | `"KGB Archiver 2 .net.exe" -c "<folder>" "<plik tymczasowy z nazwami>"` (otwiera okno nowego archiwum, jak klasyczne menu) |
| `Extract here` | wszystkie zaznaczone elementy to pliki `.kgb`/`.zip` | `kgb2compressor.exe -md "<archiwum>" "<folder archiwum>"` |
| `Extract to <nazwa>\` | j.w. | `kgb2compressor.exe -md "<archiwum>" "<folder>\<nazwa>"` |

Zmiany względem klasycznego kodu: pełne cytowanie wiersza polecenia (ścieżki z `\` na końcu, np. `C:\`), plik z listą
nazw zapisywany jako UTF-8 z BOM (GUI czyta go `StreamReader`-em), obsługa wielu archiwów (po jednym procesie).

Plik wykonywalny `KGB Archiver 2 .net.exe` **nie wymaga** zmian w swoim manifeście: tożsamość jest potrzebna
komponentowi COM (`kgbshell.dll`), który powłoka aktywuje przez pakiet, a nie samemu GUI.

### Certyfikat deweloperski i podpis

`build.ps1` tworzy samopodpisany certyfikat `CN=KGB Archiver 2 Dev` **tylko** w `Cert:\CurrentUser\My` (nie jest nigdzie
importowany jako zaufany), eksportuje `tools\kgb-dev-signing.pfx` (hasło w nieśledzonym pliku
`tools\sign-password.txt`) i klucz publiczny `installer\bin\KGBArchiver2-dev.cer`, po czym podpisuje `.msix`.
`Publisher` w manifeście jest równy `Subject` certyfikatu (`CN=KGB Archiver 2 Dev`).
`signtool verify /pa` kończy się błędem „root certificate which is not trusted” – to oczekiwane, dopóki certyfikat nie
zostanie zaufany na danym komputerze. W wydaniu produkcyjnym podpisz paczkę certyfikatem zaufanego urzędu
(np. Trusted Signing) i zmień `$publisher` w `build.ps1`; wtedy krok zaufania poniżej jest zbędny.

### Polecenia dla użytkownika (NIE były wykonywane w czasie budowy – zmieniają zaufanie systemu i stan użytkownika)

Po zainstalowaniu MSI (pliki leżą w `C:\Program Files\KGB Archiver 2\modern-menu\`):

```powershell
# 1) Raz na komputer – PowerShell jako Administrator: zaufaj certyfikatowi deweloperskiemu
Import-Certificate -FilePath "C:\Program Files\KGB Archiver 2\modern-menu\KGBArchiver2-dev.cer" `
                   -CertStoreLocation Cert:\LocalMachine\TrustedPeople

# 2) Dla bieżącego użytkownika – zwykły PowerShell: zarejestruj paczkę sparse
Add-AppxPackage -Path "C:\Program Files\KGB Archiver 2\modern-menu\KGBArchiver2-modernmenu.msix" `
                -ExternalLocation "C:\Program Files\KGB Archiver 2"

# 3) Odśwież Eksploratora (uruchomi się sam)
Stop-Process -Name explorer
```

To samo robią skrypty: `Register-ModernMenu.ps1 -TrustCertificate` (admin, krok 1+2) i `Register-ModernMenu.ps1` (krok 2).

Wycofanie (przed odinstalowaniem MSI):

```powershell
Get-AppxPackage -Name KGBArchiver2.ModernMenu | Remove-AppxPackage
# opcjonalnie, jako Administrator – usunięcie zaufania:
Get-ChildItem Cert:\LocalMachine\TrustedPeople | Where-Object Subject -eq 'CN=KGB Archiver 2 Dev' | Remove-Item
```

(`Unregister-ModernMenu.ps1 [-RemoveCertificate]`.) Menu „klasyczne” (Pokaż więcej opcji) działa od razu po instalacji MSI,
bez tych kroków.

### Jak MSI mogłoby to robić samo (tylko opis, nie zaimplementowano)

Rejestracja paczki jest *per użytkownik*, a MSI per-machine działa jako SYSTEM, więc „naiwna” akcja niestandardowa nie
zadziała. Możliwe drogi, od najprostszej:

1. **Rejestracja przy pierwszym uruchomieniu programu** (zalecane przez Microsoft dla sparse): GUI wywołuje
   `PackageManager.AddPackageByUriAsync(msix, ExternalLocationUri = katalog instalacji)` dla bieżącego użytkownika –
   bez praw administratora, bez akcji w MSI.
2. **Akcja odroczona + Active Setup** (HKLM `Software\Microsoft\Active Setup\Installed Components\…`) uruchamiająca
   `powershell.exe -File Register-ModernMenu.ps1` raz dla każdego użytkownika przy logowaniu.
3. Zaufanie certyfikatu: tabela `Certificate`/`WixCertificate` nie istnieje w czystym MSI; wymaga akcji niestandardowej
   (`Import-Certificate` do `LocalMachine\TrustedPeople`) – dlatego w wydaniu produkcyjnym lepiej podpisać paczkę zaufanym
   certyfikatem i pominąć ten krok.
4. Odinstalowanie: akcja `Remove-AppxPackage -AllUsers` (admin) przed usunięciem plików.

Wszystkie wymienione akcje uruchamiają procesy, więc łamałyby zasadę „bez akcji niestandardowych z EXE” przyjętą dla
tego etapu – dlatego zostały tylko opisane.

## 4. Test `kgbshell.dll` bez rejestracji

`src\shell\test\build_and_run.ps1` buduje wariant DLL z `-p:KgbTestHook=true` (zamiast uruchamiać procesy, dopisuje wiersze
poleceń do pliku z `KGBSHELL_DRYRUN_LOG`; wersja dostarczana w MSI nie zawiera tego kodu) oraz program
`kgbshell_test.exe`, który ładuje DLL po ścieżce przez `DllGetClassObject`, buduje `IShellItemArray`
(`SHCreateShellItemArrayFromIDLists`) z prawdziwych plików tymczasowych i wypisuje tytuły, stany i polecenia.

## 5. Czego NIE sprawdzono

Nic nie zainstalowano na tej maszynie (ani MSI, ani paczki sparse, ani certyfikatu w magazynach zaufanych), więc
nie sprawdzono: rzeczywistej integracji z Eksploratorem (pojawienie się pozycji w menu, aktywacja przez
`dllhost`/SurrogateServer, wygląd ikony), zachowania instalacji/aktualizacji/odinstalowania MSI na żywym systemie,
ani zachowania warunków uruchomienia w prawdziwej sesji instalatora (sprawdzono je przez `OpenPackage` + `DoAction(AppSearch)`
bez instalacji).
