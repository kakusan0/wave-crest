# Run the staged launcher, identify its own Shipping child and capture only its game window.
param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Tag='jetShipping')
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../../..").Path
$base="$root\Packaged\Windows"
$binary=(Resolve-Path "$base\WaveCrest\Binaries\Win64\WaveCrest-Win64-Shipping.exe").Path
$cap="$root\SourceArt\Tools\session_tools\wincap2.ps1"
$shots="$root\Saved\Shots\game"
New-Item -ItemType Directory -Force -Path $shots | Out-Null
$watch=[Diagnostics.Stopwatch]::StartNew()
$launcher=Start-Process "$base\WaveCrest.exe" -ArgumentList '-windowed -ResX=1600 -ResY=900 -CrewVoice=off' -PassThru
$game=$null
try {
    do {
        $child=Get-CimInstance Win32_Process -Filter "ParentProcessId=$($launcher.Id) AND Name='WaveCrest-Win64-Shipping.exe'" |
            Where-Object { $_.ExecutablePath -eq $binary } | Select-Object -First 1
        if ($child) { $game=Get-Process -Id $child.ProcessId; break }
        Start-Sleep -Milliseconds 500
    } while ($watch.Elapsed.TotalSeconds -lt 30)
    if (!$game) { throw 'No matching game process for this launcher' }
    Start-Sleep -Seconds 42
    $game.Refresh()
    if ($game.HasExited -or !$game.Responding) { throw 'Shipping did not respond after 42 s' }
    Write-Output "Shipping running after 42 seconds, PID $($game.Id)"
    foreach ($step in @(@('T,T,F4','deck'),@('F1,C','cockpit'),@('K','rings'),@('F4','ship'))) {
        powershell -NoProfile -File $cap -ProcessId $game.Id -Keys $step[0] -Out "$shots\${Tag}_$($step[1]).png"
        if ($LASTEXITCODE -or $game.HasExited) { throw "Shipping window failed at $($step[1])" }
    }
} finally {
    if ($game -and !$game.HasExited) {
        [void]$game.CloseMainWindow()
        if (!$game.WaitForExit(15000)) { $game.Kill(); $game.WaitForExit() }
    }
    if (!$launcher.HasExited -and !$launcher.WaitForExit(10000)) { $launcher.Kill() }
}
