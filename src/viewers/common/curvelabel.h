// curvelabel.h — имя файла в подписи кривой.

/// @file curvelabel.h
/// @brief Подпись кривой с именем её файла: видно, какая кривая из какого расчёта.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_math`: без Qt и MFC. Подпись самого документа не
/// меняется — имя добавляется только при показе.
#pragma once

#include <string>
#include <vector>

/// @brief Имя файла в подписи кривой.
namespace tmclabel {

/// Когда добавлять имя. Числа хранятся в настройках — менять нельзя.
enum Mode
{
    SEVERAL = 0,    ///< когда показаны кривые разных файлов
    ALWAYS = 1,
    NEVER = 2
};

/// Выбранное правило; одно на программу.
inline int g_mode = SEVERAL;

/// @brief Имя расчёта: без папки, расширения и окончания `_<частота>MHz`, которое ядро дописывает к файлам ДН.
std::string baseName(const std::string &path);

/// @brief Добавка к подписи кривой.
/// @param[in] files  пути файлов показанных кривых; пустой — у кривой нет своего файла (выражение)
/// @param[in] own    путь файла этой кривой
/// @param[in] label  подпись кривой в документе
/// @param[in] mode   правило
/// @return « [имя]»; если такое же имя есть в другой папке — « [папка/имя]». Пусто — добавлять не нужно: имя уже есть в
///         подписи, файл один или правило запрещает.
std::string suffix(const std::vector<std::string> &files, const std::string &own, const std::string &label, int mode);

/// @brief Добавка к подписи кривой документа.
/// @tparam Doc  `TMC_GR_DOC` или его вариант в TMC_DN
/// @param[in] doc  графики документа
/// @param[in] i    номер кривой
template <class Doc>
std::string suffix(const Doc &doc, int i)
{
    std::vector<std::string> files;
    const auto path = [&doc](int k) {
        const auto &g = doc.psGraph[k];
        return std::string(g.pcExpr || !g.szFileName ? "" : g.szFileName);
    };
    for (int k = 0; k < doc.nGraph; ++k)
        if (doc.psGraph[k].OutFlag)
            files.push_back(path(k));
    return suffix(files, path(i), doc.psGraph[i].szGrapPodp ? doc.psGraph[i].szGrapPodp : "", g_mode);
}

} // namespace tmclabel
