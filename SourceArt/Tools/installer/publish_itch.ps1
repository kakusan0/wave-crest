# Upload WAVE CREST builds to itch.io with butler.
#   powershell -File SourceArt/Tools/installer/publish_itch.ps1 -Target <user>/wave-crest [-Channel portable|installer|all] [-DryRun]
# Default channel: windows (portable Packaged/Windows folder with .itch.toml; supports automatic delta updates in the itch.io app).
# Standalone installer (WAVE_CREST_Setup_<ver>.exe) is distributed via GitHub Releases (publish_release.ps1).
# User version = ProjectVersion (Config/DefaultGame.ini). The build must already exist (build_installer.ps1 -Package).
# butler must be on PATH and logged in once by the user: `butler login` (key stays in %USERPROFILE%\.config\itch\butler_creds).
param(
	[Parameter(Mandatory = $true)][string]$Target,
	[ValidateSet("portable", "installer", "all")][string]$Channel = "portable",
	[switch]$DryRun
)
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
if ($Target -notmatch '^[\w-]+/[\w-]+$') { throw "Target must look like user/game (got '$Target')" }
if (-not (Get-Command butler -ErrorAction SilentlyContinue)) { throw "butler is not on PATH (https://itch.io/docs/butler/installing.html)" }

$ver = (Select-String -Path "$Root\Config\DefaultGame.ini" -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()

if ($Channel -eq "all" -or $Channel -eq "installer") {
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
	if ($LASTEXITCODE -ne 0) { throw "butler push (installer) failed ($LASTEXITCODE)" }
	if (-not $DryRun) { & butler status "${Target}:windows-installer" }
	Remove-Item $stage -Recurse -Force
}

if ($Channel -eq "all" -or $Channel -eq "portable") {
	$pkg = "$Root\Packaged\Windows"
	if (-not (Test-Path "$pkg\WaveCrest.exe")) { throw "no portable build at $pkg (build_installer.ps1 -Package)" }

	# Copy manual and portable AI crew pack installer into Packaged/Windows
	Copy-Item "$Root\Docs\WAVE_CREST_取扱説明書.md" "$pkg\取扱説明書.md" -Force
	Copy-Item "$PSScriptRoot\Install_CrewAI.bat" "$pkg\Install_CrewAI.bat" -Force
	Copy-Item "$PSScriptRoot\install_crew_pack.ps1" "$pkg\install_crew_pack.ps1" -Force

	# Write .itch.toml so the itch.io desktop app launches WaveCrest.exe directly
	$manifest = @"
[[actions]]
name = "play"
path = "WaveCrest.exe"
"@
	[System.IO.File]::WriteAllText("$pkg\.itch.toml", $manifest, (New-Object System.Text.UTF8Encoding($false)))

	$butlerArgs = @(
		"push", $pkg, "${Target}:windows",
		"--userversion", $ver,
		"--ignore", "Manifest_*.txt",
		"--ignore", "*.pdb",
		"--ignore", "WaveCrest/Saved/*"
	)
	if ($DryRun) { $butlerArgs += "--dry-run" }
	"butler $($butlerArgs -join ' ')"
	& butler @butlerArgs
	if ($LASTEXITCODE -ne 0) { throw "butler push (portable) failed ($LASTEXITCODE)" }
	if (-not $DryRun) { & butler status "${Target}:windows" }
}
