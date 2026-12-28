#include <winsock2.h>

#include "core.hpp"

#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cwctype>
#include <mutex>
#include <regex>
#include <thread>

std::wstring widen(std::string_view text) {
    if (text.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0);
    std::wstring result(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), result.data(), n);
    return result;
}

std::string narrow(std::wstring_view text) {
    if (text.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    std::string result(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), result.data(), n, nullptr, nullptr);
    return result;
}

// ---- Переводы ----

std::map<std::wstring, std::wstring> parseStrings(std::string_view utf8) {
    std::wstring s = widen(utf8);
    std::map<std::wstring, std::wstring> result;
    std::vector<std::wstring> quoted;
    for (size_t i = 0; i < s.size(); i++) {
        if (s.compare(i, 2, L"/*") == 0) {
            size_t end = s.find(L"*/", i + 2);
            i = end == std::wstring::npos ? s.size() : end + 1;
        } else if (s.compare(i, 2, L"//") == 0) {
            size_t end = s.find(L'\n', i);
            i = end == std::wstring::npos ? s.size() : end;
        } else if (s[i] == L'"') {
            std::wstring value;
            for (i++; i < s.size() && s[i] != L'"'; i++) {
                if (s[i] == L'\\' && i + 1 < s.size()) {
                    wchar_t c = s[++i];
                    value += c == L'n' ? L'\n' : c == L't' ? L'\t' : c;
                } else {
                    value += s[i];
                }
            }
            quoted.push_back(value);
        } else if (s[i] == L';') {
            if (quoted.size() == 2) result[quoted[0]] = quoted[1];
            quoted.clear();
        }
    }
    return result;
}

static std::wstring lower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

std::wstring bestLanguage(const std::vector<std::wstring>& preferences, const std::vector<std::wstring>& available) {
    for (const auto& preference : preferences) {
        std::wstring p = lower(preference);
        for (const auto& code : available)
            if (lower(code) == p) return code;
        std::wstring primary = p.substr(0, p.find(L'-'));
        // Традиционного китайского нет, упрощённый вместо него не подставляем.
        if (primary == L"zh" && (p.find(L"-tw") != std::wstring::npos || p.find(L"-hk") != std::wstring::npos ||
                                 p.find(L"-mo") != std::wstring::npos || p.find(L"hant") != std::wstring::npos))
            continue;
        for (const auto& code : available)
            if (lower(code.substr(0, code.find(L'-'))) == primary) return code;
    }
    return L"";
}

static std::string_view resource(const wchar_t* name) {
    HRSRC found = FindResourceW(nullptr, name, MAKEINTRESOURCEW(10) /* RCDATA */);
    if (!found) return {};
    HGLOBAL loaded = LoadResource(nullptr, found);
    return {(const char*)LockResource(loaded), SizeofResource(nullptr, found)};
}

const std::vector<std::wstring>& languages() {
    static const std::vector<std::wstring> codes = {L"de", L"en", L"es", L"fr", L"it", L"pl", L"pt-BR",
                                                    L"tr", L"ru", L"uk", L"zh-Hans", L"ja", L"ko"};
    return codes;
}

std::wstring languageName(const std::wstring& code) {
    static const std::map<std::wstring, std::wstring> names = {
        {L"de", L"Deutsch"},           {L"en", L"English"},   {L"es", L"Español"},  {L"fr", L"Français"},
        {L"it", L"Italiano"},          {L"pl", L"Polski"},    {L"pt-BR", L"Português (Brasil)"},
        {L"tr", L"Türkçe"},            {L"ru", L"Русский"},   {L"uk", L"Українська"},
        {L"zh-Hans", L"简体中文"},     {L"ja", L"日本語"},    {L"ko", L"한국어"}};
    auto found = names.find(code);
    return found == names.end() ? code : found->second;
}

static std::map<std::wstring, std::wstring> table;
static std::mutex tableLock;

