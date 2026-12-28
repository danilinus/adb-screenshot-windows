// Системные уведомления Windows: превью снимка, ошибки и ввод IP-адреса.
#pragma once
#include <windows.h>

#include <functional>
#include <string>

#include "settings.hpp"

namespace notify {

/// Действия, которые приходят из уведомления.
inline constexpr const wchar_t* open = L"open";
inline constexpr const wchar_t* reveal = L"reveal";
inline constexpr const wchar_t* settings = L"settings";
inline constexpr const wchar_t* connect = L"connect";
inline constexpr const wchar_t* installAdb = L"install-adb";

/// Нажали на уведомление или кнопку в нём: действие и введённый адрес. Вызывается в потоке интерфейса.
using Handler = std::function<void(const std::wstring& action, const std::wstring& address)>;

/// Регистрирует приложение как источник уведомлений для текущего пользователя.
void init(Handler handler);
/// При выходе уведомления убираются: без приложения кнопки в них не сработают.
void shutdown();

void working(const std::wstring& title);
void done(const std::wstring& title, const std::wstring& device, const std::wstring& warning, const std::wstring& preview,
          NotificationStyle style, bool canReveal);
void failed(const std::wstring& title, const std::wstring& detail);
/// С полем адреса и кнопкой подключения.
void failed(const std::wstring& title, const std::wstring& detail, const std::wstring& address, const std::wstring& example);
/// С одной кнопкой: установить adb или открыть настройки.
void failedWithButton(const std::wstring& title, const std::wstring& detail, const std::wstring& label, const wchar_t* action);
void shortcutTaken(const std::wstring& title, const std::wstring& detail);
void clear();

}  // namespace notify
