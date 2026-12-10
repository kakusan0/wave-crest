# Daytime storm look & bow plunge verification (editor -game): clear -> day (T x2) -> storm (Y x4) -> depart -> full ahead -> wave cam B.
param([string]$Tag = "stormday1")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 65; Key "T"; Start-Sleep -Seconds 1; Key "T"       # evening -> night -> day
At 70; Shot "0day_clear"
At 72; Key "Y"; Start-Sleep -Seconds 1; Key "Y"; Start-Sleep -Seconds 1; Key "Y"; Start-Sleep -Seconds 1; Key "Y"   # -> storm
At 95; Shot "1storm_harbor"
At 98; Key "Space"                                    # set sail
At 101; Key "W"; Key "W"; Key "W"; Key "W"; Key "W"; Key "W"
At 125; Shot "2storm_chase"
At 128; Key "B"                                       # wave cam (bow)
At 132; Shot "3bow1"
At 136; Shot "4bow2"
At 140; Shot "5bow3"
At 144; Shot "6bow4"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
"done"
