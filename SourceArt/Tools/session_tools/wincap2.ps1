param([string]$Out, [string]$Keys = "", [string]$Proc = "WaveCrest-Win64-Shipping", [int]$ProcessId = 0)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public class W {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint c, uint t);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder sb, int max);
  public struct RECT { public int L, T, R, B; }
  public static IntPtr FindGameWindow(uint pid, IntPtr fallback) {
    IntPtr unreal = IntPtr.Zero, biggest = IntPtr.Zero;
    long bestArea = 0;
    EnumWindows((h, l) => {
      uint wpid; GetWindowThreadProcessId(h, out wpid);
      if (wpid != pid || !IsWindowVisible(h)) return true;
      var cls = new StringBuilder(64); GetClassName(h, cls, 64);
      if (cls.ToString() == "UnrealWindow") { unreal = h; return false; }
      RECT r; GetClientRect(h, out r);
      long area = (long)(r.R - r.L) * (r.B - r.T);
      if (area > bestArea) { bestArea = area; biggest = h; }
      return true;
    }, IntPtr.Zero);
    return unreal != IntPtr.Zero ? unreal : (biggest != IntPtr.Zero ? biggest : fallback);
  }
}
"@
# -ProcessId: this exact process (several editors may run at once, e.g. one per worktree)
if ($ProcessId -gt 0) { $p = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } }
else { $p = Get-Process | Where-Object { $_.ProcessName -eq $Proc -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1 }
if (-not $p) { "no game process"; exit 1 }
$h = [W]::FindGameWindow([uint32]$p.Id, $p.MainWindowHandle)
if ([W]::IsIconic($h)) { [W]::ShowWindow($h, 4) | Out-Null; Start-Sleep -Milliseconds 800 }  # restore without activating
foreach ($kk in ($Keys -split "," | Where-Object { $_ })) {
  $parts = $kk -split ":"; $k = $parts[0]; $hold = if ($parts.Count -gt 1) { [int]$parts[1] } else { 120 }
  # MDown / MUp: press / release the middle mouse button (wheel press) at the window centre; the number is the wait after it
  if ($k -eq "MDown" -or $k -eq "MUp") {
    $r0 = New-Object W+RECT; [W]::GetClientRect($h, [ref]$r0) | Out-Null
    $lp = [IntPtr]((([int](($r0.B - $r0.T) / 2)) -shl 16) -bor [int](($r0.R - $r0.L) / 2))
    if ($k -eq "MDown") { [W]::PostMessage($h, 0x207, [IntPtr]0x10, $lp) | Out-Null } else { [W]::PostMessage($h, 0x208, [IntPtr]0, $lp) | Out-Null }
    Start-Sleep -Milliseconds $hold
    continue
  }
  $vk = switch ($k) { "Space" { 0x20 } "Enter" { 0x0D } "Left" { 0x25 } "Up" { 0x26 } "Right" { 0x27 } "Down" { 0x28 } "Shift" { 0x10 } "F1" { 0x70 } "F2" { 0x71 } "F3" { 0x72 } "F4" { 0x73 } "Home" { 0x24 } "Esc" { 0x1B } "Tab" { 0x09 } "Back" { 0x08 } "Delete" { 0x2E } "Equals" { 0xBB } "Hyphen" { 0xBD } "PageUp" { 0x21 } "PageDown" { 0x22 } default { [int][char]$k.ToUpper() } }
  $sc = [W]::MapVirtualKey($vk, 0)
  [W]::PostMessage($h, 0x100, [IntPtr]$vk, [IntPtr](1 -bor ($sc -shl 16))) | Out-Null
  Start-Sleep -Milliseconds $hold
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
