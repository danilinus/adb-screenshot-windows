#include "settings_window.hpp"

#include "xaml.hpp"

#include <dwmapi.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

#include "app.hpp"
#include "core.hpp"
#include "keyhook.hpp"
#include "menu.hpp"
#include "resource.h"
#include "version.h"

using namespace ui;
using winrt::box_value;
using winrt::hstring;

namespace settings_window {
namespace {

constexpr double width = 620;
constexpr UINT messageRebuild = WM_APP + 1;
constexpr UINT messageRecorded = WM_APP + 2;
const wchar_t* className = L"AdbScreenshotSettings";

SettingsHost* host = nullptr;
HWND frame = nullptr;
Island island;
wxc::ScrollViewer scroll{nullptr};
wxc::StackPanel panel{nullptr};
bool recording = false;
KeyHook recorderHook;  // сочетания с Win забрала бы Windows раньше окна
bool darkTheme = false;

void build();
Settings& settings() { return *host->settings; }

wxc::TextBlock text(std::wstring const& value, double size) {
    wxc::TextBlock block;
    block.Text(value);
    block.FontSize(size);
    block.FontFamily(textFont());
    block.TextWrapping(wx::TextWrapping::Wrap);
    return block;
}

void setNote(wxc::TextBlock const& block, std::wstring const& value, bool warning) {
    block.Text(value);
    block.Foreground(warning ? paint(darkTheme ? 0xFFFCE100 : 0xFF9D5D00) : paint(darkTheme ? 0xC5FFFFFF : 0x9E000000));
}

wxc::TextBlock note(std::wstring const& value, bool warning = false) {
    auto block = text(value, 12);
    setNote(block, value, warning);
    return block;
}

wxc::FontIcon glyph(wchar_t const* code, double size) {
    wxc::FontIcon icon;
    icon.FontFamily(iconFont());
    icon.Glyph(code);
    icon.FontSize(size);
    return icon;
}

// Скругления и шрифт Windows 11: системный XAML по умолчанию выглядит как в Windows 10.
template <typename T>
T modern(T control) {
    control.CornerRadius({4, 4, 4, 4});
    control.FontFamily(textFont());
    return control;
}

// Цвета под Windows 11: у системного XAML акцент темнее, кнопки и список контрастнее.
void restyle() {
    auto set = [](wchar_t const* key, winrt::Windows::Foundation::IInspectable const& value) {
        panel.Resources().Insert(box_value(key), value);
    };
    auto fill = paint(darkTheme ? 0x0FFFFFFF : 0xB3FFFFFF);
    auto hover = paint(darkTheme ? 0x15FFFFFF : 0x80F9F9F9);
    auto pressed = paint(darkTheme ? 0x08FFFFFF : 0x4DF9F9F9);
    auto stroke = paint(darkTheme ? 0x12FFFFFF : 0x0F000000);
    auto knob = paint(darkTheme ? 0xFF000000 : 0xFFFFFFFF);
    wxm::SolidColorBrush primary{accent()};
    for (auto key : {L"ToggleSwitchFillOn", L"ToggleSwitchFillOnPointerOver", L"ToggleSwitchFillOnPressed", L"ToggleSwitchStrokeOn",
                     L"ToggleSwitchStrokeOnPointerOver", L"ToggleSwitchStrokeOnPressed", L"HyperlinkButtonForeground"})
        set(key, primary);
    for (auto key : {L"ToggleSwitchKnobFillOn", L"ToggleSwitchKnobFillOnPointerOver", L"ToggleSwitchKnobFillOnPressed"}) set(key, knob);
    for (auto key : {L"ButtonBackground", L"ToggleButtonBackground", L"ComboBoxBackground"}) set(key, fill);
    for (auto key : {L"ButtonBackgroundPointerOver", L"ToggleButtonBackgroundPointerOver", L"ComboBoxBackgroundPointerOver"}) set(key, hover);
    for (auto key : {L"ButtonBackgroundPressed", L"ToggleButtonBackgroundPressed", L"ComboBoxBackgroundPressed"}) set(key, pressed);
    for (auto key : {L"ButtonBorderBrush", L"ButtonBorderBrushPointerOver", L"ToggleButtonBorderBrush", L"ComboBoxBorderBrush",
                     L"ComboBoxBorderBrushPointerOver"})
        set(key, stroke);
    for (auto key : {L"ButtonBorderThemeThickness", L"ComboBoxBorderThemeThickness"}) set(key, box_value(wx::Thickness{1, 1, 1, 1}));
    // Поле ввода: старый шаблон при фокусе красит его белым даже в тёмной теме.
    for (auto key : {L"TextControlBackground", L"TextControlBackgroundPointerOver"}) set(key, fill);
    set(L"TextControlBackgroundFocused", paint(darkTheme ? 0xFF1E1E1E : 0xFFFFFFFF));
    for (auto key : {L"TextControlForeground", L"TextControlForegroundPointerOver", L"TextControlForegroundFocused"})
        set(key, paint(darkTheme ? 0xFFFFFFFF : 0xE4000000));
    for (auto key : {L"TextControlPlaceholderForeground", L"TextControlPlaceholderForegroundPointerOver",
                     L"TextControlPlaceholderForegroundFocused"})
        set(key, paint(darkTheme ? 0x87FFFFFF : 0x72000000));
    for (auto key : {L"TextControlBorderBrush", L"TextControlBorderBrushPointerOver"}) set(key, stroke);
    set(L"TextControlBorderBrushFocused", primary);
    for (auto key : {L"TextControlBorderThemeThickness", L"TextControlBorderThemeThicknessFocused"})
        set(key, box_value(wx::Thickness{1, 1, 1, 1}));
}

/// Карточка: значок, название с пояснением и элемент управления справа; below — строка под названием.
/// Возвращает пояснение, чтобы его можно было менять без перестройки окна.
wxc::TextBlock card(wchar_t const* code, std::wstring const& title, std::wstring const& detail, wx::FrameworkElement const& control,
                    double gap = 0, bool warning = false, wx::FrameworkElement const& below = nullptr) {
    wxc::Grid grid;
    grid.ColumnSpacing(16);
    for (auto size : {wx::GridLength{0, wx::GridUnitType::Auto}, wx::GridLength{1, wx::GridUnitType::Star},
                      wx::GridLength{0, wx::GridUnitType::Auto}}) {
        wxc::ColumnDefinition column;
        column.Width(size);
        grid.ColumnDefinitions().Append(column);
    }

    auto icon = glyph(code, 20);
    icon.VerticalAlignment(wx::VerticalAlignment::Center);
    grid.Children().Append(icon);

    wxc::StackPanel labels;
    labels.VerticalAlignment(wx::VerticalAlignment::Center);
    labels.Children().Append(text(title, 14));
    auto hint = note(detail, warning);
    if (!detail.empty()) labels.Children().Append(hint);
    wxc::Grid::SetColumn(labels, 1);
    grid.Children().Append(labels);

    control.VerticalAlignment(wx::VerticalAlignment::Center);
    control.HorizontalAlignment(wx::HorizontalAlignment::Right);
    wxc::Grid::SetColumn(control, 2);
    grid.Children().Append(control);

    wxc::Border border;
    border.Background(paint(darkTheme ? 0x0DFFFFFF : 0xB3FFFFFF));
    border.BorderBrush(paint(darkTheme ? 0x19000000 : 0x0F000000));
    border.BorderThickness({1, 1, 1, 1});
    border.CornerRadius({4, 4, 4, 4});
    border.Padding({16, 12, 16, 12});
    border.MinHeight(68);
    border.Margin({0, gap, 0, 0});
    wxc::StackPanel content;
    content.VerticalAlignment(wx::VerticalAlignment::Center);
    content.Children().Append(grid);
    if (below) content.Children().Append(below);
    border.Child(content);
    panel.Children().Append(border);
    return hint;
}

/// Значения поменялись: сохранить, применить и перестроить окно.
void changed() {
    host->changed();
    // Перестраиваем после обработчика: элемент, вызвавший изменение, будет заменён.
    PostMessageW(frame, messageRebuild, 0, 0);
}

wxc::ToggleSwitch toggle(std::wstring const& name, bool on, std::function<void(bool)> apply, bool enabled = true) {
    wxc::ToggleSwitch element;
    element.IsOn(on);
    element.IsEnabled(enabled);
    element.OnContent(box_value(L""));
    element.OffContent(box_value(L""));
    element.MinWidth(0);
    element.Width(44);  // ширина самой «пилюли»; шаблон иначе резервирует 154 под подпись
    wx::Automation::AutomationProperties::SetName(element, name);
    element.Toggled([apply](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        apply(sender.as<wxc::ToggleSwitch>().IsOn());
        changed();
    });
    return element;
}

wxc::Button push(std::wstring const& label) {
    auto button = modern(wxc::Button());
    button.Content(box_value(hstring(label)));
    return button;
}

void tooltip(wx::DependencyObject const& element, std::wstring const& value) {
    wxc::ToolTipService::SetToolTip(element, box_value(hstring(value)));
    wx::Automation::AutomationProperties::SetName(element, value);
}

// ---- Запись сочетания ----

void startRecording() {
    host->releaseShortcut();  // иначе текущее сочетание сработает вместо записи
    recording = true;
    recorderHook.start(frame, messageRecorded, std::nullopt);
    SetFocus(island.window);
    PostMessageW(frame, messageRebuild, 0, 0);
}

void stopRecording() {
    if (!recording) return;
    recording = false;
    recorderHook.stop();
    host->shortcutFailed = !host->registerShortcut();
    PostMessageW(frame, messageRebuild, 0, 0);
}

void record(UINT key, UINT modifiers) {
    for (UINT modifier : {VK_SHIFT, VK_CONTROL, VK_MENU, VK_LWIN, VK_RWIN, VK_LSHIFT, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL, VK_LMENU,
                          VK_RMENU})
        if (key == modifier) return;
    if (key == KeyHook::maskKey) return;
    Shortcut shortcut{key, modifiers};
    if (key == VK_ESCAPE && !modifiers) {
        stopRecording();
    } else if (shortcut.valid()) {
        settings().shortcut = shortcut;
        host->changed();
        stopRecording();
    } else {
        MessageBeep(MB_ICONWARNING);
    }
}

UINT heldModifiers() {
    auto down = [](int code) { return GetKeyState(code) < 0; };
    UINT modifiers = 0;
    if (down(VK_CONTROL)) modifiers |= MOD_CONTROL;
    if (down(VK_MENU)) modifiers |= MOD_ALT;
    if (down(VK_SHIFT)) modifiers |= MOD_SHIFT;
    if (down(VK_LWIN) || down(VK_RWIN)) modifiers |= MOD_WIN;
    return modifiers;
}

// ---- Значки и язык ----

wxm::Imaging::BitmapImage picture(int resource) {
    auto module = GetModuleHandleW(nullptr);
    auto found = FindResourceW(module, MAKEINTRESOURCEW(resource), MAKEINTRESOURCEW(10) /* RCDATA */);
    auto data = static_cast<uint8_t const*>(LockResource(LoadResource(module, found)));
    auto size = SizeofResource(module, found);

    wxm::Imaging::BitmapImage image;
    image.DecodePixelType(wxm::Imaging::DecodePixelType::Logical);
    image.DecodePixelWidth(20);
    [](wxm::Imaging::BitmapImage target, std::vector<uint8_t> bytes) -> winrt::fire_and_forget {
        winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
        winrt::Windows::Storage::Streams::DataWriter writer(stream);
        writer.WriteBytes(bytes);
        co_await writer.StoreAsync();
        writer.DetachStream();
        stream.Seek(0);
        co_await target.SetSourceAsync(stream);
    }(image, std::vector<uint8_t>(data, data + size));
    return image;
}

wxc::StackPanel iconPicker() {
    wxc::StackPanel picker;
    picker.Orientation(wxc::Orientation::Horizontal);
    picker.Spacing(4);
    for (int i = 0; i < 4; i++) {
        auto kind = (TrayIcon)i;
        bool selected = settings().trayIcon == kind;
        auto button = modern(wxc::Primitives::ToggleButton());
        wxc::Image image;
        image.Source(picture((darkTheme ? IDR_PNG_DARK : IDR_PNG_LIGHT) + i));
        image.Width(20);
        image.Height(20);
        button.Content(image);
        button.Padding({8, 8, 8, 8});
        button.IsChecked(selected);
        button.IsEnabled(settings().showTrayIcon);
        // Выбранный значок выделяется рамкой: заливка акцентом скрыла бы сам рисунок.
        auto clear = paint(0);
        wxm::SolidColorBrush border{accent()};
        for (auto key : {L"ToggleButtonBackgroundChecked", L"ToggleButtonBackgroundCheckedPointerOver"})
            button.Resources().Insert(box_value(key), clear);
        for (auto key : {L"ToggleButtonBorderBrushChecked", L"ToggleButtonBorderBrushCheckedPointerOver"})
            button.Resources().Insert(box_value(key), border);
        double thickness = selected ? 2 : 1;
        button.BorderThickness({thickness, thickness, thickness, thickness});
        tooltip(button, iconTitle(kind));
        button.Click([kind](auto&&, auto&&) {
            settings().trayIcon = kind;
            changed();
        });
        picker.Children().Append(button);
    }
    return picker;
}

wxc::ComboBox stylePicker() {
    auto box = modern(wxc::ComboBox());
    box.MinWidth(200);
    wx::Automation::AutomationProperties::SetName(box, L("Notification"));
    for (int i = 0; i < 3; i++) box.Items().Append(box_value(hstring(styleTitle((NotificationStyle)i))));
    box.SelectedIndex((int)settings().notification);
    box.SelectionChanged([](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        int chosen = sender.as<wxc::ComboBox>().SelectedIndex();
        if (chosen < 0) return;
        settings().notification = (NotificationStyle)chosen;
        changed();
    });
    return box;
}

wxc::ComboBox languagePicker() {
    auto box = modern(wxc::ComboBox());
    box.MinWidth(200);
    wx::Automation::AutomationProperties::SetName(box, L("Language"));
    box.Items().Append(box_value(hstring(L("System default"))));
    int selected = 0, index = 1;
    for (auto const& code : languages()) {
        box.Items().Append(box_value(hstring(languageName(code))));
        if (code == settings().language) selected = index;
        index++;
    }
    box.SelectedIndex(selected);
    box.SelectionChanged([](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        int chosen = sender.as<wxc::ComboBox>().SelectedIndex();
        settings().language = chosen <= 0 ? L"" : languages()[chosen - 1];
        changed();
    });
    return box;
}

void chooseFolder() {
    auto dialog = winrt::try_create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
    if (!dialog) return;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    winrt::com_ptr<IShellItem> current;
    if (SUCCEEDED(SHCreateItemFromParsingName(settings().folder.c_str(), nullptr, IID_PPV_ARGS(current.put()))))
        dialog->SetFolder(current.get());
    winrt::com_ptr<IShellItem> picked;
    if (FAILED(dialog->Show(frame)) || FAILED(dialog->GetResult(picked.put()))) return;
    PWSTR path = nullptr;
    if (FAILED(picked->GetDisplayName(SIGDN_FILESYSPATH, &path))) return;
    settings().folder = path;
    CoTaskMemFree(path);
    changed();
}

std::wstring shortPath(std::wstring const& path) {
    wchar_t profile[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
    if (n && n < MAX_PATH && path.size() > n && path[n] == L'\\' && _wcsnicmp(path.c_str(), profile, n) == 0)
        return L"~" + path.substr(n);
    return path;
}

// ---- Путь к adb ----

struct AdbStatus {
    std::wstring detail, placeholder;
    bool warning = false;
};

AdbStatus adbStatus() {
    std::wstring found;
    try {
        found = Adb::locate().path;
    } catch (const ShotError&) {
    }
    AdbStatus status;
    status.placeholder = found.empty() ? L("Not found") : shortPath(found);
    auto const& chosen = settings().adbPath;
    if (chosen.find_first_not_of(L" \t\"") == std::wstring::npos) {
        status.warning = found.empty();
        status.detail = found.empty() ? L("adb was not found. Install Platform-Tools or enter the path to adb.exe.")
                                      : L("Found automatically. Enter a path to use another adb.");
    } else {
        status.warning = resolveAdb(chosen).empty();
        status.detail = status.warning ? L("There is no adb.exe at this path.") : L("This path is used instead of the automatic search.");
    }
    return status;
}

void chooseAdb() {
    auto dialog = winrt::try_create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
    if (!dialog) return;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    COMDLG_FILTERSPEC only{L"adb.exe", L"adb.exe"};
    dialog->SetFileTypes(1, &only);
    winrt::com_ptr<IShellItem> picked;
    if (FAILED(dialog->Show(frame)) || FAILED(dialog->GetResult(picked.put()))) return;
    PWSTR path = nullptr;
    if (FAILED(picked->GetDisplayName(SIGDN_FILESYSPATH, &path))) return;
    settings().adbPath = path;
    CoTaskMemFree(path);
    changed();
}

void adbCard() {
    auto status = adbStatus();
    auto field = modern(wxc::TextBox());
    field.PlaceholderText(status.placeholder);
    // Ресурс для поля с курсором шаблон не берёт, поэтому цвет подсказки задаётся прямо.
    field.PlaceholderForeground(paint(darkTheme ? 0x87FFFFFF : 0x72000000));
    field.Text(settings().adbPath);
    field.IsSpellCheckEnabled(false);
    field.Margin({36, 10, 0, 0});  // вровень с названием
    wx::Automation::AutomationProperties::SetName(field, L("Path to adb"));
    auto choose = push(L("Choose…"));
    choose.Click([](auto&&, auto&&) { app::post(chooseAdb); });
    auto hint = card(L"\uE756", L("Path to adb"), status.detail, choose, 12, status.warning, field);
    // Окно не перестраиваем: поле потеряло бы курсор.
    field.TextChanged([hint](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        std::wstring typed{sender.as<wxc::TextBox>().Text()};
        if (typed == settings().adbPath) return;
        settings().adbPath = typed;
        settings().save();
        auto now = adbStatus();
        setNote(hint, now.detail, now.warning);
    });
}

// ---- Окно ----

/// Высота окна по содержимому; при первом показе ещё и по центру рабочей области.
void fit(bool center) {
    if (!frame || !panel) return;
    panel.Measure({float(width), std::numeric_limits<float>::infinity()});
    auto dpi = GetDpiForWindow(frame);
    auto scale = dpi / 96.0;

    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromWindow(frame, MONITOR_DEFAULTTONEAREST), &monitor);
    RECT area = monitor.rcWork;

    RECT rect{0, 0, LONG(width * scale), LONG(std::ceil(panel.DesiredSize().Height * scale))};
    AdjustWindowRectExForDpi(&rect, DWORD(GetWindowLongW(frame, GWL_STYLE)), FALSE, 0, dpi);
    LONG w = rect.right - rect.left;
    LONG h = std::min(rect.bottom - rect.top, area.bottom - area.top);
    RECT now;
    GetWindowRect(frame, &now);
    LONG x = center ? area.left + (area.right - area.left - w) / 2 : now.left;
    LONG y = center ? area.top + (area.bottom - area.top - h) / 2 : std::max(area.top, std::min(now.top, area.bottom - h));
    SetWindowPos(frame, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

void applyTheme() {
    darkTheme = ui::dark();
    BOOL title = darkTheme;
    DwmSetWindowAttribute(frame, DWMWA_USE_IMMERSIVE_DARK_MODE, &title, sizeof(title));
    COLORREF caption = darkTheme ? RGB(32, 32, 32) : RGB(243, 243, 243);  // Windows 11: без акцентной заливки заголовка
    DwmSetWindowAttribute(frame, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
}

void build() {
    applyTheme();
    SetWindowTextW(frame, L("ADB Screenshot Settings").c_str());
    double offset = scroll.VerticalOffset();

    panel = wxc::StackPanel();
    restyle();
    panel.Spacing(4);
    panel.Padding({24, 16, 24, 20});
    panel.Width(width);

    // Сочетание клавиш
    wxc::StackPanel shortcut;
    shortcut.Orientation(wxc::Orientation::Horizontal);
    shortcut.Spacing(8);
    auto recorder = push(recording ? L("Press a shortcut…") : settings().shortcut ? settings().shortcut->label() : L("Not set"));
    recorder.MinWidth(160);
    if (recording) recorder.BorderBrush(wxm::SolidColorBrush(accent()));
    recorder.Click([](auto&&, auto&&) {
        if (recording) stopRecording();
        else startRecording();
    });
    shortcut.Children().Append(recorder);
    if (settings().shortcut && !recording) {
        auto clear = modern(wxc::Button());
        clear.Content(glyph(L"\uE8BB", 10));
        clear.Padding({8, 9, 8, 9});
        tooltip(clear, L("Turn the shortcut off"));
        clear.Click([](auto&&, auto&&) {
            settings().shortcut = std::nullopt;
            host->shortcutFailed = !host->registerShortcut();
            changed();
        });
        shortcut.Children().Append(clear);
    }
    // Занятые Windows сочетания узнаются по отказу в регистрации, списка таких сочетаний нет.
    bool overrides = host->shortcutIntercepted && !recording;
    std::wstring usual = settings().shortcut && !recording ? settings().shortcut->usualAction() : L"";
    card(L"\uE765", L("Keyboard shortcut"),
         host->shortcutFailed ? L("Windows or another app already uses this shortcut. Choose another one.")
         : overrides ? L("Windows or another app uses this shortcut: its usual action won't run while ADB Screenshot is open. It doesn't work in administrator windows.")
         : !usual.empty()
             ? L("This shortcut usually means “%@”. While ADB Screenshot is open, other apps won't get it.", usual)
             : L("Click and press a new shortcut. Esc cancels."),
         shortcut, 0, host->shortcutFailed || overrides || !usual.empty());

    // Сохранение
    card(L"\uE74E", L("Save screenshots to a folder"), L("Screenshots are always copied to the clipboard."),
         toggle(L("Save screenshots to a folder"), settings().saveToFile, [](bool on) { settings().saveToFile = on; }), 12);
    auto choose = push(L("Choose…"));
    choose.IsEnabled(settings().saveToFile);
    choose.Click([](auto&&, auto&&) { app::post(chooseFolder); });
    // Открыть папку можно и при выключенном сохранении: в ней лежат прежние снимки.
    auto open = push(L("Open"));
    open.Click([](auto&&, auto&&) { app::post(host->openFolder); });
    wxc::StackPanel folderButtons;
    folderButtons.Orientation(wxc::Orientation::Horizontal);
    folderButtons.Spacing(8);
    folderButtons.Children().Append(open);
    folderButtons.Children().Append(choose);
    card(L"\uE8B7", L("Folder"), shortPath(settings().folder), folderButtons);

    card(L"\uE7F4", L("Include emulators"), L("When several devices are connected, a menu opens. The last used device comes first."),
         toggle(L("Include emulators"), settings().includeEmulators, [](bool on) { settings().includeEmulators = on; }), 12);

    adbCard();

    // Приложение
    bool available = LoginItem::available();
    std::wstring unavailable = L("Extract the app from the temporary folder to turn this on.");
    card(L"\uE721", L("Find in the Start menu"), available ? L("Search for “ADB” in Start to take a screenshot.") : unavailable,
         toggle(L("Find in the Start menu"), settings().startMenu && available, [](bool on) { settings().startMenu = on; }, available), 12);
    card(L"\uE7E8", L("Launch at login"), available ? L"" : unavailable,
         toggle(
             L("Launch at login"), LoginItem::enabled(),
             [](bool on) {
                 if (on) LoginItem::enable();
                 else LoginItem::disable();
             },
             available));
    card(L"\uE737", L("Show icon in the notification area"),
         settings().showTrayIcon ? L"" : L("Without the icon, open Settings with the button in the screenshot notification."),
         toggle(L("Show icon in the notification area"), settings().showTrayIcon, [](bool on) { settings().showTrayIcon = on; }));
    card(L"\uE790", L("Icon"), L"", iconPicker());
    card(L"\uEA8F", L("Notification"), L"", stylePicker());
    card(L"\uF2B7", L("Language"), L"", languagePicker());

    wxc::Grid footer;
    footer.Margin({0, 12, 0, 0});
    auto version = note(L("ADB Screenshot") + L" " + widen(APP_VERSION));
    version.VerticalAlignment(wx::VerticalAlignment::Center);
    footer.Children().Append(version);
    wxc::HyperlinkButton link;
    link.Content(text(L"GitHub", 14));  // TextBlock внутри — без подчёркивания
    link.HorizontalAlignment(wx::HorizontalAlignment::Right);
    link.Click([](auto&&, auto&&) {
        ShellExecuteW(nullptr, L"open", L"https://github.com/danilinus/adb-screenshot-windows", nullptr, nullptr, SW_SHOWNORMAL);
    });
    footer.Children().Append(link);
    panel.Children().Append(footer);

    scroll.RequestedTheme(darkTheme ? wx::ElementTheme::Dark : wx::ElementTheme::Light);
    scroll.Background(paint(darkTheme ? 0xFF202020 : 0xFFF3F3F3));
    panel.Loaded([offset, recorder](auto&&, auto&&) {
        fit(false);
        scroll.ChangeView(nullptr, offset, nullptr, true);
        if (recording) recorder.Focus(wx::FocusState::Keyboard);
    });
    scroll.Content(panel);
}

LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case messageRebuild:
            build();
            return 0;
        case messageRecorded:
            if (recording) record((UINT)wParam, (UINT)lParam);
            return 0;
        case WM_SIZE:
            island.resize(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_SETFOCUS:
            if (island.window) SetFocus(island.window);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) stopRecording();
            break;
        case WM_DPICHANGED: {
            auto rect = (RECT*)lParam;
            SetWindowPos(window, nullptr, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_DESTROY:
            if (recording) {
                recording = false;
                recorderHook.stop();
                host->shortcutFailed = !host->registerShortcut();
            }
            island.close();
            scroll = nullptr;
            panel = nullptr;
            frame = nullptr;
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

}  // namespace

void show(SettingsHost& settingsHost) {
    host = &settingsHost;
    menu::close();
    if (frame) {
        ShowWindow(frame, SW_RESTORE);
        SetForegroundWindow(frame);
        return;
    }
    static bool registered = [] {
        WNDCLASSEXW type{sizeof(type)};
        type.lpfnWndProc = procedure;
        type.hInstance = GetModuleHandleW(nullptr);
        type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        type.hIcon = LoadIconW(type.hInstance, MAKEINTRESOURCEW(IDI_APP));
        type.hbrBackground = CreateSolidBrush(ui::dark() ? RGB(32, 32, 32) : RGB(243, 243, 243));
        type.lpszClassName = className;
        return RegisterClassExW(&type) != 0;
    }();
    if (!registered) return;

    // Окно открывается на том мониторе, где курсор.
    POINT cursor;
    GetCursorPos(&cursor);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor);
    frame = CreateWindowExW(0, className, L"", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                            monitor.rcWork.left, monitor.rcWork.top, 800, 600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    island.attach(frame);
    scroll = wxc::ScrollViewer();
    scroll.VerticalScrollBarVisibility(wxc::ScrollBarVisibility::Auto);
    build();
    scroll.Loaded([](auto&&, auto&&) { fit(true); });
    island.source.Content(scroll);

    RECT client;
    GetClientRect(frame, &client);
    island.resize(client.right, client.bottom);
    fit(true);
    ShowWindow(frame, SW_SHOW);
    SetForegroundWindow(frame);
}

void rebuild() {
    if (frame) PostMessageW(frame, messageRebuild, 0, 0);
}

HWND window() { return frame; }

bool preTranslate(MSG const& message) {
    if (!frame || GetAncestor(message.hwnd, GA_ROOT) != frame) return false;
    if (recording) {
        if (message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN) {
            record((UINT)message.wParam, heldModifiers());
            return true;
        }
        if (message.message == WM_CHAR || message.message == WM_SYSCHAR) return true;
    }
    return island.preTranslate(message);
}

void destroy() {
    if (frame) DestroyWindow(frame);
}

}  // namespace settings_window
