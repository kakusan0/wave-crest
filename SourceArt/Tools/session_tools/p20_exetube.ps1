# Shipping exe test of the dived submarine: underwater look (day / night), look-up (-SubLookPitch), tube drill messages.
param([string]$Tag = "x20t", [string]$Pre = "T", [int]$Look = -999)
# -Pre: keys at the start ("T" = evening -> night, "T,T" = day). -Look: forced look-up pitch after the dive (-999 = off).
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Keys $k | Out-Null; Start-Sleep -Milliseconds 700 }
$sav = "$env:LOCALAPPDATA\MyProject\Saved\SaveGames\ShipLoadout.sav"
$had = Test-Path $sav
if ($had) { Copy-Item $sav "$sav.bak" -Force; Remove-Item $sav -Force }
$arg = "-windowed -ResX=1600 -ResY=900 -SubIgnoreFloor"
if ($Look -gt -900) { $arg += " -SubLookPitch=$Look" }
$p = Start-Process "C:\UnrealProjects\MyProject\Packaged\Windows\MyProject.exe" -ArgumentList $arg -PassThru
Start-Sleep 40
foreach ($k in ($Pre -split "," | Where-Object { $_ })) { Key $k; Start-Sleep 2 }
Start-Sleep 4
Key "F2"; Start-Sleep 5; Shot "a0"
Key "R"; Key "R"; Key "R"          # periscope -> 40 m
Start-Sleep 45; Shot "a1"
Key "1"
foreach ($t in 1..6) { Shot "b$t" }   # each shot takes ~1.5 s: flood, equalise, door, fire
foreach ($t in 1..4) { Start-Sleep 3; Shot "c$t" }
Key "C"; Start-Sleep 3; Shot "d1"     # sail cam under the sea
Key "C"; Start-Sleep 2; Key "4"
foreach ($t in 1..4) { Shot "e$t" }
Start-Sleep 20; Shot "f1"
Stop-Process $p -Force -ErrorAction SilentlyContinue
Get-Process MyProject-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep 2
if ($had) { Copy-Item "$sav.bak" $sav -Force } elseif (Test-Path $sav) { Remove-Item $sav -Force }
"exetube done"
