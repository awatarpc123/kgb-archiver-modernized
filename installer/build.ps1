<#
.SYNOPSIS
  Builds the KGB Archiver 2 installers: "KGB Archiver 2 (x64).msi" and "KGB Archiver 2 (x86).msi" in installer\bin.

  Prerequisites (nothing is installed globally; everything lives in <repo>\tools, which is git-ignored):
    * tools\wix\wix.exe  (dotnet tool install wix --version 5.0.2 --tool-path tools\wix)
    * WiX extensions in tools\wix-ext (WIX_EXTENSIONS is set below): WixToolset.UI.wixext 5.0.2 (+ Util)
    * the program built in out\<Platform>\Release  (MSBuild "src\KGB Archiver 2.sln", Release, x64 and/or Win32)
    * Windows SDK (makeappx.exe, signtool.exe) and Visual Studio 18 (MSBuild) - for the Windows 11 menu (x64)

  Steps: kgbshell.dll (x64)  ->  logo assets  ->  dev certificate (CurrentUser\My, NOT trusted anywhere)  ->  sparse package .msix
         (makeappx + signtool)  ->  Harvest.ps1 (whole output folder)  ->  wix build.
#>
param(
    [ValidateSet('x64', 'x86')] [string[]]$Arch = @('x64', 'x86'),
    [switch]$SkipShell,        # do not rebuild kgbshell.dll
    [switch]$SkipSparse,       # do not rebuild/sign the sparse package (reuse installer\bin\*.msix)
    [switch]$NoModernMenu      # public build: no Windows 11 sparse package, no dev certificate, no kgbshell.dll
)
$ErrorActionPreference = 'Stop'
$installer = $PSScriptRoot
$repo = (Resolve-Path "$installer\..").Path
$bin = Join-Path $installer 'bin'
$gen = Join-Path $repo 'obj\installer'
New-Item -ItemType Directory -Force $bin, $gen | Out-Null

$wix = Join-Path $repo 'tools\wix\wix.exe'
$env:WIX_EXTENSIONS = Join-Path $repo 'tools\wix-ext'
$env:VSLANG = '1033'
$msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe'
$sdk = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64'
$makeappx = Join-Path $sdk 'makeappx.exe'
$signtool = Join-Path $sdk 'signtool.exe'

$version = '2.2.0'
$msixVersion = "$version.0"
$publisher = 'CN=KGB Archiver 2 Dev'
$pfx = Join-Path $repo 'tools\kgb-dev-signing.pfx'
$pfxPasswordFile = Join-Path $repo 'tools\sign-password.txt'
$cerFile = Join-Path $bin 'KGBArchiver2-dev.cer'
$msix = Join-Path $bin 'KGBArchiver2-modernmenu.msix'

# native tools write to stderr/stdout; show everything and fail on a non-zero exit code
function Invoke-Native([string]$what, [scriptblock]$cmd) {
    & $cmd 2>&1 | ForEach-Object { "$_" } | Write-Host
    if ($LASTEXITCODE) { throw "$what failed (exit code $LASTEXITCODE)" }
}

# Sets the search depth of the .NET runtime file search (see KGB.wxs). Plain database edit of a non-key column.
function Set-DotNetSearchDepth([string]$msiPath) {
    $installer = New-Object -ComObject WindowsInstaller.Installer
    $db = $installer.GetType().InvokeMember('OpenDatabase', 'InvokeMethod', $null, $installer, @($msiPath, [int]1))
    $view = $db.GetType().InvokeMember('OpenView', 'InvokeMethod', $null, $db, @("UPDATE ``DrLocator`` SET ``Depth``=1 WHERE ``Signature_``='DotNetDesktopFile'"))
    $view.GetType().InvokeMember('Execute', 'InvokeMethod', $null, $view, $null) | Out-Null
    $view.GetType().InvokeMember('Close', 'InvokeMethod', $null, $view, $null) | Out-Null
    $db.GetType().InvokeMember('Commit', 'InvokeMethod', $null, $db, $null) | Out-Null
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($view)
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($db)
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($installer)
}

