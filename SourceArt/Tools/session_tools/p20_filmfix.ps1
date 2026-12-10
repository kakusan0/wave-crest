# Film-look fixes (editor -game): dive in port (Sub.IgnoreFloor), weapon camera on, fire a torpedo at S1:
# the muzzle-door shot (lit), the bubbles under the sea, the camera backing off the water column after the hit,
# then surface (the hull is wet and dries). Game window shots only; save files are put back afterwards.
param([string]$Tag = "film20a", [string]$Pre = "")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$plan = @("Sub.IgnoreFloor 1", "Voyage.Later 35 Crew.Say 深さ40", "Voyage.Later 36 Crew.Say 目標S1", "Voyage.Later 160 Crew.Say 浮上")
$a = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + ($plan -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
if ($Pre) { At 28; foreach ($k in $Pre -split ",") { Key $k; Start-Sleep 1 } }
At 68; Key "F3"; At 70; Shot "a"
At 72; Key "G"; Start-Sleep 1; Key "1"
At 75; Shot "door1"
At 78; Shot "door2"
At 84; Shot "run1"
At 90; Shot "run2"
At 96; Shot "run3"
At 126; Shot "hit0"
At 133; Shot "hit1"
At 138; Shot "hit2"
At 195; Shot "wet1"
At 320; Shot "wet2"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "SubHull|SubHit|SubUnderwater|水雷員|潜舵員|Assertion" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(180, $_.Line.Length)) }
cd $Dir; ffmpeg -loglevel error -y -i "${Tag}_door1.png" -i "${Tag}_door2.png" -i "${Tag}_run1.png" -i "${Tag}_hit0.png" -i "${Tag}_hit1.png" -i "${Tag}_hit2.png" -i "${Tag}_wet1.png" -i "${Tag}_wet2.png" -filter_complex "[0]scale=480:270[a];[1]scale=480:270[b];[2]scale=480:270[c];[3]scale=480:270[d];[4]scale=480:270[e];[5]scale=480:270[f];[6]scale=480:270[g];[7]scale=480:270[h];[a][b][c][d][e][f][g][h]xstack=inputs=8:layout=0_0|w0_0|w0+w1_0|w0+w1+w2_0|0_h0|w0_h0|w0+w1_h0|w0+w1+w2_h0" "${Tag}_sheet.png"
"done"