void chooseLanguage(const std::wstring& code) {
    std::wstring language = code;
    if (language.empty()) {
        std::vector<std::wstring> preferences;
        ULONG count = 0, size = 0;
        GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size);
        std::wstring buffer(size, 0);
        if (size && GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, buffer.data(), &size))
            for (const wchar_t* p = buffer.c_str(); *p; p += wcslen(p) + 1) preferences.push_back(p);
        language = bestLanguage(preferences, languages());
    }
    if (language.empty()) language = L"en";

    std::wstring name = L"STRINGS_" + language;
    for (auto& c : name) c = c == L'-' ? L'_' : (wchar_t)towupper(c);
    auto loaded = parseStrings(resource(name.c_str()));
    std::lock_guard lock(tableLock);
    table = std::move(loaded);
}

std::wstring L(const char* key, const std::wstring& arg) {
    std::wstring wide = widen(key);
    std::wstring result;
    {
        std::lock_guard lock(tableLock);
        auto found = table.find(wide);
        result = found == table.end() ? wide : found->second;
    }
    size_t at = result.find(L"%@");
    if (at != std::wstring::npos) result.replace(at, 2, arg);
    return result;
}

// ---- adb ----

bool Device::wireless() const {
    return !emulator && (serial.find(L':') != std::wstring::npos || serial.find(L"._adb-tls") != std::wstring::npos);
}

std::wstring Device::connection() const { return emulator ? L("emulator") : wireless() ? L"Wi‑Fi" : L"USB"; }

std::vector<Device> arrange(std::vector<Device> devices, const std::wstring& lastUsedID) {
    auto rank = [](const Device& d) { return d.emulator ? 2 : d.wireless() ? 1 : 0; };
    std::stable_sort(devices.begin(), devices.end(), [&](const Device& a, const Device& b) { return rank(a) < rank(b); });
    std::vector<Device> unique;
    for (auto& d : devices)
        if (std::none_of(unique.begin(), unique.end(), [&](const Device& u) { return u.id == d.id; })) unique.push_back(d);
    auto last = std::find_if(unique.begin(), unique.end(), [&](const Device& d) { return d.id == lastUsedID; });
    if (last != unique.end()) std::rotate(unique.begin(), last, last + 1);
    return unique;
}

