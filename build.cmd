@echo off
rem Сборка: build.cmd [x64|arm64]. Нужны Visual Studio или Build Tools с набором
rem «Разработка классических приложений на C++» и Windows SDK. Результат — один exe в build\x64 или build\arm64.
setlocal
set ARCH=%~1
if "%ARCH%"=="" set ARCH=x64
cd /d "%~dp0"
call tools\msvc.cmd %ARCH% || exit /b 1
set OUT=build\%ARCH%
if not exist %OUT%\obj mkdir %OUT%\obj

rc /nologo /fo %OUT%\obj\app.res res\app.rc || exit /b 1
cl /nologo /MP /std:c++20 /permissive- /EHsc /O1 /GL /MT /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX ^
  src\app.cpp src\core.cpp src\settings.cpp src\image.cpp src\notify.cpp src\xaml.cpp src\menu.cpp src\settings_window.cpp src\keyhook.cpp ^
  %OUT%\obj\app.res /Fo%OUT%\obj\ /Fe%OUT%\AdbScreenshot.exe ^
  /link /LTCG /SUBSYSTEM:WINDOWS /MANIFEST:NO WindowsApp.lib user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib ^
  dwmapi.lib iphlpapi.lib ws2_32.lib windowscodecs.lib || exit /b 1
echo %OUT%\AdbScreenshot.exe
