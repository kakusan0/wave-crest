# v0.31 set course (設定針路) - editor -game, Crew.Say in place of the voice:
#   -Mode route  : XO mode, Yokosuka -> Busan at sea. The helmsman takes the set course by himself, 「針路 000」 turns
#                  away on the rudder, 「設定針路に戻せ」 turns back (readback with the rudder, then 「よーそろ」), the map (O)
#   -Mode captain: captain mode, an escort 16 km off -> TMA legs off the route, then back to the set course
#   -Mode task   : XO mode, the patrol takes the boat off the set course, 「帰港」 brings it back on (readback)
#   -Mode multi  : in port, 「S1 と S3 に魚雷 1 本ずつ発射」 then 「S2 に魚雷 2 本」 (several targets in one order, the tube queue)
#   -Mode mapwarp: free sailing, the set point round the Izu peninsula, then the world map's x100 along the way (v0.31.2)
#   -Mode transit: the AI captain on the way out of Tokyo Bay to Busan: on the surface by the coast, keeping clear of ships (v0.32)
#   -Mode xo: the XO mode (no captain) out of Tokyo Bay, the helmsman keeping the set course on the surface: keeps clear of a ship ahead (v0.33)
#   -Mode opensea: the AI captain to a point 60 km off in open water far from land: dives (v0.32)
#   -Mode land   : free sailing in Sagami Bay, the set point in Suruga Bay (round the Izu peninsula), then a point on land
#   -Mode mark   : free sailing at sea (Voyage.Jump), a point set 4 km off (Voyage.Mark) -> course to it, time warp x8, reached
param([string]$Tag = "sc31a", [ValidateSet("route", "captain", "mark", "task", "multi", "land", "mapwarp", "transit", "opensea", "xo")][string]$Mode = "route", [int]$EndReal = 200)
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Proc UnrealEditor -Keys $k | Out-Null }
$sg = "C:\UnrealProjects\MyProject\Saved\SaveGames"
$saves = "ShipLoadout.sav", "Voyage.sav", "SubHome.sav", "Casino.sav", "Location.sav"
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Move-Item "$sg\$f" "$sg\$f.scbak" -Force } }
$cmds = @("Sub.NoPatrol 1")
switch ($Mode) {
	"route"   { $cmds += @("Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 25 Crew.Say 前進半速",
	                       "Voyage.Later 75 Crew.Say 針路 000", "Voyage.Later 120 Crew.Say 設定針路に戻せ", "Voyage.Later 165 Crew.Say 針路 090 に設定") }
	"captain" { $cmds += @("Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 40 Crew.Mode captain", "Voyage.Later 80 Sub.SpawnEscort 16000") }
	"task"    { $cmds += @("Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 25 Crew.Say 前進全速",
	                       "Voyage.Later 60 Crew.Say 哨戒", "Voyage.Later 150 Crew.Say 帰港") }
	"land"    { $cmds += @("Voyage.Later 15 Voyage.Jump 35.1 139.4", "Voyage.Later 25 Crew.Say 前進全速", "Voyage.Later 35 Voyage.Mark 34.9 138.6",
	                       "Voyage.Later 140 Voyage.Mark 34.95 138.95") }
	"mapwarp" { $cmds += @("Voyage.Later 15 Voyage.Jump 35.1 139.4", "Voyage.Later 25 Crew.Say 前進全速", "Voyage.Later 35 Voyage.Mark 34.9 138.6",
	                       "Voyage.Later 100 Voyage.Status") }
	"transit" { $cmds += @("Sub.NoPatrol 1", "Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 30 Crew.Mode captain", "Voyage.Later 90 Sub.SpawnShip 5000 0 180 12") }
	"xo" { $cmds += @("Sub.NoPatrol 1", "Voyage.Plan Yokosuka Busan", "Voyage.Later 15 Voyage.Depart", "Voyage.Later 25 Crew.Say 前進全速", "Voyage.Later 90 Sub.SpawnShip 5000 0 180 12") }
	"opensea" { $cmds += @("Sub.NoPatrol 1", "Voyage.Later 15 Voyage.Jump 31.0 142.5", "Voyage.Later 30 Voyage.Mark rel 60 200", "Voyage.Later 40 Crew.Mode captain") }
	"multi"   { $cmds += @("Voyage.Later 60 Crew.Say S1 と S3 に魚雷 1 本ずつ発射", "Voyage.Later 110 Crew.Say S2 に魚雷 2 本") }
	"mark"    { $cmds += @("Voyage.Later 15 Voyage.Jump 33.5 138.5", "Voyage.Later 25 Crew.Say 前進半速", "Voyage.Later 35 Voyage.Mark rel 2.5 120",
	                       "Voyage.Later 50 Crew.Say 状況報告") }
}
$args2 = '"C:\UnrealProjects\MyProject\WaveCrest.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -SubStart -CrewVoice=off -ExecCmds="' + ($cmds -join ",") + '" -log=g_' + $Tag + '.log'
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args2 -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 55; Key "T"; Start-Sleep -Seconds 1; Key "T"
switch ($Mode) {
	"route" {
		At 70; Shot "0course"
		At 92; Shot "1turnaway"
		At 128; Shot "2back"
		At 150; Key "O"; Start-Sleep -Seconds 3; Shot "3map"; Key "Home"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 2; Shot "4mapzoom"; Key "O"
		At 175; Shot "5end"
	}
	"captain" {
		At 95; Key "9"; Start-Sleep -Seconds 1; Key "9"; Start-Sleep -Seconds 1; Key "9"
		At ($EndReal - 40); Shot "1mid"
		At $EndReal; Key "9"; Start-Sleep -Seconds 4; Shot "2end"
	}
	"task" {
		At 140; Shot "1patrol"
		At 190; Shot "2back"
	}
	"mapwarp" {
		At 60; Key "O"; Start-Sleep -Seconds 4; Key "Home"; Start-Sleep -Seconds 2; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 2; Shot "0map"
		Key "4"; Start-Sleep -Seconds 2; Shot "1warp"; Start-Sleep -Seconds 8; Shot "2near"; Key "O"
		At 110; Shot "3after"; Key "9"; Start-Sleep -Seconds 1; Key "9"; Start-Sleep -Seconds 1; Key "9"
		At 150; Shot "4helm"
	}
	"transit" {
		At 70; Shot "0start"
		At 130; Shot "1mid"
		At ($EndReal - 10); Shot "2end"
	}
	"xo" {
		At 70; Shot "0start"
		At 130; Shot "1mid"
		At ($EndReal - 10); Shot "2end"
	}
	"opensea" {
		At 70; Shot "0start"
		At ($EndReal - 10); Shot "1end"
	}
	"land" {
		At 60; Key "O"; Start-Sleep -Seconds 4; Key "Home"; Start-Sleep -Seconds 2; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 2; Shot "0map"; Key "O"
		At 72; Key "9"; Start-Sleep -Seconds 1; Key "9"; Start-Sleep -Seconds 1; Key "9"
		At 130; Shot "1sail"
		At 165; Key "O"; Start-Sleep -Seconds 4; Key "Home"; Start-Sleep -Seconds 2; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 2; Shot "2mapland"; Key "O"
	}
	"multi" {
		At 66; Shot "0order"
		At 75; Shot "1second"
		At 95; Shot "2hits"
		At 122; Shot "3two"
	}
	"mark" {
		At 45; Shot "0mark"
		At 60; Key "O"; Start-Sleep -Seconds 3; Key "Home"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 1; Key "PageUp"; Start-Sleep -Seconds 2; Shot "1map"; Key "O"
		At 70; Key "9"; Start-Sleep -Seconds 1; Key "9"; Start-Sleep -Seconds 1; Key "9"
		At ($EndReal - 20); Shot "2end"
	}
}
At $EndReal
Stop-Process $p -Force; Wait-Process -Id $p.Id -Timeout 30 -ErrorAction SilentlyContinue
Get-Process CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $saves) { if (Test-Path "$sg\$f") { Remove-Item "$sg\$f" -Force }; if (Test-Path "$sg\$f.scbak") { Move-Item "$sg\$f.scbak" "$sg\$f" -Force } }
Select-String -Path "C:\UnrealProjects\MyProject\Saved\Logs\g_$Tag.log" -Pattern "SubSpawnShip|SubTransit|SubAvoid|warp back|SubWarp|way to the set point|planning the way|SubFire|SubHit|水雷員|SubCourse|操舵員|副長|艦長（AI）|SubTma: captain|Voyage.Mark|Voyage.Jump|sea mark|Crew: task|Assertion|LogWindows: Error" -Encoding UTF8 | ForEach-Object { ($_.Line).Substring(0, [Math]::Min(220, $_.Line.Length)) }
"done"
