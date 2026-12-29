// Перехват сочетаний с Win, которые Windows не даёт зарегистрировать через RegisterHotKey.
#pragma once
#include <optional>
#include <thread>

#include "settings.hpp"

/// Низкоуровневый хук клавиатуры в своём потоке. Найденное нажатие не доходит до Windows, а окно
/// получает сообщение: wParam — код клавиши, lParam — модификаторы.
/// Пока активно окно программы, запущенной от администратора, хук нажатий не видит.
class KeyHook {
public:
    /// Служебное нажатие, которое хук сам добавляет к перехваченному: никому не назначенный код.
    /// Окно получает его раньше сообщения о клавише, и принимать его за клавишу нельзя.
    static constexpr WORD maskKey = 0xE8;
    /// Нажимает его. Свой ввод заодно даёт процессу право вывести своё окно на передний план.
    static void sendMask();

    ~KeyHook() { stop(); }
    /// only — ждать одно сочетание; без него — любое с Win, пока target на переднем плане.
    bool start(HWND target, UINT message, std::optional<Shortcut> only);
    void stop();

private:
    std::thread thread;
};
