// axisnames.h — подписи осей главного графика на языке интерфейса.

/// @file axisnames.h
/// @brief Перевод подписей осей, которые код MFC хранит короткими английскими строками («Freq GHz», «Phase S - grad»).
///
/// Часть модуля «Общие средства вьюверов».
#pragma once

#include <QString>

/// @brief Подпись на языке интерфейса.
/// @param[in] name  подпись из таблиц `gr_typX`, `gr_typY`; незнакомая (своя подпись пользователя) возвращается как есть
QString tmcAxisName(const char *name);

/// @brief То же для рисования через `CDC::TextOut`: строка в UTF-8, живёт до конца программы.
const char *tmcAxisText(const char *name);

/// @brief Короткий текст ошибки для подписи кривой: строка в UTF-8, живёт до конца программы.
/// @param[in] caption  подпись, составленная документом (`Error_…`)
const char *tmcErrorText(const char *caption);

/// @brief Текст, собранный кодом MFC для графика или строки состояния (CP1251), в строку Qt.
QString tmcDrawnText(const char *text);
