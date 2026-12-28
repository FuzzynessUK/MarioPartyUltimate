# Native stacks of every thread of a running process, named from its PDB (dbghelp). For a hung test run (mpu_test.ps1 -keep).
# Usage: stacks.ps1 -procId <pid> [-symPath dir] [-depth 16] [-filter regex]
param([int]$procId, [string]$symPath = "", [int]$depth = 16, [string]$filter = "")
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text;
public static class St {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr OpenThread(uint a, bool i, int tid);
  [DllImport("kernel32.dll")] public static extern uint SuspendThread(IntPtr h);
  [DllImport("kernel32.dll")] public static extern uint ResumeThread(IntPtr h);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern bool GetThreadContext(IntPtr h, IntPtr ctx);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
  [DllImport("dbghelp.dll", CharSet=CharSet.Ansi)] public static extern bool SymInitialize(IntPtr p, string path, bool inv);
  [DllImport("dbghelp.dll")] public static extern uint SymSetOptions(uint o);
  [DllImport("dbghelp.dll")] public static extern bool SymFromAddr(IntPtr p, ulong addr, out ulong disp, IntPtr sym);
  [DllImport("dbghelp.dll")] public static extern bool StackWalk64(uint machine, IntPtr p, IntPtr t, IntPtr frame, IntPtr ctx,
      IntPtr rd, IntPtr fta, IntPtr gmb, IntPtr tr);
  [DllImport("dbghelp.dll")] public static extern IntPtr SymFunctionTableAccess64(IntPtr p, ulong b);
  [DllImport("dbghelp.dll")] public static extern ulong SymGetModuleBase64(IntPtr p, ulong a);
  public delegate IntPtr FTA(IntPtr p, ulong b); public delegate ulong GMB(IntPtr p, ulong a);
  static FTA fta = SymFunctionTableAccess64; static GMB gmb = SymGetModuleBase64;
  public static string Name(IntPtr p, ulong a) {
    IntPtr s = Marshal.AllocHGlobal(88 + 512); for (int i = 0; i < 88 + 512; i++) Marshal.WriteByte(s, i, 0);
    Marshal.WriteInt32(s, 0, 88); Marshal.WriteInt32(s, 80, 500); ulong d;
    string r = SymFromAddr(p, a, out d, s) ? Marshal.PtrToStringAnsi(s + 84) + "+0x" + d.ToString("x") : "0x" + a.ToString("x");
    Marshal.FreeHGlobal(s); return r; }
  public static string Walk(IntPtr p, int tid, int depth) {
    IntPtr t = OpenThread(0x1FFFFF, false, tid); if (t == IntPtr.Zero) return "    (open failed " + Marshal.GetLastWin32Error() + ")\n";
    SuspendThread(t); var sb = new StringBuilder();
    IntPtr raw = Marshal.AllocHGlobal(1232 + 16); IntPtr ctx = (IntPtr)(((long)raw + 15) & ~15L);
    for (int i = 0; i < 1232; i++) Marshal.WriteByte(ctx, i, 0);
    Marshal.WriteInt32(ctx, 0x30, 0x10000B);
    if (!GetThreadContext(t, ctx)) sb.Append("    (context failed " + Marshal.GetLastWin32Error() + ")\n");
    else {
      ulong rip = (ulong)Marshal.ReadInt64(ctx, 0xF8), rsp = (ulong)Marshal.ReadInt64(ctx, 0x98), rbp = (ulong)Marshal.ReadInt64(ctx, 0xA0);
      sb.Append("  at " + Name(p, rip) + "\n");
      IntPtr fr = Marshal.AllocHGlobal(264); for (int i = 0; i < 264; i++) Marshal.WriteByte(fr, i, 0);
      // STACKFRAME64: AddrPC @0, AddrReturn @16, AddrFrame @32, AddrStack @48 (ADDRESS64: u64 Offset, u16 Segment, u32 Mode @+12)
      Marshal.WriteInt64(fr, 0, (long)rip); Marshal.WriteInt32(fr, 12, 3);
      Marshal.WriteInt64(fr, 32, (long)rbp); Marshal.WriteInt32(fr, 44, 3);
      Marshal.WriteInt64(fr, 48, (long)rsp); Marshal.WriteInt32(fr, 60, 3);
      for (int k = 0; k < depth; k++) {
        if (!StackWalk64(0x8664, p, t, fr, ctx, IntPtr.Zero, Marshal.GetFunctionPointerForDelegate(fta), Marshal.GetFunctionPointerForDelegate(gmb), IntPtr.Zero)) break;
        ulong pc = (ulong)Marshal.ReadInt64(fr, 0); if (pc == 0) break;
        sb.Append("    " + Name(p, pc) + "\n"); }
      Marshal.FreeHGlobal(fr); }
    ResumeThread(t); CloseHandle(t); Marshal.FreeHGlobal(raw); return sb.ToString(); }
}
"@
$h = [St]::OpenProcess(0x1F0FFF, $false, $procId)
[St]::SymSetOptions(0x2 -bor 0x10) | Out-Null
[St]::SymInitialize($h, $symPath, $true) | Out-Null
foreach ($th in (Get-Process -Id $procId).Threads) {
  $w = [St]::Walk($h, $th.Id, $depth)
  if (-not $filter -or $w -match $filter) { "thread $($th.Id)"; $w }
}
