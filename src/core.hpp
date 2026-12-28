// Всё, что не связано с интерфейсом: adb, устройства, адреса, файлы, переводы.
#pragma once
#include <windows.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

std::wstring widen(std::string_view text);
std::string narrow(std::wstring_view text);

// ---- Переводы. Ключ — английская строка, как в macOS-версии ----

std::map<std::wstring, std::wstring> parseStrings(std::string_view utf8);
/// Подходящий перевод для списка языков системы; пустая строка, если такого нет.
std::wstring bestLanguage(const std::vector<std::wstring>& preferences, const std::vector<std::wstring>& languages);
const std::vector<std::wstring>& languages();
std::wstring languageName(const std::wstring& code);
/// Пустой код означает «как в системе».
void chooseLanguage(const std::wstring& code);
/// Строка на выбранном языке; %@ заменяется на arg.
std::wstring L(const char* key, const std::wstring& arg = L"");  // ключ в UTF-8

// ---- adb ----

struct ShotError {
    std::wstring title, detail;
    /// Поможет ли подключение по IP: тогда в уведомлении появится кнопка.
    bool offersConnect = false;
    /// adb не найден: в уведомлении будет кнопка установки.
    bool offersInstall = false;
    /// Путь из настроек не подошёл: кнопка настроек.
    bool offersSettings = false;
};

struct Device {
    std::wstring serial;
    /// Постоянный идентификатор: у телефона не зависит от способа подключения.
    std::wstring id;
    std::wstring name;
    bool emulator = false;

    bool wireless() const;
    std::wstring connection() const;
};

/// Порядок: последнее использованное, затем телефоны (USB раньше Wi‑Fi), затем эмуляторы.
std::vector<Device> arrange(std::vector<Device> devices, const std::wstring& lastUsedID);

/// Путь, указанный вручную: сам adb.exe, папка с ним или папка Android SDK. Пустая строка, если adb там нет.
std::wstring resolveAdb(const std::wstring& typed);

struct Adb {
    std::wstring path;

    /// chosen — путь из настроек; пустой означает искать самим. Бросает ShotError, если adb.exe не найден.
    static Adb locate(const std::wstring& chosen = L"");
    std::string run(const std::vector<std::wstring>& args, DWORD timeoutMs) const;
    std::vector<Device> devices(bool includeEmulators, const std::wstring& lastUsedID) const;
    Device connect(const std::wstring& address) const;
    std::optional<Device> describe(const std::wstring& serial) const;
    std::string screenshot(const Device& device) const;
};

// ---- Адрес телефона ----

/// «адрес:порт», порт по умолчанию 5555.
std::optional<std::wstring> parseAddress(std::wstring_view input);
/// Пробел и запятая становятся точкой, после четвёртого числа — двоеточием.
std::wstring cleanAddressInput(std::wstring_view input, std::wstring_view before, std::wstring_view after);
/// Части адреса, которые маска закрывает целиком, с точкой на конце. Числа в порядке хоста.
std::wstring networkPrefix(uint32_t address, uint32_t mask);
std::wstring localNetworkPrefix();

// ---- Файлы ----

std::wstring saveShot(const std::string& png, const std::wstring& deviceName, const std::wstring& folder, const SYSTEMTIME& time);
bool fileExists(const std::wstring& path);
