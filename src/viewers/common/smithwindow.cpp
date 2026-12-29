// Окно «Диаграмма Смита» — описание в smithwindow.h.
/// @file smithwindow.cpp
/// @brief Окно диаграммы Смита: настройки, чтение данных, столбцы таблиц.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `smithwindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#include "smithwindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>

#include <algorithm>
#include <cmath>

#include "curvewindow.h"
#include "i18n/tmci18n.h"
#include "phasetools.h"

using tmcsmith::Complex;

namespace {

/// @brief Комплексное число вида «0.5 + j0.2».
/// @param[in] z  число
/// @return Текст; холостой ход — знак бесконечности.
QString complexText(Complex z)
{
    if (!std::isfinite(z.real()) || !std::isfinite(z.imag()))
        return QStringLiteral("∞");
    return numberText(z.real(), 4) + (z.imag() < 0 ? QStringLiteral(" - j") : QStringLiteral(" + j")) + numberText(std::fabs(z.imag()), 4);
}

} // namespace

SmithWindow::SmithWindow(const Source &source, const std::function<size_t()> &stamp, const SmithSettings &settings,
                         const std::function<void(const SmithSettings &)> &save, QWidget *parent)
    : RoundWindow(QStringLiteral("Smith chart"), new SmithWidget, QStringLiteral("z = —"), parent), m_source(source),
      m_settings(settings), m_save(save), m_chart(findChild<SmithWidget *>())
{
    setObjectName(QStringLiteral("smithWindow"));
    m_grid = new QComboBox(this);
    m_grid->setObjectName(QStringLiteral("grid"));
    m_grid->addItems({QStringLiteral("Impedance grid Z"), QStringLiteral("Admittance grid Y"), QStringLiteral("Both grids Z and Y")});
    m_grid->setCurrentIndex(std::clamp(settings.grid, int(SMITH_GRID_Z), int(SMITH_GRID_ZY)));
    m_vswr = new tmcui::NumberBox(this);
    m_vswr->setObjectName(QStringLiteral("vswr"));
    m_vswr->setRange(1, 100);
    m_vswr->setSingleStep(0.1);
    m_vswr->setSpecialValueText(QStringLiteral("—"));   // КСВ = 1: окружность — точка, то есть её нет
    m_vswr->setValue(settings.vswr);
    m_vswr->setToolTip(QStringLiteral("Circle of constant VSWR; 1 - no circle"));
    m_z0 = new tmcui::NumberBox(this);
    m_z0->setObjectName(QStringLiteral("z0"));
    m_z0->setRange(0, 1e6);
    m_z0->setSpecialValueText(QStringLiteral("—"));   // 0 — не задано
    m_z0->setValue(settings.z0);
    m_z0->setToolTip(QStringLiteral("Wave impedance of the port, the same for all frequencies; needed only to show R and X in ohms. 0 - not set"));
    m_xKernel = new QCheckBox(QStringLiteral("Calculated by PlanarRT_X"), this);
    m_xKernel->setObjectName(QStringLiteral("xKernel"));
    m_xKernel->setToolTip(QStringLiteral("PlanarRT_X writes the reflection of the field H: a metal wall gives +1. The box changes the sign, "
                                         "so that a short circuit is on the left as usual"));
    controls()->addWidget(m_grid);
    controls()->addWidget(new QLabel(QStringLiteral("VSWR circle:"), this));
    controls()->addWidget(m_vswr);
    controls()->addWidget(new QLabel(QStringLiteral("Z0, ohm:"), this));
    controls()->addWidget(m_z0);
    controls()->addWidget(m_xKernel);
    controls()->addStretch(1);

    m_chart->setGrid(SmithGrid(m_grid->currentIndex()));
    m_chart->setVswr(m_vswr->value());
    reload();

    connect(m_grid, &QComboBox::currentIndexChanged, this, &SmithWindow::settingsChanged);
    connect(m_vswr, &QDoubleSpinBox::valueChanged, this, &SmithWindow::settingsChanged);
    connect(m_z0, &QDoubleSpinBox::valueChanged, this, &SmithWindow::settingsChanged);
    connect(m_xKernel, &QCheckBox::toggled, this, &SmithWindow::reload);
    connect(m_chart, &SmithWidget::cursorMoved, this, &SmithWindow::showCursor);
    followData(this, stamp, [this]() { reload(); });
}

void SmithWindow::settingsChanged()
{
    m_settings.grid = m_grid->currentIndex();
    m_settings.vswr = m_vswr->value();
    m_settings.z0 = m_z0->value();
    m_chart->setGrid(SmithGrid(m_settings.grid));
    m_chart->setVswr(m_settings.vswr);
    fillMarkers();
    if (m_save)
        m_save(m_settings);
}

