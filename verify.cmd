@echo off
setlocal
pushd "%~dp0"
if not exist bin\Phosphor.exe call build.cmd
if not exist bin\Phosphor.exe goto failed
set "CHECK=build\checks-%RANDOM%-%RANDOM%"
echo Testing GPU and default loopback. No microphone or nonzero test playback.
start "" /wait bin\Phosphor.exe --verify "%CHECK%\hardware"
if errorlevel 1 goto failed
type "%CHECK%\hardware\checks.txt"
echo Testing WARP.
start "" /wait bin\Phosphor.exe --warp "%CHECK%\software"
if errorlevel 1 goto failed
type "%CHECK%\software\checks.txt"
echo Testing hidden Win32 window.
start "" /wait bin\Phosphor.exe --smoke "%CHECK%\window"
if errorlevel 1 goto failed
type "%CHECK%\window\window.txt"
echo Check images and logs in %CHECK%.
popd
exit /b 0
:failed
echo Checks did not finish. See error.txt under %CHECK%.
popd
exit /b 1
