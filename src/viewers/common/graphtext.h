/// @file graphtext.h
/// @brief Вывод подписи графика MFC: строки программы — UTF-8, имена из старых файлов — кодовая страница Windows.
#pragma once

/// @brief Рисует строку и возвращает её ширину.
/// @param[in] dc    устройство вывода
/// @param[in] x,y   левый верхний угол, логические единицы
/// @param[in] text  строка; если это верный UTF-8, рисуется как UTF-8, иначе — в кодовой странице Windows
/// @return Ширина строки в логических единицах.
inline int tmcGraphText(CDC *dc, int x, int y, const CString &text)
{
    wchar_t w[1024];
    int n = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, text.GetLength(), w, 1024);
    if (n <= 0)
        n = ::MultiByteToWideChar(CP_ACP, 0, text, text.GetLength(), w, 1024);
    ::TextOutW(dc->m_hDC, x, y, w, n);
    SIZE s = { 0, 0 };
    ::GetTextExtentPoint32W(dc->m_hAttribDC, w, n, &s);
    return s.cx;
}
