# Saves screenshots of the running client.exe window (test only): -Count shots, -Every seconds apart, after -Wait seconds.
param([int]$Wait = 0, [int]$Count = 1, [int]$Every = 3, [string]$Prefix = 'shot')
$root = Split-Path -Parent $PSScriptRoot
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class KpWin { [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rt, B; }
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r); }
'@
Start-Sleep -Seconds $Wait
for ($i = 0; $i -lt $Count; $i++) {
    $p = Get-Process client -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
    if (-not $p) { Write-Output 'no client window'; return }
    $r = New-Object KpWin+R; [KpWin]::GetWindowRect($p.MainWindowHandle, [ref]$r) | Out-Null
    $bmp = New-Object Drawing.Bitmap ($r.Rt - $r.L), ($r.B - $r.T)
    $g = [Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size); $g.Dispose()
    $out = Join-Path $root "out\$Prefix-$i.png"; $bmp.Save($out); Write-Output $out
    if ($i -lt $Count - 1) { Start-Sleep -Seconds $Every }
}
