// taskinfo.h — данные задания .tpl, из которого получен файл результатов.

/// @file taskinfo.h
/// @brief Шаг сетки, концентрация N, столкновения ν и поле B задания, посчитавшего файл `.s`, `.t` или ДН.
///
/// Часть модуля «Общие средства вьюверов». Задание ищется рядом с файлом и папкой выше; читает его код TPL Designer.
#pragma once

#include <QString>
#include <QStringList>

#include <limits>
#include <string>
#include <vector>

#include "project.h"

/// @brief Задание файла результатов.
struct TaskFile
{
    QString path;           ///< путь к .tpl; пусто — задание не найдено
    tpl::Project project;   ///< задание
    int variant = -1;       ///< вариант геометрии, которому принадлежит файл; -1 — вариантов нет
};

/// @brief Находит и читает задание файла результатов: ищет рядом с файлом и папкой выше.
/// @param[in] dataFile  путь к файлу результатов
TaskFile taskOf(const QString &dataFile);

/// @brief Файлы той же величины у всех вариантов задания, включая сам файл: `slab_N1e17.s`, `slab_N2e17.s`…
/// @param[in] dataFile  файл результатов одного из вариантов
/// @return Существующие файлы в порядке вариантов; у задания без вариантов — пусто
QStringList seriesFiles(const QString &dataFile);

/// @brief Данные задания для подписи кривой.
///
/// У варианта геометрии сначала берутся фигуры, которых нет в других вариантах: ими варианты и отличаются.
struct TaskInfo
{
    QString path;          ///< путь к .tpl; пусто — задание не найдено
    double delta = 0;      ///< шаг сетки, мм
    double n = std::numeric_limits<double>::quiet_NaN();  ///< наибольшая N среди фигур, м^-3; нет плазмы — не число
    double nu = std::numeric_limits<double>::quiet_NaN(); ///< наибольшая ν, 1/с
    double b = std::numeric_limits<double>::quiet_NaN();  ///< наибольшее по модулю B, Тл
    double eps = std::numeric_limits<double>::quiet_NaN(); ///< наибольшая eps диэлектриков, заданных числом
};

/// @brief Находит задание файла результатов и читает его данные.
///
/// Ответ хранится; изменился ли `.tpl`, проверяется не чаще раза в три секунды.
/// @param[in] dataFile  путь к файлу результатов
/// @return Данные; `path` пуст — задания рядом нет
TaskInfo taskInfo(const QString &dataFile);

/// @brief Импульс входа, как он описан в задании.
struct TaskPulse
{
    QString text;           ///< «плавный импульс, амплитуда 1, длительность 1 нс, задержка 0 нс»; пусто — не импульс или задания нет
    double amplitude = std::numeric_limits<double>::quiet_NaN();  ///< амплитуда из задания
    double start = std::numeric_limits<double>::quiet_NaN();      ///< начало, нс; не число — у формы нет резкого начала
    double length = std::numeric_limits<double>::quiet_NaN();     ///< длительность от начала до конца, нс
    double half = std::numeric_limits<double>::quiet_NaN();       ///< длительность на половине высоты, нс; не число — у формы её нет
};

/// @brief Находит импульс входа в задании и сверяет его с записанным сигналом.
/// @param[in]  signalFile  файл `.t`
/// @param[in]  block       номер блока входа
/// @param[in]  t           время, с
/// @param[in]  up          записанная падающая волна
/// @param[out] changed     true — задание с тех пор изменили: записан другой сигнал
/// @return Импульс; `text` пуст, если задания рядом нет, это не импульс или записан другой сигнал
TaskPulse taskPulse(const QString &signalFile, int block, const std::vector<double> &t, const std::vector<double> &up, bool *changed);

/// @brief Величина задания для подписи (поле `tmclabel::Field`).
/// @param[in] dataFile  путь к файлу результатов в локальной кодировке
/// @param[in] field     номер величины
/// @return «N=3e+17 m^-3» и подобное; пусто — величины нет
std::string taskField(const std::string &dataFile, int field);