bool fileExists(const std::wstring& path) {
    DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring environment(const wchar_t* name) {
    DWORD n = GetEnvironmentVariableW(name, nullptr, 0);
    if (!n) return L"";
    std::wstring value(n, 0);
    value.resize(GetEnvironmentVariableW(name, value.data(), n));
    return value;
}

// Explorer копирует путь в кавычках, поэтому они отбрасываются вместе с пробелами.
static std::wstring trimmed(const std::wstring& typed) {
    size_t start = typed.find_first_not_of(L" \t\""), end = typed.find_last_not_of(L" \t\"");
    return start == std::wstring::npos ? L"" : typed.substr(start, end - start + 1);
}

std::wstring resolveAdb(const std::wstring& typed) {
    std::wstring path = trimmed(typed);
    if (path.rfind(L"~\\", 0) == 0) path = environment(L"USERPROFILE") + path.substr(1);
    wchar_t expanded[32768] = {};
    DWORD n = ExpandEnvironmentStringsW(path.c_str(), expanded, 32768);
    if (n && n <= 32768) path = expanded;
    while (path.size() > 3 && path.back() == L'\\') path.pop_back();
    // Только полный путь: относительный искался бы в текущей папке.
    if (path.size() < 3 || (path[1] != L':' && path.rfind(L"\\\\", 0) != 0)) return L"";
    if (fileExists(path)) return path.size() > 4 && _wcsicmp(path.c_str() + path.size() - 4, L".exe") == 0 ? path : L"";
    for (const wchar_t* inside : {L"\\adb.exe", L"\\platform-tools\\adb.exe"})
        if (fileExists(path + inside)) return path + inside;
    return L"";
}

// PATH из реестра: после установки Platform-Tools у работающего приложения остаётся старый.
static std::wstring storedPath(HKEY root, const wchar_t* key) {
    std::wstring value(32768, 0);
    DWORD size = (DWORD)(value.size() * sizeof(wchar_t));
    if (RegGetValueW(root, key, L"Path", RRF_RT_REG_SZ, nullptr, value.data(), &size) != ERROR_SUCCESS) return L"";
    value.resize(wcslen(value.c_str()));
    return value;
}

Adb Adb::locate(const std::wstring& chosen) {
    if (!trimmed(chosen).empty()) {
        std::wstring path = resolveAdb(chosen);
        if (!path.empty()) return Adb{path};
        ShotError error{L("adb not found"), L("Check the path to adb in Settings")};
        error.offersSettings = true;
        throw error;
    }
    std::vector<std::wstring> candidates;
    for (const wchar_t* variable : {L"ANDROID_HOME", L"ANDROID_SDK_ROOT"}) {
        std::wstring root = environment(variable);
        if (!root.empty()) candidates.push_back(root + L"\\platform-tools\\adb.exe");
    }
    std::wstring local = environment(L"LOCALAPPDATA");
    candidates.push_back(local + L"\\Android\\Sdk\\platform-tools\\adb.exe"); // Android Studio
    // PATH: winget, scoop, chocolatey и ручная установка. Текущую папку не берём.
    std::wstring path = environment(L"PATH") + L";" + storedPath(HKEY_CURRENT_USER, L"Environment") + L";" +
                        storedPath(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment");
    for (size_t start = 0; start < path.size();) {
        size_t end = path.find(L';', start);
        if (end == std::wstring::npos) end = path.size();
        std::wstring folder = path.substr(start, end - start);
        folder.erase(std::remove(folder.begin(), folder.end(), L'"'), folder.end());
        if (folder.size() > 2 && (folder[1] == L':' || folder.rfind(L"\\\\", 0) == 0)) candidates.push_back(folder + L"\\adb.exe");
        start = end + 1;
    }
    candidates.push_back(local + L"\\Microsoft\\WinGet\\Links\\adb.exe");
    candidates.push_back(environment(L"USERPROFILE") + L"\\scoop\\apps\\adb\\current\\platform-tools\\adb.exe");
    candidates.push_back(L"C:\\platform-tools\\adb.exe");

    for (const auto& candidate : candidates)
        if (fileExists(candidate)) return Adb{candidate};
    ShotError error{L("adb not found"), L("Install Android SDK Platform-Tools")};
    error.offersInstall = true;
    throw error;
}

/// Экранирование аргумента по правилам разбора командной строки Windows.
static std::wstring quote(const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\"") == std::wstring::npos) return argument;
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (wchar_t c : argument) {
        if (c == L'\\') {
            slashes++;
        } else {
            if (c == L'"') result.append(slashes + 1, L'\\');
            slashes = 0;
        }
        result += c;
    }
    result.append(slashes, L'\\');
    return result + L"\"";
}

std::string Adb::run(const std::vector<std::wstring>& args, DWORD timeoutMs) const {
    auto failed = [] {
        DWORD code = GetLastError();
        wchar_t* message = nullptr;
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                       (wchar_t*)&message, 0, nullptr);
        std::wstring detail = message ? message : std::to_wstring(code);
        LocalFree(message);
        return ShotError{L("Could not run adb"), detail};
    };

    // Наследуются только эти три дескриптора: несколько adb запускаются одновременно.
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    HANDLE read = nullptr, write = nullptr;
    if (!CreatePipe(&read, &write, &inherit, 1 << 20)) throw failed();
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);

    std::wstring command = quote(path);
    for (const auto& a : args) command += L" " + quote(a);

    HANDLE handles[] = {write, nul};
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<char> attributes(size);
    auto list = (LPPROC_THREAD_ATTRIBUTE_LIST)attributes.data();
    InitializeProcThreadAttributeList(list, 1, 0, &size);
    UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), nullptr, nullptr);

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = nul;
    startup.StartupInfo.hStdOutput = write;
    startup.StartupInfo.hStdError = nul;
    startup.lpAttributeList = list;

    PROCESS_INFORMATION process{};
    // Рабочая папка — папка adb: сервер adb остаётся работать и не должен держать нашу.
    std::wstring folder = path.substr(0, path.find_last_of(L"\\/"));
    BOOL started = CreateProcessW(path.c_str(), command.data(), nullptr, nullptr, TRUE,
                                  CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, folder.c_str(), &startup.StartupInfo, &process);
    DWORD error = GetLastError();
    DeleteProcThreadAttributeList(list);
    CloseHandle(write);
    CloseHandle(nul);
    if (!started) {
        CloseHandle(read);
        SetLastError(error);
        throw failed();
    }

    // Конца канала не ждём: его может держать открытым сервер adb. Читаем, пока жив сам процесс.
    std::string output;
    char buffer[65536];
    ULONGLONG deadline = GetTickCount64() + timeoutMs;
    bool timedOut = false;
    for (;;) {
        bool exited = WaitForSingleObject(process.hProcess, 0) == WAIT_OBJECT_0;
        DWORD available = 0, got = 0;
        bool open = PeekNamedPipe(read, nullptr, 0, nullptr, &available, nullptr);
        if (open && available) {
            if (ReadFile(read, buffer, sizeof(buffer), &got, nullptr)) output.append(buffer, got);
        } else if (exited) {
            break;
        } else {
            WaitForSingleObject(process.hProcess, 5);
        }
        if (GetTickCount64() > deadline) {
            timedOut = true;
            TerminateProcess(process.hProcess, 1);
            break;
        }
    }
    CloseHandle(read);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (timedOut) throw ShotError{L("Device is not responding"), L("Check the cable or Wi‑Fi"), true};
    return output;
}

