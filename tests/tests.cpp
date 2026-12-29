// Проверки без телефона: вместо adb подставляется fake\adb.exe. Запускаются из корня проекта: test.cmd.
#include "core.hpp"
#include "image.hpp"
#include "settings.hpp"

#include <algorithm>
#include <cstdio>
#include <regex>
#include <set>

static int failures = 0;

static void check(bool ok, const char* name) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok) failures++;
}

static std::wstring folderOfTests() {
    std::wstring path = executablePath();
    return path.substr(0, path.find_last_of(L'\\'));
}

static Adb fake(const wchar_t* scenario) {
    SetEnvironmentVariableW(L"FAKE_ADB", scenario);
    return Adb{folderOfTests() + L"\\fake\\adb.exe"};
}

static std::vector<std::wstring> names(const wchar_t* scenario, bool emulators = true, const std::wstring& last = L"") {
    std::vector<std::wstring> result;
    try {
        for (auto& device : fake(scenario).devices(emulators, last)) result.push_back(device.name);
    } catch (const ShotError&) {
    }
    return result;
}

static std::wstring errorTitle(const wchar_t* scenario, bool emulators = true) {
    try {
        fake(scenario).devices(emulators, L"");
        return L"";
    } catch (const ShotError& e) {
        return e.title;
    }
}

static std::optional<ShotError> connectError(const wchar_t* address) {
    try {
        fake(L"none").connect(address);
        return std::nullopt;
    } catch (const ShotError& e) {
        return e;
    }
}

/// Набор по одному символу в конец поля.
static std::wstring typed(const std::wstring& keys) {
    std::wstring text;
    for (wchar_t key : keys) text += cleanAddressInput(std::wstring(1, key), text, L"");
    return text;
}

