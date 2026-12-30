/// @file tmci18n.h
/// @brief Язык текстов, которые программа MFC собирает сама: русский, если русская Windows, иначе английский.
#pragma once

#include "../qtlite.h"

namespace tmci18n {

/// Язык интерфейса Windows; переменная среды TMC_LANG=ru или en задаёт его явно.
inline bool russian()
{
    static const bool ru = [] {
        char v[8] = "";
        ::GetEnvironmentVariableA("TMC_LANG", v, sizeof v);
        return v[0] ? v[0] == 'r' : PRIMARYLANGID(::GetUserDefaultUILanguage()) == LANG_RUSSIAN;
    }();
    return ru;
}
inline QString tr(const char *ru, const char *en) { return QString(russian() ? ru : en); }

} // namespace tmci18n
