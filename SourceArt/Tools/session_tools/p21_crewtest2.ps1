# Phase 21b: numbered sonar contacts, the crew's own reports and the crew log panel (editor -game, no keys).
# In port: the practice targets become S1-S3, target S3, fire a torpedo (the tube drill is reported by the torpedoman),
# slow ahead (the engine room reports the speed). Then depart: the open sea's ships get new numbers, dive to 80 m (the
# planesman reports it), next target, report. Shots of the game window only; save files are put back afterwards.
param([string]$Tag = "crew21b2")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.p21bak" -Force } }
$plan = @(
	"Voyage.Plan Yokosuka Kure",
	"Voyage.Later 40 Crew.Say 目標S3",
	"Voyage.Later 44 Crew.Say 魚雷発射",
	"Voyage.Later 52 Crew.Say 前進微速",
	"Voyage.Later 60 Crew.Say アクティブ",
	"Voyage.Later 110 Voyage.Depart",
	"Voyage.Later 118 Crew.Say 前進全速",
	"Voyage.Later 120 Crew.Say 深さ80",
	"Voyage.Later 200 Crew.Say 次の目標",
	"Voyage.Later 205 Crew.Say 状況報告"
)
$exec = $plan -join ","
$a = '"C:\UnrealProjects\MyProject\MyProject.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + $exec + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 62; Shot "p1"
At 105; Shot "p2"
At 150; Shot "o1"
At 215; Shot "o2"
At 290; Shot "o3"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.p21bak") { Move-Item "$sg\$f.p21bak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|Assertion|Ensure" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(200, $_.Line.Length)) }
"done"
