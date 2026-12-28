@echo off
rem Находит Visual Studio и настраивает компилятор: msvc.cmd [x64|arm64].
set VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe
if not exist "%VSWHERE%" (echo Не найдены Visual Studio Build Tools. & exit /b 1)
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (echo Не установлен набор инструментов C++. & exit /b 1)
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
set TARGET=x64
if /i "%~1"=="arm64" set TARGET=x64_arm64
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" %TARGET% >nul
