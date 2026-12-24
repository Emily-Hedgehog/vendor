@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
set "config=release"
if /i "%~1"=="debug" set "config=debug"
if not "%~1"=="" if /i not "%~1"=="debug" if /i not "%~1"=="release" goto usage
if not "%~2"=="" if /i not "%~2"=="test" goto usage

rem Use the VS copy of CMake, independent of MinGW/Octave on PATH.
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto missing
set "suffix="
set "vsroot="
set "versions=[17.0,19.0)"
if "%VENDOR_VS_VERSION%"=="2022" set "versions=[17.0,18.0)"
if "%VENDOR_VS_VERSION%"=="2026" set "versions=[18.0,19.0)"
pushd "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer" || goto missing
for /f "usebackq delims=" %%I in (`.\vswhere.exe -latest -products * -version "%versions%" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath`) do set "vsroot=%%I"
for /f "usebackq delims=." %%I in (`.\vswhere.exe -latest -products * -version "%versions%" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationVersion`) do if "%%I"=="17" set "suffix=-2022"
popd
if not defined vsroot goto missing
set "tools=%vsroot%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
if not exist "%tools%\cmake.exe" goto missing
"%tools%\cmake.exe" --preset windows%suffix% || goto fail
"%tools%\cmake.exe" --build --preset %config%%suffix% || goto fail
if /i "%~2"=="test" (
    "%tools%\ctest.exe" --preset %config%%suffix% || goto fail
)
popd
exit /b 0

:usage
echo Usage: build.cmd [release^|debug] [test]
goto fail
:missing
echo Visual Studio 2022 or 2026 with MSVC x64 and CMake tools was not found.
:fail
popd
if "%~1"=="" pause
exit /b 1
