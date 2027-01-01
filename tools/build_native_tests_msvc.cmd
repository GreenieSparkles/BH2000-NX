@echo off
rem Native (Windows x64) regression build for BH2000 resources.
rem Requires Visual Studio 2022 Build Tools with the C++ workload.
setlocal
set "ROOT=%~dp0.."
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
pushd "%ROOT%"
cl /nologo /EHsc /utf-8 /std:c++20 /O2 /MD /I src /I third_party\BeachLattice\src ^
  tools\bh2_engine_bh2000_render_regression.cpp ^
  src\core\bh2_engine.cpp src\core\bh2_engine_bh2000.cpp src\core\bh2_engine_bh2000_play.cpp src\core\bh2_level.cpp src\bh2000\bh2000_level.cpp ^
  src\platform\fs.cpp third_party\BeachLattice\src\texparser.cpp ^
  third_party\BeachLattice\src\bl_types.cpp ^
  /Fe:tools\bh2_engine_bh2000_render_regression.exe /Fo:tools\ 2>&1
if errorlevel 1 exit /b 1
cl /nologo /EHsc /utf-8 /std:c++20 /O2 /MD /I src /I third_party\BeachLattice\src ^
  tools\bh2_engine_bh2000_init_probe.cpp ^
  src\core\bh2_engine.cpp src\core\bh2_engine_bh2000.cpp src\core\bh2_engine_bh2000_play.cpp src\core\bh2_level.cpp src\bh2000\bh2000_level.cpp ^
  src\platform\fs.cpp third_party\BeachLattice\src\texparser.cpp ^
  third_party\BeachLattice\src\bl_types.cpp ^
  /Fe:tools\bh2_engine_bh2000_init_probe_msvc.exe /Fo:tools\ 2>&1
exit /b %errorlevel%
