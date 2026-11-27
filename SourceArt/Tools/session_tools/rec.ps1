param([string]$Dir, [string]$Plan)
# Records the game window (PrintWindow, window only) to numbered JPEGs while sending keys at planned times.
# Plan: "secs:keys;secs:keys;...;END:secs"  e.g. "0:;15:B;27:B;40:B;52:C;END:60"
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class W {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint c, uint t);
  public struct RECT { public int L, T, R, B; }
}
"@
$p = Get-Process | Where-Object { $_.ProcessName -eq "MyProject-Win64-Shipping" } | Select-Object -First 1
if (-not $p) { "no game"; exit 1 }
$h = $p.MainWindowHandle
New-Item -ItemType Directory -Force $Dir | Out-Null
$codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq "image/jpeg" }
$ep = New-Object System.Drawing.Imaging.EncoderParameters 1
$ep.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter ([System.Drawing.Imaging.Encoder]::Quality), 92L
$events = @(); $endAt = 60
foreach ($e in ($Plan -split ";")) {
  $kv = $e -split ":", 2
  if ($kv[0] -eq "END") { $endAt = [double]$kv[1] } else { $events += ,@([double]$kv[0], $kv[1]) }
}
function Send-Key($k) {
  $vk = switch ($k) { "Space" { 0x20 } "Enter" { 0x0D } "F1" { 0x70 } default { [int][char]$k.ToUpper() } }
  $sc = [W]::MapVirtualKey($vk, 0)
  [W]::PostMessage($h, 0x100, [IntPtr]$vk, [IntPtr](1 -bor ($sc -shl 16))) | Out-Null
  Start-Sleep -Milliseconds 60
  [W]::PostMessage($h, 0x101, [IntPtr]$vk, [IntPtr](1 -bor ($sc -shl 16) -bor (0xC0000000 -as [long]))) | Out-Null
}
$r = New-Object W+RECT; [W]::GetClientRect($h, [ref]$r) | Out-Null
$bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$sw = [System.Diagnostics.Stopwatch]::StartNew()
$n = 0; $next = 0
while ($sw.Elapsed.TotalSeconds -lt $endAt) {
  $t = $sw.Elapsed.TotalSeconds
  while ($next -lt $events.Count -and $events[$next][0] -le $t) {
    foreach ($k in ($events[$next][1] -split "," | Where-Object { $_ })) { Send-Key $k }
    $next++
  }
  $dc = $g.GetHdc(); [W]::PrintWindow($h, $dc, 3) | Out-Null; $g.ReleaseHdc($dc)
  $bmp.Save((Join-Path $Dir ("f{0:D5}.jpg" -f $n)), $codec, $ep)
  $n++
}
"frames $n in $([math]::Round($sw.Elapsed.TotalSeconds,1)) s = $([math]::Round($n / $sw.Elapsed.TotalSeconds,1)) fps"
