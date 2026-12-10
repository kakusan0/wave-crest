# Phase 19b slot machine (editor -game): walk mode starts in front of a west-wall slot machine; E sits, Space spins,
# Up raises the bet, E stands up. Game window shots only; save files (Casino.sav too) are put back afterwards.
param([string]$Tag = "slot19a", [string]$Start = "-3047:-1150:180")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$plan = @("Walk.Start $Start", "Casino.Seed 7", "Casino.Chips 4800", "Casino.Refill")
$a = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -ExecCmds="' + ($plan -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 70; Key "V"
At 80; Shot "1walk"
At 82; Key "E"
At 86; Shot "2sit"
At 88; Key "Space"
At 88.8; Shot "3spin"
At 92; Shot "4res"
At 94; Key "Up"
At 95; Key "Up"
At 96; Key "Space"
At 100; Shot "5res"
At 102; Key "Space"
At 106; Shot "6res"
At 108; Key "E"
At 111; Shot "7stand"
At 124
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Casino:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(170, $_.Line.Length)) }
cd $Dir; ffmpeg -loglevel error -y -i "${Tag}_%d*.png" -vf "scale=640:360,tile=4x2" -frames:v 1 "${Tag}_sheet.png" 2>$null
"done"
