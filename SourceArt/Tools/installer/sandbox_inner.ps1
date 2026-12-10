# Installer I-d: runs INSIDE Windows Sandbox (a clean, throw-away Windows) as its logon command; started by
# sandbox_test.ps1 on the host. C:\Test\installer and C:\Test\tools are the host's folders (read-only); results go to
# C:\Test\out (the host's Saved\Shots\sandbox\<tag>). Nothing here touches the host.
param([string]$Type = "game", [string]$GameArgs = "")
$out = "C:\Test\out"
Start-Transcript "$out\inner_log.txt" | Out-Null
function Shot($name, $proc) { powershell -ExecutionPolicy Bypass -File C:\Test\tools\wincap2.ps1 -Proc $proc -Out "$out\$name.png" | Out-Null }
function VC { $v = 0; [void](Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64' -ErrorAction SilentlyContinue | ForEach-Object { $v = $_.Installed }); $v }

$t0 = Get-Date
"windows: " + (Get-CimInstance Win32_OperatingSystem).Caption + " " + (Get-CimInstance Win32_OperatingSystem).Version
"gpu: " + ((Get-CimInstance Win32_VideoController).Name -join ", ")
"VC++ runtime before: $(VC)"

$hasCrewPack = $false
if ($Type -eq "portable") {
  $app = "C:\WaveCrestApp"
  "mode: portable  game args: $GameArgs"
  Copy-Item "C:\Test\portable" $app -Recurse -Force
  "copied portable: " + (Test-Path "$app\WaveCrest.exe") + "  Install_CrewAI.bat: " + (Test-Path "$app\Install_CrewAI.bat") + "  files: " + (Get-ChildItem $app -Recurse -File).Count
  if (Test-Path "C:\Test\crewpack") {
    $pub = Join-Path $env:PUBLIC "WaveCrest"
    New-Item -ItemType Directory -Force $pub | Out-Null
    $enc = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText((Join-Path $pub "CrewAIDir.txt"), "C:\Test\crewpack", $enc)
    [System.IO.File]::WriteAllText((Join-Path $app "CrewAIDir.txt"), "C:\Test\crewpack", $enc)
    "registered CrewAIDir.txt -> C:\Test\crewpack"
    $hasCrewPack = $true
  }
} else {
  $setup = Get-ChildItem C:\Test\installer\WAVE_CREST_Setup_*.exe | Where-Object Name -notlike '*_dev*' | Sort-Object LastWriteTime | Select-Object -Last 1
  "setup: $($setup.Name)  type: $Type  game args: $GameArgs"
  $p = Start-Process $setup.FullName -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/TYPE=$Type", "/LOG=`"$out\install.log`"" -PassThru -Wait
  "install exit $($p.ExitCode) in $([int]((Get-Date) - $t0).TotalSeconds) s"
  $app = "$env:LOCALAPPDATA\Programs\WAVE CREST"
  "installed: " + (Test-Path "$app\WaveCrest.exe") + "  files: " + (Get-ChildItem $app -Recurse -File).Count + "  MB: " + [int]((Get-ChildItem $app -Recurse -File | Measure-Object Length -Sum).Sum / 1MB)
  "VC++ runtime after: $(VC)"
  "start menu: " + ((Get-ChildItem "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\WAVE CREST" -ErrorAction SilentlyContinue).Name -join ", ")
  "desktop: " + ((Get-ChildItem "$env:USERPROFILE\Desktop" -Filter "WAVE CREST*" -ErrorAction SilentlyContinue).Name -join ", ")
  "uninstall entry: " + ((Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*' | Where-Object DisplayName -eq 'WAVE CREST' | ForEach-Object { "$($_.DisplayName) $($_.DisplayVersion) ($($_.Publisher))" }))
  if (Test-Path "$app\CrewAI") { "CrewAI: " + ((Get-ChildItem "$app\CrewAI").Name -join ", "); $hasCrewPack = $true }
}

# run the installed game from its shortcut target
$g = Start-Process "$app\WaveCrest.exe" -ArgumentList "-windowed -ResX=1280 -ResY=720 $GameArgs" -PassThru
Start-Sleep 20
# what is on screen 20 s in (an error box from the launcher or the engine, or the game)
Get-Process | Where-Object { $_.MainWindowHandle -ne 0 -and $_.ProcessName -notmatch '^(explorer|powershell|conhost)$' } | ForEach-Object {
  "window after 20 s: $($_.ProcessName) '$($_.MainWindowTitle)'"
  Shot "start_$($_.ProcessName)" $_.ProcessName
}
"launcher exited: $($g.HasExited)" + $(if ($g.HasExited) { " code $($g.ExitCode)" } else { "" })
Start-Sleep 70
Get-ChildItem "$env:LOCALAPPDATA\WaveCrest" -Recurse -File -ErrorAction SilentlyContinue | ForEach-Object { "saved file: $($_.FullName.Substring($env:LOCALAPPDATA.Length))" }
Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Level = 2; StartTime = $t0 } -ErrorAction SilentlyContinue | Select-Object -First 5 | ForEach-Object { "event: $($_.ProviderName) " + ($_.Message -split "`n")[0..3] -join ' | ' }
$ship = Get-Process WaveCrest-Win64-Shipping -ErrorAction SilentlyContinue
"game running after 90 s: " + [bool]$ship
if ($ship) { Shot "game" "WaveCrest-Win64-Shipping" }
function Servers { Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(llama-server|whisper-server|run)\.exe$' } | ForEach-Object { "$($_.Name) $($_.ExecutablePath)" } }
if ($ship -and $hasCrewPack) {
  # AI crew: F2 = board the submarine, the game starts llama / whisper / AivisSpeech from CrewAI / %PUBLIC%
  powershell -ExecutionPolicy Bypass -File C:\Test\tools\wincap2.ps1 -Keys F2 | Out-Null
  Start-Sleep 60
  "crew servers after F2 + 60 s:"; Servers
  Shot "crew" "WaveCrest-Win64-Shipping"
  powershell -ExecutionPolicy Bypass -File C:\Test\tools\wincap2.ps1 -Keys "Q:1500" -Out "$out\crew_q.png" | Out-Null
  Start-Sleep 5
  Shot "crew_q2" "WaveCrest-Win64-Shipping"
}
$crash = Get-ChildItem "$env:LOCALAPPDATA\WaveCrest\Saved\Crashes" -ErrorAction SilentlyContinue
"crash reports: " + [int]($crash | Measure-Object).Count
Get-ChildItem "$env:LOCALAPPDATA\WaveCrest\Saved\Logs\*.log" -ErrorAction SilentlyContinue | Copy-Item -Destination $out
Get-Process WaveCrest-Win64-Shipping, WaveCrest -ErrorAction SilentlyContinue | ForEach-Object { $_.CloseMainWindow() | Out-Null }
Start-Sleep 10
Get-Process WaveCrest-Win64-Shipping, WaveCrest -ErrorAction SilentlyContinue | Stop-Process -Force
if ($hasCrewPack) { Start-Sleep 5; $left = Servers; "crew servers after closing the game: " + $(if ($left) { $left -join "; " } else { "none" }) }

# uninstall (installer mode only)
if ($Type -ne "portable") {
  Start-Process "$app\unins000.exe" -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -Wait
  Start-Sleep 8
  "after uninstall: folder " + (Test-Path $app) + ", start menu " + (Test-Path "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\WAVE CREST") + ", entry " + [bool](Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*' | Where-Object DisplayName -eq 'WAVE CREST') + ", saves " + (Test-Path "$env:LOCALAPPDATA\WaveCrest")
}
Stop-Transcript | Out-Null
"done" | Set-Content "$out\done.txt"
