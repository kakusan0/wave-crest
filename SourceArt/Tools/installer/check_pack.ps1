# Installer I-c: check that every AI crew pack download in crew_pack.isi is still served, with the size Setup expects.
# Asks each server for the first byte only (Range: bytes=0-0) and reads the total size from Content-Range, so
# nothing large is downloaded. Run before each release:
#   powershell -File SourceArt/Tools/installer/check_pack.ps1
param([string]$List = "$PSScriptRoot\crew_pack.isi")
$bad = 0
foreach ($line in Get-Content $List -Encoding UTF8) {
    if ($line -notmatch '^Source: "([^"]+)"; DestName: "([^"]+)".*ExternalSize: ([0-9_]+)') { continue }
    $url = $Matches[1]; $name = $Matches[2]; $want = [int64]($Matches[3] -replace '_', '')
    $hdr = & curl.exe -sSL -r 0-0 -o NUL -D - --max-time 60 $url 2>&1
    $code = ($hdr | Select-String '^HTTP/\S+ (\d+)' | Select-Object -Last 1).Matches.Groups[1].Value
    $range = ($hdr | Select-String '(?i)^content-range: bytes \d+-\d+/(\d+)' | Select-Object -Last 1)
    $got = if ($range) { [int64]$range.Matches.Groups[1].Value } else { -1 }
    $ok = ($code -eq '206' -or $code -eq '200') -and $got -eq $want
    if (-not $ok) { $bad++ }
    "{0,-4} {1,-46} HTTP {2}  {3,14:N0} / expected {4,14:N0}" -f ($(if ($ok) { 'ok' } else { 'BAD' })), $name, $code, $got, $want
}
if ($bad) { "$bad download(s) changed or unreachable"; exit 1 } else { "all downloads OK" }
