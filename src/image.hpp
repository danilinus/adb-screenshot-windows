// Снимок как картинка: разбор PNG, буфер обмена и превью для уведомления. Всё на системном WIC.
#pragma once
#include <windows.h>

#include <optional>
#include <string>
#include <vector>

struct Image {
    UINT width = 0, height = 0;
    std::vector<BYTE> bgra;  // строки сверху вниз
};

std::optional<Image> decodePng(const std::string& png);
/// Кладёт картинку как CF_DIB и отдельно как PNG: его берут браузеры, мессенджеры и редакторы.
bool setClipboardImage(HWND owner, const std::string& png, const Image& image);
/// Картинка для уведомления: снимок целиком на прозрачном холсте width × height.
/// Нулевой холст — по размеру самого уменьшенного снимка. Пустая строка, если сделать не удалось.
std::wstring savePreview(const Image& image, const std::wstring& folder, UINT canvasWidth, UINT canvasHeight);
