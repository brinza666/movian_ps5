# SPDX-License-Identifier: GPL-3.0-or-later
# Screenshot of the WSLg Movian window (or the whole virtual screen) on the Windows desktop.
# usage (Windows PowerShell 5.1):  powershell -NoProfile -File wslg-shot.ps1 -Out C:\path\shot.png [-Title ^Movian] [-Full]
param([string]$Out = "$env:TEMP\wslg-shot.png", [string]$Title = '^Movian', [switch]$Full)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class W32 {
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
"@
[W32]::SetProcessDPIAware() | Out-Null
$x = 0; $y = 0; $w = 0; $h = 0
if (-not $Full) {
  $p = Get-Process msrdc -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowTitle -match $Title } | Select-Object -First 1
  if ($p) {
    [W32]::ShowWindow($p.MainWindowHandle, 9) | Out-Null
    [W32]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
    Start-Sleep -Milliseconds 400
    $r = New-Object W32+RECT
    [W32]::GetWindowRect($p.MainWindowHandle, [ref]$r) | Out-Null
    $x = $r.L; $y = $r.T; $w = $r.R - $r.L; $h = $r.B - $r.T
  }
}
if ($w -lt 50 -or $h -lt 50) { $b = [Windows.Forms.SystemInformation]::VirtualScreen; $x = $b.Left; $y = $b.Top; $w = $b.Width; $h = $b.Height }
$bmp = New-Object Drawing.Bitmap $w, $h
$g = [Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($x, $y, 0, 0, $bmp.Size)
$bmp.Save($Out, [Drawing.Imaging.ImageFormat]::Png)
Write-Output "$Out $($w)x$($h)"
