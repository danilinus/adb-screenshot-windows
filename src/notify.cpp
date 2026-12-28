#include "notify.hpp"

#include <NotificationActivationCallback.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.Notifications.h>

#include <chrono>
#include <memory>

#include "app.hpp"
#include "core.hpp"
#include "resource.h"
#include "settings.hpp"

using namespace winrt::Windows::UI::Notifications;

namespace notify {
namespace {

const wchar_t* appId = L"danilinus.ADBScreenshot";
// Свой COM-класс: через него Windows сообщает о щелчках по уведомлению и передаёт введённый текст.
constexpr GUID activatorId = {0x6b0e0c2a, 0x9d5c, 0x4e4b, {0x9b, 0x0c, 0x3b, 0x9e, 0x5a, 0x7f, 0x2d, 0x41}};
const wchar_t* activatorText = L"{6B0E0C2A-9D5C-4E4B-9B0C-3B9E5A7F2D41}";
const wchar_t* tag = L"status";
const wchar_t* group = L"adb";

Handler handler;
ToastNotifier notifier{nullptr};
DWORD registration = 0;

struct Activator : winrt::implements<Activator, INotificationActivationCallback> {
    HRESULT __stdcall Activate(LPCWSTR, LPCWSTR arguments, const NOTIFICATION_USER_INPUT_DATA* data, ULONG count) noexcept override {
        std::wstring action = arguments ? arguments : L"";
        std::wstring address;
        for (ULONG i = 0; i < count; i++)
            if (wcscmp(data[i].Key, L"address") == 0) address = data[i].Value;
        // Из чужого вызова окон не открываем: всё уходит в очередь интерфейса.
        app::post([action, address] {
            if (handler) handler(action, address);
        });
        return S_OK;
    }
};

struct Factory : winrt::implements<Factory, IClassFactory> {
    HRESULT __stdcall CreateInstance(IUnknown* outer, GUID const& iid, void** result) noexcept override {
        *result = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        return winrt::make<Activator>()->QueryInterface(iid, result);
    }
    HRESULT __stdcall LockServer(BOOL) noexcept override { return S_OK; }
};

void writeRegistry(const std::wstring& key, const wchar_t* name, const std::wstring& value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t)));
}

/// Значок уведомлений обязан быть файлом, а программа — один exe: выкладываем значок в свою папку.
std::wstring iconFile() {
    std::wstring path = app::dataFolder() + L"\\icon.png";
    HRSRC found = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_ICON_PNG), MAKEINTRESOURCEW(10) /* RCDATA */);
    if (!found) return path;
    const void* bytes = LockResource(LoadResource(nullptr, found));
    DWORD size = SizeofResource(nullptr, found), written = 0;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, bytes, size, &written, nullptr);
        CloseHandle(file);
    }
    return path;
}

std::wstring escape(const std::wstring& text) {
    std::wstring result;
    for (wchar_t c : text) {
        if (c == L'&') result += L"&amp;";
        else if (c == L'<') result += L"&lt;";
        else if (c == L'>') result += L"&gt;";
        else if (c == L'"') result += L"&quot;";
        else if (c >= 32 || c == L'\n' || c == L'\t') result += c;
    }
    return result;
}

std::wstring button(const std::wstring& text, const wchar_t* action, const wchar_t* extra = L"") {
    return L"<action content=\"" + escape(text) + L"\" arguments=\"" + action + L"\"" + extra + L"/>";
}

std::wstring texts(std::initializer_list<std::wstring> lines) {
    std::wstring result;
    for (const auto& line : lines)
        if (!line.empty()) result += L"<text>" + escape(line) + L"</text>";
    return result;
}

void show(const wchar_t* launch, const std::wstring& visual, const std::wstring& actions, bool longer = false) {
    if (!notifier) return;
    std::wstring xml = std::wstring(L"<toast launch=\"") + launch + L"\"" + (longer ? L" duration=\"long\"" : L"") +
                       L"><visual><binding template=\"ToastGeneric\">" + visual + L"</binding></visual>";
    if (!actions.empty()) xml += L"<actions>" + actions + L"</actions>";
    xml += L"<audio silent=\"true\"/></toast>";
    try {
        winrt::Windows::Data::Xml::Dom::XmlDocument document;
        document.LoadXml(xml);
        ToastNotification toast(document);
        // Одна метка на все: новое уведомление заменяет прежнее, а не копится в центре уведомлений.
        toast.Tag(tag);
        toast.Group(group);
        toast.ExpirationTime(winrt::Windows::Foundation::IReference<winrt::Windows::Foundation::DateTime>(
            winrt::clock::now() + std::chrono::hours(12)));
        notifier.Show(toast);
    } catch (const winrt::hresult_error& e) {
        app::log(L"toast: " + std::wstring(e.message()));
    }
}

}  // namespace

