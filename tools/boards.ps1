# Plays boards with four computer players, one at a time: shots/<tag>_<n> with a frame every 6 s (4000+n of --ultimate-lab-ui-pick)
param([string]$boards = "6 7 8 9 10 11 12 13 14 15 16 17 18 19", [int]$minutes = 6, [string]$party = "6,7,0,4", [int]$turns = 10, [string]$tag = "bd", [string]$copy = "testrun2", [string]$extra = "")
$r = Split-Path $PSScriptRoot -Parent; $env:MPU_LAB_PARTY = $party; $env:MPU_LAB_TURNS = "$turns"
$s = "wait:12;shot" + (";press:A;wait:5.8;shot" * 16) + (";wait:6;shot" * [Math]::Max(0, [int]($minutes * 10) - 18))
foreach ($b in $boards -split ' ') {
  & "$PSScriptRoot\mpu_test.ps1" -dir "$r\$copy" -out "$r\shots\$($tag)_$b" -steps $s -extra "--ultimate-lab-ui-pick $(4000 + [int]$b) $extra" 2>&1 | Out-Null
  $f = @(Get-ChildItem "$r\shots\$($tag)_$b" -Filter "f*.png" | sort Name | % FullName)
  "$((Get-Date).ToString('HH:mm:ss')) board $b : $($f.Count) frames"
}
