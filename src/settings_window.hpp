// Окно настроек в духе «Параметров» Windows 11.
#pragma once
#include <windows.h>

#include <functional>

#include "settings.hpp"

struct SettingsHost {
    Settings* settings = nullptr;
    /// Сохранить настройки и применить их: значок, язык, меню «Пуск».
    std::function<void()> changed;
    std::function<bool()> registerShortcut;
    std::function<void()> releaseShortcut;
    std::function<void()> openFolder;
    bool shortcutFailed = false;
    /// Сочетание занято Windows или другой программой и работает через перехват клавиш.
    bool shortcutIntercepted = false;
};

namespace settings_window {

void show(SettingsHost& host);
/// Перестроить открытое окно: сменились тема, язык или значения.
void rebuild();
HWND window();
/// Запись сочетания и клавиши XAML. true — сообщение обработано.
bool preTranslate(MSG const& message);
void destroy();

}  // namespace settings_window
