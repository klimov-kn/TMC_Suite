/// @file filedrop.h
/// @brief Открытие файла перетаскиванием в окно программы, с анимацией.
///
/// Часть модуля «Общий слой интерфейса», библиотека `tmc_ui_base`. Пока файл держат над окном, поверх него
/// видна рамка с бегущим пунктиром и листок с именем файла; отпустили — листок «входит» в окно, и файл
/// открывается. Чужой файл показан красным и не открывается.
#pragma once

#include <QStringList>

#include <functional>

QT_BEGIN_NAMESPACE
class QWidget;
QT_END_NAMESPACE

namespace filedrop {

/// @brief Что принимает окно и что с этим делать.
struct Options {
    /// Расширения без точки, строчными; пусто — любые файлы.
    QStringList suffixes;
    /// Можно ли бросить сразу несколько файлов (иначе открывается первый подходящий).
    bool many = false;
    /// Дополнительная проверка файла (например, числовое расширение ДН); пусто — только расширения.
    std::function<bool(const QString &path)> accepts;
    /// Открыть файлы. Вызывается после анимации, из цикла событий.
    std::function<void(const QStringList &paths)> open;
    /// Подпись под именем файла («Отпустите — ядро откроет задание»); пусто — общая.
    std::function<QString(const QStringList &paths)> hint;
};

/// @brief Включает приём файлов окном и всеми его частями.
/// @param[in,out] window  окно верхнего уровня
/// @param[in]     options что принимать и чем открывать
void install(QWidget *window, const Options &options);

} // namespace filedrop
