#include "keyhook.hpp"

#include <bitset>
#include <future>

namespace {

// Нажатие «между» не даёт отпусканию Win открыть «Пуск», а Alt — меню окна.
constexpr WORD maskKey = KeyHook::maskKey;

struct State {
    HWND target = nullptr;
    UINT message = 0;
    std::optional<Shortcut> only;
    std::bitset<256> swallowed;
};

// У каждого хука свой поток, поэтому и состояние своё.
thread_local State state;

bool isModifier(DWORD key) {
    return key == VK_LWIN || key == VK_RWIN || (key >= VK_LSHIFT && key <= VK_RMENU) || key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU;
}

UINT heldModifiers() {
    auto down = [](int key) { return GetAsyncKeyState(key) < 0; };
    UINT modifiers = 0;
    if (down(VK_CONTROL)) modifiers |= MOD_CONTROL;
    if (down(VK_MENU)) modifiers |= MOD_ALT;
    if (down(VK_SHIFT)) modifiers |= MOD_SHIFT;
    if (down(VK_LWIN) || down(VK_RWIN)) modifiers |= MOD_WIN;
    return modifiers;
}

/// true — нажатие наше и дальше не идёт.
bool handle(DWORD key, bool pressed) {
    if (key >= state.swallowed.size() || key == maskKey || isModifier(key)) return false;
    if (!pressed) {
        bool ours = state.swallowed[key];
        state.swallowed[key] = false;
        return ours;
    }
    UINT modifiers = heldModifiers();
    bool matches = state.only ? key == state.only->key && modifiers == state.only->modifiers
                              : (modifiers & MOD_WIN) && GetForegroundWindow() == state.target;
    if (!matches) {
        state.swallowed[key] = false;
        return false;
    }
    if (state.swallowed[key]) return true;  // автоповтор удерживаемой клавиши
    state.swallowed[key] = true;
    KeyHook::sendMask();
    PostMessageW(state.target, state.message, key, modifiers);
    return true;
}

LRESULT CALLBACK procedure(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && handle(((KBDLLHOOKSTRUCT*)lParam)->vkCode, wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) return 1;
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

}  // namespace

void KeyHook::sendMask() {
    INPUT input[2] = {};
    for (auto& event : input) {
        event.type = INPUT_KEYBOARD;
        event.ki.wVk = maskKey;
    }
    input[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, input, sizeof(INPUT));
}

bool KeyHook::start(HWND target, UINT message, std::optional<Shortcut> only) {
    stop();
    std::promise<bool> ready;
    auto installed = ready.get_future();
    thread = std::thread([target, message, only, ready = std::move(ready)]() mutable {
        state = {target, message, only};
        MSG queued;
        PeekMessageW(&queued, nullptr, WM_USER, WM_USER, PM_NOREMOVE);  // очередь нужна до того, как придёт WM_QUIT
        HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, procedure, GetModuleHandleW(nullptr), 0);
        ready.set_value(hook != nullptr);
        if (!hook) return;
        while (GetMessageW(&queued, nullptr, 0, 0) > 0) {}
        UnhookWindowsHookEx(hook);
    });
    if (installed.get()) return true;
    thread.join();
    return false;
}

void KeyHook::stop() {
    if (!thread.joinable()) return;
    PostThreadMessageW(GetThreadId(thread.native_handle()), WM_QUIT, 0, 0);
    thread.join();
}
