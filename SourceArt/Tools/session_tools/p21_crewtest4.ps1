# Phase 21e: spoken orders (editor -game, no keys, no microphone). The game starts llama-server, whisper-server and the
# AivisSpeech Engine itself. Crew.Hear plays recorded orders (synthetic voices, Saved/Voice21e/order_*.wav from
# p21_voice_test.py) into the ears exactly like the Q key does: recognise -> put misheard order words back -> orders.
# The crew answer in their voices. Shots of the game window only; saves are put back and all servers stopped after.
param([string]$Tag = "crew21e")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.p21bak" -Force } }
Get-Process llama-server, whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process run -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*AivisSpeech*" } | Stop-Process -Force
$plan = @(
	"stat fps",
	"Voyage.Later 55 Crew.Hear Saved/Voice21e/order_0.wav",
	"Voyage.Later 65 Crew.Hear Saved/Voice21e/order_1.wav",
	"Voyage.Later 75 Crew.Hear Saved/Voice21e/order_2.wav",
	"Voyage.Later 85 Crew.Hear Saved/Voice21e/order_3.wav",
	"Voyage.Later 95 Crew.Hear Saved/Voice21e/order_4.wav",
	"Voyage.Later 105 Crew.Hear Saved/Voice21e/order_5.wav",
	"Voyage.Later 115 Crew.Hear Saved/Voice21e/order_6.wav",
	"Voyage.Later 125 Crew.Hear Saved/Voice21e/order_7.wav",
	"Voyage.Later 135 Crew.Hear Saved/Voice21e/order_8.wav",
	"Voyage.Later 145 Crew.Hear Saved/Voice21e/order_9.wav"
)
$exec = $plan -join ","
$a = '"C:\UnrealProjects\MyProject\MyProject.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + $exec + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 75; Shot "a"
At 100; Shot "b"
At 125; Shot "c"
At 150; Shot "d"
At 170; Shot "e"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server, whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process run -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*AivisSpeech*" } | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.p21bak") { Move-Item "$sg\$f.p21bak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|CrewAI|CrewVoice|Assertion|Ensure" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
