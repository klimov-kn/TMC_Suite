// sensorfiles.h — файлы датчиков рядом с файлами сигналов.
/// @file sensorfiles.h
/// @brief Находит файлы `<задание>_<датчик>.sns` рядом с `<задание>.t` и дочитывает их, пока ядро считает.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
#pragma once

#include "sensortools.h"

#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

/// Сигналы одного расчёта: вход для сравнения и нормировки.
struct SensorRun
{
    QString signalFile;     ///< файл `.t`
    tmcsens::Ports ports;   ///< сигналы портов
    int source = -1;        ///< порт с падающей волной; -1 — нет
    double peak = 0;        ///< наибольшее |Up| этого порта
};

/// Датчик на диске.
struct SensorItem
{
    QString path;                           ///< файл `.sns`
    QString label;                          ///< имя для списка
    std::shared_ptr<tmcsens::Sensor> data;  ///< содержимое
    std::shared_ptr<SensorRun> run;         ///< его расчёт
};

/// Все датчики открытого документа.
class SensorStore
{
public:
    /// @param[in] files  отдаёт файлы `.t` документа (полные пути)
    explicit SensorStore(std::function<QStringList()> files) : m_files(std::move(files)) {}

    /// @brief Проверяет папки и дочитывает новое.
    /// @return Отпечаток содержимого, не 0: изменился — данные новые.
    size_t refresh();
    /// Датчики по порядку файлов и имён.
    const std::vector<SensorItem> &items() const { return m_items; }

private:
    struct Tail
    {
        qint64 read = 0;    ///< прочитано байт
        QByteArray last;    ///< их конец: файл мог быть записан заново
        qint64 time = 0;    ///< время изменения файла
        size_t version = 0; ///< растёт с каждым чтением
    };
    bool update(SensorItem &item, Tail &tail);
    std::function<QStringList()> m_files;
    std::vector<SensorItem> m_items;
    std::vector<Tail> m_tails;
    std::vector<std::shared_ptr<SensorRun>> m_runs;
    std::vector<Tail> m_runTails;
    size_t m_version = 0;
};
