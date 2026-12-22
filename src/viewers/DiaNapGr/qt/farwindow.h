// farwindow.h — окно «Дальний датчик».
/// @file farwindow.h
/// @brief Импульс за пределами счётной области: выбор расстояния, углов и импульса, запись файлов датчиков.
///
/// Часть модуля «Вьювер TMC_DN». Расчёт — `fartools.h`. Рядом с файлами ДН появляются `<имя>-far.t` и
/// `<имя>-far_<датчик>.sns`; показывают их те же окна «Датчики поля» и «Дуга датчиков», что и в TMCROS.
#pragma once

#include "fartools.h"
#include "freqset.h"

#include <QDialog>
#include <QStringList>

#include <functional>

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
QT_END_NAMESPACE

/// Настройки окна.
struct FarSettings
{
    double r = 10;                              ///< расстояние, м
    QString angles = QStringLiteral("0");       ///< углы точечных датчиков, градусы, через «;»
    bool arc = true;                            ///< рассчитать дугу
    double from = -90, to = 90, step = 1;       ///< дуга, градусы
    int pulse = 0;                              ///< 0 — импульс расчёта, 1 — гауссов
};

/// Источники одного расчёта, найденные рядом с файлом ДН.
struct FarSource
{
    QString folder;                 ///< папка файлов ДН
    QString base;                   ///< имя расчёта
    QList<FrequencyFile> files;     ///< файлы ДН по частотам
    QString signalFile;             ///< файл `.t`; пусто — не найден
    double from = 0, to = 0;        ///< окно накопления, с; to = 0 — из задания не прочитано
    double freq = 0;                ///< частота строки ДН, Гц (по ней ядро округляет окно)
    bool xKernel = false;           ///< задание называет X-ядро (заголовок у обеих мод одинаковый, поэтому бывает неизвестно)
    bool task = false;              ///< задание найдено
};
/// @brief Находит файлы расчёта по одному файлу ДН: частоты, задание `.tpl`, сигналы `.t`.
FarSource farSource(const QString &path);

/// @brief Окно «Дальний датчик».
class FarWindow : public QDialog
{
    Q_OBJECT

public:
    /// @param[in] source    файлы расчёта
    /// @param[in] settings  настройки
    /// @param[in] save      сохраняет изменённые настройки
    /// @param[in] show      показывает результат: файл `.t` и есть ли в нём дуга
    /// @param[in] parent    главное окно
    FarWindow(const FarSource &source, const FarSettings &settings, std::function<void(const FarSettings &)> save,
              std::function<void(const QString &, bool)> show, QWidget *parent);

    /// @brief Считает и записывает файлы.
    /// @return Файл `.t`; пусто — ошибка, она показана в окне.
    QString calculate();

private:
    bool load(QString *error);
    void fail(const QString &text);

    FarSource m_source;
    FarSettings m_settings;
    std::function<void(const FarSettings &)> m_save;
    std::function<void(const QString &, bool)> m_show;
    std::vector<tmcfar::Array> m_arrays;    ///< прочитанные файлы
    tmcsens::Ports m_ports;                 ///< сигналы
    QDoubleSpinBox *m_r, *m_x, *m_y, *m_arcFrom, *m_arcTo, *m_arcStep, *m_begin, *m_end;
    QLineEdit *m_angles;
    QCheckBox *m_arc;
    QComboBox *m_pulse, *m_field;
    QPushButton *m_run;
    QLabel *m_note;
};
