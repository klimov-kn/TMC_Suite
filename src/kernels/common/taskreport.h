/// @file taskreport.h
/// @brief Ошибки всего задания: проверка, места в исходных файлах, вывод в консоль и в окно «Ошибка».
#pragma once

/// @brief Проверяет задание и сообщает обо всех ошибках: по одной на строку исходного файла.
///
/// В консоль (`/Ar`, `/Arb`) пишутся все ошибки с местом, в окно программы — через строку
/// состояния. Вызывается из потока расчёта или из окна, когда расчёт не идёт.
/// @param[in] pszFile     путь к `.tpl`
/// @param[in] nFirstStep  первый проверяемый шаг (с 1)
/// @param[in] bConsole    писать ли в консоль; при открытии задания — нет: запуск проверит его ещё раз
/// @return Число ошибок; 0 — задание верно.
int TmcReportTaskErrors(const char *pszFile, int nFirstStep, bool bConsole = true);

/// @brief Нашла ли последняя проверка задания ошибки в шаге.
/// @param[in] nStep  номер шага (с 1)
bool TmcTaskStepHasError(int nStep);

#if defined(QT_CORE_LIB) || defined(TMC_QTLITE)
#include "errorhelp.h"

/// Начало служебного сообщения строки состояния: проверка нашла ошибки, список готов.
inline constexpr char kTaskErrorsMark[] = "Task errors:";

/// @brief Ошибки последней проверки задания.
QVector<errorhelp::Found> TmcTaskErrors();
#endif
