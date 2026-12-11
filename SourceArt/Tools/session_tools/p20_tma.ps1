# 20l TMA test (editor -game): open sea (Yokosuka -> Busan), half ahead on one leg, then a leg change to 180,
# with the time warp at x8. The log SubTma: shows each contact's solution against the true range.
param([string]$Tag = "tma20a", [int]$TurnAt = 115, [int]$EndReal = 180)   # Voyage.Later counts real seconds
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav", "Location.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.tmabak" -Force } }
$cmds = @("Sub.NoPatrol 1", "Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 40 Crew.Say 前進半速", "Voyage.Later $TurnAt Crew.Say 針路 180")
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="' + ($cmds -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
$log = "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log"
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 60; Key "T"; Start-Sleep -Seconds 1; Key "T"
At 75; Key "9"; Start-Sleep -Seconds 1; Key "9"; Start-Sleep -Seconds 1; Key "9"
At $EndReal; Key "9"
Start-Sleep -Seconds 4; Shot "1end"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.tmabak") { Move-Item "$sg\$f.tmabak" "$sg\$f" -Force } }
Select-String -Path $log -Pattern "SubTma:|副長：|SubWarp|warp|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
