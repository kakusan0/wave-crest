# Phase 19g Caribbean Stud Poker (editor -game): sit at a stud chair, deal, raise, deal, fold, raise again, stand.
param([string]$Tag = "pok19a", [int]$Chair = 3, [int]$Seed = 29)
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
# SM_Casino_Stud at ship-local (-2300, +750), yaw 180; same 5-chair half-moon as blackjack
$a = [Math]::PI + [Math]::PI * ($Chair + 0.5) / 5
$ox = 145 * [Math]::Cos($a); $oy = -122 * [Math]::Sin($a); $len = [Math]::Sqrt($ox * $ox + $oy * $oy)
$sx = $ox * (1 + 38 / $len); $sy = -40 + $oy * (1 + 38 / $len)
$x = [Math]::Round(-2300 - $sx); $y = [Math]::Round(750 - $sy)
$yaw = [Math]::Round([Math]::Atan2(40 + $sy, $sx) * 180 / [Math]::PI)
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -ExecCmds="Casino.Seed ' + $Seed + ',Walk.Start ' + $x + ':' + $y + ':' + $yaw + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 70; Key "V"
At 75; Shot "0near"
At 77; Key "E"
At 79; Shot "1sit"
At 80; Key "Space"
At 83; Shot "2dealt"
At 85; Key "Space"
At 88; Shot "3raise1"
At 90; Key "Up"
At 91; Key "Space"
At 94; Shot "4dealt2"
At 95; Key "Right"
At 97; Shot "5fold"
At 99; Key "Space"
At 102; Key "Left"
At 105; Shot "6raise2"
At 107; Key "E"
At 109; Shot "7stand"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Casino:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(170, $_.Line.Length)) }
"done"
