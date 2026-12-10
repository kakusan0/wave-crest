# Phase 19e blackjack (editor -game): sit at a blackjack chair, deal, hit, stand, then deal and double. Game window shots
# only; the save files are put back afterwards. -Chair picks the chair (0..4; the people take some).
param([string]$Tag = "bj19a", [int]$Chair = 2)
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
# the chair's stand point (CasinoBlackjack.cpp ChairSeats): table at ship-local (-2300, -750), yaw 0
$a = [Math]::PI + [Math]::PI * ($Chair + 0.5) / 5
$ox = 145 * [Math]::Cos($a); $oy = -122 * [Math]::Sin($a); $len = [Math]::Sqrt($ox * $ox + $oy * $oy)
$sx = $ox * (1 + 38 / $len); $sy = -40 + $oy * (1 + 38 / $len)
$yaw = [Math]::Round([Math]::Atan2(-40 - $sy, -$sx) * 180 / [Math]::PI)
$x = [Math]::Round(-2300 + $sx); $y = [Math]::Round(-750 + $sy)
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -ExecCmds="Casino.Seed 11,Walk.Start ' + $x + ':' + $y + ':' + $yaw + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 70; Key "V"
At 75; Shot "0near"
At 77; Key "E"
At 79; Key "Space"
At 82; Shot "1dealt"
At 84; Key "Space"
At 86; Shot "2hit"
At 88; Key "Right"
At 92; Shot "3dealer"
At 95; Shot "4done"
At 97; Key "Up"
At 98; Key "Space"
At 101; Shot "5dealt"
At 102; Key "Left"
At 106; Shot "6double"
At 109; Shot "7done"
At 111; Key "E"
At 113; Shot "8stand"
At 125; Shot "9later"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Casino:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(170, $_.Line.Length)) }
"done"
