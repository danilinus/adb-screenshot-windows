// Подставной adb: сценарий выбирается переменной FAKE_ADB, FAKE_PNG подставляет настоящий снимок.
#include <windows.h>

#include <string>
#include <vector>

static void print(const std::string& text) {
    DWORD written = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text.data(), (DWORD)text.size(), &written, nullptr);
}

static std::wstring environment(const wchar_t* name) {
    wchar_t value[1024] = {};
    DWORD n = GetEnvironmentVariableW(name, value, 1024);
    return n && n < 1024 ? value : L"";
}

int wmain(int argc, wchar_t** argv) {
    std::wstring scenario = environment(L"FAKE_ADB");
    if (scenario.empty()) scenario = L"mixed";
    auto argument = [&](int i) { return i < argc - 1 ? std::wstring(argv[i + 1]) : std::wstring(); };
    auto narrowAscii = [](const std::wstring& s) { return std::string(s.begin(), s.end()); };

    if (argument(0) == L"devices") {
        print("List of devices attached\r\n");
        if (scenario == L"mixed")
            print("emulator-5554\tdevice\r\n10.0.0.2:5555\tdevice\r\nusb1\tdevice\r\n10.0.0.9:5555\tdevice\r\nzzz\tunauthorized\r\n");
        else if (scenario == L"same") print("10.0.0.3:5555\tdevice\r\nusb1\tdevice\r\n");
        else if (scenario == L"unauthorized") print("usb1\tunauthorized\r\n");
        else if (scenario == L"offline") print("usb1\toffline\r\n");
        else if (scenario == L"emulator") print("emulator-5554\tdevice\r\n");
        return 0;
    }
    if (argument(0) == L"connect") {
        std::wstring to = argument(1);
        if (to == L"10.0.0.2:5555") print("connected to " + narrowAscii(to) + "\n");
        else if (to == L"10.0.0.3:5555") print("already connected to " + narrowAscii(to) + "\n");
        else if (to == L"10.0.0.4:5555") print("failed to authenticate to " + narrowAscii(to) + "\n");
        else print("failed to connect to '" + narrowAscii(to) + "': Connection refused\n");
        return 0;
    }
    // -s SERIAL shell|exec-out …
    std::wstring serial = argument(1);
    if (argument(2) == L"exec-out") {
        if (scenario == L"broken") {
            print("error\n");
            return 1;
        }
        std::wstring file = environment(L"FAKE_PNG");
        if (!file.empty()) {
            HANDLE handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            std::vector<char> buffer(65536);
            DWORD read = 0;
            while (ReadFile(handle, buffer.data(), (DWORD)buffer.size(), &read, nullptr) && read) print(std::string(buffer.data(), read));
            CloseHandle(handle);
            return 0;
        }
        print("[Warning] Multiple displays were found\n");
        print(std::string("\x89PNG\r\n\x1a\n", 8) + "data");
        return 0;
    }
    // qemu, qemu, avd, avd, serial, market name, manufacturer, model
    if (serial == L"emulator-5554") print("1\r\n1\r\nPixel_8_API_35\r\n\r\nEMULATOR35X1\r\n\r\nGoogle\r\nsdk_gphone64\r\n");
    else if (serial == L"10.0.0.9:5555") print("\r\n1\r\nRemote_AVD\r\n\r\nEMULATOR35X1\r\n\r\nGoogle\r\nsdk_gphone64\r\n");
    else if (serial == L"10.0.0.2:5555") print("\r\n\r\n\r\n\r\nWIFI1\r\nNord WiFi\r\nOnePlus\r\nCPH1\r\n");
    else if (serial == L"usb1" || serial == L"10.0.0.3:5555") print("\r\n\r\n\r\n\r\nUSB1\r\n\r\nPixel\r\nPixel USB\r\n");
    return 0;
}
