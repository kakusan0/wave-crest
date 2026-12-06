# Shipping exe test of Phase 20h: the submarine at its home port (moored boats along the quay) and the submarine's world map.
param([string]$Tag = "x20h", [string]$Pre = "T,T")
# -Pre: keys at the start ("T,T" = day). Saves (ShipLoadout / SubHome) are set aside and put back afterwards.
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Keys $k | Out-Null; Start-Sleep -Milliseconds 700 }
$sg = "$env:LOCALAPPDATA\WaveCrest\Saved\SaveGames"
$saves = @("ShipLoadout.sav", "SubHome.sav")
foreach ($s in $saves) { if (Test-Path "$sg\$s") { Move-Item "$sg\$s" "$sg\$s.x20h" -Force } }
$p = Start-Process "C:\UnrealProjects\MyProject\Packaged\Windows\WaveCrest.exe" -ArgumentList "-windowed -ResX=1600 -ResY=900" -PassThru
Start-Sleep 40
foreach ($k in ($Pre -split "," | Where-Object { $_ })) { Key $k; Start-Sleep 2 }
Start-Sleep 4
Key "F2"; Start-Sleep 5; Shot "a0"
Key "C"; Start-Sleep 3; Shot "a1"      # sail cam: the quay and the moored boats
Key "C"; Start-Sleep 2
Key "O"; Start-Sleep 3; Shot "m1"      # the submarine's world map
Key "H"; Start-Sleep 2; Shot "m2"
Key "O"; Start-Sleep 2; Shot "z1"
Stop-Process $p -Force -ErrorAction SilentlyContinue
Get-Process WaveCrest-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep 2
foreach ($s in $saves) {
    if (Test-Path "$sg\$s") { Remove-Item "$sg\$s" -Force }
    if (Test-Path "$sg\$s.x20h") { Move-Item "$sg\$s.x20h" "$sg\$s" -Force }
}
"exehome done"
