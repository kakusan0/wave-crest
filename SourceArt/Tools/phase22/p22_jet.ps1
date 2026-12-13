param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Tag='jetFlight',[switch]$Sea,[switch]$Cockpit,[switch]$Circuit)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../../..").Path
$cap="$root/SourceArt/Tools/session_tools/wincap2.ps1"
$dir="$root/Saved/Shots/game"
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$name="g_${Tag}_$(Get-Date -Format yyyyMMdd_HHmmss).log"
$log="$root/Saved/Logs/$name"
$editor='C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$extra=if ($Sea) { '-ExecCmds="Voyage.Plan Yokosuka Busan,Voyage.Later 12 Voyage.Depart"' } else { '' }
if ($Circuit) { $extra+=' -JetCircuitTest' }
if ($Cockpit -and !$Sea) { $extra+=' -JetObstacleTest' }
if ($env:P22_VSM_DIAG -and !$Sea) { $extra+=' -ExecCmds="r.Shadow.Virtual.NonNanite.NumPageAreaDiagSlots -1,r.Shadow.Virtual.NonNanite.LargeInstancePageAreaThreshold 250"' }
$p=Start-Process $editor -PassThru -ArgumentList "`"$root/WaveCrest.uproject`" -game -windowed -ResX=1600 -ResY=900 -nosplash -CrewVoice=off -log=$name $extra"
function Wait-JetEvent([string]$Pattern,[int]$Seconds=12) {
    $end=(Get-Date).AddSeconds($Seconds)
    do {
        if ($p.HasExited) { throw "Editor exited. See $log" }
        if ((Test-Path $log) -and (Select-String -Path $log -Pattern 'JetCircuit: FAIL|JetPawn: .*crash=1|Fatal error|Ensure condition failed|Assertion failed|LogWindows: Error|Non-Nanite Marking Job Queue overflow|missing usage flag Nanite|Jet obstacles unavailable' -Quiet)) { throw "Game error in $log" }
        if ((Test-Path $log) -and (Select-String -Path $log -Pattern $Pattern -Quiet)) { return }
        Start-Sleep -Milliseconds 400
    } while ((Get-Date) -lt $end)
    throw "Missing $Pattern in $log"
}
function Invoke-JetInput([string]$Keys,[string]$Shot) {
    if ($p.HasExited) { throw 'Editor exited' }
    $argsList=@('-ProcessId',$p.Id)
    if ($Keys) { $argsList+=@('-Keys',$Keys) }
    if ($Shot) { $argsList+=@('-Out',"$dir/${Tag}_$Shot.png") }
    powershell -NoProfile -File $cap @argsList
    if ($LASTEXITCODE) { throw "Window input failed: $Keys" }
}
try {
    Wait-JetEvent 'Bringing World .* up for play' 240
    Start-Sleep -Seconds 12
    if ($Cockpit) {
        Invoke-JetInput 'T,F4,F1,C' 'night'
        Wait-JetEvent 'JetPawn: deck ready, parts=39'
        if (!$Sea) { Wait-JetEvent 'Jet obstacles: land=1 bridge=1 wing=1 clear=1' }
        Wait-JetEvent 'JetPawn: view=cockpit'
        Invoke-JetInput 'H' 'clear'
        Invoke-JetInput 'T,H,Down:4200' 'day'
        Wait-JetEvent 'JetPawn: grounded=0 crash=0'
        Invoke-JetInput 'Up:7500' 'land'
        Wait-JetEvent 'JetPawn: grounded=1 crash=0'
        Invoke-JetInput 'F4' 'returned'
        Wait-JetEvent 'JetPawn: returned to ship'
        return
    }
    if ($Sea) { Start-Sleep -Seconds 15 }
    Invoke-JetInput 'T,T,F4' 'guide'
    Wait-JetEvent 'JetPawn: deck ready'
    if ($Sea) { Wait-JetEvent 'deck speed=7\.7' 2 }
    Invoke-JetInput 'F1' 'deck'
    Invoke-JetInput 'Down:5500' 'rise'
    Wait-JetEvent 'JetPawn: grounded=0 crash=0'
    Invoke-JetInput 'C' 'hover'
    Invoke-JetInput 'Up:8500' 'land'
    Wait-JetEvent 'JetPawn: grounded=1 crash=0'
    Invoke-JetInput 'F4' 'return'
    Wait-JetEvent 'JetPawn: returned to ship'
    Invoke-JetInput 'F4,C' 'cockpit'
    if (@(Select-String -Path $log -Pattern 'JetPawn: view=cockpit').Count -lt 2) { throw 'Second cockpit view missing' }
    Invoke-JetInput 'K' 'rings'
    Invoke-JetInput 'W:3900'
    Start-Sleep -Seconds 3
    Invoke-JetInput 'Down:10000' 'climb'
    if (@(Select-String -Path $log -Pattern 'JetPawn: grounded=0 crash=0').Count -lt 2) { throw 'Second takeoff missing' }
    Invoke-JetInput 'Right:1300' 'bank'
    Invoke-JetInput 'C,C' 'air'
    Wait-JetEvent 'JetRings: gate=3 score=[1-9]' 25
    Invoke-JetInput 'G,V,Down:700'
    Wait-JetEvent 'JetPawn: mode=cruise'
    Start-Sleep -Seconds 3
    Invoke-JetInput '' 'cruise'
    Invoke-JetInput 'V,C'
    Wait-JetEvent 'JetPawn: mode=STOVL'
    Start-Sleep -Seconds 5
    Invoke-JetInput '' 'convert'
    if ($Circuit) {
        Invoke-JetInput 'G' 'inbound'
        Wait-JetEvent 'JetCircuit: hover over deck' 270
        Invoke-JetInput '' 'overdeck'
        Wait-JetEvent 'JetCircuit: PASS' 45
        Invoke-JetInput '' 'touchdown'
        Invoke-JetInput 'F4' 'finished'
        if (@(Select-String -Path $log -Pattern 'JetPawn: returned to ship').Count -lt 2) { throw 'Final return missing' }
    }
    if (Select-String -Path $log -Pattern 'crash=1|Fatal error|Ensure condition failed|Assertion failed|LogWindows: Error|Set new viewmode: (Wireframe|Lit_DetailLighting)' -Quiet) { throw "Check $log" }
} finally {
    if (!$p.HasExited) { Stop-Process -Id $p.Id -Force; $p.WaitForExit() }
    if (Test-Path $log) { Select-String -Path $log -Pattern 'JetPawn:' }
    Write-Output $log
}
