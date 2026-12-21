# Run from a Visual Studio x64 Developer PowerShell.
param(
    [string]$ObsDll = "$env:ProgramFiles\obs-studio\bin\64bit\obs.dll",
    [string]$Headers = "$env:OBS_HEADERS"
)
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot\.."
if (!(Test-Path $ObsDll)) { throw "Specify -ObsDll with the path of your 64-bit obs.dll" }
New-Item -ItemType Directory -Force -Path build\secretlive\data | Out-Null
if (!$Headers) {
    $Headers = "build\obs-studio\libobs"
    if (!(Test-Path "$Headers\obs-module.h")) {
        git clone --filter=blob:none --depth 1 --branch 31.0.2 --sparse https://github.com/obsproject/obs-studio.git build/obs-studio
        if ($LASTEXITCODE) { throw 'OBS clone failed' }
        git -C build/obs-studio sparse-checkout set libobs
        if ($LASTEXITCODE) { throw 'OBS headers unavailable' }
    }
}
# Use the exports of the installed OBS build to produce an import library.
$names = dumpbin.exe /nologo /exports "$ObsDll" | ForEach-Object {
    if ($_ -match '^\s*\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+((?:obs_|gs_|audio_output_)\w*)\b') { $Matches[1] }
}
if ($LASTEXITCODE -or $names -notcontains 'obs_register_source_s') {
    throw "Could not read OBS exports from $ObsDll. Found $($names.Count) matching symbols."
}
@('LIBRARY obs.dll', 'EXPORTS') + $names | Set-Content -Encoding ascii build\obs.def
lib.exe /nologo /def:build\obs.def /out:build\obs.lib /machine:x64
if ($LASTEXITCODE) { throw 'Could not build import library' }
cl.exe /nologo /std:c++17 /EHsc /MD /O2 /LD /utf-8 /DNOMINMAX /D_WIN32_WINNT=0x0A00 "/I$Headers" /Fobuild\ src\plugin.cpp src\windows.cpp build\obs.lib ole32.lib oleaut32.lib uuid.lib uiautomationcore.lib /link /OUT:build\secretlive\secretlive.dll
if ($LASTEXITCODE) { throw 'Build failed' }
Write-Output "Built build\secretlive\secretlive.dll"
