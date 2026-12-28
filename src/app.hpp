// Общие службы приложения.
#pragma once
#include <windows.h>

#include <functional>
#include <string>

namespace app {

/// Выполнить в потоке интерфейса; можно звать из любого потока.
void post(std::function<void()> task);
/// %LOCALAPPDATA%\ADB Screenshot.
std::wstring dataFolder();
void log(const std::wstring& message);

}  // namespace app
