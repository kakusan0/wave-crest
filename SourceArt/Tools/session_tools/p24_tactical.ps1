# v0.24: the tactical layer in editor -game: the XO's proposal (approve / withdraw by a key), then the AI captain with
# standing orders against an escort. Uses the AI pack (llama-server) as the game does; voice off.
param([string]$Tag = "tac24a")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.ffbak" -Force } }
$cmds = @(
	"Sub.IgnoreFloor 1",
	"Voyage.Later 50 Crew.Event 深い水域に出た（可潜 1800 m）",
	"Voyage.Later 62 Crew.Say よしやれ",
	"Voyage.Later 75 Crew.Event 護衛艦を探知（方位 010、6 km、接近中）",
	"Voyage.Later 100 Crew.Say 護衛艦を避けながら哨戒する方針でいけ",
	"Voyage.Later 108 Crew.Mode captain",
	"Voyage.Later 110 Sub.SpawnEscort 3000"
) -join ","
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="' + $cmds + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
$log = "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log"
# wait for the second proposal, then press X (rudder midships) to see it withdrawn
$deadline = (Get-Date).AddSeconds(240)
$n = 0
while ((Get-Date) -lt $deadline) {
	Start-Sleep -Seconds 2
	if (-not (Test-Path $log)) { continue }
	$c = @(Select-String -Path $log -Pattern "Crew: proposal \(" -Encoding UTF8).Count
	# 1st proposal is approved by voice (Crew.Say at 62 s); the 2nd is withdrawn by a key (X: rudder midships)
	if ($c -ge 1 -and $n -eq 0) { $n = 1; Start-Sleep -Seconds 1; Shot "0proposal" }
	if ($c -ge 2 -and $n -eq 1) { $n = 2; Start-Sleep -Seconds 1; Shot "1proposal2"; Key "X"; Start-Sleep -Seconds 2; Shot "2withdrawn"; break }
}
At 200; Shot "3captain"
At 240; Shot "4captain2"
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -gt $t0 } | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.ffbak") { Move-Item "$sg\$f.ffbak" "$sg\$f" -Force } }
Select-String -Path $log -Pattern "Crew:|SubEscort:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(230, $_.Line.Length)) }
"done"