void SmithWindow::reload()
{
    SmithData data = m_source();
    const double sign = m_xKernel->isChecked() ? -1 : 1;
    int empty = 0;
    QStringList active, absent;
    QList<RoundCurve> curves;
    for (RoundCurve &c : data.curves) {
        bool above = false;
        int missing = 0;
        for (Complex &g : c.point) {
            // Нули на частоте с ошибкой расчёта — не согласование, FLT_MAX — не отражение.
            if (!tmcphase::calculated(g.real(), g.imag())) {
                g = Complex(std::nan(""), 0);
                ++missing;
            }
            g *= sign;
            above = above || std::abs(g) > 1.001;   // запас — погрешность расчёта
        }
        if (missing == int(c.point.size())) {
            absent << c.name;
            continue;
        }
        empty += missing;
        if (above)
            active << c.name;
        curves << c;
    }
    m_chart->setCurves(curves);
    fillMarkers();

    QStringList note;
    if (curves.isEmpty())
        note << tmci18n::tr("Кривых отражения (S11, S22, …) с данными нет.", "There are no reflection curves (S11, S22, ...) with data.");
    else
        note << tmci18n::tr("Щелчок по кривой ставит маркер. Пустой кружок — первая точка, сплошной — последняя.",
                            "Click a curve to place a marker. The hollow dot is the first point, the solid one is the last.");
    if (!data.skipped.isEmpty())
        note << tmci18n::tr("Не показаны, так как это не отражение: ", "Not shown because they are not a reflection: ")
                    + data.skipped.join(QStringLiteral(", ")) + QLatin1Char('.');
    if (!absent.isEmpty())
        note << tmci18n::tr("Не рассчитаны (вход не возбуждался): ", "Not calculated (the port was not excited): ")
                    + absent.join(QStringLiteral(", ")) + QLatin1Char('.');
    if (empty)
        note << tmci18n::tr("Пропущено точек, где S не рассчитан: %1.",
                            "Points skipped because S is not calculated there: %1.").arg(empty);
    if (!active.isEmpty())
        note << tmci18n::tr("Модуль отражения больше 1: ", "The reflection magnitude exceeds 1: ")
                    + active.join(QStringLiteral(", ")) + QLatin1Char('.');
    if (m_xKernel->isChecked())
        note << tmci18n::tr("Знак S изменён: угол отличается от графика фазы на 180°.",
                            "The sign of S is changed: the angle differs from the phase graph by 180°.");
    setNote(note.join(QLatin1Char(' ')));
}

QStringList SmithWindow::headers() const
{
    QStringList h = {QStringLiteral("Curve"), QStringLiteral("f, GHz"), QStringLiteral("|S|"), QStringLiteral("Angle, deg"),
                     QStringLiteral("r"), QStringLiteral("x"), QStringLiteral("VSWR"), QStringLiteral("Return loss, dB")};
    if (m_settings.z0 > 0)
        h << QStringLiteral("R, ohm") << QStringLiteral("X, ohm");
    return h;
}

QStringList SmithWindow::cells(const RoundCurve &curve, int i, int digits) const
{
    const Complex gamma = curve.point[size_t(i)];
    const Complex z = tmcsmith::impedance(gamma);
    const double m = std::abs(gamma);
    QStringList out;
    for (const double v : {curve.param[size_t(i)], m, std::arg(gamma) * 180 / 3.14159265358979323846, z.real(), z.imag(), tmcsmith::vswr(m), tmcsmith::returnLoss(m)})
        out << numberText(v, digits);
    if (m_settings.z0 > 0)
        out << numberText(z.real() * m_settings.z0, digits) << numberText(z.imag() * m_settings.z0, digits);
    return out;
}

void SmithWindow::showCursor(double re, double im)
{
    const Complex g(re, im);
    const double m = std::abs(g);
    if (m > 1) {
        setCursorText(QStringLiteral("z = —"));
        return;
    }
    const Complex z = tmcsmith::impedance(g);
    QString text = QStringLiteral("z = ") + complexText(z) + QStringLiteral(";  |S| = ") + numberText(m, 4) + QStringLiteral(";  ")
                   + tmci18n::tr("КСВ", "VSWR") + QStringLiteral(" = ") + numberText(tmcsmith::vswr(m), 4);
    if (m_settings.z0 > 0)
        text += QStringLiteral(";  Z = ") + complexText(z * m_settings.z0) + tmci18n::tr(" Ом", " ohm");
    setCursorText(text);
}
