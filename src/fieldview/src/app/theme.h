// Оформление FieldView: палитра, шрифты и таблица стилей виджетов.
//
// Значения — из единого оформления пакета (палитра сайта проекта и TPL Designer,
// описание — TMC_Suite_Mobile/docs/style-guide.md, токены Theme.qml). Здесь они
// записаны константами: каталог программы собирается сам по себе.
/// @file theme.h
/// @brief Оформление FieldView: цвета, шрифты, таблица стилей виджетов.
///
/// Часть модуля FieldView (слой `app`). Пространство имён `theme` — своё у FieldView
/// (не `gui_common/theme.h`).
/// @see https://www.tamic.ru/docs/code/fieldview.html#theme
#pragma once

#include "skin/tmcskin.h"

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;

/// @brief Цвета, шрифты и таблица стилей оформления FieldView.
namespace theme {

/// @name Цвета оформления
/// Фон, поверхности, линии, текст, акценты, предупреждение, опасность, «включено».
///@{
/// @brief Возвращает цвет оформления, названный именем функции.
/// @return Цвет sRGB (значение — в комментарии справа).
inline QColor bg()        { return tmcskin::color(0x0a0e16); }   // #0a0e16
inline QColor bg2()       { return tmcskin::color(0x0e1320); }   // #0e1320
inline QColor surface()   { return tmcskin::color(0x131a28); }   // #131a28
inline QColor surface2()  { return tmcskin::color(0x1a2335); }   // #1a2335
inline QColor line()      { return tmcskin::color(0x243049); }   // #243049
inline QColor text()      { return tmcskin::color(0xe7eef7); }   // #e7eef7
inline QColor textDim()   { return tmcskin::color(0x9fb0c8); }   // #9fb0c8
inline QColor textMute()  { return tmcskin::color(0x6c7d97); }   // #6c7d97
inline QColor accent()    { return tmcskin::color(0x34e3c4); }   // #34e3c4
inline QColor accentPressed() { return tmcskin::color(0x5cebd1); }
inline QColor textOnAccent()  { return tmcskin::color(0x06231e); }
inline QColor accent2()   { return tmcskin::color(0xb07cff); }   // #b07cff
inline QColor accent3()   { return tmcskin::color(0xffcf5c); }   // #ffcf5c
inline QColor warn()      { return tmcskin::color(0xe3b341); }   // #e3b341
inline QColor danger()    { return tmcskin::color(0xff6b6b); }   // #ff6b6b
inline QColor ok()        { return tmcskin::color(0x5ce08a); }   // #5ce08a
///@}

/// @brief Возвращает имя семейства шрифта интерфейса.
/// @return «Inter».
inline QString fontUi()   { return QStringLiteral("Inter"); }
/// @brief Возвращает имя моноширинного семейства шрифта.
/// @return «JetBrains Mono».
inline QString fontMono() { return QStringLiteral("JetBrains Mono"); }

/// @brief Возвращает шрифт интерфейса заданного размера.
/// @param[in] pixelSize  размер, пиксели
/// @param[in] weight     насыщенность `QFont::Weight`
/// @return Шрифт Inter.
QFont uiFont(int pixelSize, int weight = QFont::Normal);
/// @brief Возвращает моноширинный шрифт заданного размера.
/// @param[in] pixelSize  размер, пиксели
/// @param[in] weight     насыщенность `QFont::Weight`
/// @return Шрифт JetBrains Mono.
QFont monoFont(int pixelSize, int weight = QFont::Normal);

/// @brief Применяет оформление к приложению.
///
/// Регистрирует встроенные шрифты и ставит таблицу стилей приложения.
/// @param[in,out] app  приложение
void apply(QApplication &app);

} // namespace theme
