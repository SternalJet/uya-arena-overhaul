@echo off
setlocal EnableExtensions DisableDelayedExpansion

rem Usage: build.cmd [path-to-OpenRAC\sdk\cmake]
rem You can set OpenRACMod_DIR instead. Defaults to ..\OpenRAC\sdk\cmake.

set "SDK_CMAKE=%~1"
if not defined SDK_CMAKE set "SDK_CMAKE=%OpenRACMod_DIR%"
if not defined SDK_CMAKE set "SDK_CMAKE=%~dp0..\OpenRAC\sdk\cmake"
for %%I in ("%SDK_CMAKE%") do set "SDK_CMAKE=%%~fI"

if not exist "%SDK_CMAKE%\OpenRACModConfig.cmake" (
  echo OpenRAC SDK not found. Usage: build.cmd "path-to-OpenRAC\sdk\cmake"
  exit /b 1
)

pushd "%~dp0" || exit /b 1

rem Use the current developer prompt, or locate an installed Visual Studio.
where cl.exe >nul 2>&1
if not errorlevel 1 goto compiler_ready
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto no_compiler
set "VSINSTALL="
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%I"
if not defined VSINSTALL goto no_compiler
call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto no_compiler

:compiler_ready
where cmake.exe >nul 2>&1
if not errorlevel 1 goto cmake_ready
if defined VCINSTALLDIR if exist "%VCINSTALLDIR%..\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "PATH=%VCINSTALLDIR%..\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
where cmake.exe >nul 2>&1
if errorlevel 1 (
  echo CMake not found. Install CMake and add it to PATH.
  goto fail
)

:cmake_ready
if not exist build-tests mkdir build-tests
pushd build-tests
cl /nologo /std:c++20 /EHsc /W3 /I"..\src" "..\src\uya_core.cpp" "..\tests\test_uya_core.cpp" /Fe"test_uya_core.exe"
if errorlevel 1 (
  popd
  goto fail
)
test_uya_core.exe
if errorlevel 1 (
  popd
  goto fail
)
popd

cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release "-DOpenRACMod_DIR=%SDK_CMAKE%" -DUYA_ARENA_DEV_HARNESS=OFF
if errorlevel 1 goto fail
cmake --build build --config Release
if errorlevel 1 goto fail
popd
exit /b 0

:no_compiler
echo MSVC not found. Install Visual Studio with Desktop development with C++.

:fail
popd
exit /b 1
