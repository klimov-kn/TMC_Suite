/// @file errorhelp.h
/// @brief Пояснения к сообщениям ядер: что означает ошибка, как исправить, где она в задании.
///
/// Ядра и библиотеки не меняются: на вход идёт готовый текст строки состояния. Зависит
/// только от Qt Core, поэтому проверяется тестом без окон (tests/tst_errorhelp.cpp).
#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace errorhelp {

/// Вид сообщения строки состояния.
enum class Kind {
    None,       ///< обычный текст хода расчёта
    Warning,    ///< расчёт выполнен, но есть предупреждение
    Error       ///< ошибка в задании или при расчёте
};

/// Сообщение ядра, отделённое от номера шага.
struct Message {
    Kind    kind = Kind::None;
    int     step = 0;       ///< номер шага; 0 — в тексте не указан
    QString text;           ///< исходный текст ядра без приставки `Step:n;`
};

/// Пояснение к сообщению. Пустые поля — пояснения нет, показывается только исходный текст.
struct Help {
    QString meaning;        ///< что произошло
    QString fix;            ///< что сделать
    bool known() const { return !meaning.isEmpty(); }
};

/// Строка задания для показа в окне.
struct SourceLine {
    int     number = 0;     ///< номер строки файла, с 1
    QString text;
};

/// Место ошибки в файле задания.
struct Place {
    QString file;                   ///< файл: само задание или включённый `#include`
    int     line = 0;               ///< номер строки с 1; 0 — место не определено
    int     column = -1;            ///< начало выделения в строке; -1 — выделяется вся строка
    int     length = 0;             ///< длина выделения
    bool    fromMacro = false;      ///< ошибочный текст получен подстановкой `#define`
    bool    bracket = false;        ///< в строке не сходятся скобки
    QString note;                   ///< что именно неверно в выделенном месте; пусто — не определено
    QVector<SourceLine> context;    ///< строка с ошибкой и соседние
    bool found() const { return line > 0; }
};

/// Ошибка записи формулы, найденная разбором текста.
struct FormulaHint {
    int     pos = -1;       ///< позиция в формуле; -1 — не найдена
    int     length = 0;
    QString text;           ///< что именно не так
    bool found() const { return pos >= 0; }
};

/// @brief Разбирает текст строки состояния.
/// @param[in] status  исходный (английский) текст ядра
/// @return Вид, номер шага и текст; для обычного хода расчёта — Kind::None.
Message parse(const QString &status);

/// @brief Подбирает описание и совет.
/// @param[in] text  текст ядра (Message::text)
/// @return Пояснение на языке интерфейса; пустое, если сообщение неизвестно.
Help explain(const QString &text);

struct Place;
/// @brief То же с учётом найденного места: незакрытую скобку ядро называет пропущенным «;».
/// @param[in] message  разобранное сообщение
/// @param[in] place    место из `locate`
/// @return Пояснение; пустое, если сообщение неизвестно.
Help explain(const Message &message, const Place &place);

/// @brief Ищет в формуле ошибку записи по правилам вычислителя ядра (libs/Expr).
/// @param[in] formula  текст формулы после подстановки макросов
/// @return Место и причина; не найдено — если уверенности нет.
FormulaHint checkFormula(const QString &formula);

/// @brief Находит место ошибки в задании.
/// @param[in] tplPath  путь к файлу `.tpl`
/// @param[in] message  разобранное сообщение
/// @return Место; если подходит несколько строк или ни одной — не найдено.
Place locate(const QString &tplPath, const Message &message);

} // namespace errorhelp
