# 20j realistic detection test (editor -game, in port with Sub.IgnoreFloor):
#   -Mode quiet : dive to 250 m (below the layer, 120 m in port), slow to dead slow, escort spawned 4 km off -> not heard
#   -Mode loud  : 40 m (above the layer) at full ahead (cavitating), escort spawned 8 km off -> heard and hunted
#   -Mode sea   : Voyage.Plan Yokosuka Busan, Voyage.Depart -> open sea, Sub.Patrol -> a patrol 16..26 km off, layer on the HUD
param([string]$Tag = "det20a", [ValidateSet("quiet", "loud", "sea")][string]$Mode = "quiet")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
switch ($Mode) {
	"quiet" { $cmds = @("Sub.IgnoreFloor 1", "Voyage.Later 20 Crew.Say 深さ 250 まで潜航", "Voyage.Later 22 Crew.Say 前進全速", "Voyage.Later 110 Crew.Say 前進微速", "Voyage.Later 140 Sub.SpawnEscort 4000"); $end = 260 }
	"loud"  { $cmds = @("Sub.IgnoreFloor 1", "Voyage.Later 20 Crew.Say 深さ 40 まで潜航", "Voyage.Later 22 Crew.Say 前進全速", "Voyage.Later 100 Sub.SpawnEscort 8000"); $end = 230 }
	"sea"   { $cmds = @("Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 60 Sub.Patrol"); $end = 150 }
}
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="' + ($cmds -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 65; Key "T"; Start-Sleep -Seconds 1; Key "T"       # daytime
At ($end - 60); Shot "1mid"
At ($end - 5); Shot "2end"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "SubEscort:|SubHit:|Crew:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(200, $_.Line.Length)) }
"done"
