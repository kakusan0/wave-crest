# Free sailing and firing at a point (editor -game, no keys): the submarine leaves port with no voyage (full ahead
# 2 km) -> the open sea off its port; then orders by bearing and range (Crew.Say, quick reading and the AI),
# a deep dive, and a voyage set from the sea (Voyage.FromSea). Shots of the game window only; saves put back after.
param([string]$Tag = "free21")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.p21bak" -Force } }
Get-Process llama-server, whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process run -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*AivisSpeech*" } | Stop-Process -Force
$plan = @(
	"stat fps",
	"Sub.IgnoreFloor 1",
	"Voyage.Later 30 Crew.Say 前進全速",
	"Voyage.Later 330 Crew.Say 北東 5 キロにミサイル発射",
	"Voyage.Later 345 Crew.Say 方位 090、距離 3 キロに魚雷発射",
	"Voyage.Later 360 Crew.Say 方位 180、距離 1 キロに機雷敷設",
	"Voyage.Later 375 Crew.Say 南西 8 キロの地点にミサイルを撃ち込め",
	"Voyage.Later 420 Crew.Say 深さ300",
	"Voyage.Later 560 Crew.Say 状況を報告しろ",
	"Voyage.Later 575 Voyage.FromSea Yokohama",
	"Voyage.Later 580 Voyage.Status"
)
$exec = $plan -join ","
$a = '"C:\UnrealProjects\MyProject\MyProject.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + $exec + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 120; Shot "a"
At 340; Shot "b"
At 352; Shot "c"
At 395; Shot "d"
At 560; Shot "e"
At 590; Shot "f"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server, whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process run -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*AivisSpeech*" } | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.p21bak") { Move-Item "$sg\$f.p21bak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|Voyage|SubHit|Assertion|Ensure|Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
