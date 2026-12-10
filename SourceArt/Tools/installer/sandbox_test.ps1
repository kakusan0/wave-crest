# Installer / Portable clean-Windows test in Windows Sandbox (thrown away when it closes).
# Needs the Windows feature "Windows Sandbox" (Containers-DisposableClientVM) turned on once by an admin.
#   powershell -File SourceArt/Tools/installer/sandbox_test.ps1 [-Tag sb1] [-Type portable|game|full] [-Gpu] [-MapCrewPack] [-GameArgs "-warp"]
# The sandbox sees Packaged\Windows (portable), Packaged\Installer, and session_tools read-only and writes its results
# (log, shots, game logs) to Saved\Shots\sandbox\<Tag>. It runs sandbox_inner.ps1 at logon; this script waits for done.txt, then closes it.
param([string]$Tag = "sb1", [ValidateSet("portable", "game", "full")][string]$Type = "portable", [switch]$Gpu, [switch]$MapCrewPack, [int]$TimeoutMin = 20, [string]$GameArgs = "")
$Root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$out = "$Root\Saved\Shots\sandbox\$Tag"
New-Item -ItemType Directory -Force $out | Out-Null
Remove-Item "$out\*" -Force -ErrorAction SilentlyContinue
$wsb = "$out\test.wsb"
$crewMap = ""
if ($MapCrewPack -and (Test-Path "D:\CrewAIPack")) {
  $crewMap = "`n    <MappedFolder><HostFolder>D:\CrewAIPack</HostFolder><SandboxFolder>C:\Test\crewpack</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>"
}
@"
<Configuration>
  <vGPU>$(if ($Gpu) { 'Enable' } else { 'Disable' })</vGPU>
  <Networking>Enable</Networking>
  <MemoryInMB>8192</MemoryInMB>
  <MappedFolders>
    <MappedFolder><HostFolder>$Root\Packaged\Windows</HostFolder><SandboxFolder>C:\Test\portable</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$Root\Packaged\Installer</HostFolder><SandboxFolder>C:\Test\installer</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$Root\SourceArt\Tools\session_tools</HostFolder><SandboxFolder>C:\Test\tools</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$PSScriptRoot</HostFolder><SandboxFolder>C:\Test\scripts</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>$crewMap
    <MappedFolder><HostFolder>$out</HostFolder><SandboxFolder>C:\Test\out</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder>
  </MappedFolders>
  <LogonCommand><Command>powershell -ExecutionPolicy Bypass -File C:\Test\scripts\sandbox_inner.ps1 -Type $Type$(if ($GameArgs) { " -GameArgs `" $GameArgs`"" })</Command></LogonCommand>
</Configuration>
"@ | Set-Content -Encoding UTF8 $wsb
"sandbox config: $wsb"
# Starting a sandbox while the previous one is still shutting down (its vmmem process) fails: wait for it to go.
$wait = (Get-Date).AddMinutes(3)
while ((Get-Process vmmemWindowsSandbox, WindowsSandboxRemoteSession -ErrorAction SilentlyContinue) -and (Get-Date) -lt $wait) { Start-Sleep 5 }
Start-Process "$env:windir\System32\WindowsSandbox.exe" -ArgumentList "`"$wsb`""
$deadline = (Get-Date).AddMinutes($TimeoutMin)
$started = (Get-Date)
while (-not (Test-Path "$out\done.txt") -and (Get-Date) -lt $deadline) {
  Start-Sleep 5
  # the sandbox window went away (it failed to start, or logged off) before the test finished
  if (((Get-Date) - $started).TotalSeconds -gt 60 -and -not (Get-Process WindowsSandboxRemoteSession -ErrorAction SilentlyContinue)) { "sandbox closed before the test finished"; break }
  if (((Get-Date) - $started).TotalMinutes -gt 6 -and -not (Test-Path "$out\inner_log.txt")) { "the test inside the sandbox did not start (no inner_log.txt after 6 min)"; break }
}
if (Test-Path "$out\done.txt") { "finished" } elseif ((Get-Date) -ge $deadline) { "timed out after $TimeoutMin min" }
Get-Content -Encoding UTF8 "$out\inner_log.txt" -ErrorAction SilentlyContinue | Where-Object { $_ -notmatch '^\*{5,}|^(Windows PowerShell|Start time|Username|RunAs|Configuration|Machine|Host Application|Process ID|PSVersion|PSEdition|PSCompatible|BuildVersion|CLRVersion|WSManStack|PSRemoting|Serialization|End time|Transcript)' }
Get-Process WindowsSandbox*, WindowsSandboxRemoteSession, WindowsSandboxServer -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
