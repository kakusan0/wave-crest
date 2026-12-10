# Build the WAVE CREST installer (installer stage I-a, 2026-12-06).
#   powershell -File SourceArt/Tools/installer/build_installer.ps1 [-Package]
# -Package first makes the Shipping build (RunUAT BuildCookRun) into Packaged/Windows. Without it, the current
# Packaged/Windows is used. Output: Packaged/Installer/WAVE_CREST_Setup_<ProjectVersion>.exe
# -Dev: the AI crew pack comes from the local mirror (make_dev_mirror.py; http://127.0.0.1:8765/), output *_dev.exe
param([switch]$Package, [switch]$Dev)
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$Pkg = "$Root\Packaged\Windows"
$Iscc = "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $Iscc)) { $Iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" }
if (-not (Test-Path $Iscc)) { throw "Inno Setup 6 (ISCC.exe) not found" }

if ($Package) {
    & "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Root\WaveCrest.uproject" `
        -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive "-archivedirectory=$Root\Packaged" `
        -utf8output -unattended
    if ($LASTEXITCODE -ne 0) { throw "packaging failed ($LASTEXITCODE)" }
}
if (-not (Test-Path "$Pkg\WaveCrest.exe")) { throw "no Packaged\Windows\WaveCrest.exe (run with -Package)" }

# the manual and portable AI crew pack installer next to the game
Copy-Item "$Root\Docs\WAVE_CREST_取扱説明書.md" "$Pkg\取扱説明書.md" -Force
Copy-Item "$PSScriptRoot\Install_CrewAI.bat" "$Pkg\Install_CrewAI.bat" -Force
Copy-Item "$PSScriptRoot\install_crew_pack.ps1" "$Pkg\install_crew_pack.ps1" -Force

$ver = (Select-String -Path "$Root\Config\DefaultGame.ini" -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
$extra = @()
if ($Dev) { $extra = @("/DPackDev", "/DSuffix=_dev") }
& $Iscc /Q "/DAppVer=$ver" "/DPkg=$Pkg" @extra "$PSScriptRoot\WaveCrest.iss"
if ($LASTEXITCODE -ne 0) { throw "ISCC failed ($LASTEXITCODE)" }
Get-Item "$Root\Packaged\Installer\WAVE_CREST_Setup_$ver$(if ($Dev) { '_dev' }).exe" | Select-Object Name, Length, LastWriteTime
