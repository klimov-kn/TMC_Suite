// curvelabel.h — имя файла в подписи кривой.

/// @file curvelabel.h
/// @brief Подпись кривой с именем её файла: видно, какая кривая из какого расчёта.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_math`: без Qt и MFC. Подпись самого документа не
/// меняется — имя добавляется только при показе.
#pragma once

#include <cstring>
#include <string>
#include <vector>

/// @brief Имя файла и данные задания в подписи кривой, подписи осей.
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

/// Данные задания в подписи.
enum Field
{
    TASK,    ///< имя .tpl
    N,       ///< концентрация
    NU,      ///< частота столкновений
    B,       ///< подмагничивание
    DELTA,   ///< шаг сетки
    FIELDS   ///< число полей
};

/// Правило для данных задания: `SEVERAL` — те, что у показанных кривых разные; одно на программу.
inline int g_taskMode = SEVERAL;

/// Читает величину задания для файла (`taskField` в taskinfo.h); NULL — задания не читаются.
inline std::string (*g_taskField)(const std::string &file, int field) = nullptr;

/// Перевод подписи оси для рисования (`tmcAxisText` в axisnames.h); NULL — без перевода.
inline const char *(*g_axisText)(const char *name) = nullptr;

/// @brief Подпись оси на языке интерфейса, UTF-8.
inline const char *axis(const char *name)
{
    return g_axisText ? g_axisText(name) : name;
}

/// @brief Данные задания для подписи.
/// @param[in] files  пути файлов показанных кривых
/// @param[in] own    путь файла этой кривой
/// @param[in] mode   правило
/// @return « {N=3e+17 m^-3, B=0.2 T}»; пусто — добавлять нечего
std::string taskSuffix(const std::vector<std::string> &files, const std::string &own, int mode);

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
    return suffix(files, path(i), doc.psGraph[i].szGrapPodp ? doc.psGraph[i].szGrapPodp : "", g_mode)
           + taskSuffix(files, path(i), g_taskMode);
}

/// @brief Стоит ли в подписи ошибка чтения или формулы (`curveerror.h`).
/// @param[in] caption  подпись кривой; NULL — ошибки нет
inline bool isError(const char *caption)
{
    return caption && std::strncmp(caption, "Error_", 6) == 0;
}

/// Короткий текст ошибки в UTF-8; NULL — программа без интерфейса, рисуется сама подпись.
inline const char *(*g_errorText)(const char *caption) = nullptr;

/// @brief Текст ошибки для подписи на графике.
/// @param[in] caption  подпись, для которой `isError` — true
inline const char *error(const char *caption)
{
    return g_errorText ? g_errorText(caption) : caption;
}

/// @brief Вид подписи с ошибкой на время рисования: красная, на экране — подчёркнутая, как ссылка.
/// @tparam Doc  документ вьювера: шрифт `lfInitial` и цвет `scTextColor`
template <class Doc>
class ErrorStyle
{
public:
    /// @param[in] doc    документ
    /// @param[in] error  false — подпись обычная, ничего не меняется
    /// @param[in] paper  true — печать: без подчёркивания
    ErrorStyle(Doc *doc, bool error, bool paper) : m_doc(doc), m_line(doc->lfInitial.lfUnderline), m_color(doc->scTextColor)
    {
        if (!error)
            return;
        doc->lfInitial.lfUnderline = paper ? m_line : 1;
        doc->scTextColor = 0x0000FF;    // COLORREF: красный
    }
    ~ErrorStyle()
    {
        m_doc->lfInitial.lfUnderline = m_line;
        m_doc->scTextColor = m_color;
    }
    ErrorStyle(const ErrorStyle &) = delete;
    ErrorStyle &operator=(const ErrorStyle &) = delete;

private:
    Doc *m_doc;
    decltype(m_doc->lfInitial.lfUnderline) m_line;
    decltype(m_doc->scTextColor) m_color;
};

} // namespace tmclabel
