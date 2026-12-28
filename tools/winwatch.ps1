# Notes every window that becomes visible on the user's desktop while a test runs: winwatch.ps1 -sec 60 (must list nothing of ours)
param([int]$sec = 60)
Add-Type @"
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class VW { public delegate bool P(IntPtr h, IntPtr l);
 [DllImport("user32.dll")] static extern bool EnumWindows(P f, IntPtr l); [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p); [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
 public static Dictionary<long,string> All() { var d = new Dictionary<long,string>(); EnumWindows((h,l)=>{ if (IsWindowVisible(h)) { uint p; GetWindowThreadProcessId(h, out p); var s = new StringBuilder(200); GetClassNameW(h, s, 200); d[(long)h] = p + " " + s; } return true; }, IntPtr.Zero); return d; } }
"@
$seen = [VW]::All(); $end = (Get-Date).AddSeconds($sec)
while ((Get-Date) -lt $end) { $n = [VW]::All(); foreach ($k in $n.Keys) { if (-not $seen.ContainsKey($k)) { $seen[$k] = 1; $q = $n[$k]; "$((Get-Date).ToString('HH:mm:ss.f')) $q $((Get-Process -Id ([int]($q -split ' ')[0]) -ErrorAction SilentlyContinue).Name)" } }; Start-Sleep -Milliseconds 15 }
"watched $sec s"
