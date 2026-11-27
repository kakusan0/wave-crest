param([string]$Out, [string]$Keys = "")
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
if (-not $p) { "no game process"; exit 1 }
$h = $p.MainWindowHandle
foreach ($k in ($Keys -split "," | Where-Object { $_ })) {
  $vk = switch ($k) { "Space" { 0x20 } "Enter" { 0x0D } default { [int][char]$k.ToUpper() } }
  $sc = [W]::MapVirtualKey($vk, 0)
  [W]::PostMessage($h, 0x100, [IntPtr]$vk, [IntPtr](1 -bor ($sc -shl 16))) | Out-Null
  Start-Sleep -Milliseconds 120
  [W]::PostMessage($h, 0x101, [IntPtr]$vk, [IntPtr](1 -bor ($sc -shl 16) -bor (0xC0000000 -as [long]))) | Out-Null
  Start-Sleep -Milliseconds 600
}
if ($Out) {
  $r = New-Object W+RECT; [W]::GetClientRect($h, [ref]$r) | Out-Null
  $bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
  $g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
  [W]::PrintWindow($h, $dc, 3) | Out-Null
  $g.ReleaseHdc($dc); $bmp.Save($Out)
  "saved $($bmp.Width)x$($bmp.Height) mem $([int]($p.WorkingSet64/1MB))MB responding $($p.Responding)"
}
