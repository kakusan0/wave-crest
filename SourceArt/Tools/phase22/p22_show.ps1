# Phase 22: look at the F-35B / assault ship in the editor -game (no packaging), take pictures of the game window only.
# Works from any copy of the project (a git worktree too): the project is found from this script's place, and only the
# editor this script starts is stopped. Never moves the real mouse; keys go to the game window (wincap2.ps1 -ProcessId).
#
#   powershell -File SourceArt/Tools/phase22/p22_show.ps1 -Tag stovl1 -Steps "Jet.Show deck+Jet.View chase|Jet.Stovl 1|Jet.View cockpit"
#
# -Steps  console commands, "|" between pictures, "+" between commands of one step. Each step runs 8 s after the last
#         (-Gap), its picture is taken 5 s after it: Saved/Shots/game/<Tag>_<n>.png (n from 1).
# -Time   day (T T, default) | evening (as started) | night (T)
# -Exec   extra commands run at the start (before the steps)
# -Hud    keep the cruise ship's screen parts (default: F3 hides them all for clean pictures)
param([string]$Tag = "p22", [string]$Steps = "Jet.Show deck|Jet.Stovl 1", [string]$Time = "day", [string]$Exec = "", [switch]$Hud,
      [int]$Gap = 8, [int]$Timeout = 240)
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
$Dir = Join-Path $Root "Saved\Shots\game"
New-Item -ItemType Directory -Force $Dir | Out-Null
$w = Join-Path $Root "SourceArt\Tools\session_tools\wincap2.ps1"
$Log = Join-Path $Root "Saved\Logs\g_$Tag.log"
if (Test-Path $Log) { Remove-Item $Log -Force }
$list = @($Steps -split "\|" | Where-Object { $_.Trim() })
$start = 20   # game seconds after the world starts: the first step (time for the keys that set the time of day)
$cmds = @()
if ($Exec) { $cmds += $Exec -split "," }
for ($i = 0; $i -lt $list.Count; $i++) {
  foreach ($c in ($list[$i] -split "\+")) { if ($c.Trim()) { $cmds += "Voyage.Later $($start + $i * $Gap) $($c.Trim())" } }
}
$exe = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$a = "`"$Root\WaveCrest.uproject`" -game -windowed -ResX=1600 -ResY=900 -nosplash -CrewVoice=off -ExecCmds=`"$($cmds -join ',')`" -log=g_$Tag.log"
$p = Start-Process $exe -ArgumentList $a -PassThru
"started editor -game pid $($p.Id)"
function Shot($n) { powershell -File $w -ProcessId $p.Id -Out (Join-Path $Dir "${Tag}_$n.png") }
function Key($k) { powershell -File $w -ProcessId $p.Id -Keys $k | Out-Null }
function Stop-Mine { if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue }
# wait for the world to start, then set the time of day
$t0 = Get-Date
while (-not ((Test-Path $Log) -and (Select-String -Path $Log -Pattern "Bringing World .* up for play" -Quiet))) {
  if (((Get-Date) - $t0).TotalSeconds -gt $Timeout -or $p.HasExited) { "timeout / exited before the world"; Stop-Mine; exit 1 }
  Start-Sleep -Seconds 2
}
$tw = Get-Date
Start-Sleep -Seconds 4
if ($Time -eq "day") { Key "T"; Start-Sleep -Seconds 1; Key "T" } elseif ($Time -eq "night") { Key "T" }
if (-not $Hud) { Start-Sleep -Seconds 1; Key "F3" }
# the steps run at game time start + i*Gap; real time follows game time closely enough at these frame rates
for ($i = 0; $i -lt $list.Count; $i++) {
  $due = $start + $i * $Gap + 5
  $d = $due - ((Get-Date) - $tw).TotalSeconds
  if ($d -gt 0) { Start-Sleep -Seconds $d }
  Shot ($i + 1)
}
Stop-Mine
Select-String -Path $Log -Pattern "LogTemp: Jet|LogVoyage: Voyage.Later|Assertion|LogWindows: Error" -Encoding UTF8 | Select-Object -First 40 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(200, $_.Line.Length)) }
"done: $Dir\${Tag}_*.png"
