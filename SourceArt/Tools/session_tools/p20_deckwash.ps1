# Deck wash and wet hull (editor -game): dive to 40 m in port (Sub.IgnoreFloor), come up slowly ahead:
# water runs off the deck as it surfaces; then the hull held dry (Sub.Wet 0) and wet (Sub.Wet 1). Game window shots only; save files are put back afterwards.
param([string]$Tag = "film20a", [string]$Pre = "")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$plan = @("Sub.IgnoreFloor 1", "Voyage.Later 35 Crew.Say 深さ40", "Voyage.Later 95 Crew.Say 浮上", "Voyage.Later 96 Crew.Say 前進微速", "Voyage.Later 175 Sub.Wet 0", "Voyage.Later 185 Sub.Wet 1")
$a = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -ExecCmds="' + ($plan -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 68; Key "F3"
At 90; Shot "deep"
$i = 0; foreach ($s in 118, 124, 130, 136, 142, 148, 154, 162) { At $s; $i++; Shot "up$i" }
At 180; Shot "dry"
At 190; Shot "wet"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in "ShipLoadout.sav", "Voyage.sav", "SubHome.sav") { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "SubDeckWash|SubHull|潜舵員|機関員|Assertion" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(160, $_.Line.Length)) }
cd $Dir; ffmpeg -loglevel error -y -i "${Tag}_up%d.png" -vf "scale=480:270,tile=4x2" -frames:v 1 "${Tag}_sheet.png"
ffmpeg -loglevel error -y -i "${Tag}_dry.png" -i "${Tag}_wet.png" -filter_complex "[0]scale=800:450[a];[1]scale=800:450[b];[a][b]hstack" "${Tag}_wetdry.png"
"done"
