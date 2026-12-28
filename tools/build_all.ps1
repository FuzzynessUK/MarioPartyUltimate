# Builds the named programs side by side: build_all.ps1 [-what mp1,mp2,main]; says what failed and how fresh each exe is.
param([string]$what = "mp1,mp2,main")
$r = Split-Path $PSScriptRoot -Parent; $t = Get-Date
$map = @{ mp1 = @("build_mp1.cmd", "engines\mp1\build\MarioPartyUltimate_MP1.exe"); mp2 = @("build_mp2.cmd", "engines\mp2\build\MarioPartyUltimate_MP2.exe"); main = @("build.cmd", "src\build\MarioPartyUltimate.exe") }
$w = $what -split ','
$j = foreach ($k in $w) { Start-Process cmd -ArgumentList "/c `"`"$r\$($map[$k][0])`" > `"$r\tmp\$k.log`" 2>&1`"" -PassThru -NoNewWindow }
foreach ($p in $j) { try { $p.PriorityClass = "BelowNormal" } catch {} }  # the user may be playing or streaming
$j | Wait-Process
foreach ($k in $w) { "== $k $((Get-Item "$r\$($map[$k][1])").LastWriteTime.ToString('HH:mm:ss'))"; Select-String -Path "$r\tmp\$k.log" -Pattern "error:|error LNK|undefined symbol|FAILED" | Select-Object -First 8 -ExpandProperty Line; Get-Content "$r\tmp\$k.log" -Tail 1 }
"$([int]((Get-Date)-$t).TotalSeconds) s"
