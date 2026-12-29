/// @file search.h
/// @brief Поиск по библиотеке шаблонов: насколько запись подходит к словам запроса.
///
/// Часть модуля «Редактор заданий TPL Designer», ядро редактора.
#pragma once

#include <QString>

namespace tpl::samples {

/// @brief Тексты записи по убыванию веса.
struct SearchText {
    QString title;      ///< название
    QString keys;       ///< стандарт, идентификатор, раздел
    QString params;     ///< названия и значения параметров
    QString summary;    ///< короткое описание
    QString help;       ///< справка
};

/// @brief Оценивает запись: каждое слово запроса должно где-нибудь найтись.
///
/// Окончания не мешают («рупорная» находит «рупор», «плазмой» — «плазма»), регистр и «ё» не важны. Слова с
/// цифрами (WR-90) ищутся точно.
/// @param[in] query  слова через пробел
/// @param[in] text   тексты записи
/// @return 0 — не подходит; больше — ближе к началу списка.
int searchScore(const QString &query, const SearchText &text);

} // namespace tpl::samples
