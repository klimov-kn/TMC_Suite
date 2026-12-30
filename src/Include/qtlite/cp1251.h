/// @file cp1251.h
/// @brief Чтение файла задания с определением кодировки: UTF-8 или прежняя CP1251 (docs/standart-kodirovok-i-chisel.md).
#pragma once

#include "qtlite.h"

namespace tpl {

/// @brief Текст из байтов: с меткой BOM или правильный UTF-8 — UTF-8, иначе CP1251.
inline QString decodeTplBytes(const QByteArray &bytes)
{
    const std::string s = bytes.startsWith("\xEF\xBB\xBF") ? bytes.mid(3).toStdString() : bytes.toStdString();
    if (s.empty())
        return QString();
    const bool utf8 = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0) > 0;
    std::wstring w(s.size(), L'\0');
    w.resize(size_t(::MultiByteToWideChar(utf8 ? CP_UTF8 : 1251, 0, s.data(), int(s.size()), &w[0], int(w.size()))));
    return QString(w);
}

/// @param[out] text  текст с переводами строк '\n'
/// @return false — файл не открылся.
inline bool readTplFileText(const QString &path, QString *text)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    *text = decodeTplBytes(f.readAll()).remove(QString("\r"));
    return true;
}

} // namespace tpl
