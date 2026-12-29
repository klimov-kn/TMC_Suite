// pathcheck.h — можно ли передать путь коду Windows-версии.
//
// Расчётный код открывает файлы байтовыми функциями (fopen). Манифест
// tmc.manifest назначает им UTF-8, и подходит любой путь.
// До Windows 10 1903 манифест не действует: буквы вне кодовой страницы Windows
// молча заменяет похожими (é -> e) или знаком «?», и открылся бы файл из ДРУГОЙ
// папки (café\ -> cafe\) (Т-20). Такой путь не передаём, а говорим человеку.

/// @file pathcheck.h
/// @brief Проверка, что путь можно без потерь перевести в кодовую страницу Windows.
///
/// Часть модуля «Общий слой интерфейса» (только заголовок).
/// @see https://www.tamic.ru/docs/code/gui-common.html#path-check
#pragma once

#include <QString>
#include <QByteArray>

/// @brief Мелкие средства надёжности интерфейса.
namespace tmcui {

/// Путь переводится в кодовую страницу Windows без потерь.
/// @param[in] path  путь
/// @return true — `toLocal8Bit` и обратное преобразование дают исходную строку.
inline bool pathFitsCodePage(const QString &path)
{
    return QString::fromLocal8Bit(path.toLocal8Bit()) == path;
}

} // namespace tmcui
