// Настройки в реестре, сочетание клавиш, автозапуск и ярлык в меню «Пуск».
#pragma once
#include "core.hpp"

struct Shortcut {
    UINT key = 0;       // виртуальный код
    UINT modifiers = 0; // MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN

    static Shortcut standard() { return {'A', MOD_ALT | MOD_SHIFT}; }
    /// Для глобального нужен Ctrl, Alt или Win либо функциональная клавиша.
    bool valid() const;
    std::wstring label() const;
    /// Что это сочетание обычно делает в программах; пусто — не из известных.
    std::wstring usualAction() const;
    bool operator==(const Shortcut&) const = default;
};

enum class TrayIcon { framedLetters, framedPhone, letters, camera };
std::wstring iconTitle(TrayIcon icon);

/// Как выглядит уведомление о снимке. Ширину задаёт Windows, меняется только расположение.
enum class NotificationStyle { large, side, thumbnail };
std::wstring styleTitle(NotificationStyle style);

class Settings {
public:
    explicit Settings(std::wstring registryKey = L"Software\\danilinus\\ADB Screenshot");

    bool saveToFile = true;
    std::wstring folder;
    /// Путь к adb, указанный вручную; пустой — искать самим.
    std::wstring adbPath;
    bool includeEmulators = true;
    bool showTrayIcon = true;
    TrayIcon trayIcon = TrayIcon::framedLetters;
    NotificationStyle notification = NotificationStyle::thumbnail;
    std::wstring language; // пусто — как в системе
    std::optional<Shortcut> shortcut = Shortcut::standard();
    bool startMenu = true;
    std::wstring lastDeviceID;
    std::wstring lastAddress;

    static std::wstring defaultFolder();
    void save() const;

private:
    std::wstring root;
};

std::wstring executablePath();

/// Автозапуск через ключ Run; аргумент --background отличает вход в систему от запуска пользователем.
namespace LoginItem {
bool enabled();
/// Из временной папки (например, прямо из zip) запускать при входе нечего: файл исчезнет.
bool available();
bool enable();
void disable();
void refresh();
/// Нет ли уже программы, на которую указывает команда автозапуска.
bool needsRefresh(const std::wstring& command);
} // namespace LoginItem

/// Ярлык в меню «Пуск», чтобы приложение находилось поиском.
namespace StartMenu {
void apply(bool wanted);
}
