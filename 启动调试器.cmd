@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist "jelt_test\jelt_test.exe" call build.cmd release
if not exist "jelt_test\jelt_test.exe" goto failed
"jelt_test\jelt_test.exe" %*
if errorlevel 1 goto failed
popd
exit /b 0
:failed
echo Startup failed. See the error above.
popd
if "%~1"=="" pause
exit /b 1
