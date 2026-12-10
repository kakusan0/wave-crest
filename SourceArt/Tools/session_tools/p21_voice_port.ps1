# Verify voice destination routing without opening the world map (submarine Crew.Say + cruise ship Voyage.Voice).
param([string]$Tag = "vport1")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
$ue = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$uproj = '"C:\UnrealProjects\MyProject\WaveCrest.uproject"'
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.vpbak" -Force } }
try {
	$args2 = $uproj + ' -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -CrewVoice=off -ExecCmds="Voyage.Later 12 Crew.Say シンガポールへ航海,Voyage.Later 22 Voyage.Voice 釜山に向かえ" -log=g_' + $Tag + '.log'
	$p = Start-Process $ue -ArgumentList $args2 -PassThru
	Start-Sleep -Seconds 68
	powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_0sub.png" | Out-Null
	Stop-Process $p -Force -ErrorAction SilentlyContinue
	Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
	Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
} finally {
	foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.vpbak") { Move-Item "$sg\$f.vpbak" "$sg\$f" -Force } }
}
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "Crew:|ShipVoicePort:|Voyage:|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(170, $_.Line.Length)) }
"done"
