#include "settings.hpp"

#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

bool Shortcut::valid() const {
    if (modifiers == MOD_WIN && key == 'L') return false;  // блокировку экрана не перехватить
    return (modifiers & (MOD_CONTROL | MOD_ALT | MOD_WIN)) != 0 || (key >= VK_F1 && key <= VK_F24);
}

std::wstring Shortcut::label() const {
    std::wstring result;
    if (modifiers & MOD_WIN) result += L"Win + ";
    if (modifiers & MOD_CONTROL) result += L"Ctrl + ";
    if (modifiers & MOD_ALT) result += L"Alt + ";
    if (modifiers & MOD_SHIFT) result += L"Shift + ";
    // Буквы и цифры по виртуальному коду латинские при любой раскладке.
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) return result + (wchar_t)key;
    if (key >= VK_F1 && key <= VK_F24) return result + L"F" + std::to_wstring(key - VK_F1 + 1);
    static const std::map<UINT, const wchar_t*> names = {
        {VK_SPACE, L"Space"}, {VK_RETURN, L"Enter"},  {VK_TAB, L"Tab"},       {VK_BACK, L"Backspace"}, {VK_DELETE, L"Delete"},
        {VK_INSERT, L"Insert"}, {VK_HOME, L"Home"},   {VK_END, L"End"},       {VK_PRIOR, L"Page Up"},  {VK_NEXT, L"Page Down"},
        {VK_LEFT, L"←"},      {VK_RIGHT, L"→"},       {VK_UP, L"↑"},          {VK_DOWN, L"↓"},         {VK_SNAPSHOT, L"PrtScn"},
        {VK_ESCAPE, L"Esc"},  {VK_PAUSE, L"Pause"}};
    auto found = names.find(key);
    if (found != names.end()) return result + found->second;
    UINT character = MapVirtualKeyW(key, MAPVK_VK_TO_CHAR) & 0x7FFF;
    if (character > 32) return result + (wchar_t)character;
    return result + L"#" + std::to_wstring(key);
}

std::wstring Shortcut::usualAction() const {
    // Только то, что Windows считает свободным: занятое ею самой видно по отказу в регистрации.
    struct Known {
        UINT modifiers, key;
        const char* action;  // ключ перевода
    };
    constexpr UINT ctrl = MOD_CONTROL, shift = MOD_SHIFT, alt = MOD_ALT;
    static const Known known[] = {
        {ctrl, 'C', "Copy"},          {ctrl, VK_INSERT, "Copy"},      {ctrl, 'V', "Paste"},
        {ctrl | shift, 'V', "Paste"}, {ctrl, 'X', "Cut"},             {ctrl, 'Z', "Undo"},
        {ctrl, 'Y', "Redo"},          {ctrl | shift, 'Z', "Redo"},    {ctrl, 'A', "Select all"},
        {ctrl, 'S', "Save"},          {ctrl, 'F', "Find"},            {0, VK_F3, "Find"},
        {ctrl, 'N', "New"},           {ctrl, 'O', "Open"},            {ctrl, 'P', "Print"},
        {ctrl, 'T', "New tab"},       {ctrl, 'W', "Close tab"},       {ctrl, 'R', "Refresh"},
        {0, VK_F5, "Refresh"},        {0, VK_F1, "Help"},             {0, VK_F2, "Rename"},
        {0, VK_F11, "Full screen"},   {alt, VK_LEFT, "Back"},         {alt, VK_RIGHT, "Forward"},
        {alt, VK_ESCAPE, "Switch windows"},                            {alt, VK_SNAPSHOT, "Window screenshot"},
        {MOD_WIN, 'V', "Clipboard history"},
    };
    for (auto const& entry : known)
        if (entry.modifiers == modifiers && entry.key == key) return L(entry.action);
    return L"";
}

std::wstring iconTitle(TrayIcon icon) {
    switch (icon) {
        case TrayIcon::framedLetters: return L("ADB in a frame");
        case TrayIcon::framedPhone: return L("Phone in a frame");
        case TrayIcon::letters: return L("ADB");
        default: return L("Camera");
    }
}

