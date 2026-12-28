#include "xaml.hpp"

namespace ui {

using winrt::Windows::UI::ViewManagement::UIColorType;
using winrt::Windows::UI::ViewManagement::UISettings;

void init() {
    // Живёт до конца процесса; повторные вызовы ничего не делают.
    static auto manager = wx::Hosting::WindowsXamlManager::InitializeForCurrentThread();
}

bool dark(bool taskbar) {
    DWORD light = 1, size = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 taskbar ? L"SystemUsesLightTheme" : L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return light == 0;
}

winrt::Windows::UI::Color accent() {
    // Те же оттенки, что берут «Параметры» Windows 11.
    return UISettings().GetColorValue(dark() ? UIColorType::AccentLight2 : UIColorType::AccentDark1);
}

wxm::SolidColorBrush paint(uint32_t argb) {
    return wxm::SolidColorBrush(
        winrt::Windows::UI::Color{uint8_t(argb >> 24), uint8_t(argb >> 16), uint8_t(argb >> 8), uint8_t(argb)});
}

wxm::FontFamily textFont() { return wxm::FontFamily(L"Segoe UI Variable Text, Segoe UI"); }

wxm::FontFamily iconFont() { return wxm::FontFamily(L"Segoe Fluent Icons, Segoe MDL2 Assets"); }

void Island::attach(HWND parent) {
    init();
    source = wx::Hosting::DesktopWindowXamlSource();
    native = source.as<IDesktopWindowXamlSourceNative2>();
    winrt::check_hresult(native->AttachToWindow(parent));
    winrt::check_hresult(native->get_WindowHandle(&window));
}

void Island::resize(int width, int height) const {
    if (window) SetWindowPos(window, nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_SHOWWINDOW);
}

bool Island::preTranslate(MSG const& message) const {
    BOOL handled = FALSE;
    if (native) native->PreTranslateMessage(&message, &handled);
    return handled;
}

void Island::close() {
    if (source) source.Close();
    source = nullptr;
    native = nullptr;
    window = nullptr;
}

}  // namespace ui
