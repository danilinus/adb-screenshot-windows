#include "menu.hpp"

#include "xaml.hpp"

#include <winrt/Windows.UI.Xaml.Interop.h>

#include "app.hpp"
#include "keyhook.hpp"

using namespace ui;

namespace menu {
namespace {

const wchar_t* className = L"AdbScreenshotMenu";

HWND host = nullptr;
Island island;
wxc::Grid root{nullptr};
wxc::MenuFlyout current{nullptr};
std::vector<std::function<void()>> numbered;  // действия пунктов по порядку, для цифр
HWND previous = nullptr;

LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    // Щёлкнули мимо меню.
    if (message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE && current) current.Hide();
    return DefWindowProcW(window, message, wParam, lParam);
}

void create() {
    WNDCLASSEXW type{sizeof(type)};
    type.lpfnWndProc = procedure;
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = className;
    RegisterClassExW(&type);
    // XAML-меню нужен элемент, поэтому под ним лежит окно размером в точку.
    host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, className, L"ADB Screenshot", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr,
                           type.hInstance, nullptr);
    island.attach(host);
    root = wxc::Grid();
    island.source.Content(root);
    island.resize(1, 1);
}

wx::Style presenterStyle() {
    wx::Style style{winrt::xaml_typename<wxc::MenuFlyoutPresenter>()};
    style.Setters().Append(wx::Setter(wxc::Control::CornerRadiusProperty(), winrt::box_value(wx::CornerRadius{8, 8, 8, 8})));
    style.Setters().Append(wx::Setter(wxc::Control::PaddingProperty(), winrt::box_value(wx::Thickness{0, 4, 0, 4})));
    return style;
}

wxc::MenuFlyoutItem item(Entry const& entry) {
    wxc::MenuFlyoutItem result;
    result.Text(entry.text);
    result.FontFamily(textFont());
    result.Margin({4, 1, 4, 1});
    result.CornerRadius({4, 4, 4, 4});
    if (entry.glyph) {
        wxc::FontIcon icon;
        icon.FontFamily(iconFont());
        icon.Glyph(winrt::hstring(std::wstring_view(&entry.glyph, 1)));
        result.Icon(icon);
    }
    if (!entry.hint.empty()) result.KeyboardAcceleratorTextOverride(entry.hint);
    result.IsEnabled((bool)entry.action);
    return result;
}

}  // namespace

void show(std::vector<Entry> entries, POINT anchor, float offsetX, float offsetY, bool focusFirst, std::function<void()> closed) {
    close();
    if (!host) create();

    wxc::MenuFlyout flyout;
    flyout.ShouldConstrainToRootBounds(false);
    flyout.MenuFlyoutPresenterStyle(presenterStyle());
    wxc::MenuFlyoutItem first{nullptr};
    numbered.clear();
    for (auto const& entry : entries) {
        if (entry.separator) {
            flyout.Items().Append(wxc::MenuFlyoutSeparator());
            continue;
        }
        auto element = item(entry);
        if (entry.action) {
            auto action = entry.action;
            numbered.push_back(action);
            // Действие выполняется после того, как меню закроется.
            element.Click([action](auto&&, auto&&) { app::post(action); });
            if (!first) first = element;
        }
        flyout.Items().Append(element);
    }
    flyout.Closed([closed](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        if (!current || sender.as<wxc::MenuFlyout>() != current) return;
        current = nullptr;
        numbered.clear();
        // Возвращаем фокус программе, в которой работал пользователь.
        if (GetForegroundWindow() == host && previous) SetForegroundWindow(previous);
        ShowWindow(host, SW_HIDE);
        app::post(closed);
    });
    if (focusFirst && first) flyout.Opened([first](auto&&, auto&&) { first.Focus(wx::FocusState::Keyboard); });

    previous = GetForegroundWindow();
    current = flyout;
    root.RequestedTheme(dark() ? wx::ElementTheme::Dark : wx::ElementTheme::Light);
    SetWindowPos(host, HWND_TOPMOST, anchor.x, anchor.y, 1, 1, SWP_SHOWWINDOW);
    // После перехваченного сочетания права на передний план нет: Windows видела только чужой ввод.
    if (!SetForegroundWindow(host)) {
        KeyHook::sendMask();
        SetForegroundWindow(host);
    }
    SetFocus(island.window);

    auto open = [flyout, offsetX, offsetY] {
        if (!current || flyout != current) return;
        flyout.XamlRoot(root.XamlRoot());
        wxc::Primitives::FlyoutShowOptions options;
        options.Position(winrt::Windows::Foundation::Point{offsetX, offsetY});
        options.Placement(wxc::Primitives::FlyoutPlacementMode::BottomEdgeAlignedLeft);
        flyout.ShowAt(root, options);
    };
    if (root.IsLoaded()) {
        open();
    } else {
        auto token = std::make_shared<winrt::event_token>();
        *token = root.Loaded([open, token](auto&&, auto&&) {
            root.Loaded(*token);
            open();
        });
    }
}

void close() {
    if (current) current.Hide();
}

bool isOpen() { return (bool)current; }

bool preTranslate(MSG const& message) {
    if (!current) return false;
    if (message.message == WM_KEYDOWN) {
        int number = -1;
        if (message.wParam >= '1' && message.wParam <= '9') number = (int)message.wParam - '1';
        if (message.wParam >= VK_NUMPAD1 && message.wParam <= VK_NUMPAD9) number = (int)message.wParam - VK_NUMPAD1;
        if (number >= 0 && number < (int)numbered.size()) {
            auto action = numbered[number];
            current.Hide();
            app::post(action);
            return true;
        }
    }
    return island.preTranslate(message);
}

void destroy() {
    island.close();
    root = nullptr;
    if (host) DestroyWindow(host);
    host = nullptr;
}

}  // namespace menu
