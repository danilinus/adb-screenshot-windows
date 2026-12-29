<div align="center">

<img src="res/icon.png" width="144" height="144" alt="ADB Screenshot icon">

# ADB Screenshot for Windows

**An Android screenshot straight to your clipboard**

From the Start menu or with a keyboard shortcut, without Android Studio or a terminal.

[![Release](https://img.shields.io/github/v/release/danilinus/adb-screenshot-windows?label=release&color=0E8A5A)](https://github.com/danilinus/adb-screenshot-windows/releases/latest)
[![Build](https://github.com/danilinus/adb-screenshot-windows/actions/workflows/build.yml/badge.svg)](https://github.com/danilinus/adb-screenshot-windows/actions/workflows/build.yml)
[![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4)](#installation)
[![License: MIT](https://img.shields.io/badge/license-MIT-1565C0)](LICENSE)

**English** · [Русский](README.md) · [macOS version](https://github.com/danilinus/adb-screenshot-macos)

<img src="docs/images/en/notification.png" width="340" alt="Notification with the screenshot, labelled “Copied and saved”">
&nbsp;&nbsp;
<img src="docs/images/en/settings.png" width="400" alt="Settings window">

</div>

## Features

- **Launch from Start.** Type `adb` and press Enter: the screenshot is on the clipboard and focus is back in the app you were using.
- **Global shortcut.** <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>A</kbd> by default, changeable in Settings. Win shortcuts that Windows keeps for itself (such as <kbd>Win</kbd>+<kbd>Shift</kbd>+<kbd>A</kbd>) work too: the app intercepts them, though not while a window run as administrator is active. <kbd>Win</kbd>+<kbd>L</kbd> cannot be intercepted.
- **Windows notification with a preview.** Click it to open the screenshot; its buttons show the file in Explorer and open Settings. Pick its look in Settings: thumbnail (default), screenshot on the side or large preview.
- **Save to a folder.** `Pictures\ADB Screenshots` by default; choose another folder or turn saving off.
- **Several devices.** A menu opens at the cursor: the last used one first, then phones, then emulators. Pick with a click, Enter or a number key.
- **USB and Wi‑Fi.** If no phone is found, connect one by IP right from the notification; the last address is filled in. A space or comma works as a dot, and the port defaults to 5555. A phone connected both ways is listed once.

The interface is available in 13 languages: English, Russian, Ukrainian, Polish, German, French, Spanish, Italian, Portuguese (Brazil), Turkish, Chinese (Simplified), Japanese and Korean. It follows the system language, or you can pick one in Settings.

Found a translation mistake? Fix `res/strings/<language>.strings` and send a pull request.

## Installation

You need Windows 10 version 2004 or later (or Windows 11) and `adb`. It comes with Android Studio, or install it on its own:

```powershell
winget install Google.PlatformTools
```

1. Download `ADB-Screenshot-Setup.exe` from the [release page](https://github.com/danilinus/adb-screenshot-windows/releases/latest) and run it. One installer covers x64 and ARM; no administrator rights needed.
2. The app is not signed, so Windows may show a SmartScreen warning: click More info → Run anyway.
3. For the shortcut to always work, turn on starting at sign-in in the installer or in Settings.

Without installing: extract `ADB-Screenshot-x64.zip` (or `arm64`) to a permanent folder and run `AdbScreenshot.exe`. It is a single file of about 1 MB.

[USB debugging](https://developer.android.com/studio/debug/dev-options) must be enabled on the phone. For Wi‑Fi on Android 11 and later, [pair the phone](https://developer.android.com/tools/adb#connect-to-a-device-over-wi-fi) once with `adb pair` or in Android Studio.

## Settings

Open them from the icon in the notification area (it may be among the hidden icons, under the `^` arrow); you can also choose how the icon looks. If the icon is off, use the button in the screenshot notification.

`adb` is looked up in `%ANDROID_HOME%` and `%ANDROID_SDK_ROOT%`, then in `%LOCALAPPDATA%\Android\Sdk`, `PATH`, winget links and `C:\platform-tools`. If yours is elsewhere, set it in the "Path to adb" field. If no `adb` is found at all, the notification offers an "Install adb" button: it runs `winget install Google.PlatformTools`, and you accept Google's terms yourself.

No notifications? Check whether Do not disturb is on: in that mode they go straight to the notification center.

## Privacy

The app only talks to `adb` on your computer. It has no analytics or network requests of its own, and screenshots are not sent anywhere.

## Building

You need Visual Studio or Build Tools with the "Desktop development with C++" workload and the Windows SDK. The app is written in C++: Win32 and the XAML built into Windows, with no third-party libraries.

```powershell
.\build.cmd x64
```

```powershell
.\test.cmd
```

The first command builds the app into `build\x64` (`.\build.cmd arm64` for ARM), the second runs checks against a fake adb, no phone needed. The notification area icons are in `res\tray`; `dotnet run --project tools/TrayIcons` redraws them (needs the .NET SDK).

### Releasing a version

Raise the version in `src/version.h`, describe it in [CHANGELOG.md](CHANGELOG.md) and push a `vX.Y.Z` tag. GitHub Actions builds the archives and the installer (Inno Setup, `installer.cmd`), tests it and creates the release.

## Uninstalling

If you used the installer, remove the app under Settings → Apps: it closes itself, and autostart and the shortcut go away. If you extracted the archive, turn off starting at sign-in and the Start menu shortcut in Settings, quit the app and delete its folder. Settings are kept in the registry under `HKCU\Software\danilinus\ADB Screenshot`; the notification icon and the error log are in `%LOCALAPPDATA%\ADB Screenshot`.

## License

[MIT](LICENSE). This project is not affiliated with Google; Android is a trademark of Google LLC.
