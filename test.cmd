@echo off
setlocal
cd /d "%~dp0"
call build.cmd || exit /b 1
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
cl /nologo /std:c++17 /utf-8 /DUNICODE /D_UNICODE /W4 /permissive- /O2 /MT /EHsc tests\SettingsTests.cpp build\EdgeVolume.res /Fo:"build\SettingsTests.obj" /Fe:"build\SettingsTests.exe" /link /SUBSYSTEM:CONSOLE user32.lib shell32.lib gdi32.lib ole32.lib uuid.lib advapi32.lib || exit /b 1
build\SettingsTests.exe
exit /b %errorlevel%