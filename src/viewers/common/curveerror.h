// curveerror.h — почему кривая не построена: разбор подписи с ошибкой и пояснение.

/// @file curveerror.h
/// @brief Разбор подписи «Error_…», которую документ ставит кривой без данных, и пояснение к ней.
///
/// Часть модуля «Общие средства вьюверов». Без окон: проверяется отдельно (tests/tst_curveerror).
#pragma once

#include <QString>
#include <QStringList>

namespace tmcerr {

/// Кривая, которую не удалось построить.
struct Fault
{
    int     curve = 0;      ///< номер в документе, с 0
    QString caption;        ///< подпись, составленная документом: `Error_when_read_a.s`
    QString file;           ///< полный путь к файлу данных; у ошибок в формуле — не определён
    QString wanted;         ///< что искали в файле (порт, тип волны); пусто — не указано
};

/// Что случилось.
enum class Reason {
    Absent,         ///< файла нет
    Empty,          ///< файл пуст
    NotFound,       ///< файл есть, нужных данных в нём нет
    Locked,         ///< файл есть, но не открывается
    Pattern,        ///< файл прочитан не до конца или диаграмма не считается
    NameTooLong,    ///< путь не помещается
    Formula,        ///< ошибка записи формулы или имени в ней
    Grid,           ///< у файлов формулы разные точки
    Memory,         ///< не хватило памяти
    Unknown         ///< подпись не разобрана
};

/// Пояснение к ошибке; тексты — на языке интерфейса.
struct Report
{
    Reason  reason = Reason::Unknown;
    QString brief;          ///< для подписи на графике: `нет файла a.s`
    QString title;          ///< для окна: `Кривая 2: нет файла`
    QString message;        ///< исходный текст программы без подчёркиваний вместо пробелов
    QString meaning;        ///< что произошло
    QString fix;            ///< что сделать
    QString path;           ///< файл, к которому относится ошибка; пусто — ошибка не в файле
    QString note;           ///< похожие файлы в папке; пусто — их нет
};

/// @brief Стоит ли в подписи сообщение об ошибке.
/// @param[in] caption  подпись кривой
bool isError(const QString &caption);

/// @brief Разбирает ошибку и проверяет файл на диске.
/// @param[in] fault  кривая
/// @return Пояснение; у неизвестного сообщения `reason` = Unknown, остальные поля заполнены.
Report explain(const Fault &fault);

/// @brief Короткий текст для подписи на графике; файл на диске не читается.
/// @param[in] caption  подпись с ошибкой
QString brief(const QString &caption);

} // namespace tmcerr
