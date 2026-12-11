# 20l captain's TMA legs (editor -game, open sea Yokosuka -> Busan, no escort patrols, time warp x8):
#   -Mode follow : XO mode, "S4 を追尾" -> legs 50 deg off the bearing until the plot is fair, then steer by the plot
#   -Mode port   : captain mode (go to port), an escort spawned 16 km off -> once it is known as a warship the
#                  captain weaves 40 deg off the route until its range is plotted, then back to the route
param([string]$Tag = "cap20a", [ValidateSet("follow", "port")][string]$Mode = "follow", [int]$EndReal = 230)
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav", "Location.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.capbak" -Force } }
$cmds = @("Sub.NoPatrol 1", "Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart")
switch ($Mode) {
	"follow" { $cmds += @("Voyage.Later 40 Crew.Say 前進半速", "Voyage.Later 70 Crew.Say S4 を追尾") }
	"port"   { $cmds += @("Voyage.Later 40 Crew.Mode captain", "Voyage.Later 80 Sub.SpawnEscort 16000") }
}
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="' + ($cmds -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 60; Key "T"; Start-Sleep -Seconds 1; Key "T"
At 95; Key "9"; Start-Sleep -Seconds 1; Key "9"; Start-Sleep -Seconds 1; Key "9"
At ($EndReal - 40); Shot "1mid"
At $EndReal; Key "9"; Start-Sleep -Seconds 4; Shot "2end"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.capbak") { Move-Item "$sg\$f.capbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "SubTma: captain|SubTma: S15|艦長（AI）|操舵員：TMA|SubWarp|Crew: task|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(200, $_.Line.Length)) }
"done"
