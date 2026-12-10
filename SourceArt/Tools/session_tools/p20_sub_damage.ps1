# Phase 20i + hull damage: verify nearby decoy blast damage (and AI captain evasion) in editor -game.
param([string]$Tag = "subdmg1")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="Sub.IgnoreFloor 1,Voyage.Later 15 Sub.SpawnEscort 900" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 52; Key "T"; Start-Sleep -Seconds 1; Key "T"
At 58; Key "3"                                        # drop decoy while stationary (close to sub -> nearby blast when enemy torp hits it)
At 76; Shot "0decoy_blast"
At 88; Shot "1after"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "SubEscort:|SubHit:|Crew:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(170, $_.Line.Length)) }
"done"
