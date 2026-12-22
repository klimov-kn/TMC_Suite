/// @file kernelrun.h
/// @brief Кнопка «Рассчитать в ядре»: откуда запущен TPL Designer и как запустить расчёт.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
///
/// Два случая (решение пользователя 21.12.2026):
/// - TPL Designer запущен из ядра H или X (File -> New task). Ядро передало ключи
///   `--kernel-link <канал>` и `--kernel H|X`; задание уходит этому ядру по каналу,
///   нового ядра не появляется;
/// - TPL Designer запущен сам. Запускается новое ядро из папки программы с ключом `--run`:
///   оно открывает задание и сразу считает, окно после расчёта остаётся.
/// Задание другого ядра (открыт из H, а задание для X) считает новое ядро нужного вида.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-run
#pragma once

#include "kernellink.h"
#include "project.h"

#include <QString>
#include <QStringList>

namespace kernelrun {

/// @brief Запомнить, из какого ядра запущен TPL Designer (ключи командной строки).
/// @param[in] server  имя канала ядра (`--kernel-link`); пусто — запущен сам.
/// @param[in] kernel  вид этого ядра (`--kernel H|X`).
void setCaller(const QString &server, tpl::Kernel kernel);

/// @brief Разбирает ключи `--kernel-link` и `--kernel` и вызывает `setCaller`.
/// @param[in] args  доводы программы без имени самой программы.
/// @return Доводы без этих ключей и их значений (остаётся, например, путь к заданию).
QStringList takeCallerOptions(const QStringList &args);

/// @brief Запущен ли TPL Designer из ядра.
bool hasCaller();

/// @brief Вид ядра, из которого запущен TPL Designer (имеет смысл при `hasCaller()`).
tpl::Kernel callerKernel();

/// @brief Имя канала ядра, из которого запущен TPL Designer; пусто — запущен сам.
QString callerServer();

/// @brief Передаёт сохранённое задание ядру, из которого запущен TPL Designer.
///
/// В Windows ядру заранее разрешается вывести своё окно вперёд: иначе система не даст
/// окну другой программы встать поверх TPL Designer.
/// @param[in]  tplPath  полный путь к `.tpl`.
/// @param[out] detail   текст ошибки ядра.
/// @return Итог передачи.
kernellink::SendResult sendToCaller(const QString &tplPath, QString *detail);

/// @brief Полный путь к программе ядра рядом с TPL Designer.
/// @param[in] k  ядро задания.
/// @return Путь к `planarrt_h.exe` / `planarrt_x.exe` (macOS — к пакету `.app`); пусто — не найдено.
QString kernelExecutable(tpl::Kernel k);

/// @brief Запускает новое ядро на задание: открыть и сразу считать (`--run`).
/// @param[in]  k        ядро задания.
/// @param[in]  tplPath  полный путь к `.tpl`.
/// @param[in]  timing   добавить ключ замера времени `/Time`.
/// @param[out] error    причина отказа.
/// @return true — ядро запущено.
bool startKernel(tpl::Kernel k, const QString &tplPath, bool timing, QString *error);

/// @brief Открывает FieldView с файлом поля шага `step`, затем ядро, которое считает только этот шаг.
///
/// FieldView запускается первым: при синхронном выводе ядро ждёт, пока он прочитает каждый такт.
/// @param[in] field  файл поля шага; его может ещё не быть
bool startStepWithField(tpl::Kernel k, const QString &tplPath, int step, const QString &field, QString *error);

/// @brief Запускает пакетный файл конвейера `<имя>_run.bat` (`.sh`) в окне консоли.
///
/// Ядро для него — рядом с TPL Designer (переменная `KERNEL` пакетного файла).
/// @param[in]  k       ядро задания.
/// @param[in]  dir     папка задания.
/// @param[in]  script  имя пакетного файла.
/// @param[out] error   причина отказа.
/// @return true — пакетный файл запущен.
bool startBatch(tpl::Kernel k, const QString &dir, const QString &script, QString *error);

} // namespace kernelrun
