// Окна фаз TMC_DN — описание в phasewindows.h.
/// @file phasewindows.cpp
/// @brief Построение фазовой диаграммы и графика возбуждения излучателей.
///
/// Часть модуля «Вьювер TMC_DN». Описание классов — в `phasewindows.h`.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#phase
#include "phasewindows.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>

#include "i18n/tmci18n.h"
#include "phasetools.h"
#include "skin/tmcskin.h"

namespace {

/// Число пи.
constexpr double kPi = 3.14159265358979323846;

/// @brief Цвет кривой по её номеру.
/// @param[in] i  номер кривой с 0
/// @return Цвет, различимый на тёмном фоне; через шесть кривых цвета повторяются.
QColor curveColor(size_t i)
{
    const QColor colors[] = {tmcskin::color(0x34e3c4), tmcskin::color(0xffb454), tmcskin::color(0x7aa2ff),
                                    tmcskin::color(0xff7ba5), tmcskin::color(0xb7e05a), tmcskin::color(0xc792ea)};
    return colors[i % 6];
}

} // namespace

PhasePatternWindow::PhasePatternWindow(const ArraySource &source, const std::function<size_t()> &stamp, QWidget *parent)
    : CurveWindow(QStringLiteral("Phase pattern"), parent), m_arrays(source())
{
    setObjectName(QStringLiteral("phasePattern"));
    m_units = new QComboBox(this);
    m_units->setObjectName(QStringLiteral("units"));
    m_units->addItems({tmci18n::tr("Градусы", "Degrees"), tmci18n::tr("Радианы", "Radians")});
    m_continuous = new QCheckBox(QStringLiteral("Continuous"), this);
    m_continuous->setObjectName(QStringLiteral("continuous"));
    controls()->addWidget(m_units);
    controls()->addWidget(m_continuous);
    controls()->addStretch(1);
    connect(m_units, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    connect(m_continuous, &QCheckBox::toggled, this, [this]() { rebuild(false); });
    rebuild(false);
    follow(stamp, [this, source]() {
        m_arrays = source();
        rebuild(true);
    });
}

void PhasePatternWindow::rebuild(bool keepZoom)
{
    const bool radians = m_units->currentIndex() == 1;
    const double period = radians ? 2 * kPi : 360.0;
    bool coarse = false;
    QList<PlotSeries> series;
    for (size_t i = 0; i < m_arrays.size(); ++i) {
        PlotSeries s;
        s.name = m_arrays[i].name;
        s.color = curveColor(i);
        s.x = m_arrays[i].angle;
        s.y = m_arrays[i].phase;
        for (double &v : s.y)
            v *= period / (2 * kPi);
        if (m_continuous->isChecked()) {
            tmcphase::unwrap(s.y, period);
            coarse = coarse || tmcphase::stepTooCoarse(s.y, period);
        } else {
            for (double &v : s.y)
                v = tmcphase::wrapSigned(v, period);
            s.jump = period / 2;
        }
        series.append(s);
    }
    plot()->setAxisNames(tmci18n::tr("Угол, град", "Angle, deg"),
                         radians ? tmci18n::tr("Фаза ДН, рад", "Pattern phase, rad") : tmci18n::tr("Фаза ДН, град", "Pattern phase, deg"));
    plot()->setSeries(series, keepZoom);
    setNote(series.isEmpty() ? tmci18n::tr("Рассчитанных диаграмм нет.", "There are no calculated patterns.")
            : coarse ? tmci18n::tr("Сетка углов слишком редка для непрерывной фазы: сузьте диапазон углов в окне «Область просмотра».",
                                   "The angle grid is too coarse for the continuous phase: narrow the angle range in the Viewport window.")
                     : tmci18n::tr("Фаза отсчитывается от начала координат файла решётки: перенос решётки меняет её.",
                                   "The phase refers to the coordinate origin of the array file: moving the array changes it."));
}

EmitterWindow::EmitterWindow(const ArraySource &source, const std::function<size_t()> &stamp, QWidget *parent)
    : CurveWindow(QStringLiteral("Emitter phases"), parent), m_arrays(source())
{
    setObjectName(QStringLiteral("emitterPhases"));
    m_value = new QComboBox(this);
    m_value->setObjectName(QStringLiteral("value"));
    m_value->addItems({tmci18n::tr("Фаза ±180°", "Phase ±180°"), tmci18n::tr("Фаза непрерывная", "Continuous phase"),
                       tmci18n::tr("Амплитуда", "Amplitude")});
    m_axis = new QComboBox(this);
    m_axis->setObjectName(QStringLiteral("axis"));
    m_axis->addItems({tmci18n::tr("По номеру", "By number"), tmci18n::tr("По X", "By X"), tmci18n::tr("По Y", "By Y")});
    controls()->addWidget(m_value);
    controls()->addWidget(m_axis);
    controls()->addStretch(1);
    connect(m_value, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    connect(m_axis, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    rebuild(false);
    follow(stamp, [this, source]() {
        m_arrays = source();
        rebuild(true);
    });
}

void EmitterWindow::rebuild(bool keepZoom)
{
    const int value = m_value->currentIndex(), axis = m_axis->currentIndex();
    QList<PlotSeries> series;
    for (size_t i = 0; i < m_arrays.size(); ++i) {
        const ArrayData &a = m_arrays[i];
        PlotSeries s;
        s.name = a.name;
        s.color = curveColor(i);
        s.dots = true;
        s.y = value == 2 ? a.amplitude : a.excitation;
        if (value == 0) {
            for (double &v : s.y)
                v = tmcphase::wrapSigned(v, 360);
            s.jump = 180;
        } else if (value == 1) {
            tmcphase::unwrap(s.y, 360);
        }
        if (axis == 0)
            for (size_t k = 0; k < s.y.size(); ++k)
                s.x.push_back(double(k + 1));
        else
            s.x = axis == 1 ? a.x : a.y;
        series.append(s);
    }
    plot()->setAxisNames(axis == 0 ? tmci18n::tr("Номер излучателя", "Emitter number") : axis == 1 ? tmci18n::tr("X, мм", "X, mm") : tmci18n::tr("Y, мм", "Y, mm"),
                         value == 2 ? tmci18n::tr("Амплитуда", "Amplitude") : tmci18n::tr("Фаза, град", "Phase, deg"));
    plot()->setSeries(series, keepZoom);
    setNote(series.isEmpty() ? tmci18n::tr("Рассчитанных диаграмм нет.", "There are no calculated patterns.") : QString());
}
