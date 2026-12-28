// Меню в духе Windows в произвольном месте экрана: у курсора и у значка в области уведомлений.
#pragma once
#include <windows.h>

#include <functional>
#include <string>
#include <vector>

namespace menu {

struct Entry {
    std::wstring text, hint;
    wchar_t glyph = 0;
    std::function<void()> action;  // без действия — неактивный заголовок
    bool separator = false;
};

/// offsetX/offsetY — смещение нижнего левого края от точки anchor в единицах XAML;
/// focusFirst выделяет первый пункт, чтобы хватило Enter. closed зовётся после действия.
void show(std::vector<Entry> entries, POINT anchor, float offsetX, float offsetY, bool focusFirst,
          std::function<void()> closed);
void close();
bool isOpen();
/// Цифры выбирают пункт, клавиши XAML доходят до меню. true — сообщение обработано.
bool preTranslate(MSG const& message);
void destroy();

}  // namespace menu
