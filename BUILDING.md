# Building

These steps are for Windows; Linux is below. They are written down from the project's own build; they haven't been tried from a fresh
copy yet, so expect a rough edge.

You need the USA versions of all three games, as `roms/marioparty.us.z64`, `roms/marioparty2.us.z64` and
`roms/marioparty3.us.z64`, and each again in the `roms` folder of the part that reads it (`src/roms`,
`engines/mp1/roms`, `engines/mp2/roms`). No ROM, and nothing made from one, belongs in this repository.

Tools: Visual Studio's C++ tools with clang-cl, CMake 3.31, Ninja, Python 3, Git Bash, and an LLVM with a MIPS backend
and `ld.lld`. The `.cmd` files hold this PC's paths to them: change those first.

1. `git -c core.longpaths=true submodule update --init --recursive`
2. `bash apply_patches.sh`: this project's changes to the projects it builds on (`patches/`).
3. `build_mp1.cmd recompile` and `build_mp2.cmd recompile`: Mario Party 1's helper, which makes the board backgrounds
   on the first start, and the two games' picture patches.
4. `python tools/gen_mp1_boards.py`, `tools/gen_mp2_boards.py`, `tools/gen_mp3_paths.py` and `tools/gen_vm_patches.py`:
   the files made from your ROMs and from step 3.
5. `build.cmd recompile`: `src/build/MarioPartyUltimate.exe`.

Mario Party 1's helper goes in an `mp1` folder beside the game as `MarioPartyUltimate_MP1.exe`, with its `assets`.

## Linux

The Linux version is built from a tree already prepared on Windows (steps 1 to 5), with its generated code as it is: in an
Ubuntu 22.04 container with clang 19, CMake, Ninja and SDL 2.30.3 installed in `/opt/sdl`. In `src`:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_PREFIX_PATH=/opt/sdl -DMP_READY=ON
ninja -C build MarioParty3Recompiled
```

The same in `engines/mp1`, with the target `MarioPartyRecompiled`, makes Mario Party 1's helper.

| Folder | What |
|---|---|
| `src/` | The game, from [mario-party-3-recomp](https://github.com/n64hub/mario-party-3-recomp) v0.2.127. Ours are mostly `src/src/game/ultimate_*`, `src/patches/ultimate_*` and `src/include/mpu_*`. |
| `src/lib/`, `engines/` | The projects it builds on, as submodules at the versions used. |
| `patches/` | Our changes to those, and which goes where (`list.txt`). |
| `tools/`, `data/` | What makes the generated files, and the lists of minigames. |