std::wstring styleTitle(NotificationStyle style) {
    switch (style) {
        case NotificationStyle::large: return L("Large preview");
        case NotificationStyle::side: return L("Preview on the side");
        default: return L("Thumbnail");
    }
}

// ---- Реестр ----

static std::optional<std::wstring> readString(const std::wstring& key, const wchar_t* name) {
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS) return std::nullopt;
    std::wstring value(size / sizeof(wchar_t), 0);
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_SZ, nullptr, value.data(), &size) != ERROR_SUCCESS) return std::nullopt;
    value.resize(wcsnlen(value.c_str(), value.size()));
    return value;
}

static std::optional<DWORD> readNumber(const std::wstring& key, const wchar_t* name) {
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS) return std::nullopt;
    return value;
}

static bool writeString(const std::wstring& key, const wchar_t* name, const std::wstring& value) {
    return RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t))) ==
           ERROR_SUCCESS;
}

static void writeNumber(const std::wstring& key, const wchar_t* name, DWORD value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_DWORD, &value, sizeof(value));
}

static std::wstring knownFolder(REFKNOWNFOLDERID id) {
    PWSTR path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path))) result = path;
    CoTaskMemFree(path);
    return result;
}

std::wstring Settings::defaultFolder() { return knownFolder(FOLDERID_Pictures) + L"\\ADB Screenshots"; }

static const wchar_t* iconNames[] = {L"framedLetters", L"framedPhone", L"letters", L"camera"};
static const wchar_t* styleNames[] = {L"large", L"side", L"thumbnail"};

Settings::Settings(std::wstring registryKey) : root(std::move(registryKey)) {
    auto flag = [&](const wchar_t* name, bool fallback) {
        auto value = readNumber(root, name);
        return value ? *value != 0 : fallback;
    };
    saveToFile = flag(L"saveToFile", true);
    includeEmulators = flag(L"includeEmulators", true);
    showTrayIcon = flag(L"showTrayIcon", true);
    startMenu = flag(L"startMenu", true);
    folder = readString(root, L"folder").value_or(defaultFolder());
    adbPath = readString(root, L"adbPath").value_or(L"");
    language = readString(root, L"language").value_or(L"");
    lastDeviceID = readString(root, L"lastDevice").value_or(L"");
    lastAddress = readString(root, L"lastAddress").value_or(L"");
    std::wstring icon = readString(root, L"trayIcon").value_or(L"");
    for (int i = 0; i < 4; i++)
        if (icon == iconNames[i]) trayIcon = (TrayIcon)i;
    std::wstring style = readString(root, L"notification").value_or(L"");
    for (int i = 0; i < 3; i++)
        if (style == styleNames[i]) notification = (NotificationStyle)i;
    // Ноль означает «сочетание отключено», отсутствие значения — «по умолчанию».
    if (auto key = readNumber(root, L"shortcutKey")) {
        if (*key)
            shortcut = Shortcut{*key, readNumber(root, L"shortcutModifiers").value_or(0)};
        else
            shortcut = std::nullopt;
    }
}

void Settings::save() const {
    writeNumber(root, L"saveToFile", saveToFile);
    writeNumber(root, L"includeEmulators", includeEmulators);
    writeNumber(root, L"showTrayIcon", showTrayIcon);
    writeNumber(root, L"startMenu", startMenu);
    writeString(root, L"folder", folder);
    writeString(root, L"adbPath", adbPath);
    writeString(root, L"language", language);
    writeString(root, L"lastDevice", lastDeviceID);
    writeString(root, L"lastAddress", lastAddress);
    writeString(root, L"trayIcon", iconNames[(int)trayIcon]);
    writeString(root, L"notification", styleNames[(int)notification]);
    writeNumber(root, L"shortcutKey", shortcut ? shortcut->key : 0);
    writeNumber(root, L"shortcutModifiers", shortcut ? shortcut->modifiers : 0);
}

