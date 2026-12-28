# Finds each MP2 minigame's type: runs the MP2 engine (off-screen, muted, no pads) on each id in data/mp2_minigames.json
# until its rules screen logs "[ultimate-mp2] type <id> <type>", then stops it (by pid). Writes data/mp2_types.txt.
$root = Split-Path $PSScriptRoot -Parent
$dir = Join-Path $root "engines\mp2-testrun"
$hand = Join-Path $root "handoff-types"
New-Item -ItemType Directory -Force $hand | Out-Null
$env:SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT = "0x0000/0x0000"; $env:SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS = "0"
$env:SDL_JOYSTICK_HIDAPI = "0"; $env:SDL_XINPUT_ENABLED = "0"; $env:SDL_JOYSTICK_RAWINPUT = "0"; $env:SDL_JOYSTICK_WGI = "0"; $env:SDL_DIRECTINPUT_ENABLED = "0"
Remove-Item Env:RT64_FRAME_DUMP -ErrorAction SilentlyContinue
$rom = Join-Path $root "roms\marioparty2.us.z64"
$ids = (Get-Content (Join-Path $root "data\mp2_minigames.json") -Raw | ConvertFrom-Json) | ForEach-Object { $_.id }
$out = Join-Path $root "data\mp2_types.txt"; Set-Content $out ""
$n = 0
foreach ($id in $ids) {
  $n++
  Set-Content (Join-Path $hand "request.txt") ("$n $id 0 1 2 3 1 1 1 1 2 2 2 2 0 1 2 3")
  $log = Join-Path $hand "stderr.txt"
  $p = Start-Process -FilePath (Join-Path $dir "MarioPartyUltimate_MP2.exe") -WorkingDirectory $dir -ArgumentList "--offscreen", "--boot", "--window", "320x240", "`"--rom=$rom`"", "--ultimate-helper", "`"$hand`"" -PassThru -RedirectStandardError $log -RedirectStandardOutput (Join-Path $hand "stdout.txt")
  $line = $null
  for ($i = 0; $i -lt 60 -and -not $line; $i++) { Start-Sleep -Milliseconds 250; $line = Select-String -Path $log -Pattern "\[ultimate-mp2\] type" -ErrorAction SilentlyContinue | Select-Object -First 1 }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
  Start-Sleep -Milliseconds 300
  $t = if ($line) { ($line.Line -split ' ')[-1] } else { "?" }
  Add-Content $out "$id $t"; "$id $t"
}
