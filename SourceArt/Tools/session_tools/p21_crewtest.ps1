# Phase 21a: the crew's orders in editor -game, without keys (Crew.Say / Crew.Cmd scheduled with Voyage.Later).
# In port: report, a depth the harbour cannot take, full ahead and steady. On the open sea: dive to 150 m, come right to
# 000, refusals (missile too deep, below crush depth), a JSON order to come left to 090, cancel. Reports every 30 s
# trace the heading. Shots of the game window only; the save files are put back afterwards.
param([string]$Tag = "crew21a")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.p21bak" -Force } }
$plan = @(
	"Voyage.Plan Yokosuka Kure",
	"Voyage.Later 45 Voyage.Depart",
	"Voyage.Later 50 Crew.Say 状況報告",
	"Voyage.Later 52 Crew.Say 深さ150",
	"Voyage.Later 54 Crew.Say 前進全速",
	"Voyage.Later 56 Crew.Say ヨーソロー",
	"Voyage.Later 240 Crew.Say 状況報告",
	"Voyage.Later 245 Crew.Say 深さ150",
	"Voyage.Later 250 Crew.Say 面舵、針路まるまるまる",
	"Voyage.Later 330 Crew.Say ミサイル発射",
	"Voyage.Later 335 Crew.Say 深さ500",
	"Voyage.Later 340 Crew.Cmd {'type':'report'}",
	"Voyage.Later 345 Crew.Cmd {'say':'取舵、針路 090';'commands':[{'type':'heading';'deg':90;'turn':'left'}]}",
	"Voyage.Later 480 Crew.Say 取り消し"
)
foreach ($t in 270, 300, 360, 390, 420, 450, 500) { $plan += "Voyage.Later $t Crew.Say 状況報告" }
$exec = $plan -join ","
$a = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + $exec + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 80; Shot "p1"
At 260; Shot "o1"
At 330; Shot "o2"
At 350; Shot "o3"
At 470; Shot "o4"
At 530; Shot "o5"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.p21bak") { Move-Item "$sg\$f.p21bak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|Voyage.Later|Submarine spawn|OpenSea|open sea|Assertion|Ensure" | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
