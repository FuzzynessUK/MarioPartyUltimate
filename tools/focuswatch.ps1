# Runs a test (mpu_test.ps1's arguments) and says how often one of its windows had the user's focus: must be 0.
param([string]$steps, [string]$dir = "", [string]$out, [string]$extra = "", [string]$party = "", [switch]$ui)
Add-Type -Namespace FG -Name W -MemberDefinition '[DllImport("user32.dll")] public static extern System.IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(System.IntPtr h, out uint p);'
if ($party) { $env:MPU_LAB_PARTY = $party }
$a = @("-NoProfile","-ExecutionPolicy","Bypass","-File","`"$PSScriptRoot\mpu_test.ps1`"","-out","`"$out`"","-steps","`"$steps`"")
if ($dir) { $a += @("-dir","`"$dir`"") }; if ($extra) { $a += @("-extra","`"$extra`"") }; if ($ui) { $a += "-ui" }
$log = [IO.Path]::GetTempFileName()
$p = Start-Process powershell -ArgumentList $a -PassThru -NoNewWindow -RedirectStandardOutput $log
$n = 0; $t = 0
while (-not $p.HasExited) { Start-Sleep -Milliseconds 200; $t++; $f = 0; [void][FG.W]::GetWindowThreadProcessId([FG.W]::GetForegroundWindow(), [ref]$f)
  $q = Get-Process -Id $f -ErrorAction SilentlyContinue; if ($q -and $q.Path -like "*Mario Party Ultimate\testrun*") { $n++ } }
Get-Content $log | Select-Object -Last 8; Remove-Item $log; "focus taken: $n of $t samples"
