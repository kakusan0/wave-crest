# Reference photo downloader (Wikimedia Commons, open licenses only)
# Run: right-click > "Run with PowerShell", or in PowerShell:  .\download_reference.ps1
$ErrorActionPreference = 'Continue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$ua = 'UE-reference-downloader/1.0 (personal reference use)'
$perQuery = 6

$jobs = @(
  @{ dir = '01_hull';      q = @('cruise ship hull', 'ship hull rust streaks', 'ship hull waterline red paint') },
  @{ dir = '02_deck';      q = @('ship teak deck', 'cruise ship deck railing') },
  @{ dir = '03_calm_sea';  q = @('calm blue sea waves', 'open ocean surface') },
  @{ dir = '04_rough_sea'; q = @('rough sea whitecaps storm', 'stormy sea waves spray') },
  @{ dir = '05_wake';      q = @('ship wake', 'propeller wash wake ship stern') }
)

$log = New-Object System.Collections.ArrayList

foreach ($j in $jobs) {
  $dir = Join-Path $root $j.dir
  New-Item -ItemType Directory -Force -Path $dir | Out-Null
  foreach ($q in $j.q) {
    $url = 'https://commons.wikimedia.org/w/api.php?action=query&format=json&generator=search&gsrnamespace=6&gsrlimit=40' +
           '&gsrsearch=' + [uri]::EscapeDataString($q + ' filetype:bitmap') +
           '&prop=imageinfo&iiprop=url|size|mime|extmetadata&iiurlwidth=3000'
    try { $r = Invoke-RestMethod -Uri $url -UserAgent $ua }
    catch { Write-Warning "search failed: $q"; continue }
    if (-not $r.query) { continue }
    $count = 0
    $pages = $r.query.pages.PSObject.Properties.Value | Sort-Object index
    foreach ($p in $pages) {
      if ($count -ge $perQuery) { break }
      $ii = $p.imageinfo[0]
      if ($ii.mime -ne 'image/jpeg') { continue }
      if ($ii.width -lt 2000) { continue }
      $lic = $ii.extmetadata.LicenseShortName.value
      if ($lic -notmatch '^(CC0|CC BY|Public domain|PD)') { continue }
      $name = ($p.title -replace '^File:', '') -replace '[^\w\.\-]', '_'
      $dest = Join-Path $dir $name
      if (Test-Path $dest) { continue }
      try {
        Invoke-WebRequest -Uri $ii.thumburl -OutFile $dest -UserAgent $ua
      } catch { Write-Warning "download failed: $name"; continue }
      $author = ($ii.extmetadata.Artist.value -replace '<[^>]+>', '')
      [void]$log.Add([pscustomobject]@{
        Category = $j.dir; File = $name; License = $lic; Author = $author; Page = $ii.descriptionurl })
      Write-Host "saved $($j.dir)/$name  [$lic]"
      $count++
      Start-Sleep -Milliseconds 800
    }
  }
}
$log | Export-Csv -Path (Join-Path $root 'SOURCES.csv') -NoTypeInformation -Encoding UTF8
Write-Host "Done. $($log.Count) files. Credits are in SOURCES.csv"
