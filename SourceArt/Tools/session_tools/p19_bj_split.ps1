# Phase 19e polish: verify blackjack split (editor -game) by dealing rounds and pressing BackSpace (Split) on each hand.
param([string]$Tag = "bjsplit", [int]$Chair = 2, [int]$Seed = 7)
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$a = [Math]::PI + [Math]::PI * ($Chair + 0.5) / 5
$ox = 145 * [Math]::Cos($a); $oy = -122 * [Math]::Sin($a); $len = [Math]::Sqrt($ox * $ox + $oy * $oy)
$sx = $ox * (1 + 38 / $len); $sy = -40 + $oy * (1 + 38 / $len)
$yaw = [Math]::Round([Math]::Atan2(-40 - $sy, -$sx) * 180 / [Math]::PI)
$x = [Math]::Round(-2300 + $sx); $y = [Math]::Round(-750 + $sy)
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -ExecCmds="Casino.Seed ' + $Seed + ',Walk.Start ' + $x + ':' + $y + ':' + $yaw + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 70; Key "V"
At 75; Key "E"
$t = 77
for ($r = 1; $r -le 8; $r++) {
  At $t; Key "Space"
  $t += 3; At $t; Key "Back"
  $t += 1; At $t; Shot "r${r}_split"
  $t += 1; At $t; Key "Right"
  $t += 1; At $t; Key "Right"
  $t += 5; At $t; Shot "r${r}_done"
  $t += 1
}
At ($t + 1); Key "E"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Casino: blackjack|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(170, $_.Line.Length)) }
"done"
