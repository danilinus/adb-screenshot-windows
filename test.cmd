@echo off
rem Проверки с подставным adb, телефон не нужен.
setlocal
cd /d "%~dp0"
call tools\msvc.cmd x64 || exit /b 1
set OUT=build\tests
if not exist %OUT%\obj mkdir %OUT%\obj
if not exist %OUT%\fake mkdir %OUT%\fake

cl /nologo /std:c++20 /EHsc /MT /W3 /utf-8 /DUNICODE /D_UNICODE tests\fake_adb.cpp /Fo%OUT%\obj\ /Fe%OUT%\fake\adb.exe >nul || exit /b 1
rc /nologo /i res /fo %OUT%\obj\strings.res res\strings.rc || exit /b 1
cl /nologo /MP /std:c++20 /permissive- /EHsc /MT /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /Isrc ^
  tests\tests.cpp src\core.cpp src\settings.cpp src\image.cpp %OUT%\obj\strings.res /Fo%OUT%\obj\ /Fe%OUT%\tests.exe ^
  /link user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib iphlpapi.lib ws2_32.lib windowscodecs.lib windowsapp.lib >nul || exit /b 1
%OUT%\tests.exe