static std::string readFile(const std::wstring& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return "";
    std::string data(GetFileSize(file, nullptr), 0);
    DWORD read = 0;
    ReadFile(file, data.data(), (DWORD)data.size(), &read, nullptr);
    CloseHandle(file);
    return data;
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    chooseLanguage(L"en");

    const std::vector<std::wstring> mixed = {L"Pixel USB", L"Nord WiFi", L"Pixel 8 API 35", L"Remote AVD"};
    check(names(L"mixed") == mixed, "телефоны раньше эмуляторов, USB раньше Wi‑Fi");
    check(names(L"mixed", true, L"WIFI1") == std::vector<std::wstring>{L"Nord WiFi", L"Pixel USB", L"Pixel 8 API 35", L"Remote AVD"},
          "последнее использованное первым");
    check(!names(L"mixed", true, L"emulator:Pixel_8_API_35").empty() && names(L"mixed", true, L"emulator:Pixel_8_API_35")[0] == L"Pixel 8 API 35",
          "последним мог быть и эмулятор");
    check(names(L"mixed", true, L"gone") == mixed, "неизвестное последнее не меняет порядок");
    check(names(L"mixed", false) == std::vector<std::wstring>{L"Pixel USB", L"Nord WiFi"}, "эмуляторы можно отключить");
    check(names(L"same") == std::vector<std::wstring>{L"Pixel USB"}, "один телефон по USB и Wi‑Fi не двоится");
    check(fake(L"same").devices(true, L"")[0].connection() == L"USB", "из двух подключений выбран USB");
    check(errorTitle(L"none") == L"No device connected", "нет устройств");
    check(errorTitle(L"unauthorized") == L"Device access denied", "нет разрешения на отладку");
    check(errorTitle(L"offline") == L"Device is offline", "офлайн");
    check(errorTitle(L"emulator", false) == L"No device connected", "только эмулятор при отключённых эмуляторах");
    check(names(L"emulator") == std::vector<std::wstring>{L"Pixel 8 API 35"}, "единственный эмулятор");

    bool parsed = true;
    for (auto [input, expected] : std::initializer_list<std::pair<const wchar_t*, const wchar_t*>>{
             {L"192.168.1.5", L"192.168.1.5:5555"}, {L" 192.168.1.5:37099\n", L"192.168.1.5:37099"}, {L"192,168,1,5", L"192.168.1.5:5555"},
             {L"pixel.local", L"pixel.local:5555"}, {L"[fe80::1]:5555", L"[fe80::1]:5555"}, {L"192.168.1.5:", L"192.168.1.5:5555"}})
        parsed = parsed && parseAddress(input) == std::wstring(expected);
    check(parsed, "адрес дополняется портом, запятые становятся точками");
    bool rejected = true;
    for (auto input : {L"", L"  ", L"-s", L":", L"1.2.3.4::", L"1.2.3.4:0", L"1.2.3.4:70000", L"1.2.3.4 x", L"192.168.31.", L"1..2.3.4", L"a:b:c"})
        rejected = rejected && !parseAddress(input);
    check(rejected, "неверный адрес не принимается");

    check(typed(L"192 168,31.35") == L"192.168.31.35", "пробел и запятая становятся точкой");
    check(typed(L"., 192.. ,168") == L"192.168", "двух точек подряд и точки в начале не бывает");
    check(cleanAddressInput(L".", L"192", L".168") == L"" && cleanAddressInput(L" 10 0,0.5:37099\n", L"", L"") == L"10.0.0.5:37099",
          "точка перед точкой и вставка из буфера");
    check(typed(L"192 168 31 35 5555") == L"192.168.31.35:5555" && typed(L"192.168.31.35.") == L"192.168.31.35:",
          "после четвёртого числа ставится двоеточие");
    check(typed(L"192.168.31.35:: ,5555.") == L"192.168.31.35:5555" && typed(L"192.168.31.300 ") == L"192.168.31.300.",
          "двоеточие одно и только после верного адреса");
    check(cleanAddressInput(L" ", L"1.2.3.4", L":5555") == L"" && cleanAddressInput(L"[fe80::1]:5555", L"", L"") == L"[fe80::1]:5555",
          "второе двоеточие не ставится, IPv6 не меняется");
    check(networkPrefix(0xC0A81F23, 0xFFFFFF00) == L"192.168.31." && networkPrefix(0x0A010203, 0xFFFFFE00) == L"10.1." &&
              networkPrefix(0xA9FE0102, 0xFFFF0000).empty(),
          "сеть определяется по маске");

    check(fake(L"none").connect(L"10.0.0.2:5555").id == L"WIFI1", "подключение по IP");
    check(fake(L"none").connect(L"10.0.0.3:5555").id == L"USB1", "уже подключённый телефон — не ошибка");
    auto denied = connectError(L"10.0.0.4:5555"), refused = connectError(L"10.0.0.5:5555");
    check(denied && denied->title == L"Device access denied", "по IP нужно разрешение на телефоне");
    check(refused && refused->title == L"Could not connect to 10.0.0.5:5555", "нет связи, хотя код возврата adb нулевой");
    check(denied && refused && denied->offersConnect && refused->offersConnect, "после неудачи адрес можно исправить");

    Device phone{L"usb1", L"USB1", L"Pixel USB", false};
    check(fake(L"mixed").screenshot(phone).substr(0, 4) == "\x89PNG", "предупреждение перед PNG отбрасывается");
    bool broken = false;
    try {
        fake(L"broken").screenshot(phone);
    } catch (const ShotError&) {
        broken = true;
    }
    check(broken, "вывод без PNG — ошибка");
    check(!decodePng("\x89PNG\r\n\x1a\ndata"), "повреждённый снимок не разбирается");

    std::wstring own = folderOfTests(), adbExe = own + L"\\fake\\adb.exe";
    check(resolveAdb(adbExe) == adbExe && resolveAdb(L" \"" + adbExe + L"\" ") == adbExe, "путь к adb можно вставить в кавычках");
    check(resolveAdb(own + L"\\fake\\") == adbExe, "можно указать папку с adb");
    check(resolveAdb(L"fake\\adb.exe").empty() && resolveAdb(own + L"\\нет").empty(), "неполный и неверный путь не берутся");
    check(Adb::locate(adbExe).path == adbExe, "путь из настроек важнее поиска");
    bool wrongPath = false;
    try {
        Adb::locate(own + L"\\нет\\adb.exe");
    } catch (const ShotError& e) {
        wrongPath = e.offersSettings && !e.offersInstall;
    }
    check(wrongPath, "неверный путь из настроек не подменяется молча");

    wchar_t temp[MAX_PATH + 1];
    GetTempPathW(MAX_PATH + 1, temp);
    std::wstring folder = temp + (L"adb-screenshot-tests-" + std::to_wstring(GetTickCount64()));
    SYSTEMTIME day{2026, 1, 4, 1};
    std::wstring first = saveShot("1", L"A/B:C", folder, day), second = saveShot("2", L"A/B:C", folder, day);
    check(first.rfind(folder + L"\\A-B-C ", 0) == 0, "имя файла без запрещённых символов");
    check(first != second && readFile(first) == "1", "снимки за одну секунду не затирают друг друга");
    DeleteFileW(first.c_str());
    DeleteFileW(second.c_str());
    RemoveDirectoryW(folder.c_str());

    std::wstring root = L"Software\\adb-screenshot-tests-" + std::to_wstring(GetTickCount64());
    {
        Settings s(root);
        check(s.shortcut == Shortcut::standard() && s.saveToFile && s.trayIcon == TrayIcon::framedLetters &&
                  s.notification == NotificationStyle::thumbnail,
              "настройки по умолчанию");
        s.shortcut = std::nullopt;
        s.saveToFile = false;
        s.folder = folder;
        s.lastAddress = L"192.168.1.5";
        s.adbPath = L"C:\\tools\\adb.exe";
        s.trayIcon = TrayIcon::framedPhone;
        s.notification = NotificationStyle::large;
        s.save();
        Settings again(root);
        check(!again.shortcut && !again.saveToFile && again.folder == folder, "настройки сохраняются, сочетание можно отключить");
        check(again.lastAddress == L"192.168.1.5" && again.trayIcon == TrayIcon::framedPhone, "адрес и значок запоминаются");
        check(again.notification == NotificationStyle::large, "вид уведомления запоминается");
        check(again.adbPath == L"C:\\tools\\adb.exe", "путь к adb запоминается");
        s.shortcut = Shortcut{VK_F1, MOD_CONTROL};
        s.save();
        check(Settings(root).shortcut && Settings(root).shortcut->label() == L"Ctrl + F1", "своё сочетание сохраняется");
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, root.c_str());
    check(!Shortcut{'A', MOD_SHIFT}.valid() && Shortcut{VK_F12, 0}.valid(), "глобальному сочетанию нужен Ctrl, Alt, Win или F1–F24");
    check(Shortcut{'A', MOD_WIN | MOD_SHIFT}.valid() && !Shortcut{'L', MOD_WIN}.valid(), "сочетания с Win можно назначить, кроме Win + L");
    check(Shortcut{'C', MOD_CONTROL}.usualAction() == L"Copy" && Shortcut{'C', MOD_CONTROL | MOD_SHIFT}.usualAction().empty() &&
              Shortcut::standard().usualAction().empty(),
          "о привычных сочетаниях известно, что они делают");

    check(!LoginItem::needsRefresh(L"\"" + executablePath() + L"\" --background"), "вторая копия не перехватывает автозапуск");
    check(LoginItem::needsRefresh(L"\"C:\\nope\\app.exe\" --background"), "после перемещения путь обновляется");

    const std::vector<std::wstring> codes = {L"en", L"ru", L"pt-BR", L"zh-Hans"};
    check(bestLanguage({L"ru-PL", L"en"}, codes) == L"ru", "язык с регионом находит перевод");
    check(bestLanguage({L"xx", L"pt-BR"}, codes) == L"pt-BR", "берётся следующий язык из списка системы");
    check(bestLanguage({L"zh-CN"}, codes) == L"zh-Hans" && bestLanguage({L"zh-TW", L"en-US"}, codes) == L"en",
          "традиционный китайский не подменяется упрощённым");
    check(bestLanguage({}, codes).empty(), "язык не выбран");

    chooseLanguage(L"ru");
    check(L("Copied") == L"Скопировано" && L("Shortcut %@ is taken", L"F1") == L"Сочетание F1 занято", "переводы встроены в exe");

    // Во всех переводах должны быть те же строки и подстановки, что и в английском.
    auto english = parseStrings(readFile(L"res\\strings\\en.strings"));
    for (const auto& code : languages()) {
        auto translated = parseStrings(readFile(L"res\\strings\\" + code + L".strings"));
        bool same = !english.empty() && translated.size() == english.size();
        for (const auto& [key, value] : translated) {
            auto slots = [](const std::wstring& s) { return s.find(L"%@") != std::wstring::npos; };
            same = same && english.count(key) && !value.empty() && slots(key) == slots(value);
        }
        check(same, ("перевод полный: " + narrow(code)).c_str());
    }

    // Каждая строка, которую просит код, есть в переводе.
    std::set<std::wstring> missing;
    const std::regex call(R"re(\bL\("((?:[^"\\]|\\.)*)")re");
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW(L"src\\*.cpp", &found);
    int files = 0;
    if (search != INVALID_HANDLE_VALUE) {
        do {
            std::string source = readFile(std::wstring(L"src\\") + found.cFileName);
            files++;
            for (std::sregex_iterator it(source.begin(), source.end(), call), end; it != end; ++it)
                if (!english.count(widen((*it)[1].str()))) missing.insert(widen((*it)[1].str()));
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
    for (const auto& key : missing) printf("     нет перевода: %s\n", narrow(key).c_str());
    check(files > 0 && missing.empty(), "все строки из кода переведены");

    if (failures == 0) printf("Все проверки пройдены\n");
    else printf("Ошибок: %d\n", failures);
    return failures == 0 ? 0 : 1;
}
