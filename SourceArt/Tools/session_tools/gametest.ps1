# Editor "-game" run (uncooked, no packaging) -> game-window-only screenshots.
# Usage: gametest.ps1 -Tag name [-Exec "r.X 0"] [-Shots "keys1|keys2|..."] [-Wait 75]
# Each entry of -Shots is a key list for wincap2.ps1 (sent, then 4 s later a shot <Tag>_<n>.png). Do not use F1 (editor wireframe).
param([string]$Tag, [string]$Exec = "", [string]$Shots = "", [int]$Wait = 75, [string]$Dir = "C:\UnrealProjects\MyProject\Saved\Shots\game")
New-Item -ItemType Directory -Force $Dir | Out-Null
$w = Join-Path $PSScriptRoot "wincap2.ps1"
$a = '"C:\UnrealProjects\MyProject\MyProject.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -walkfps -log=g_' + $Tag + '.log'
if ($Exec) { $a += ' -ExecCmds="' + $Exec + '"' }
$p = Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
Start-Sleep $Wait
if ($p.HasExited) { "game exited early: $($p.ExitCode)"; exit 1 }
powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_0.png"
$i = 1
foreach ($k in ($Shots -split "\|" | Where-Object { $_ })) {
  foreach ($kk in ($k -split ",")) { powershell -File $w -Proc UnrealEditor -Keys $kk | Out-Null; Start-Sleep -Milliseconds 400 }
  Start-Sleep 10
  powershell -File $w -Proc UnrealEditor -Out "$Dir\${Tag}_$i.png"
  $i++
}
Stop-Process $p -Force
