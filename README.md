<div align="center">

<img src="res/icon.png" width="144" height="144" alt="Значок ADB Screenshot">

# ADB Screenshot для Windows

**Снимок экрана Android-устройства сразу в буфер обмена**

Из меню «Пуск» или по сочетанию клавиш, без Android Studio и терминала.

[![Релиз](https://img.shields.io/github/v/release/danilinus/adb-screenshot-windows?label=релиз&color=0E8A5A)](https://github.com/danilinus/adb-screenshot-windows/releases/latest)
[![Сборка](https://github.com/danilinus/adb-screenshot-windows/actions/workflows/build.yml/badge.svg)](https://github.com/danilinus/adb-screenshot-windows/actions/workflows/build.yml)
[![Windows 10 и 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4)](#установка)
[![Лицензия: MIT](https://img.shields.io/badge/лицензия-MIT-1565C0)](LICENSE)

[English](README.en.md) · **Русский** · [Версия для macOS](https://github.com/danilinus/adb-screenshot-macos)

<img src="docs/images/ru/notification.png" width="340" alt="Уведомление со снимком и подписью «Скопировано и сохранено»">
&nbsp;&nbsp;
<img src="docs/images/ru/settings.png" width="400" alt="Окно настроек">

</div>

## Возможности

- **Запуск из «Пуска».** Наберите `adb` или `скриншот` и нажмите Enter: снимок уже в буфере, а фокус вернулся в программу, где вы работали.
- **Глобальное сочетание клавиш.** По умолчанию <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>A</kbd>, меняется в настройках.
- **Уведомление Windows с превью.** Щелчок открывает снимок, кнопки показывают файл в Проводнике и открывают настройки. Вид выбирается в настройках: миниатюра (по умолчанию), снимок сбоку или большое превью.
- **Сохранение в папку.** По умолчанию «Изображения\ADB Screenshots»; папку можно сменить, а сохранение — выключить.
- **Несколько устройств.** Откроется меню у курсора: первым стоит последнее использованное, затем телефоны, затем эмуляторы. Выбрать можно щелчком, клавишей Enter или цифрой.
- **USB и Wi‑Fi.** Если телефон не найден, его можно подключить по IP прямо из уведомления: последний адрес уже подставлен. Вместо точки можно ставить пробел или запятую, без порта используется 5555. Телефон, подключённый обоими способами, показывается один раз.

Интерфейс на 13 языках: русский, английский, украинский, польский, немецкий, французский, испанский, итальянский, португальский (Бразилия), турецкий, китайский (упрощённый), японский и корейский. По умолчанию язык как в системе, другой можно выбрать в настройках.

Нашли неточность в переводе? Исправьте `res/strings/<язык>.strings` и пришлите pull request.

## Установка

Нужны Windows 10 версии 2004 или новее (или Windows 11) и `adb`. Он ставится вместе с Android Studio или отдельно:

```powershell
winget install Google.PlatformTools
```

1. Скачайте `ADB-Screenshot-x64.zip` со [страницы релиза](https://github.com/danilinus/adb-screenshot-windows/releases/latest). Для компьютеров на ARM есть `ADB-Screenshot-arm64.zip`.
2. Распакуйте архив в постоянную папку, например `%LOCALAPPDATA%\Programs\ADB Screenshot`, и запустите `AdbScreenshot.exe`. Это один файл около 1 МБ: устанавливать его и что-то докачивать не нужно.
3. Приложение не подписано, поэтому Windows может показать предупреждение SmartScreen: нажмите «Подробнее» → «Выполнить в любом случае».
4. Чтобы сочетание клавиш работало всегда, включите в настройках «Запускать при входе в систему».

На телефоне должна быть включена [отладка по USB](https://developer.android.com/studio/debug/dev-options?hl=ru). Для Wi‑Fi на Android 11 и новее телефон нужно один раз [связать с компьютером](https://developer.android.com/tools/adb?hl=ru#connect-to-a-device-over-wi-fi) командой `adb pair` или в Android Studio.

## Настройки

Откройте их из значка в области уведомлений (он может быть среди скрытых значков, под стрелкой `^`); вид значка тоже можно выбрать. Если значок выключен — кнопкой в уведомлении о снимке.

`adb` ищется в `%ANDROID_HOME%` и `%ANDROID_SDK_ROOT%`, затем в `%LOCALAPPDATA%\Android\Sdk`, в `PATH`, среди ссылок winget и в `C:\platform-tools`.

Уведомлений не видно? Проверьте, не включён ли режим «Не беспокоить»: в нём они сразу попадают в центр уведомлений.

## Приватность

Приложение обращается только к `adb` на вашем компьютере. Аналитики и собственных сетевых запросов в нём нет, снимки никуда не отправляются.

## Сборка

Нужны Visual Studio или Build Tools с набором «Разработка классических приложений на C++» и Windows SDK. Приложение написано на C++: Win32 и встроенный в Windows XAML, без сторонних библиотек.

```powershell
.\build.cmd x64
```

```powershell
.\test.cmd
```

Первая команда собирает приложение в `build\x64` (`.\build.cmd arm64` — для ARM), вторая запускает проверки с подставным adb, телефон не нужен. Значки для области уведомлений лежат в `res\tray`; перерисовать их можно командой `dotnet run --project tools/TrayIcons` (нужен .NET SDK).

### Выпуск версии

Поднимите версию в `src/version.h`, опишите её в [CHANGELOG.md](CHANGELOG.md) и отправьте тег `vX.Y.Z`. GitHub Actions соберёт архивы и создаст релиз.

## Удаление

Выключите в настройках «Запускать при входе в систему» и «Находить в меню „Пуск“», завершите приложение и удалите его папку. Настройки хранятся в реестре, в `HKCU\Software\danilinus\ADB Screenshot`; значок уведомлений и журнал ошибок — в `%LOCALAPPDATA%\ADB Screenshot`.

## Лицензия

[MIT](LICENSE). Проект не связан с Google; Android — товарный знак Google LLC.
