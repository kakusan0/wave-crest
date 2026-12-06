# Shipping exe test (12-06 night): the submarine at night goes deep (outline of the hull in the dark sea), sails out of
# port with no voyage (free sailing), and the world map zooms with + / -. Keys only (no console in Shipping); game window
# shots only. Saves are set aside and put back afterwards; the crew's servers are stopped after.
param([string]$Tag = "x21free")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Keys $k | Out-Null; Start-Sleep -Milliseconds 700 }
$sg = "$env:LOCALAPPDATA\MyProject\Saved\SaveGames"
$saves = @("ShipLoadout.sav", "SubHome.sav", "Voyage.sav")
foreach ($s in $saves) { if (Test-Path "$sg\$s") { Move-Item "$sg\$s" "$sg\$s.x21" -Force } }
$p = Start-Process "C:\UnrealProjects\MyProject\Packaged\Windows\MyProject.exe" -ArgumentList "-windowed -ResX=1600 -ResY=900 -SubIgnoreFloor" -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 40
Key "T"; Start-Sleep 2          # evening -> night
Key "F2"; Start-Sleep 6; Shot "a"
Key "F1"                        # the key guide off (it covers the view)
foreach ($i in 1..4) { Key "W" }
foreach ($i in 1..7) { Key "R" }   # down to 350 m (the harbour floor ignored)
At 150; Shot "b"
At 230; Shot "c"
At 420; Shot "d"                # free sailing by now (2 km out of port)
Key "O"; Start-Sleep 3; Shot "m1"
foreach ($i in 1..4) { Key "Equals" }
Start-Sleep 1; Shot "m2"
foreach ($i in 1..2) { Key "Hyphen" }
Start-Sleep 1; Shot "m3"
Key "O"; Start-Sleep 2; Shot "e"
Stop-Process $p -Force -ErrorAction SilentlyContinue
Get-Process MyProject-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server, whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process run -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*AivisSpeech*" } | Stop-Process -Force
Start-Sleep 2
foreach ($s in $saves) {
    if (Test-Path "$sg\$s") { Remove-Item "$sg\$s" -Force }
    if (Test-Path "$sg\$s.x21") { Move-Item "$sg\$s.x21" "$sg\$s" -Force }
}
"exefree done"
