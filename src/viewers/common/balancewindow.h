// balancewindow.h — окно «Баланс мощности и КПД».

/// @file balancewindow.h
/// @brief Куда ушла мощность: отражено, прошло в другие входы, излучено, поглощено; КПД излучения.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Отражённое и прошедшее — из матрицы `.s`, излучённое —
/// из файлов ДН того же расчёта (`radiation.h`), поглощённое — остаток. Файлы только читаются. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "networkwindow.h"
#include "radiation.h"

/// @brief Окно баланса мощности.
class BalanceWindow : public CurveWindow
{
    Q_OBJECT

public:
    using Source = std::function<std::vector<NetworkFile>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source  читает файлы документа заново
    /// @param[in] stamp   отпечаток данных (см. `followData`)
    /// @param[in] parent  окно программы
    BalanceWindow(const Source &source, const std::function<size_t()> &stamp, QWidget *parent);

private:
    void reload();
    /// @brief Заполняет список возбуждённых входов и читает файлы ДН выбранного расчёта.
    void fileChanged();
    void rebuild(bool keepZoom);

    Source m_source;
    std::vector<NetworkFile> m_files;
    TaskFile m_task;
    Radiated m_radiated;
    QComboBox *m_file;
    QComboBox *m_input;
    QTableWidget *m_table;
};
