# Phase 21e: spoken orders (editor -game, no keys, no microphone). The game starts llama-server, whisper-server and the
# AivisSpeech Engine itself. Crew.Hear plays recorded orders (synthetic voices, Saved/Voice21e/order_*.wav from
# p21_voice_test.py) into the ears exactly like the Q key does: recognise -> put misheard order words back -> orders.
# The crew answer in their voices. Shots of the game window only; saves are put back and all servers stopped after.
param([string]$Tag = "subwx")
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
	"Voyage.Later 95 Crew.Say 深さ150"
)
$exec = $plan -join ","
$a = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + $exec + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 45; Shot "a"
powershell -File $w -Proc UnrealEditor -Keys "T" -Out "$Dir\${Tag}_t.png" | Out-Null
At 60; Shot "b"
powershell -File $w -Proc UnrealEditor -Keys "Y" -Out "$Dir\${Tag}_y.png" | Out-Null
At 75; Shot "c"
powershell -File $w -Proc UnrealEditor -Keys "T" -Out "$Dir\${Tag}_t2.png" | Out-Null
At 90; Shot "d"
At 130; Shot "e"
At 160; Shot "f"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server, whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process run -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*AivisSpeech*" } | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.p21bak") { Move-Item "$sg\$f.p21bak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|KeyGuide|Assertion|Ensure" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
