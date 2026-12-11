# 20k listening test (editor -game):
#   -Mode port : the practice targets in port (2-3 km). L at 70 s -> headphones on the nearest; they are identified
#                (不明 -> 小型船 -> 演習標的) faster than the others. HUD shows the signal (dB) and ♪.
#   -Mode sea  : Voyage.Plan Yokosuka Busan, Voyage.Depart -> open sea, Sub.Patrol -> escorts 16..26 km off, L at 90 s.
param([string]$Tag = "lis20a", [ValidateSet("port", "sea")][string]$Mode = "port")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav", "Location.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.lisbak" -Force } }
switch ($Mode) {
	"port" { $cmds = @("Crew.Say 前進微速"); $listen = 70; $end = 130 }
	"sea"  { $cmds = @("Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 60 Sub.Patrol"); $listen = 95; $end = 175 }
}
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="' + ($cmds -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 60; Key "T"; Start-Sleep -Seconds 1; Key "T"       # daytime
At $listen; Key "L"
At ($listen + 8); Shot "1listen"
At ($end - 5); Shot "2end"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.lisbak") { Move-Item "$sg\$f.lisbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "SubSonar:|SubEscort:|ソナー員|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
