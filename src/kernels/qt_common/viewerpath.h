#pragma once

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>

/// @brief Какой программой заменить записанный в настройках просмотрщик; пустая строка — менять не нужно.
///
/// Программа пакета, лежащая рядом с ядром, важнее такой же из другой папки: настройки общие для всех
/// копий пакета, и путь мог записать запуск ядра из другого места (старая установка, папка сборки).
/// Другая программа, выбранная человеком, остаётся, если она есть на диске.
/// @param[in] stored   значение из настроек
/// @param[in] dir      папка ядра
/// @param[in] program  файл программы пакета, например `tmcros.exe`
/// @see https://www.tamic.ru/docs/code/kernel-shell.html#viewers
inline QString packageViewer(const QString &stored, const QString &dir, const QString &program)
{
    const QFileInfo own(dir + QLatin1Char('/') + program), now(stored);
    if (!own.isFile())
        return {};
    const QString base = now.fileName().toLower(), name = now.completeBaseName().toLower();
    const bool path = stored.contains(QLatin1Char('/')) || stored.contains(QLatin1Char('\\'));
    const bool word = name == QLatin1String("winword") || name == QLatin1String("notepad");
    const bool found = path ? now.isFile() : !QStandardPaths::findExecutable(stored).isEmpty() || QFileInfo(dir + QLatin1Char('/') + stored).isFile();
    const bool same = base == program.toLower() && path && now.absoluteFilePath().compare(own.absoluteFilePath(), Qt::CaseInsensitive) != 0;
    return stored.isEmpty() || word || !found || same ? QDir::toNativeSeparators(own.absoluteFilePath()) : QString();
}