# ---------------------------------------------------------------- Windows 11 menu (x64 only)
if ($Arch -contains 'x64' -and -not $NoModernMenu) {
    if (-not $SkipShell) {
        Write-Host '== kgbshell.dll (x64 Release)'
        Invoke-Native 'kgbshell build' { & $msbuild "$repo\src\shell\kgbshell\kgbshell.vcxproj" /nologo /v:m /p:Configuration=Release /p:Platform=x64 }
    }

    if (-not $SkipSparse) {
        Write-Host '== sparse package'
        if (-not (Test-Path "$installer\sparse\Assets\StoreLogo.png")) { & "$installer\New-Assets.ps1" }

        # development certificate: only in CurrentUser\My, never imported into a trusted store by this script
        $cert = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq $publisher -and $_.NotAfter -gt (Get-Date) } | Select-Object -First 1
        if (-not $cert) {
            Write-Host "creating self-signed code signing certificate $publisher in Cert:\CurrentUser\My"
            $cert = New-SelfSignedCertificate -Type Custom -Subject $publisher -KeyUsage DigitalSignature `
                -FriendlyName 'KGB Archiver 2 development signing' -CertStoreLocation Cert:\CurrentUser\My `
                -KeyExportPolicy Exportable -NotAfter (Get-Date).AddYears(5) `
                -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}')
        }
        if (-not (Test-Path $pfx) -or -not (Test-Path $pfxPasswordFile)) {
            $chars = (48..57) + (65..90) + (97..122)
            $pw = -join (1..28 | ForEach-Object { [char]($chars | Get-Random) })
            [IO.File]::WriteAllText($pfxPasswordFile, $pw)
            Export-PfxCertificate -Cert $cert -FilePath $pfx -Password (ConvertTo-SecureString $pw -AsPlainText -Force) | Out-Null
        }
        Export-Certificate -Cert $cert -FilePath $cerFile | Out-Null     # public part, shipped in the MSI
        $pfxPassword = (Get-Content $pfxPasswordFile -Raw).Trim()

        $stage = Join-Path $gen 'sparse'
        if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
        New-Item -ItemType Directory -Force $stage | Out-Null
        Copy-Item "$installer\sparse\Assets" "$stage\Assets" -Recurse
        $manifest = (Get-Content "$installer\sparse\AppxManifest.xml" -Raw -Encoding UTF8).Replace('@PUBLISHER@', $publisher).Replace('@VERSION@', $msixVersion)
        [IO.File]::WriteAllText("$stage\AppxManifest.xml", $manifest, (New-Object Text.UTF8Encoding($false)))
        if (Test-Path $msix) { Remove-Item $msix }
        # /nv: no semantic validation (the executable named in the manifest lives in the external location, not in the package)
        Invoke-Native 'makeappx' { & $makeappx pack /d $stage /p $msix /nv }
        Invoke-Native 'signtool sign' { & $signtool sign /fd SHA256 /f $pfx /p $pfxPassword $msix }
    }
}

# ---------------------------------------------------------------- MSI
foreach ($a in $Arch) {
    $platform = if ($a -eq 'x64') { 'x64' } else { 'Win32' }
    $outDir = Join-Path $repo "out\$platform\Release"
    if (-not (Test-Path $outDir)) { throw "$outDir does not exist - build the solution first" }
    $harvest = Join-Path $gen "Harvest.$a.wxs"
    $exclude = if ($a -eq 'x64' -and -not $NoModernMenu) { @() } else { @('kgbshell.dll') }   # the 32-bit package has no Windows 11 menu
    & "$installer\Harvest.ps1" -SourceDir $outDir -OutFile $harvest -ExcludePath $exclude

    $msi = Join-Path $bin "KGB Archiver 2 ($a).msi"
    Write-Host "== wix build ($a)"
    Invoke-Native "wix build ($a)" {
        & $wix build "$installer\KGB.wxs" $harvest -arch $a -d "Arch=$a" -d "ModernMenu=$(if ($NoModernMenu) { 0 } else { 1 })" -culture en-US `
            -ext WixToolset.UI.wixext -bindpath "Out=$outDir" -bindpath "Installer=$installer" -bindpath "Src=$repo\src" -o $msi
    }
    Set-DotNetSearchDepth $msi
    Get-Item $msi | Select-Object Name, Length
}
