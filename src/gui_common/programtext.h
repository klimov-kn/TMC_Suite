/// @file programtext.h
/// @brief Перевод между строками Qt и байтовыми строками расчётного кода и слоя MFC.
///
/// Байтовые строки программы — UTF-8 (манифест src/resources/tmc.manifest). Из файлов, записанных
/// прежними версиями, приходит и CP1251: она распознаётся.
#pragma once

#include <QByteArray>
#include <QString>

#include "cp1251.h"

namespace tmcui {

/// @brief Байтовая строка программы или текст из файла → строка Qt.
/// @param[in] text  строка или NULL
/// @param[in] len   длина, байт; < 0 — до нуля
inline QString fromProgram(const char *text, int len = -1)
{
    return text ? tpl::decodeTplBytes(QByteArray(text, len)) : QString();
}

/// @brief Строка Qt → байтовая строка программы.
inline QByteArray toProgram(const QString &text)
{
    return text.toLocal8Bit();
}

} // namespace tmcui
