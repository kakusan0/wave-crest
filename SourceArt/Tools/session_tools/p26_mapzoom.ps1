# World map zoom test (v0.26): sharp land and grid when zoomed in, the current position and heading.
#   -Mode port : submarine in Yokosuka, O, PageUp x5 / x10 / x15
#   -Mode sea  : Voyage.Plan Yokosuka Busan + Depart (at sea, turning), O, PageUp x5 / x12
param([string]$Tag = "map26a", [ValidateSet("port", "sea")][string]$Mode = "port")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
function Zoom($n) { for ($i = 0; $i -lt $n; $i++) { Key "PageUp"; Start-Sleep -Milliseconds 600 } }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$cmds = @("Sub.IgnoreFloor 1")
if ($Mode -eq "sea") { $cmds = @("Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 40 Crew.Say 前進全速", "Voyage.Later 42 Crew.Say 面舵 20") }
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="' + ($cmds -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 65; Key "T"; Start-Sleep -Seconds 1; Key "T"
At 80; Key "O"
At 84; Shot "0open"
Zoom 5; Start-Sleep -Seconds 1; Shot "1z5"
Zoom 5; Start-Sleep -Seconds 1; Shot "2z10"
Zoom 5; Start-Sleep -Seconds 1; Shot "3z15"
Start-Sleep -Seconds 6; Shot "4later"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "WorldMap:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(200, $_.Line.Length)) }
"done"
