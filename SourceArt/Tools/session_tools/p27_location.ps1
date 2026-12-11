# v0.27 location save / restore and the world map's jump (Voyage.Jump = the map's J), over several starts.
#   -Run A : (saves backed up) F2 into the sub, jump to Kure, then to the sea south of Japan; kill (no EndPlay: the jump saved it)
#   -Run B : start again: back in the sub, free sailing at that point; O for the map; jump to Busan
#   -Run C : start again: the sub in Busan; an escort hunting it -> jump refused; F2 to the ship; ship jumps to Singapore
#   -Run D : start again: the cruise ship in Singapore; then the saves are put back
#   -Run E : on its own (saves backed up and put back): the cruise ship jumps to Singapore; the harbour route must be clear to leave
param([string]$Tag = "loc27a", [ValidateSet("A", "B", "C", "D", "E")][string]$Run = "A")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}${Run}_$n.png" | Out-Null }
function WaitLog($pat, $sec) { $log = "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag$Run.log"; $end = (Get-Date).AddSeconds($sec); while ((Get-Date) -lt $end) { if ((Test-Path $log) -and (Select-String -Path $log -Pattern $pat -SimpleMatch -Quiet)) { Start-Sleep -Seconds 2; return }; Start-Sleep -Milliseconds 500 } }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav", "Location.sav"
if ($Run -eq "A" -or $Run -eq "E") { foreach ($f in $saves) { if ((Test-Path "$sg\$f") -and -not (Test-Path "$sg\$f.locbak")) { Move-Item "$sg\$f" "$sg\$f.locbak" -Force } elseif (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force } } }
$cmds = @()
if ($Run -eq "A") { $cmds = @("Voyage.Later 50 Voyage.Jump Kure", "Voyage.Later 75 Voyage.Jump 33.5 138.5") }
if ($Run -eq "B") { $cmds = @("Voyage.Later 78 Voyage.Jump Busan") }
if ($Run -eq "C") { $cmds = @("Voyage.Later 45 Sub.SpawnEscort 6000 alert", "Voyage.Later 52 Voyage.Jump Kure", "Voyage.Later 75 Voyage.Jump Singapore") }
if ($Run -eq "D") { $cmds = @() }
if ($Run -eq "E") { $cmds = @("Voyage.Later 30 Voyage.Jump Singapore") }
$ec = if ($cmds.Count) { ' -ExecCmds="' + ($cmds -join ",") + '"' } else { "" }
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -CrewVoice=off' + $ec + ' -log=g_' + $Tag + $Run + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
if ($Run -eq "A") {
  At 55; Key "T"; Start-Sleep -Seconds 1; Key "T"
  At 62; Key "F2"
  At 68; Shot "0sub"
  At 80; Shot "1kure"
  At 106; Shot "2sea"
}
if ($Run -eq "B") {
  At 70; Shot "0start"
  At 80; Key "O"
  At 84; Shot "1map"
  At 90; Key "O"
  At 112; Shot "2busan"
}
if ($Run -eq "C") {
  WaitLog "Location: start in" 120; Shot "0start"
  WaitLog "Voyage.Jump Kure:" 120; Shot "1refused"
  Key "F2"
  WaitLog "Voyage.Jump Singapore:" 120; Shot "2ship"
}
if ($Run -eq "E") {
  WaitLog "Voyage.Jump Singapore:" 150; Shot "0jumped"
}
if ($Run -eq "D") {
  WaitLog "Location: start in" 120; Shot "0start"
}
if ($Run -eq "C") { Start-Sleep -Seconds 2 }
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
if ($Run -eq "D" -or $Run -eq "E") { foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.locbak") { Move-Item "$sg\$f.locbak" "$sg\$f" -Force } } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag$Run.log" -Pattern "Location:|Jump|Voyage.Jump|Submarine spawn|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
