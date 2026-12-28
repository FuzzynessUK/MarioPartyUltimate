# Several muted runs side by side, each in its own test copy (testrun2..4) on the hidden desktop.
# usage: multi.ps1 -name x -steps "..." -runs "party|extra;party|extra;..."
param([string]$name, [string]$steps, [string]$runs)
$root = Split-Path $PSScriptRoot -Parent; $ps = @(); $i = 0
foreach ($r in $runs -split ';') { $i++; $party, $extra = $r -split '\|'
  $env:MPU_LAB_PARTY = $party; $o = "$root\shots\$name$i"; New-Item -ItemType Directory -Force $o | Out-Null
  $ps += Start-Process powershell -PassThru -NoNewWindow -RedirectStandardOutput "$o\run.txt" -RedirectStandardError "$o\runerr.txt" -ArgumentList @("-NoProfile","-ExecutionPolicy","Bypass","-File","`"$PSScriptRoot\mpu_test.ps1`"","-dir","`"$root\testrun$($i+1)`"","-out","`"$o`"","-steps","`"$steps`"","-extra","`"$extra`"") }
$ps | Wait-Process
for ($k = 1; $k -le $i; $k++) { "== $k"; Get-Content "$root\shots\$name$k\run.txt" -Tail 3; Get-Content "$root\shots\$name$k\runerr.txt" -Tail 3 }
