# Shipping exe look test (clear day, harbour): watch camera on targets, torpedo column + break, missile launch / fireball / fire, wake.
param([string]$Tag = "p20xf", [int]$Watch = 350, [string]$Pre = "T,T", [switch]$ShipCam)
# -Pre: keys pressed at the start (default T,T = evening -> night -> day; "T" = night; "Y,Y,Y,Y,T,T" = storm by day).
# -ShipCam: before F2, shoot the cruise ship with the wave camera (B: bow, stern, side).
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Keys $k | Out-Null; Start-Sleep -Milliseconds 700 }
$sav = "$env:LOCALAPPDATA\MyProject\Saved\SaveGames\ShipLoadout.sav"
$had = Test-Path $sav
if ($had) { Copy-Item $sav "$sav.bak" -Force; Remove-Item $sav -Force }
$p = Start-Process "C:\UnrealProjects\MyProject\Packaged\Windows\MyProject.exe" -ArgumentList "-windowed -ResX=1600 -ResY=900 -SubWatch=$Watch" -PassThru
Start-Sleep 40
foreach ($k in ($Pre -split "," | Where-Object { $_ })) { Key $k; Start-Sleep 2 }
Start-Sleep 4
if ($ShipCam) { Key "W"; Key "W"; Start-Sleep 6; foreach ($i in 1..3) { Key "B"; Start-Sleep 4; Shot "s$i" }; Key "B"; Key "S"; Key "S"; Start-Sleep 2 }
Key "F2"; Start-Sleep 4; Shot "a0"
Key "C"; Start-Sleep 2; Shot "a2"; Key "C"; Start-Sleep 1     # sail-top look at the hull, then chase
powershell -File $w -Keys "1" -Out "$Dir\${Tag}_a1a.png" | Out-Null; Shot "a1b"; Shot "a1"   # tube door opening (weapon camera under the sea)
foreach ($t in 1..20) { Start-Sleep 2; Shot "b$t" }          # torpedo run, column, break
Key "C"; Start-Sleep 1; Key "C"; Start-Sleep 1
Key "P"; Start-Sleep 2; Key "Tab"; Start-Sleep 1
Key "2"; Start-Sleep 1; Shot "c1"; Start-Sleep 1.5; Shot "c2"; Start-Sleep 1.5; Shot "c3"
foreach ($t in 4..16) { Start-Sleep 2; Shot "c$t" }
Key "C"; Start-Sleep 1; Key "C"; Start-Sleep 1
foreach ($k in 1..3) { Key "W" }
Start-Sleep 20; Shot "d1"; Start-Sleep 10; Shot "d2"
Stop-Process $p -Force -ErrorAction SilentlyContinue
Get-Process MyProject-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep 2
if ($had) { Copy-Item "$sav.bak" $sav -Force } elseif (Test-Path $sav) { Remove-Item $sav -Force }
"exefx done"