static std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> result;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.erase(line.begin());
        result.push_back(line);
        start = end + 1;
    }
    return result;
}

std::vector<Device> Adb::devices(bool includeEmulators, const std::wstring& lastUsedID) const {
    struct Row {
        std::wstring serial;
        std::string state;
    };
    std::vector<Row> rows, ready;
    for (const auto& line : lines(run({L"devices"}, 12000))) {
        size_t tab = line.find('\t');
        if (tab == std::string::npos || line.find('\t', tab + 1) != std::string::npos) continue;
        rows.push_back({widen(line.substr(0, tab)), line.substr(tab + 1)});
        if (rows.back().state == "device") ready.push_back(rows.back());
    }

    std::vector<std::optional<Device>> described(ready.size());
    {
        std::vector<std::jthread> threads;
        for (size_t i = 0; i < ready.size(); i++)
            threads.emplace_back([&, i] { described[i] = describe(ready[i].serial); });
    }
    std::vector<Device> all, wanted;
    for (auto& d : described)
        if (d) all.push_back(*d);
    for (auto& d : all)
        if (includeEmulators || !d.emulator) wanted.push_back(d);

    auto result = arrange(wanted, lastUsedID);
    if (result.empty()) {
        auto phone = [&](const char* state) {
            return std::any_of(rows.begin(), rows.end(),
                               [&](const Row& r) { return r.serial.rfind(L"emulator-", 0) != 0 && r.state == state; });
        };
        if (phone("unauthorized")) throw ShotError{L("Device access denied"), L("Allow debugging on the phone screen")};
        if (phone("offline")) throw ShotError{L("Device is offline"), L("Reconnect the phone"), true};
        throw ShotError{L("No device connected"),
                        all.empty() ? L("Connect a phone with debugging enabled") : L("Emulators are turned off in Settings"), true};
    }
    return result;
}

Device Adb::connect(const std::wstring& address) const {
    std::string reply = run({L"connect", address}, 12000);
    std::string target = narrow(address);
    ShotError denied{L("Device access denied"), L("Allow debugging on the phone screen"), true};
    if (reply.find("failed to authenticate") != std::string::npos) throw denied;
    // adb сообщает об ошибке текстом, код возврата у него и тогда нулевой.
    if (reply.find("connected to " + target) == std::string::npos || reply.find("failed to connect") != std::string::npos)
        throw ShotError{L("Could not connect to %@", address), L("Check the address and debugging over Wi‑Fi"), true};
    // Сразу после подключения устройство ещё секунду-другую может числиться офлайн.
    for (int attempt = 0; attempt < 6; attempt++) {
        if (attempt) Sleep(500);
        if (auto device = describe(address)) return *device;
    }
    if (run({L"devices"}, 12000).find(target + "\tunauthorized") != std::string::npos) throw denied;
    throw ShotError{L("Device is offline"), L("Reconnect the phone"), true};
}

