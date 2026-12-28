@echo off
rem Установщик: dist\ADB-Screenshot-Setup.exe. Сначала build.cmd x64 и build.cmd arm64; нужен Inno Setup 6.
setlocal
cd /d "%~dp0"
for /f "tokens=3" %%v in ('findstr /c:"#define APP_VERSION " src\version.h') do set "VERSION=%%~v"
set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" (echo Не найден Inno Setup 6. & exit /b 1)
"%ISCC%" /Qp "/DAppVersion=%VERSION%" installer\setup.iss || exit /b 1
echo dist\ADB-Screenshot-Setup.exe
