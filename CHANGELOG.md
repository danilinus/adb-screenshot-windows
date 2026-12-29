# История версий

## 1.0.2

- Можно назначить сочетания с Win, которые Windows держит за собой, например Win + Shift + A. / Win shortcuts that Windows keeps for itself, such as Win + Shift + A, can now be assigned.
- Если сочетание занято Windows или другой программой, настройки предупреждают об этом. / Settings warn when Windows or another app already uses the shortcut.
- Настройки предупреждают и о привычных сочетаниях вроде Ctrl + C. / They also warn about familiar shortcuts such as Ctrl + C.

Приложение не подписано: если Windows покажет предупреждение SmartScreen, нажмите «Подробнее» → «Выполнить в любом случае». / The app is not signed: if SmartScreen warns you, click More info → Run anyway.

## 1.0.1

- Если adb не найден, в уведомлении есть кнопка «Установить adb». / When adb is missing, the notification has an "Install adb" button.
- Путь к adb можно указать в настройках. / The path to adb can be set in Settings.
- Добавлен установщик `ADB-Screenshot-Setup.exe` для x64 и ARM64: не требует прав администратора, при обновлении сам закрывает и снова запускает приложение, при удалении убирает автозапуск и ярлык. / Added the `ADB-Screenshot-Setup.exe` installer for x64 and ARM64: no administrator rights needed, it closes and restarts the app on update and removes autostart and the shortcut on uninstall.

Приложение не подписано: если Windows покажет предупреждение SmartScreen, нажмите «Подробнее» → «Выполнить в любом случае». / The app is not signed: if SmartScreen warns you, click More info → Run anyway.

## 1.0.0

- Первая версия для Windows с функциями [ADB Screenshot для macOS](https://github.com/danilinus/adb-screenshot-macos) 1.4.0: снимок в буфер обмена из «Пуска» или по Alt+Shift+A, сохранение в папку, выбор из нескольких устройств, подключение по IP, 13 языков. / First Windows release with the features of ADB Screenshot 1.4.0 for macOS: screenshot to the clipboard from Start or with Alt+Shift+A, saving to a folder, choosing among devices, connecting by IP, 13 languages.
- Результат показывается уведомлением Windows с превью, его вид выбирается в настройках. / The result is shown as a Windows notification with a preview; its look is chosen in Settings.

Приложение не подписано: если Windows покажет предупреждение SmartScreen, нажмите «Подробнее» → «Выполнить в любом случае». / The app is not signed: if SmartScreen warns you, click More info → Run anyway.
