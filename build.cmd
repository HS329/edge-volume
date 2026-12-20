@echo off
setlocal
cd /d "%~dp0"
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSW%" (echo Install Visual Studio C++ Build Tools first. & exit /b 1)
for /f "usebackq tokens=*" %%i in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
if not exist "build" mkdir "build"
pushd src || exit /b 1
rc /nologo /fo "..\build\EdgeVolume.res" EdgeVolume.rc || exit /b 1
cl /nologo /std:c++17 /utf-8 /DUNICODE /D_UNICODE /W4 /permissive- /O2 /GL /MT /EHsc /guard:cf EdgeVolume.cpp "..\build\EdgeVolume.res" /Fo:"..\build\EdgeVolume.obj" /Fe:"..\build\EdgeVolume.exe" /link /LTCG /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /Brepro user32.lib shell32.lib gdi32.lib ole32.lib uuid.lib advapi32.lib
set "EC=%errorlevel%"
popd
exit /b %EC%
