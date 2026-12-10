# Capture clean cinematic screenshots (no HUD via F3, no FPS counter, no guide lines) for itch.io store page.
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\itch"
New-Item -ItemType Directory -Force $Dir | Out-Null
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
$ue = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$uproj = '"C:\UnrealProjects\MyProject\WaveCrest.uproject"'
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
function StopUE($p) {
	Stop-Process $p -Force -ErrorAction SilentlyContinue
	Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
	Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
}

$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.itchbak" -Force } }

try {
	# --- Part 1: Cruise ship (clear bow, sunset bow, daytime storm bow & chase) ---
	$p = Start-Process $ue -ArgumentList ($uproj + ' -game -windowed -ResX=1600 -ResY=900 -nosplash -CrewVoice=off -log=g_itch1.log') -PassThru
	Start-Sleep -Seconds 52
	Key "F3"; Start-Sleep -Seconds 1             # hide all HUD
	Key "Space"; Start-Sleep -Seconds 2          # depart
	Key "W"; Start-Sleep -Milliseconds 300; Key "W"; Start-Sleep -Milliseconds 300; Key "W"  # full ahead
	Start-Sleep -Seconds 14                      # build speed & wake
	Key "B"; Start-Sleep -Seconds 3              # wave camera (bow quarter!)
	Shot "itch_01_clear_bow"
	Key "T"; Start-Sleep -Seconds 3              # sunset!
	Shot "itch_02_sunset_bow"
	Key "T"; Start-Sleep -Seconds 1; Key "T"; Start-Sleep -Seconds 2   # back to daytime
	# cycle weather Y to Storm (Clear -> Overcast -> Rain -> Fog -> Storm)
	Key "Y"; Start-Sleep -Milliseconds 500; Key "Y"; Start-Sleep -Milliseconds 500; Key "Y"; Start-Sleep -Milliseconds 500; Key "Y"
	Start-Sleep -Seconds 14                      # let storm waves & bow spray build
	Shot "itch_03_storm_bow"
	Key "B"; Start-Sleep -Milliseconds 400; Key "B"; Start-Sleep -Milliseconds 400; Key "B"; Start-Sleep -Seconds 2  # back to chase cam
	Shot "itch_04_storm_chase"
	StopUE $p

	# --- Part 2: Luxury Casino interior (37 NPCs, 5 playable games, clean F3) ---
	$p = Start-Process $ue -ArgumentList ($uproj + ' -game -windowed -ResX=1600 -ResY=900 -nosplash -CrewVoice=off -ExecCmds="Walk.Start -2900:-400:0" -log=g_itch2.log') -PassThru
	Start-Sleep -Seconds 50
	Key "V"; Start-Sleep -Seconds 6              # enter walk mode in casino
	Key "F3"; Start-Sleep -Seconds 2             # hide all HUD
	Shot "itch_05_casino_wide"
	# walk slightly forward/right for closer table view
	for ($i = 0; $i -lt 5; $i++) { Key "W"; Start-Sleep -Milliseconds 250 }
	Start-Sleep -Seconds 2
	Shot "itch_06_casino_tables"
	StopUE $p

	# --- Part 3: Nuclear Submarine SSN-01 (escort destroyer + underwater dive, clean F3 + N) ---
	$p = Start-Process $ue -ArgumentList ($uproj + ' -game -windowed -ResX=1600 -ResY=900 -nosplash -SubStart -CrewVoice=off -ExecCmds="Sub.IgnoreFloor 1,Voyage.Later 12 Sub.SpawnEscort 700" -log=g_itch3.log') -PassThru
	Start-Sleep -Seconds 50
	Key "F3"; Start-Sleep -Seconds 1             # hide HUD
	Key "N"; Start-Sleep -Seconds 1              # hide 3D guide lines
	Key "T"; Start-Sleep -Seconds 1; Key "T"; Start-Sleep -Seconds 2   # daytime
	Shot "itch_07_sub_escort"
	Key "W"; Start-Sleep -Milliseconds 300; Key "W"; Start-Sleep -Milliseconds 300; Key "W"  # full ahead
	Key "R"; Start-Sleep -Milliseconds 300; Key "R"; Start-Sleep -Milliseconds 300; Key "R"  # dive to 80 m
	Start-Sleep -Seconds 20
	Shot "itch_08_sub_underwater"
	Key "R"; Start-Sleep -Milliseconds 300; Key "R"  # deeper (250 m)
	Start-Sleep -Seconds 16
	Shot "itch_09_sub_deep"
	StopUE $p
}
finally {
	foreach ($f in $saves) {
		if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }
		if (Test-Path "$sg\$f.itchbak") { Move-Item "$sg\$f.itchbak" "$sg\$f" -Force }
	}
}
Get-ChildItem $Dir -Filter "*.png" | Select-Object Name, @{N='KB';E={[math]::Round($_.Length/1KB,0)}}
"done"
