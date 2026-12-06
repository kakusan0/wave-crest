# Installer I-d style check on this PC (2026-12-06): install silently into a test folder, start the installed game
# (harbour, F2 submarine, Q without the AI crew pack), then uninstall silently and see what is left.
# Shots are of the game window / setup window only.
param([string]$Tag = "inst", [string]$Dir = "$env:TEMP\WaveCrestInstallTest")
$Root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$Shots = "$Root\Saved\Shots\game"
$w = "$Root\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n, $proc = "WaveCrest-Win64-Shipping") { powershell -File $w -Proc $proc -Out "$Shots\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Keys $k | Out-Null; Start-Sleep -Milliseconds 700 }
$ver = (Select-String -Path "$Root\Config\DefaultGame.ini" -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
$setup = "$Root\Packaged\Installer\WAVE_CREST_Setup_$ver.exe"
"setup: $setup ($([math]::Round((Get-Item $setup).Length / 1MB)) MB)"
"signature: " + (Get-AuthenticodeSignature $setup).Status

# the wizard's first window (language), then close it
$s = Start-Process $setup -PassThru
Start-Sleep 6
$wiz = Get-Process | Where-Object { $_.ProcessName -like "WAVE_CREST_Setup*" -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if ($wiz) { Shot "wizard" $wiz.ProcessName }
Get-Process | Where-Object { $_.ProcessName -like "WAVE_CREST_Setup*" } | Stop-Process -Force
Start-Sleep 2

# silent install
if (Test-Path $Dir) { Remove-Item $Dir -Recurse -Force }
$t = Get-Date
Start-Process $setup -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /LANG=ja /DIR=`"$Dir`" /LOG=`"$env:TEMP\wc_install.log`"" -Wait
"installed in {0:N0} s: {1} files, {2:N0} MB" -f ((Get-Date) - $t).TotalSeconds, (Get-ChildItem $Dir -Recurse -File).Count, ((Get-ChildItem $Dir -Recurse -File | Measure-Object Length -Sum).Sum / 1MB)
$menu = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\WAVE CREST"
"start menu: " + ((Get-ChildItem $menu -ErrorAction SilentlyContinue | ForEach-Object Name) -join ", ")
$un = Get-ChildItem HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall | Where-Object { $_.GetValue("DisplayName") -eq "WAVE CREST" }
"uninstall entry: " + ($un | ForEach-Object { $_.GetValue("DisplayName") + " " + $_.GetValue("DisplayVersion") + " (" + $_.GetValue("Publisher") + ")" })

# run the installed game
$p = Start-Process "$Dir\WaveCrest.exe" -ArgumentList "-windowed -ResX=1600 -ResY=900" -PassThru
Start-Sleep 40; Shot "a"
Key "F2"; Start-Sleep 6
Key "Q"; Start-Sleep 2; Shot "b"     # no AI crew pack here: the first officer says so
Get-Process WaveCrest-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force
Stop-Process $p -Force -ErrorAction SilentlyContinue
Start-Sleep 3

# silent uninstall (keeps the saves: it does not ask when silent)
Start-Process "$Dir\unins000.exe" -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -Wait
Start-Sleep 3
"after uninstall: dir exists=" + (Test-Path $Dir) + ", start menu exists=" + (Test-Path $menu) + ", saves kept=" + (Test-Path "$env:LOCALAPPDATA\WaveCrest\Saved\SaveGames")
