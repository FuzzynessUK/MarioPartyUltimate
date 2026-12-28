# Plays MP2 board events alone in the MP2 helper (engines/mp2 patches/ultimate_helper.c, request 1400 + board), hidden
# and muted, one after another in one program: mp2_events.ps1 -events "board:space:act:chain:index[:cpu] ..." [-tag ev]
# -game mp1: Mario Party's boards in the MP1 helper (0 DK's Jungle Adventure .. 7 Eternal Star).
# Shots every 2 s to shots\<tag>; tmp\<tag>.log says which event played when (its shots' numbers) and its result.
param([string]$events, [string]$tag = "ev", [string]$copy = "testrun3", [int]$limit = 45, [string]$chars = "6,7,0,4", [int]$gap = 2, [string]$game = "mp2", [string]$costumes = "0 0 0 0 0 0")
$r = Split-Path $PSScriptRoot -Parent
$n = @($events -split ' ' | ? { $_ }).Count
$secs = 14 + $n * $limit
$env:MPU_SOUND = "0"
[IO.Directory]::CreateDirectory("$r\$copy\$game\handoff") | Out-Null
[IO.File]::WriteAllText("$r\$copy\$game\handoff\costumes.txt", "$costumes 0 0`n") # MP2's costumes, by character
$w = Start-Process python -ArgumentList "`"$PSScriptRoot\mp2_events.py`" `"$r\$copy\$game\handoff`" `"$r\tmp\$tag.log`" $limit $chars $gap `"$events`"" -PassThru -NoNewWindow
$s = "wait:1;shot" + (";wait:$gap;shot" * [int]($secs / $gap))
& "$PSScriptRoot\mpu_test.ps1" -dir "$r\$copy\$game" -exe "MarioPartyUltimate_$($game.ToUpper()).exe" -rom $(if ($game -eq "mp1") { "marioparty.us.z64" } else { "marioparty2.us.z64" }) -out "$r\shots\$tag" -steps $s -extra "--ultimate-helper handoff --ultimate-mp3-rom=..\..\roms\marioparty3.us.z64 --ultimate-mp2-rom=..\..\roms\marioparty2.us.z64" -until "$r\$copy\$game\handoff\events_done" 2>&1 | Out-Null
if (-not $w.HasExited) { Stop-Process -Id $w.Id -Force }
gc "$r\tmp\$tag.log"