std::optional<Device> Adb::describe(const std::wstring& serial) const {
    const wchar_t* keys[] = {L"ro.kernel.qemu",  L"ro.boot.qemu",
                             L"ro.boot.qemu.avd_name", L"ro.kernel.qemu.avd_name",
                             L"ro.serialno",     L"ro.vendor.oplus.market.name",
                             L"ro.product.manufacturer", L"ro.product.model"};
    std::wstring query;
    for (const wchar_t* key : keys) query += (query.empty() ? L"getprop " : L"; getprop ") + std::wstring(key);
    std::string output;
    try {
        output = run({L"-s", serial, L"shell", query}, 8000);
    } catch (const ShotError&) {
        return std::nullopt;
    }
    std::vector<std::wstring> p;
    for (const auto& line : lines(output)) p.push_back(widen(line));
    if (p.size() < std::size(keys)) return std::nullopt;

    std::wstring model = lower(p[7]).rfind(lower(p[6]), 0) == 0 ? p[7] : p[6] + L" " + p[7];
    // Эмулятор, подключённый через `adb connect`, по серийнику не отличить, поэтому смотрим и на qemu.
    if (serial.rfind(L"emulator-", 0) == 0 || p[0] == L"1" || p[1] == L"1") {
        std::wstring avd = p[2].empty() ? p[3] : p[2];
        std::wstring name = avd.empty() ? model : avd;
        if (!avd.empty()) std::replace(name.begin(), name.end(), L'_', L' ');
        return Device{serial, L"emulator:" + (avd.empty() ? serial : avd), name, true};
    }
    return Device{serial, p[4].empty() ? serial : p[4], p[5].empty() ? model : p[5], false};
}

std::string Adb::screenshot(const Device& device) const {
    std::string data = run({L"-s", device.serial, L"exec-out", L"screencap -p 2>/dev/null"}, 20000);
    // Некоторые прошивки печатают предупреждение перед PNG, поэтому ищем сигнатуру.
    size_t start = data.find(std::string("\x89PNG\r\n\x1a\n", 8));
    if (start == std::string::npos) throw ShotError{L("Could not take a screenshot"), device.name};
    return data.substr(start);
}

// ---- Адрес ----

static std::wstring trimmed(std::wstring_view s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) a++;
    while (b > a && iswspace(s[b - 1])) b--;
    return std::wstring(s.substr(a, b - a));
}

std::optional<std::wstring> parseAddress(std::wstring_view input) {
    std::wstring text = trimmed(input);
    // На русской цифровой клавиатуре вместо точки вводится запятая.
    std::replace(text.begin(), text.end(), L',', L'.');
    static const std::wregex pattern(LR"(([A-Za-z0-9][A-Za-z0-9._\-]*|\[[0-9A-Fa-f:.]+\])(?::([0-9]{1,5})?)?)");
    std::wsmatch match;
    if (text.size() > 300 || text.find(L"..") != std::wstring::npos || !std::regex_match(text, match, pattern)) return std::nullopt;
    std::wstring host = match[1];
    if (host.back() == L'.') return std::nullopt;
    int port = match[2].matched ? std::stoi(match[2].str()) : 5555;
    if (port < 1 || port > 65535) return std::nullopt;
    return host + L":" + std::to_wstring(port);
}

/// Введены все четыре числа, порта ещё нет.
static bool completeHost(std::wstring_view text) {
    int parts = 0;
    size_t start = 0;
    for (;;) {
        size_t end = text.find(L'.', start);
        std::wstring_view part = text.substr(start, end == std::wstring_view::npos ? end : end - start);
        if (part.empty() || part.size() > 3) return false;
        int value = 0;
        for (wchar_t c : part) {
            if (c < L'0' || c > L'9') return false;
            value = value * 10 + (c - L'0');
        }
        if (value > 255) return false;
        parts++;
        if (end == std::wstring_view::npos) break;
        start = end + 1;
    }
    return parts == 4;
}

