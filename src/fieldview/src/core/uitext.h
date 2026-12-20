// Текст на языке интерфейса для строк, которые программа рисует или собирает сама.
/// @file uitext.h
/// @brief Выбор русской или английской строки для надписей поверх сцены и строк с числами.
///
/// Часть модуля FieldView (слой `core`). Надписи виджетов переводит словарь пакета при показе окна;
/// рисованные надписи ему не видны, поэтому оба языка задаются прямо в коде.
/// @see https://www.tamic.ru/docs/code/gui-common.html#i18n
#pragma once

#include <QString>

#ifdef TMC_FV_COMMON_ABOUT
#include "i18n/tmci18n.h"
#endif

namespace fieldview {

/// @brief Возвращает строку на языке интерфейса.
/// @param[in] ru  русский текст (UTF-8)
/// @param[in] en  английский текст (UTF-8)
/// @return Одна из двух строк; при сборке без общих средств пакета — русская.
inline QString uiText(const char *ru, const char *en)
{
#ifdef TMC_FV_COMMON_ABOUT
    return tmci18n::tr(ru, en);
#else
    Q_UNUSED(en)
    return QString::fromUtf8(ru);
#endif
}

} // namespace fieldview
