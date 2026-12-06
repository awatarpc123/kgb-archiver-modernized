# Builds the test variant of kgbshell.dll (command lines are logged instead of started) and the COM test driver,
# then runs it. Nothing is registered: the DLL is loaded by path. Output goes to <repo>\obj\shelltest.
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$out = Join-Path $repo 'obj\shelltest'
New-Item -ItemType Directory -Force "$out\int" | Out-Null
$env:VSLANG = '1033'
$msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe'
& $msbuild "$repo\src\shell\kgbshell\kgbshell.vcxproj" /nologo /v:m /p:Configuration=Release /p:Platform=x64 `
    /p:KgbTestHook=true /p:TargetName=kgbshell_test "/p:OutDir=$out\" "/p:IntDir=$out\dllint\"
if ($LASTEXITCODE) { throw "dll build failed" }

$vcvars = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat'
$cmd = "`"$vcvars`" >nul && cd /d `"$out\int`" && cl /nologo /EHsc /W4 /utf-8 /DUNICODE /D_UNICODE `"$PSScriptRoot\kgbshell_test.cpp`" /Fe:`"$out\kgbshell_test.exe`" ole32.lib shell32.lib uuid.lib user32.lib"
cmd /c $cmd
if ($LASTEXITCODE) { throw "test exe build failed" }

& "$out\kgbshell_test.exe" "$out\kgbshell_test.dll"
exit $LASTEXITCODE
