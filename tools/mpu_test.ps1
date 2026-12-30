# Scripted test run of Mario Party Ultimate: off-screen, muted (testrun\sound.json), no controller opened.
# Runs on a Windows desktop of its own ("mpu_test", never shown), which the helpers inherit: no window of a test can
# take the focus from whoever is using the computer. (key: steps don't reach another desktop; use press: / stick:.)
# Usage: mpu_test.ps1 -steps "wait:8;shot;key:ENTER;wait:2;shot" [-out dir] [-dir testrun] [-keep] [-ui]
# Steps: wait:<s> | shot | press:<button>[:<holdms>] (A B Z START L R DU DD DL DR CU CD CL CR) |
#        stick:<x>:<y>:<holdms> (x/y -1..1; y up) | key:<name>[:<holdms>] (window keys; an unfocused window ignores them)
param([string]$steps = "wait:10;shot", [string]$out = "", [string]$dir = "", [switch]$keep, [string]$extra = "", [string]$exe = "MarioPartyUltimate.exe", [string]$rom = "marioparty3.us.z64", [switch]$ui, [string]$until = "", [string]$size = "960x720", [switch]$keepdump, [switch]$launcher)
$root = Split-Path $PSScriptRoot -Parent
if (-not $dir) { $dir = Join-Path $root "testrun" }
if (-not $out) { $out = Join-Path $root "shots" }
Add-Type -ReferencedAssemblies System.Drawing @"
using System; using System.Runtime.InteropServices; using System.Text; using System.Drawing;
public static class MW {
  [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  public static void Close(IntPtr h) { PostMessageW(h, 0x10, IntPtr.Zero, IntPtr.Zero); }
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr l);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint c, uint t);
  public struct RECT { public int L, T, R, B; }
  public static IntPtr Find(uint pid) { IntPtr found = IntPtr.Zero;
    EnumDesktopWindows(desk, (h, l) => { uint p; GetWindowThreadProcessId(h, out p);
      if (p == pid && IsWindowVisible(h)) { found = h; return false; } return true; }, IntPtr.Zero); return found; }
  [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateDesktopW(string n, IntPtr d, IntPtr m, uint f, uint a, IntPtr s);
  [DllImport("user32.dll")] static extern bool EnumDesktopWindows(IntPtr d, EnumProc f, IntPtr l);
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct SI { public int cb; public string r, desktop, title; public int x, y, xs, ys, xc, yc, fill, flags; public short show, cbr2; public IntPtr r2, hin, hout, herr; }
  [StructLayout(LayoutKind.Sequential)] struct PI { public IntPtr proc, thread; public int pid, tid; }
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcessW(string app, StringBuilder cmd, IntPtr pa, IntPtr ta, bool inherit, uint flags, IntPtr env, string dir, ref SI si, out PI pi);
  [DllImport("kernel32.dll")] static extern bool SetHandleInformation(IntPtr h, uint m, uint f);
  static IntPtr desk = IntPtr.Zero;
  public static int Start(string exe, string args, string dir, string outFile, string errFile) {
    if (desk == IntPtr.Zero) desk = CreateDesktopW("mpu_test", IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero);
    if (desk == IntPtr.Zero) throw new Exception("CreateDesktop " + Marshal.GetLastWin32Error());
    var share = System.IO.FileShare.ReadWrite | System.IO.FileShare.Delete;
    using (var o = new System.IO.FileStream(outFile, System.IO.FileMode.Create, System.IO.FileAccess.Write, share))
    using (var e = new System.IO.FileStream(errFile, System.IO.FileMode.Create, System.IO.FileAccess.Write, share)) {
      IntPtr ho = o.SafeFileHandle.DangerousGetHandle(), he = e.SafeFileHandle.DangerousGetHandle();
      SetHandleInformation(ho, 1, 1); SetHandleInformation(he, 1, 1);
      var si = new SI(); si.cb = Marshal.SizeOf(typeof(SI)); si.desktop = "mpu_test"; si.flags = 0x100; si.hout = ho; si.herr = he;
      PI pi; var cmd = new StringBuilder("\"" + exe + "\" " + args);
      if (!CreateProcessW(null, cmd, IntPtr.Zero, IntPtr.Zero, true, 0x8004000, IntPtr.Zero, dir, ref si, out pi)) throw new Exception("CreateProcess " + Marshal.GetLastWin32Error());
      return pi.pid;
    }
  }
  public static void Shot(IntPtr h, string file) {
    RECT r; GetClientRect(h, out r);
    using (var b = new Bitmap(Math.Max(1, r.R - r.L), Math.Max(1, r.B - r.T))) { using (var g = Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 3); g.ReleaseHdc(dc); } b.Save(file); }
  }
  public static void Key(IntPtr h, uint vk, bool up) {
    uint sc = MapVirtualKey(vk, 0);
    long l = 1 | ((long)sc << 16) | (vk >= 0x21 && vk <= 0x28 ? 1L << 24 : 0) | (up ? (3L << 30) : 0);
    PostMessage(h, up ? 0x101u : 0x100u, (IntPtr)vk, (IntPtr)l);
  }
}
"@
$vk = @{ ENTER=0x0D; BACK=0x08; SPACE=0x20; LSHIFT=0xA0; ESC=0x1B; W=0x57; A=0x41; S=0x53; D=0x44; Q=0x51; E=0x45; R=0x52; UP=0x26; DOWN=0x28; LEFT=0x25; RIGHT=0x27 }
$out = (New-Item -ItemType Directory -Force $out).FullName  # absolute: the game runs in its own folder
Get-ChildItem $out -Filter "*.png" -ErrorAction SilentlyContinue | Remove-Item -Force
$env:SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT = "0x0000/0x0000"
if ($env:MPU_GC_FAKE) { $env:SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT = "0x057e/0x0337" } # the made-up GameCube adapter alone
$env:SDL_AUDIODRIVER = "dummy" # never a sound device, whatever the settings in the folder say
if ($env:MPU_SOUND_FILE) { $env:SDL_AUDIODRIVER = "disk"; $env:SDL_DISKAUDIOFILE = $env:MPU_SOUND_FILE } # into a file, nothing heard
$env:SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS = "0"; if ($env:MPU_GC_FAKE) { $env:SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS = "1" }
$env:SDL_JOYSTICK_HIDAPI = "0"; $env:SDL_XINPUT_ENABLED = "0"; $env:SDL_JOYSTICK_RAWINPUT = "0"; $env:SDL_JOYSTICK_WGI = "0"; $env:SDL_DIRECTINPUT_ENABLED = "0"
$dump = Join-Path $out "dump"; if (Test-Path $dump) { Remove-Item -Recurse -Force $dump }; New-Item -ItemType Directory -Force $dump | Out-Null
$env:RT64_FRAME_DUMP = $dump
$env:RT64_FRAME_DUMP_UI = if ($ui) { "1" } else { "0" }  # -ui: the window's picture, the UI over the game
$shots = @()
$inputFile = Join-Path $out "input.txt"; Set-Content $inputFile "0 0 0"
$env:MPU_TEST_INPUT = $inputFile
$btn = @{ A=0x8000; B=0x4000; Z=0x2000; START=0x1000; DU=0x0800; DD=0x0400; DL=0x0200; DR=0x0100; L=0x20; R=0x10; CU=8; CD=4; CL=2; CR=1; LZ=0x2020; CDB=0x4004 }
$rom = Join-Path $root ("roms\" + $rom)
$argline = (@("--offscreen", $(if ($launcher) { "--no-boot" } else { "--boot" }), "--window", $size, "`"--rom=$rom`"") + @($extra -split ' ' | Where-Object { $_ })) -join ' '
$dir = (Resolve-Path $dir).Path
$p = Get-Process -Id ([MW]::Start((Join-Path $dir $exe), $argline, $dir, (Join-Path $out "stdout.txt"), (Join-Path $out "stderr.txt")))
$null = $p.Handle
"pid $($p.Id)"
$h = [IntPtr]::Zero
for ($i = 0; $i -lt 400 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 50; $h = [MW]::Find([uint32]$p.Id) }
if ($h -eq [IntPtr]::Zero) { "no window"; if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }; exit 1 }
$k = 0
Add-Type 'using System; using System.Runtime.InteropServices; public class MM { [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l); public static void At(IntPtr h, int x, int y, bool press) { IntPtr l = (IntPtr)(y << 16 | (x & 0xFFFF)); for (int i = 0; i < 4; i++) { PostMessageW(h, 0x200, IntPtr.Zero, (IntPtr)(y << 16 | ((x + i) & 0xFFFF))); System.Threading.Thread.Sleep(60); } if (press) { PostMessageW(h, 0x201, (IntPtr)1, l); System.Threading.Thread.Sleep(120); PostMessageW(h, 0x202, IntPtr.Zero, l); } } }'
foreach ($st in $steps -split ';') {
  if ($p.HasExited) { "exited, code $($p.ExitCode)"; break }
  if ($until -and (Test-Path $until)) { "until: done"; break }
  $a = $st -split ':'
  switch ($a[0]) {
    'wait' { Start-Sleep -Milliseconds ([int]([double]$a[1] * 1000)) }
    'shot' { $k++; $shots += [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds(); "shot $k" }
    'press' { $hold = if ($a.Count -gt 2) { [int]$a[2] } else { 150 }
              Set-Content $inputFile ("{0:x} 0 0" -f $btn[$a[1]]); Start-Sleep -Milliseconds $hold; Set-Content $inputFile "0 0 0"; Start-Sleep -Milliseconds 100 }
    'stick' { Set-Content $inputFile ("0 {0} {1}" -f $a[1], $a[2]); Start-Sleep -Milliseconds ([int]$a[3]); Set-Content $inputFile "0 0 0" }
    'seq' { # seq:<buttons hex>/<ms>,..:<times>
      $sw = [Diagnostics.Stopwatch]::StartNew(); $due = 0
      for ($r = 0; $r -lt [int]$a[2]; $r++) { foreach ($q in $a[1] -split ',') { $b, $ms = $q -split '/'; [IO.File]::WriteAllText($inputFile, "$b 0 0"); $due += [int]$ms; $left = $due - $sw.ElapsedMilliseconds; if ($left -gt 0) { Start-Sleep -Milliseconds $left } } }
      [IO.File]::WriteAllText($inputFile, '0 0 0') }
    'point' { [MM]::At($h, [int]$a[1], [int]$a[2], $false) } # point:x:y, click:x:y in the window's picture (its own messages only)
    'click' { [MM]::At($h, [int]$a[1], [int]$a[2], $true) }
    'close' { [MW]::Close($h) } # its window's X
    'key'  { $c = [uint32]$vk[$a[1]]; $hold = if ($a.Count -gt 2) { [int]$a[2] } else { 120 }
             [MW]::Key($h, $c, $false); Start-Sleep -Milliseconds $hold; [MW]::Key($h, $c, $true) }
  }
}
if ($p.HasExited) { "GAME EXITED BY ITSELF: code $($p.ExitCode) at $($p.ExitTime)" }
$kids = Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" | Where-Object { $_.Name -like "MarioPartyUltimate*" }
if (-not $keep -and -not $p.HasExited) { Stop-Process -Id $p.Id -Force; "stopped $($p.Id)" }
foreach ($c in $kids) { if (-not $keep) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue; "stopped helper $($c.ProcessId)" } }
Start-Sleep -Milliseconds 500
& python (Join-Path $PSScriptRoot "dumpshots.py") $dump $out --atms ($shots -join ",") --last
foreach ($g in "mp2", "mp1", "mp2m", "mp1m") { if (Test-Path (Join-Path $dump "$g\frames.bin")) { & python (Join-Path $PSScriptRoot "dumpshots.py") (Join-Path $dump $g) (Join-Path $out $g) --atms ($shots -join ",") --last } }
if (-not $keepdump) { Remove-Item -Recurse -Force $dump }
