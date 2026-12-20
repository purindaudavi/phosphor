@echo off
setlocal EnableExtensions
pushd "%~dp0"
if defined VSCMD_VER goto compiler
set "FINDER=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%FINDER%" goto needtools
for /f "usebackq tokens=*" %%i in (`"%FINDER%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto needtools
call "%VSDIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
if errorlevel 1 goto failed
:compiler
if not exist build mkdir build
if not exist bin mkdir bin
set "FLAGS=/nologo /std:c++20 /permissive- /utf-8 /EHsc /W4 /O2 /fp:precise /MT /MP4 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00 /Ibuild /Isrc /Fobuild\\"
for %%s in (screenVS beamVS) do (
  fxc /nologo /O3 /T vs_5_0 /E %%s /Fh build\%%s.h /Vn %%s shaders\crt.hlsl || goto failed
)
for %%s in (fadePS beamPS blurPS finishPS) do (
  fxc /nologo /O3 /T ps_5_0 /E %%s /Fh build\%%s.h /Vn %%s shaders\crt.hlsl || goto failed
)
rc /nologo /fo build\app.res app.rc || goto failed
cl %FLAGS% src\*.cpp build\app.res /Febin\Phosphor.exe /link /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT user32.lib gdi32.lib shell32.lib shlwapi.lib ole32.lib oleaut32.lib comdlg32.lib avrt.lib uuid.lib dxgi.lib d3d11.lib d2d1.lib dwrite.lib windowscodecs.lib windowsapp.lib dwmapi.lib winmm.lib
if errorlevel 1 goto failed
echo Built bin\Phosphor.exe
popd
exit /b 0
:needtools
echo Install VS 2022 Desktop development with C++ and a Windows 10/11 SDK.
:failed
popd
exit /b 1
