// Системный XAML (Windows.UI.Xaml) в обычных окнах Win32: общий запуск, тема и мелкие помощники.
#pragma once
#include <windows.h>
#include <unknwn.h>
#undef GetCurrentTime

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.h>

#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>

#include <string>

namespace ui {

namespace wx = winrt::Windows::UI::Xaml;
namespace wxc = winrt::Windows::UI::Xaml::Controls;
namespace wxm = winrt::Windows::UI::Xaml::Media;

/// Запускает XAML в потоке интерфейса при первой надобности: пока окон нет, он не занимает память.
void init();

/// Тёмная ли тема приложений (панель задач настраивается отдельно: taskbar = true).
bool dark(bool taskbar = false);
winrt::Windows::UI::Color accent();

wxm::SolidColorBrush paint(uint32_t argb);
wxm::FontFamily textFont();
wxm::FontFamily iconFont();

/// Остров XAML внутри окна: занимает всю клиентскую часть.
struct Island {
    winrt::Windows::UI::Xaml::Hosting::DesktopWindowXamlSource source{nullptr};
    winrt::com_ptr<IDesktopWindowXamlSourceNative2> native;
    HWND window = nullptr;

    void attach(HWND parent);
    void resize(int width, int height) const;
    /// Tab, стрелки и пробел внутри XAML; true — сообщение уже обработано.
    bool preTranslate(MSG const& message) const;
    void close();
};

}  // namespace ui
