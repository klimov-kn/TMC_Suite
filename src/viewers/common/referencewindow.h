// referencewindow.h — окно «Сравнение с точным решением (слоистый слой)».

/// @file referencewindow.h
/// @brief S11 и S21 расчёта рядом с точным решением для плоских слоёв поперёк тракта: проверка счёта и учебный материал.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Слои берутся из задания `.tpl` (`slabtask.h`) или
/// вводятся в таблицу; решение — в `slabtools.h`. Файлы только читаются. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "networkwindow.h"
#include "slabtask.h"

QT_BEGIN_NAMESPACE
class QPushButton;
QT_END_NAMESPACE

/// Что показано. Числа хранятся в настройках — менять нельзя.
enum ReferenceView
{
    REFERENCE_VIEW_DB = 0,          ///< |S|, дБ
    REFERENCE_VIEW_MAGNITUDE = 1,   ///< |S|
    REFERENCE_VIEW_PHASE = 2,       ///< фаза, градусы
    REFERENCE_VIEW_ABSORBED = 3     ///< доля поглощённой мощности, %
};

/// @brief Окно сравнения с точным решением.
class ReferenceWindow : public CurveWindow
{
    Q_OBJECT

public:
    using Source = std::function<std::vector<NetworkFile>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source  читает файлы документа заново
    /// @param[in] stamp   отпечаток данных (см. `followData`)
    /// @param[in] view    начальный вид (`ReferenceView`)
    /// @param[in] save    вызывается при смене вида
    /// @param[in] parent  окно программы
    ReferenceWindow(const Source &source, const std::function<size_t()> &stamp, int view, const std::function<void(int)> &save, QWidget *parent);

private:
    void reload();
    /// @brief Берёт слои из задания выбранного файла.
    void takeFromTask();
    /// @brief Показывает слои в таблице и полях.
    void showSlab();
    /// @brief Читает слои из таблицы и полей; неверные ячейки остаются прежними.
    void readSlab();
    void rebuild(bool keepZoom);

    Source m_source;
    std::vector<NetworkFile> m_files;
    tmcslab::Slab m_slab;
    QString m_taskNote;         ///< откуда слои и чего решение не учитывает
    bool m_edited = false;      ///< слои изменил пользователь
    QComboBox *m_file;
    QComboBox *m_view;
    QDoubleSpinBox *m_width;
    QDoubleSpinBox *m_before;
    QDoubleSpinBox *m_after;
    QTableWidget *m_layers;
    QTableWidget *m_table;
};