std::wstring executablePath() {
    std::wstring path(32768, 0);
    path.resize(GetModuleFileNameW(nullptr, path.data(), (DWORD)path.size()));
    return path;
}

// ---- Автозапуск ----

static const wchar_t* runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* approvedKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
static const wchar_t* runName = L"ADB Screenshot";

bool LoginItem::enabled() {
    if (!readString(runKey, runName)) return false;
    // Автозапуск могли выключить в диспетчере задач.
    BYTE state[12] = {};
    DWORD size = sizeof(state);
    if (RegGetValueW(HKEY_CURRENT_USER, approvedKey, runName, RRF_RT_REG_BINARY, nullptr, state, &size) != ERROR_SUCCESS) return true;
    return (state[0] & 1) == 0;
}

bool LoginItem::available() {
    std::wstring path = executablePath();
    wchar_t temp[MAX_PATH + 1], full[32768];
    GetTempPathW(MAX_PATH + 1, temp);
    DWORD n = GetLongPathNameW(temp, full, 32768);
    std::wstring folder = n && n < 32768 ? full : temp;
    if (path.size() > folder.size() && _wcsnicmp(path.c_str(), folder.c_str(), folder.size()) == 0) return false;
    return path.size() < 3 || GetDriveTypeW(path.substr(0, 3).c_str()) != DRIVE_CDROM;
}

bool LoginItem::enable() {
    if (!writeString(runKey, runName, L"\"" + executablePath() + L"\" --background")) return false;
    RegDeleteKeyValueW(HKEY_CURRENT_USER, approvedKey, runName);
    return true;
}

void LoginItem::disable() { RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, runName); }

bool LoginItem::needsRefresh(const std::wstring& command) {
    size_t end = command.size() > 1 && command[0] == L'"' ? command.find(L'"', 1) : std::wstring::npos;
    return end == std::wstring::npos || !fileExists(command.substr(1, end - 1));
}

/// Приложение могли переместить: обновляем путь. Если прежняя копия на месте, автозапуск остаётся за ней.
void LoginItem::refresh() {
    auto command = readString(runKey, runName);
    if (command && available() && needsRefresh(*command)) writeString(runKey, runName, L"\"" + executablePath() + L"\" --background");
}

// ---- Меню «Пуск» ----

/// Куда ведёт ярлык; пусто, если его нет.
static std::wstring shortcutTarget(const std::wstring& link) {
    ComPtr<IShellLinkW> shell;
    ComPtr<IPersistFile> file;
    wchar_t target[MAX_PATH] = {};
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shell))) || FAILED(shell.As(&file)) ||
        FAILED(file->Load(link.c_str(), STGM_READ)) || FAILED(shell->GetPath(target, MAX_PATH, nullptr, SLGP_RAWPATH)))
        return L"";
    return target;
}

void StartMenu::apply(bool wanted) {
    std::wstring programs = knownFolder(FOLDERID_Programs);
    if (programs.empty()) return;
    std::wstring own = executablePath();
    std::wstring name = L("ADB Screenshot");
    std::wstring link = programs + L"\\" + name + L".lnk";

    // Убираем свои ярлыки с названиями на других языках.
    for (const wchar_t* other : {L"ADB Screenshot", L"ADB Скриншот"}) {
        std::wstring old = programs + L"\\" + other + L".lnk";
        if ((!wanted || old != link) && _wcsicmp(shortcutTarget(old).c_str(), own.c_str()) == 0) DeleteFileW(old.c_str());
    }
    std::wstring current = shortcutTarget(link);
    if (!wanted) {
        if (_wcsicmp(current.c_str(), own.c_str()) == 0) DeleteFileW(link.c_str());
        return;
    }
    if (!LoginItem::available() || (!current.empty() && fileExists(current))) return;
    ComPtr<IShellLinkW> shell;
    ComPtr<IPersistFile> file;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shell)))) return;
    shell->SetPath(own.c_str());
    shell->SetDescription(L("Take ADB Screenshot").c_str());
    if (SUCCEEDED(shell.As(&file))) file->Save(link.c_str(), TRUE);
}
