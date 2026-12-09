# Upload the installer to itch.io with butler (itch.io stage, 2026-12-09).
#   powershell -File SourceArt/Tools/installer/publish_itch.ps1 -Target <user>/wave-crest [-DryRun]
# Channel: windows-installer (itch.io tags a channel with "windows" in its name as a Windows build).
# User version = ProjectVersion (Config/DefaultGame.ini). The installer must already be built (build_installer.ps1).
# butler must be on PATH and logged in once by the user: `butler login` (opens the browser; the key stays in
# %USERPROFILE%\.config\itch\butler_creds, never in this repository).
param([Parameter(Mandatory = $true)][string]$Target, [switch]$DryRun)
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
if ($Target -notmatch '^[\w-]+/[\w-]+$') { throw "Target must look like user/game (got '$Target')" }
if (-not (Get-Command butler -ErrorAction SilentlyContinue)) { throw "butler is not on PATH (https://itch.io/docs/butler/installing.html)" }

$ver = (Select-String -Path "$Root\Config\DefaultGame.ini" -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
$setup = "$Root\Packaged\Installer\WAVE_CREST_Setup_$ver.exe"
if (-not (Test-Path $setup)) { throw "no installer $setup (build_installer.ps1 -Package)" }

# butler pushes a folder: put the installer alone in a fresh one
$stage = Join-Path $env:TEMP "wavecrest_itch_$ver"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory $stage | Out-Null
Copy-Item $setup $stage

$butlerArgs = @("push", $stage, "${Target}:windows-installer", "--userversion", $ver)
if ($DryRun) { $butlerArgs += "--dry-run" }
"butler $($butlerArgs -join ' ')"
& butler @butlerArgs
if ($LASTEXITCODE -ne 0) { throw "butler push failed ($LASTEXITCODE)" }
if (-not $DryRun) { & butler status "${Target}:windows-installer" }
Remove-Item $stage -Recurse -Force
