# Publish the installer as a GitHub Release of kakusan0/wave-crest (installer stage, 2026-12-06).
# The user's rule: when they ask to commit and push, also publish the installer to Releases.
#   powershell -File SourceArt/Tools/installer/publish_release.ps1 -NotesFile <notes.md> [-Prerelease]
# Tag = v<ProjectVersion> (Config/DefaultGame.ini). A version is released once: bump ProjectVersion for a new release.
# Checks first: the work is committed and pushed, the installer exists and is that version, the tag is free.
param([Parameter(Mandatory = $true)][string]$NotesFile, [switch]$Prerelease)
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
Set-Location $Root
$ver = (Select-String -Path "Config\DefaultGame.ini" -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
$tag = "v$ver"
$setup = "$Root\Packaged\Installer\WAVE_CREST_Setup_$ver.exe"
if (-not (Test-Path $setup)) { throw "no installer $setup (build_installer.ps1 -Package)" }

git fetch -q origin
$head = (git rev-parse HEAD).Trim()
$remote = (git rev-parse origin/main).Trim()
if ($head -ne $remote) { throw "HEAD $head is not origin/main $remote (commit and push first)" }
$dirty = git status --porcelain --untracked-files=no
if ($dirty) { throw "uncommitted changes:`n$dirty" }
# (gh writes "release not found" to stderr; do not let that stop the script)
$ErrorActionPreference = "Continue"
gh release view $tag --repo kakusan0/wave-crest *> $null
$exists = ($LASTEXITCODE -eq 0)
$ErrorActionPreference = "Stop"
if ($exists) { throw "release $tag already exists (bump ProjectVersion)" }

$hash = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
$mb = [math]::Round((Get-Item $setup).Length / 1MB)
$notes = (Get-Content $NotesFile -Raw -Encoding UTF8) + @"

---
**Download**: ``WAVE_CREST_Setup_$ver.exe`` ($mb MB, Windows 10/11 x64)
SHA-256: ``$hash``
Commit: $head
"@
$tmp = New-TemporaryFile
Set-Content $tmp $notes -Encoding UTF8
$ghArgs = @("release", "create", $tag, $setup, "--repo", "kakusan0/wave-crest", "--target", $head,
          "--title", "WAVE CREST $ver", "--notes-file", $tmp.FullName)
if ($Prerelease) { $ghArgs += "--prerelease" }
gh @ghArgs
Remove-Item $tmp
