# Phase 21c: the local AI as the XO (editor -game, no keys). The game starts llama-server itself; orders that are not
# set phrases go to the AI. In port with the practice targets S1-S3: relative turns, a target by number, a question,
# "move away from", a fire order with a target, a vague order, a report. Shots of the game window only; the save files
# are put back and llama-server is stopped afterwards (a forced stop of the game does not run its clean-up).
param([string]$Tag = "crew21c")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.p21bak" -Force } }
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
$plan = @(
	"stat fps",
	"Voyage.Later 40 Crew.Say 前進半速",
	"Voyage.Later 50 Crew.Say 右に30度変針しろ",
	"Voyage.Later 58 Crew.Say S2を狙え",
	"Voyage.Later 66 Crew.Say いま何隻探知している？",
	"Voyage.Later 80 Crew.Say S1から離れろ",
	"Voyage.Later 95 Crew.Say S3に魚雷を撃て",
	"Voyage.Later 108 Crew.Say なんとかしろ",
	"Voyage.Later 118 Crew.Say 状況を報告しろ"
)
$exec = $plan -join ","
$a = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + $exec + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 63; Shot "a"
At 88; Shot "b"
At 112; Shot "c"
At 128; Shot "d"
At 150; Shot "e"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.p21bak") { Move-Item "$sg\$f.p21bak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|CrewAI|Assertion|Ensure" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
