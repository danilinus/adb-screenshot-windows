// Точка входа: значок в области уведомлений, глобальное сочетание и сам снимок.
#include "core.hpp"

#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>

#include <winrt/base.h>

#include <memory>
#include <thread>

#include "app.hpp"
#include "image.hpp"
#include "keyhook.hpp"
#include "menu.hpp"
#include "notify.hpp"
#include "resource.h"
#include "settings.hpp"
#include "settings_window.hpp"
#include "xaml.hpp"

namespace {

const wchar_t* windowClass = L"AdbScreenshotMain";
const wchar_t* mutexName = L"Local\\danilinus.adb-screenshot";

enum { messageTask = WM_APP + 1, messageReopen, messageTray, messageQuit, messageSettings, messageHooked };
enum { hotCapture = 1 };
enum { timerWorking = 1 };

struct Shot {
    std::string png;
    std::wstring file, temporary, device;
    SYSTEMTIME time{};
};

HWND mainWindow;
Settings* settings;
SettingsHost host;
std::wstring language;
bool busy = false;
std::optional<Shot> lastShot;
std::wstring workingTitle;
HICON trayHandle = nullptr;
bool trayShown = false;
HWND lastForeground = nullptr;
UINT taskbarCreated = 0;
KeyHook keyHook;

void capture(std::wstring address = L"");
void openSettings() { settings_window::show(host); }

void releaseShortcut() {
    UnregisterHotKey(mainWindow, hotCapture);
    keyHook.stop();
}

bool registerShortcut() {
    releaseShortcut();
    host.shortcutIntercepted = false;
    if (!settings->shortcut) return true;
    if (RegisterHotKey(mainWindow, hotCapture, settings->shortcut->modifiers | MOD_NOREPEAT, settings->shortcut->key)) return true;
    // Многие сочетания с Win держит за собой Windows, даже те, что ничего не делают: такие перехватываем.
    host.shortcutIntercepted = (settings->shortcut->modifiers & MOD_WIN) && keyHook.start(mainWindow, messageHooked, settings->shortcut);
    return host.shortcutIntercepted;
}

// ---- Файл последнего снимка ----

std::wstring temporaryFolder() {
    wchar_t temp[MAX_PATH + 1];
    GetTempPathW(MAX_PATH + 1, temp);
    return std::wstring(temp) + L"ADB Screenshot";
}

/// Windows сама временную папку не чистит: убираем свои старые снимки при запуске.
void cleanTemporary() {
    std::wstring folder = temporaryFolder();
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW((folder + L"\\*.png").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    auto value = [](FILETIME t) { return (ULONGLONG)t.dwHighDateTime << 32 | t.dwLowDateTime; };
    do {
        if (value(now) - value(found.ftLastWriteTime) > 24ull * 3600 * 10'000'000) DeleteFileW((folder + L"\\" + found.cFileName).c_str());
    } while (FindNextFileW(search, &found));
    FindClose(search);
}

/// Если сохранение выключено или файл уже убрали, создаётся временный.
std::wstring lastShotFile() {
    if (!lastShot) return L"";
    if (!lastShot->file.empty() && fileExists(lastShot->file)) return lastShot->file;
    if (!lastShot->temporary.empty() && fileExists(lastShot->temporary)) return lastShot->temporary;
    try {
        lastShot->temporary = saveShot(lastShot->png, lastShot->device, temporaryFolder(), lastShot->time);
    } catch (const ShotError&) {
        return L"";
    }
    return lastShot->temporary;
}

void openLastShot() {
    std::wstring file = lastShotFile();
    if (!file.empty()) ShellExecuteW(nullptr, L"open", file.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void revealLastShot() {
    if (!lastShot || lastShot->file.empty()) return;
    if (PIDLIST_ABSOLUTE item = ILCreateFromPathW(lastShot->file.c_str())) {
        SHOpenFolderAndSelectItems(item, 0, nullptr, 0);
        ILFree(item);
    }
}

void openFolder() {
    SHCreateDirectoryExW(nullptr, settings->folder.c_str(), nullptr);
    ShellExecuteW(nullptr, L"open", settings->folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void quit() { DestroyWindow(mainWindow); }

// ---- Значок в области уведомлений ----

void updateTray() {
    NOTIFYICONDATAW data{sizeof(data)};
    data.hWnd = mainWindow;
    data.uID = 1;
    if (!settings->showTrayIcon) {
        if (trayShown) Shell_NotifyIconW(NIM_DELETE, &data);
        trayShown = false;
        return;
    }
    HICON old = trayHandle;
    int size = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem());
    int resource = (ui::dark(true) ? IDI_TRAY_DARK : IDI_TRAY_LIGHT) + (int)settings->trayIcon;
    trayHandle = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(resource), IMAGE_ICON, size, size, LR_DEFAULTCOLOR);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = messageTray;
    data.hIcon = trayHandle;
    wcsncpy_s(data.szTip, L("ADB Screenshot").c_str(), _TRUNCATE);
    if (!trayShown || !Shell_NotifyIconW(NIM_MODIFY, &data)) {
        trayShown = Shell_NotifyIconW(NIM_ADD, &data);
        data.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
    }
    if (old) DestroyIcon(old);
}

void trayMenu(POINT anchor) {
    if (menu::isOpen()) return;
    menu::show(
        {
            {L("Take ADB Screenshot"), settings->shortcut ? settings->shortcut->label() : L"", L'\uE722', [] { capture(); }},
            {L("Open Screenshots Folder"), L"", L'\uE8B7', openFolder},
            {L"", L"", 0, nullptr, true},
            {L("Settings…"), L"", L'\uE713', openSettings},
            {L"", L"", 0, nullptr, true},
            {L("Quit"), L"", L'\uE7E8', quit},
        },
        anchor, 0, 0, false, [] {});
}

void settingsChanged() {
    settings->save();
    if (language != settings->language) {
        language = settings->language;
        chooseLanguage(language);
    }
    StartMenu::apply(settings->startMenu);
    updateTray();
}

// ---- Снимок ----

/// Уведомление о ходе работы нужно, только если снимок задерживается: иначе оно мелькает перед результатом.
void startWorking(const std::wstring& title) {
    workingTitle = title;
    SetTimer(mainWindow, timerWorking, 1500, nullptr);
}

void stopWorking() { KillTimer(mainWindow, timerWorking); }

/// Ошибка с полем адреса. Подставляется прошлый адрес, а без него начало адреса вашей сети.
void showConnect(const std::wstring& title, const std::wstring& detail) {
    std::wstring network = localNetworkPrefix();
    std::wstring example = network.empty() ? L"192.168.1." : network;
    for (auto dots = std::count(example.begin(), example.end(), L'.'); dots < 3; dots++) example += L"5.";
    std::wstring text = settings->lastAddress.empty() ? network : settings->lastAddress;
    notify::failed(title, detail, text, example + L"5:5555");
}

void fail(const ShotError& error) {
    stopWorking();
    busy = false;
    if (error.offersConnect)
        showConnect(error.title, error.detail);
    else if (error.offersInstall)
        notify::failedWithButton(error.title, error.detail, L("Install adb"), notify::installAdb);
    else if (error.offersSettings)
        notify::failedWithButton(error.title, error.detail, L("Settings…"), notify::settings);
    else
        notify::failed(error.title, error.detail);
}

void finish(std::string png, const Device& device) {
    stopWorking();
    auto image = decodePng(png);
    if (!image) return fail({L("The screenshot is damaged"), device.name});
    if (!setClipboardImage(mainWindow, png, *image)) return fail({L("Could not copy"), L("The clipboard is not available")});

    busy = false;
    settings->lastDeviceID = device.id;
    settings->save();
    Shot shot;
    shot.png = std::move(png);
    shot.device = device.name;
    GetLocalTime(&shot.time);
    std::wstring warning;
    if (settings->saveToFile) {
        try {
            shot.file = saveShot(shot.png, device.name, settings->folder, shot.time);
        } catch (const ShotError& e) {
            warning = e.title;
        }
    }
    bool saved = !shot.file.empty();
    lastShot = std::move(shot);
    // Колонка слева узкая: горизонтальный снимок в ней не разглядеть, ему нужна вся ширина.
    auto style = settings->notification;
    if (style == NotificationStyle::side && image->width > image->height) style = NotificationStyle::large;
    std::wstring preview = style == NotificationStyle::large       ? savePreview(*image, temporaryFolder(), 728, 360)
                           : style == NotificationStyle::thumbnail ? savePreview(*image, temporaryFolder(), 192, 192)
                                                                   : savePreview(*image, temporaryFolder(), 0, 0);
    notify::done(saved ? L("Copied and saved") : L("Copied"), device.name, warning, preview, style, saved);
}

/// Работа с adb идёт в отдельном потоке, результат возвращается в поток интерфейса.
void background(std::function<void()> work) {
    std::thread([work = std::move(work)] {
        try {
            work();
        } catch (const ShotError& e) {
            app::post([e] { fail(e); });
        } catch (const std::exception& e) {
            app::post([what = widen(e.what())] { fail({L("Error"), what}); });
        }
    }).detach();
}

void take(const Adb& adb, const Device& device) {
    std::string png = adb.screenshot(device);
    app::post([png = std::move(png), device]() mutable { finish(std::move(png), device); });
}

/// Меню у курсора; первый пункт сразу под ним, так что достаточно клика или Enter.
void pickDevice(const Adb& adb, const std::vector<Device>& devices) {
    stopWorking();  // пока открыто меню, ничего не задерживается
    std::vector<menu::Entry> entries = {{L("Which device?")}, {L"", L"", 0, nullptr, true}};
    auto picked = std::make_shared<std::optional<Device>>();
    for (size_t i = 0; i < devices.size(); i++) {
        std::wstring number = i < 9 ? L"   " + std::to_wstring(i + 1) : L"";
        entries.push_back({devices[i].name, devices[i].connection() + number, devices[i].emulator ? L'\uE7F4' : L'\uE8EA',
                           [picked, device = devices[i]] { *picked = device; }});
    }
    POINT cursor;
    GetCursorPos(&cursor);
    menu::show(std::move(entries), cursor, -28, -62, true, [adb, picked] {
        if (!*picked) {
            busy = false;
            return;
        }
        Device device = **picked;
        startWorking(L("Taking a screenshot…"));
        background([adb, device] { take(adb, device); });
    });
}

/// С адресом сначала подключает телефон по сети и снимает именно его.
void capture(std::wstring address) {
    if (busy) return;
    busy = true;
    menu::close();
    notify::clear();
    startWorking(address.empty() ? L("Taking a screenshot…") : L("Connecting…"));
    bool includeEmulators = settings->includeEmulators;
    std::wstring lastID = settings->lastDeviceID, adbPath = settings->adbPath;
    background([address, includeEmulators, lastID, adbPath] {
        Adb adb = Adb::locate(adbPath);
        if (!address.empty()) {
            take(adb, adb.connect(address));
            return;
        }
        auto devices = adb.devices(includeEmulators, lastID);
        if (devices.size() > 1)
            app::post([adb, devices] { pickDevice(adb, devices); });
        else
            take(adb, devices[0]);
    });
}

void connectTo(const std::wstring& typed) {
    // Пробел и запятая становятся точкой, после четвёртого числа — двоеточием.
    std::wstring text = typed;
    while (!text.empty() && iswspace(text.back())) text.pop_back();
    while (!text.empty() && iswspace(text.front())) text.erase(text.begin());
    text = cleanAddressInput(text, L"", L"");
    auto address = parseAddress(text);
    if (!address) {
        showConnect(L("Could not connect to %@", typed), L("Check the address and debugging over Wi‑Fi"));
        return;
    }
    while (!text.empty() && text.back() == L':') text.pop_back();
    settings->lastAddress = text;
    settings->save();
    capture(*address);
}

// Пакет Google ставится через winget в видимом окне: его условия пользователь принимает сам.
void installAdb() {
    wchar_t winget[MAX_PATH] = {}, command[MAX_PATH] = {};
    ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\Microsoft\\WindowsApps\\winget.exe", winget, MAX_PATH);
    if (GetFileAttributesW(winget) == INVALID_FILE_ATTRIBUTES) {  // нет winget — страница загрузки
        ShellExecuteW(nullptr, L"open", L"https://developer.android.com/tools/releases/platform-tools", nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
    ExpandEnvironmentStringsW(L"%SystemRoot%\\System32\\cmd.exe", command, MAX_PATH);
    std::wstring arguments = L"/k \"\"" + std::wstring(winget) + L"\" install --exact --id Google.PlatformTools --source winget\"";
    ShellExecuteW(nullptr, L"open", command, arguments.c_str(), nullptr, SW_SHOWNORMAL);
}

void notificationInvoked(const std::wstring& action, const std::wstring& address) {
    if (action == notify::open) openLastShot();
    else if (action == notify::reveal) revealLastShot();
    else if (action == notify::settings) openSettings();
    else if (action == notify::connect) connectTo(address);
    else if (action == notify::installAdb) installAdb();
}

// ---- Окно ----

/// Программа, в которой работал пользователь: ей возвращается фокус после запуска из «Пуска».
void CALLBACK foregroundChanged(HWINEVENTHOOK, DWORD, HWND window, LONG, LONG, DWORD, DWORD) {
    wchar_t name[64] = {};
    if (!window || !GetClassNameW(window, name, 64)) return;
    // Панель задач, «Пуск», поиск и переключатель окон не считаются.
    for (const wchar_t* shell : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"Windows.UI.Core.CoreWindow", L"XamlExplorerHostIslandWindow",
                                 L"TopLevelWindowForOverflowXamlIsland", L"Progman", L"WorkerW", L"ForegroundStaging"})
        if (wcscmp(name, shell) == 0) return;
    lastForeground = window;
}

void reopen() {
    if (lastForeground && lastForeground != settings_window::window() && IsWindow(lastForeground) && IsWindowVisible(lastForeground) &&
        !IsIconic(lastForeground))
        SetForegroundWindow(lastForeground);
    capture();
}

LRESULT CALLBACK mainProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == taskbarCreated && taskbarCreated) {
        trayShown = false;
        updateTray();
        return 0;
    }
    switch (message) {
        case messageTask: {
            std::unique_ptr<std::function<void()>> task((std::function<void()>*)lParam);
            try {
                (*task)();
            } catch (const winrt::hresult_error& e) {
                app::log(std::wstring(e.message()));
            }
            return 0;
        }
        // Из оконной процедуры не открываем окна напрямую: всё уходит в очередь интерфейса.
        case messageReopen:
            app::post(reopen);
            return 0;
        case messageSettings:
            app::post(openSettings);
            return 0;
        case messageQuit:
            app::post(quit);
            return 0;
        case messageTray:
            switch (LOWORD(lParam)) {
                case WM_CONTEXTMENU:
                case NIN_SELECT:
                case NIN_KEYSELECT: {
                    POINT anchor{GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam)};
                    app::post([anchor] { trayMenu(anchor); });
                    break;
                }
            }
            return 0;
        case WM_HOTKEY:
            if (wParam == hotCapture) app::post([] { capture(); });
            return 0;
        case messageHooked:
            app::post([] { capture(); });
            return 0;
        case WM_TIMER:
            if (wParam == timerWorking) {
                KillTimer(window, timerWorking);
                notify::working(workingTitle);
            }
            return 0;
        case WM_SETTINGCHANGE:
            // Сменили светлую тему на тёмную или наоборот.
            if (lParam && wcscmp((const wchar_t*)lParam, L"ImmersiveColorSet") == 0) {
                updateTray();
                settings_window::rebuild();
            }
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            updateTray();
            return 0;
        case WM_DESTROY: {
            NOTIFYICONDATAW data{sizeof(data)};
            data.hWnd = window;
            data.uID = 1;
            Shell_NotifyIconW(NIM_DELETE, &data);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

/// Повторный запуск: передать просьбу работающей копии.
void forward(const std::wstring& arguments) {
    if (arguments.find(L"--background") != std::wstring::npos) return;
    HWND other = nullptr;
    for (int i = 0; i < 250 && !(other = FindWindowW(windowClass, nullptr)); i++) Sleep(20);
    if (!other) return;
    DWORD process = 0;
    GetWindowThreadProcessId(other, &process);
    AllowSetForegroundWindow(process);
    UINT message = arguments.find(L"--quit") != std::wstring::npos       ? messageQuit
                   : arguments.find(L"--settings") != std::wstring::npos ? messageSettings
                                                                         : messageReopen;
    PostMessageW(other, message, 0, 0);
}

}  // namespace

namespace app {

void post(std::function<void()> task) {
    auto pointer = new std::function<void()>(std::move(task));
    if (!PostMessageW(mainWindow, messageTask, 0, (LPARAM)pointer)) delete pointer;
}

std::wstring dataFolder() {
    PWSTR path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) result = std::wstring(path) + L"\\ADB Screenshot";
    CoTaskMemFree(path);
    CreateDirectoryW(result.c_str(), nullptr);
    return result;
}

void log(const std::wstring& message) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[32];
    swprintf_s(stamp, L"%04d-%02d-%02dT%02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::string line = narrow(stamp + message + L"\n");
    HANDLE file = CreateFileW((dataFolder() + L"\\error.log").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, line.data(), (DWORD)line.size(), &written, nullptr);
    CloseHandle(file);
}

}  // namespace app

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    std::wstring arguments = commandLine;

    // Второй запуск только передаёт просьбу уже работающему приложению.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, mutexName);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        forward(arguments);
        return 0;
    }
    if (arguments.find(L"--quit") != std::wstring::npos) return 0;

    winrt::init_apartment(winrt::apartment_type::single_threaded);

    static Settings stored;
    settings = &stored;
    language = settings->language;
    chooseLanguage(language);

    WNDCLASSEXW type{sizeof(type)};
    type.lpfnWndProc = mainProc;
    type.hInstance = instance;
    type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    type.lpszClassName = windowClass;
    RegisterClassExW(&type);
    // Обычное окно, а не message-only: только такие получают TaskbarCreated и смену темы.
    mainWindow = CreateWindowExW(WS_EX_TOOLWINDOW, windowClass, L"ADB Screenshot", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    host = {settings, settingsChanged, registerShortcut, releaseShortcut, openFolder};
    notify::init(notificationInvoked);
    HWINEVENTHOOK hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, foregroundChanged, 0, 0,
                                         WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    foregroundChanged(nullptr, 0, GetForegroundWindow(), 0, 0, 0, 0);

    LoginItem::refresh();
    StartMenu::apply(settings->startMenu);
    cleanTemporary();
    updateTray();
    host.shortcutFailed = !registerShortcut();
    if (host.shortcutFailed && settings->shortcut)
        notify::shortcutTaken(L("Shortcut %@ is taken", settings->shortcut->label()), L("Choose another one in Settings"));

    // При входе в систему приложение только ждёт сочетания клавиш, снимок не делает.
    // Запуск щелчком по старому уведомлению тоже не должен делать снимок.
    if (arguments.find(L"--settings") != std::wstring::npos)
        app::post(openSettings);
    else if (arguments.find(L"--background") == std::wstring::npos && arguments.find(L"-ToastActivated") == std::wstring::npos &&
             arguments.find(L"-Embedding") == std::wstring::npos)
        app::post([] { capture(); });

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (menu::preTranslate(message) || settings_window::preTranslate(message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    releaseShortcut();
    settings_window::destroy();
    menu::destroy();
    notify::shutdown();
    if (hook) UnhookWinEvent(hook);
    CloseHandle(mutex);
    return 0;
}