void init(Handler invoked) {
    handler = std::move(invoked);
    std::wstring model = std::wstring(L"Software\\Classes\\AppUserModelId\\") + appId;
    writeRegistry(model, L"DisplayName", L"ADB Screenshot");
    writeRegistry(model, L"IconUri", iconFile());
    writeRegistry(model, L"CustomActivator", activatorText);
    writeRegistry(std::wstring(L"Software\\Classes\\CLSID\\") + activatorText + L"\\LocalServer32", nullptr,
                  L"\"" + executablePath() + L"\" -ToastActivated");
    SetCurrentProcessExplicitAppUserModelID(appId);

    static auto factory = winrt::make<Factory>();
    CoRegisterClassObject(activatorId, factory.get(), CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &registration);
    try {
        notifier = ToastNotificationManager::CreateToastNotifier(appId);
    } catch (const winrt::hresult_error& e) {
        app::log(L"notifier: " + std::wstring(e.message()));
    }
}

void shutdown() {
    if (registration) CoRevokeClassObject(registration);
    if (!notifier) return;
    try {
        ToastNotificationManager::History().Clear(appId);
    } catch (const winrt::hresult_error&) {
    }
}

void working(const std::wstring& title) { show(L"none", texts({title}), L""); }

void done(const std::wstring& title, const std::wstring& device, const std::wstring& warning, const std::wstring& preview,
          NotificationStyle style, bool canReveal) {
    std::wstring image = preview.empty() ? L"" : L"src=\"file:///" + escape(preview) + L"\"";
    std::wstring visual;
    if (image.empty()) {
        visual = texts({title, device, warning});
    } else if (style == NotificationStyle::side) {
        // Две колонки: слева снимок, справа подписи.
        std::wstring caption = L"<text hint-wrap=\"true\">" + escape(device) + L"</text>";
        if (!warning.empty()) caption += L"<text hint-style=\"captionSubtle\" hint-wrap=\"true\">" + escape(warning) + L"</text>";
        visual = texts({title}) + L"<group><subgroup hint-weight=\"1\"><image " + image +
                 L" hint-removeMargin=\"true\"/></subgroup><subgroup hint-weight=\"3\">" + caption + L"</subgroup></group>";
    } else {
        const wchar_t* placement = style == NotificationStyle::thumbnail ? L"placement=\"appLogoOverride\" " : L"";
        visual = texts({title, device, warning}) + L"<image " + placement + image + L"/>";
    }
    std::wstring actions;
    if (canReveal) actions += button(L("Show in Explorer"), reveal);
    actions += button(L("Settings…"), settings);
    show(open, visual, actions);
}

void failed(const std::wstring& title, const std::wstring& detail) { show(L"none", texts({title, detail}), L""); }

void failed(const std::wstring& title, const std::wstring& detail, const std::wstring& address, const std::wstring& example) {
    std::wstring actions = L"<input id=\"address\" type=\"text\" title=\"" + escape(L("Connection by IP")) +
                           L"\" placeHolderContent=\"" + escape(example) + L"\" defaultInput=\"" + escape(address) + L"\"/>" +
                           button(L("Connect"), connect, L" hint-inputId=\"address\"");
    show(L"none", texts({title, detail}), actions, true);
}

void failedWithButton(const std::wstring& title, const std::wstring& detail, const std::wstring& label, const wchar_t* action) {
    show(L"none", texts({title, detail}), button(label, action), true);
}

void shortcutTaken(const std::wstring& title, const std::wstring& detail) {
    show(settings, texts({title, detail}), button(L("Settings…"), settings));
}

void clear() {
    if (!notifier) return;
    try {
        ToastNotificationManager::History().Remove(tag, group, appId);
    } catch (const winrt::hresult_error&) {
    }
}

}  // namespace notify