std::wstring cleanAddressInput(std::wstring_view input, std::wstring_view before, std::wstring_view after) {
    // У вставленного из буфера пробелы и переводы строк по краям случайны.
    std::wstring text = input.size() > 1 ? trimmed(input) : std::wstring(input);
    std::wstring head = std::wstring(before) + text;
    if (!head.empty() && head[0] == L'[') return text; // IPv6: там свои правила
    std::wstring result;
    for (wchar_t character : text) {
        wchar_t c = character == L',' || iswspace(character) ? L'.' : character;
        std::wstring left = std::wstring(before) + result;
        if (c == L'.' && completeHost(left)) c = L':';
        if ((c == L'.' || c == L':') && (left.empty() || left.back() == L'.' || left.find(L':') != std::wstring::npos)) continue;
        result += c;
    }
    if (!result.empty()) {
        wchar_t last = result.back();
        if ((last == L'.' || last == L':') &&
            ((!after.empty() && after.front() == last) || (last == L':' && after.find(L':') != std::wstring_view::npos)))
            result.pop_back();
    }
    return result;
}

std::wstring networkPrefix(uint32_t address, uint32_t mask) {
    if (address >> 16 == (169 << 8 | 254)) return L""; // сеть не выдала адрес
    std::wstring result;
    for (int shift = 24; shift > 0 && ((mask >> shift) & 255) == 255; shift -= 8)
        result += std::to_wstring((address >> shift) & 255) + L".";
    return result;
}

std::wstring localNetworkPrefix() {
    ULONG size = 32 * 1024;
    std::vector<char> buffer;
    ULONG status;
    do {
        buffer.resize(size);
        status = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST,
                                      nullptr, (IP_ADAPTER_ADDRESSES*)buffer.data(), &size);
    } while (status == ERROR_BUFFER_OVERFLOW);
    if (status != NO_ERROR) return L"";
    std::wstring best;
    ULONG bestMetric = ULONG_MAX;
    for (auto a = (IP_ADAPTER_ADDRESSES*)buffer.data(); a; a = a->Next) {
        // Только Wi‑Fi и Ethernet со шлюзом: у VPN и виртуальных адаптеров телефона нет.
        if (a->OperStatus != IfOperStatusUp || (a->IfType != IF_TYPE_ETHERNET_CSMACD && a->IfType != IF_TYPE_IEEE80211) ||
            !a->FirstGatewayAddress || !a->FirstUnicastAddress || a->Ipv4Metric >= bestMetric)
            continue;
        auto unicast = a->FirstUnicastAddress;
        uint32_t address = ntohl(((sockaddr_in*)unicast->Address.lpSockaddr)->sin_addr.s_addr);
        uint32_t mask = unicast->OnLinkPrefixLength ? 0xFFFFFFFFu << (32 - unicast->OnLinkPrefixLength) : 0;
        std::wstring prefix = networkPrefix(address, mask);
        if (!prefix.empty()) best = prefix, bestMetric = a->Ipv4Metric;
    }
    return best;
}

// ---- Файлы ----

std::wstring saveShot(const std::string& png, const std::wstring& deviceName, const std::wstring& folder, const SYSTEMTIME& t) {
    int created = SHCreateDirectoryExW(nullptr, folder.c_str(), nullptr);
    if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS && created != ERROR_FILE_EXISTS)
        throw ShotError{L("Could not save the file"), folder};
    std::wstring name = deviceName;
    for (auto& c : name)
        if (c < 32 || wcschr(L"/:\\*?\"<>|", c)) c = L'-';
    wchar_t stamp[32];
    swprintf_s(stamp, L" %04d-%02d-%02d %02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::wstring base = folder + L"\\" + name + stamp;
    std::wstring path = base + L".png";
    for (int n = 2;; n++) {
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            bool ok = WriteFile(file, png.data(), (DWORD)png.size(), &written, nullptr) && written == png.size();
            CloseHandle(file);
            if (ok) return path;
            DeleteFileW(path.c_str());
        } else if (GetLastError() == ERROR_FILE_EXISTS) {
            path = base + L" (" + std::to_wstring(n) + L").png";
            continue;
        }
        throw ShotError{L("Could not save the file"), path};
    }
}
