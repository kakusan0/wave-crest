# Installer I-0 (2026-12-06): check the renamed exe. WaveCrest.exe exists with its version info, the first start copies
# the saves from %LOCALAPPDATA%\MyProject to %LOCALAPPDATA%\WaveCrest, and the game runs (harbour, F2 submarine, O map).
# Game window shots only.
param([string]$Tag = "i0x")
$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game"
$w = "C:\UnrealProjects\MyProject\SourceArt\Tools\session_tools\wincap2.ps1"
function Shot($n) { powershell -File $w -Out "$Dir\${Tag}_$n.png" | Out-Null }
function Key($k) { powershell -File $w -Keys $k | Out-Null; Start-Sleep -Milliseconds 700 }
$exe = "C:\UnrealProjects\MyProject\Packaged\Windows\WaveCrest.exe"
$ship = "C:\UnrealProjects\MyProject\Packaged\Windows\WaveCrest\Binaries\Win64\WaveCrest-Win64-Shipping.exe"
foreach ($f in @($exe, $ship)) {
    $v = (Get-Item $f).VersionInfo
    "{0}: product '{1}' company '{2}' copyright '{3}' version {4}" -f (Split-Path $f -Leaf), $v.ProductName, $v.CompanyName, $v.LegalCopyright, $v.ProductVersion
}
$old = "$env:LOCALAPPDATA\MyProject\Saved\SaveGames"
$new = "$env:LOCALAPPDATA\WaveCrest\Saved\SaveGames"
"old saves: " + ((Get-ChildItem $old -Filter *.sav -ErrorAction SilentlyContinue | ForEach-Object Name) -join ", ")
"new saves before: " + ((Get-ChildItem $new -Filter *.sav -ErrorAction SilentlyContinue | ForEach-Object Name) -join ", ")
$p = Start-Process $exe -ArgumentList "-windowed -ResX=1600 -ResY=900" -PassThru
$t0 = Get-Date
function At($s) { $d = $s - ((Get-Date) - $t0).TotalSeconds; if ($d -gt 0) { Start-Sleep -Seconds $d } }
At 40; Shot "a"
Key "F2"; Start-Sleep 6; Shot "b"
Key "O"; Start-Sleep 3; Shot "c"
Key "O"; Start-Sleep 1
"new saves after: " + ((Get-ChildItem $new -Filter *.sav -ErrorAction SilentlyContinue | ForEach-Object Name) -join ", ")
Stop-Process $p -Force -ErrorAction SilentlyContinue
Get-Process WaveCrest-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process llama-server, whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Get-Process run -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*AivisSpeech*" } | Stop-Process -Force
"i0 exe test done"
