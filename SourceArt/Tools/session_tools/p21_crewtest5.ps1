# Phase 21f: tasks and the two modes (editor -game, no keys).
# In port: follow S2 (the XO asks before firing), patrol, a player order ends the task, the AI captain takes the boat
# (follows the nearest), Crew.AutoFire 1 lets it fire. Then depart: the captain picks from the open sea's ships;
# go_to_port. Shots of the game window only; save files are put back afterwards.
param([string]$Tag = "crew21f1")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.p21fbak" -Force } }
$plan = @(
	"Voyage.Plan Yokosuka Kure",
	"Voyage.Later 40 Crew.Cmd {'type':'task';'task':'follow';'contact':'S2'}",
	"Voyage.Later 58 Crew.Say 哨戒",
	"Voyage.Later 70 Crew.Say 前進微速",
	"Voyage.Later 80 Crew.Mode captain",
	"Voyage.Later 100 Crew.AutoFire 1",
	"Voyage.Later 125 Crew.AutoFire 0",
	"Voyage.Later 130 Voyage.Depart",
	"Voyage.Later 230 Crew.Cmd {'type':'task';'task':'go_to_port'}",
	"Voyage.Later 260 Crew.Say 状況報告"
)
$exec = $plan -join ","
$a = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + $exec + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 50; Shot "p1"
At 92; Shot "p2"
At 118; Shot "p3"
At 180; Shot "o1"
At 225; Shot "o2"
At 270; Shot "o3"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.p21fbak") { Move-Item "$sg\$f.p21fbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|Assertion|Ensure" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(200, $_.Line.Length)) }
"done"
