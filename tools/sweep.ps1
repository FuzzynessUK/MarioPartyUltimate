# Every minigame of a game (or -ids "2:5 1:7") played for a bit with Daisy, Waluigi, Peach and Luigi, two at a time (-n): shots/sw_<game>_<id>
param([string]$ids, [string]$chars = "7,6,2,1", [string]$tag = "sw", [int]$n = 2, [string]$cpu = "", [string]$steps = "")
$r = Split-Path $PSScriptRoot -Parent; $env:MPU_LOG_READS = "1"
$l = if ($ids) { $ids -split ' ' } else { Select-String -Path "$r\src\patches\ultimate_minigames.h" -Pattern '\{ ([12]), (\d+), (\d), "' | % { $m = $_.Matches[0]; $m.Groups[1].Value + ":" + $m.Groups[2].Value } | sort -desc { [int]($_ -split ':')[0] } }
$s = "wait:12;press:A;wait:1;press:START;wait:3;press:A;wait:2" + (";wait:3;shot" * 6)
if ($steps) { $s = $steps }
$c = if ($cpu) { " --ultimate-lab-cpu $cpu" } else { "" }
for ($i = 0; $i -lt $l.Count; $i += $n) {
  $b = $l[$i..([Math]::Min($i + $n - 1, $l.Count - 1))]
  & "$PSScriptRoot\multi.ps1" -name tmp_sw -steps $s -runs (($b | % { "$chars|--ultimate-lab-minigame $_ --ultimate-lab-chars $chars$c" }) -join ';') | Out-Null
  $k = 0; foreach ($x in $b) { $k++; $d = "$r\shots\$($tag)_$($x -replace ':','_')"; if (Test-Path $d) { Remove-Item -Recurse -Force $d }; Move-Item "$r\shots\tmp_sw$k" $d }
  "$((Get-Date).ToString('HH:mm:ss')) $b"
}
