@echo off
rem Builds the Mario Party 2 helper engine (engines\mp2) on this PC. Usage: build_mp2.cmd [recompile]
rem   recompile = also regenerate RecompiledFuncs (first build, or after us.toml / syms change)
call "D:\Software\Visual Studio\Product\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "VSCM=D:\Software\Visual Studio\Product\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%VSCM%\CMake\bin;%VSCM%\Ninja;D:\Software\Visual Studio\Product\VC\Tools\Llvm\x64\bin;C:\ProgramData\chocolatey\bin;%PATH%"
set "TMP=%~dp0tmp" & set "TEMP=%~dp0tmp" & set "TMPDIR=%~dp0tmp"
set "MIPSBIN=D:/Software/portable-llvm/LLVM-19.1.3-Windows-X64/bin"
cd /d "%~dp0engines\mp2" || exit /b 1
if /i "%1"=="recompile" (
  "C:\Program Files\Git\bin\bash.exe" tools/recompile.sh -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl || exit /b 1
)
if not exist build\build.ninja (
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DPATCHES_C_COMPILER=%MIPSBIN%/clang.exe -DPATCHES_LD=%MIPSBIN%/ld.lld.exe || exit /b 1
)
ninja -C build MarioParty2Recompiled
