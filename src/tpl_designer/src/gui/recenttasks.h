/// @file recenttasks.h
/// @brief Список недавних заданий TPL Designer: открытые, сохранённые и отправленные в ядро.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса. Хранится в настройках программы
/// (`TPL Designer.ini`, раздел `recent`).
#pragma once

#include <QStringList>

namespace recenttasks {

/// Сколько заданий помнит список: одиннадцатое вытесняет самое старое.
inline constexpr int kMax = 10;

/// @brief Список путей, новые — первыми.
/// @return Полные пути; не больше `kMax`.
QStringList files();
/// @brief Ставит задание первым; повтор не создаёт второй записи.
/// @param[in] path  путь к .tpl
void add(const QString &path);
/// @brief Убирает задание из списка (файл на диске остаётся).
/// @param[in] path  путь к .tpl
void remove(const QString &path);
/// @brief Очищает список.
void clear();

} // namespace recenttasks
