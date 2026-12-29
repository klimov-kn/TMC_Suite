// curvename.h — имя кривой документа и выбор «Имя файла в подписи».

/// @file curvename.h
/// @brief Имя кривой для окон, маркеров и таблиц — то же, что в подписи на главном графике.
///
/// Часть модуля «Общие средства вьюверов». Правило добавления имени файла — в `curvelabel.h`.
#pragma once

#include <QActionGroup>
#include <QString>
#include <QWidget>

#include <functional>

#include "curveerror.h"
#include "programtext.h"
#include "curvelabel.h"

/// @brief Имя кривой: подпись или номер, при нескольких файлах — с именем файла.
/// @tparam Doc  `TMC_GR_DOC` или его вариант в TMC_DN
/// @param[in] doc  графики документа
/// @param[in] i    номер кривой
template <class Doc>
QString tmcCurveName(const Doc &doc, int i)
{
    const char *label = doc.psGraph[i].szGrapPodp;
    if (tmclabel::isError(label))
        return tmcerr::brief(tmcui::fromProgram(label));
    const QString text = tmcui::fromProgram(label).trimmed();
    return (text.isEmpty() ? QString::number(i + 1) : text) + tmcui::fromProgram(tmclabel::suffix(doc, i).c_str());
}

/// @brief Строки списка «Имя файла в подписи» для `ViewportPanel::addChoice`.
/// @param[in] parent   главное окно
/// @param[in] saved    сохранённое правило
/// @param[in] changed  вызывается после смены правила: сохранить его и перерисовать графики
QActionGroup *createFileLabelChoice(QObject *parent, int saved, const std::function<void(int)> &changed);

/// @brief Строки списка «Данные задания в подписи»: имя .tpl, N, ν, B и шаг сетки.
/// @param[in] parent   главное окно
/// @param[in] saved    сохранённое правило
/// @param[in] changed  вызывается после смены правила
QActionGroup *createTaskLabelChoice(QObject *parent, int saved, const std::function<void(int)> &changed);

/// @brief Подключает к подписям графика чтение заданий и перевод осей; вызывается один раз при создании окна.
/// @param[in] window   главное окно
/// @param[in] refresh  вызывается после смены языка: перерисовать графики и строку состояния
void tmcInstallLabels(QWidget *window, const std::function<void()> &refresh);
