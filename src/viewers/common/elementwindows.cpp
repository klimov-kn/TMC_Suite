// Полярная S и график с двумя осями — описание в elementwindows.h.
/// @file elementwindows.cpp
/// @brief Реализация `elementwindows.h`.
#include "elementwindows.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"
#include "phasetools.h"

using tmcmatch::Complex;

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180;

double decibels(double m)
{
    return m > 0 ? 20 * std::log10(m) : -INFINITY;
}

/// Элемент рассчитан хотя бы на одной частоте.
bool present(const MatchCurve &c)
{
    return std::any_of(c.s.begin(), c.s.end(), [](Complex s) { return tmcphase::calculated(s.real(), s.imag()); });
}

QString nothingText()
{
    return tmci18n::tr("Рассчитанных элементов S в этом выборе нет. Кривые-выражения здесь не показываются.",
                       "There are no calculated S elements in this selection. Expression curves are not shown here.");
}

/// Имена элементов, которых в файле нет: вход не возбуждался.
QString absentText(const std::vector<const MatchCurve *> &shown)
{
    QStringList names;
    for (const MatchCurve *c : shown)
        if (!present(*c))
            names << c->name;
    return names.isEmpty() ? QString()
                           : tmci18n::tr(" Не рассчитаны (вход не возбуждался): ", " Not calculated (the port was not excited): ")
                                 + names.join(QStringLiteral(", ")) + QLatin1Char('.');
}

/// Круглое число не меньше данного.
double roundUp(double v)
{
    const double power = std::pow(10.0, std::floor(std::log10(v)));
    for (const double k : {1.0, 2.0, 3.0, 5.0})
        if (k * power >= v * (1 - 1e-9))
            return k * power;
    return 10 * power;
}

} // namespace

// --- список ---

ElementBox::ElementBox(QWidget *parent)
    : QComboBox(parent)
{
    setObjectName(QStringLiteral("elements"));
}

void ElementBox::fill(const std::vector<MatchCurve> &curves)
{
    const QSignalBlocker quiet(this);
    const QVariant last = currentData();
    clear();
    bool graph = false, through = false, back = false;
    for (const MatchCurve &c : curves) {
        graph = graph || !c.extra;
        (c.reflection ? back : through) = (c.reflection ? back : through) || present(c);
    }
    if (graph)
        addItem(tmci18n::tr("Все кривые графика", "All curves of the graph"), int(ELEMENTS_GRAPH));
    if (through)
        addItem(tmci18n::tr("Вся передача (S21, S12, …)", "All transmission (S21, S12, ...)"), int(ELEMENTS_TRANSMISSION));
    if (back)
        addItem(tmci18n::tr("Всё отражение (S11, S22, …)", "All reflection (S11, S22, ...)"), int(ELEMENTS_REFLECTION));
    for (const MatchCurve &c : curves) {
        addItem(c.name, c.id);
        setItemData(count() - 1, true, Qt::UserRole + 1);
    }
    int now = m_filled ? findData(last) : -1;
    // Первый показ — один элемент передачи: ради него окно и открывают.
    for (size_t i = 0; now < 0 && i < curves.size(); ++i)
        if (!curves[i].reflection && present(curves[i]))
            now = findData(curves[i].id);
    setCurrentIndex(now < 0 ? 0 : now);
    m_filled = m_filled || through;
}

std::vector<const MatchCurve *> ElementBox::chosen(const std::vector<MatchCurve> &curves) const
{
    std::vector<const MatchCurve *> out;
    const int what = currentData().toInt();
    for (const MatchCurve &c : curves)
        if (currentIndex() >= 0
            && (what == ELEMENTS_GRAPH ? !c.extra : what == ELEMENTS_TRANSMISSION ? !c.reflection && present(c)
                : what == ELEMENTS_REFLECTION ? c.reflection && present(c) : c.id == what))
            out.push_back(&c);
    return out;
}

// --- полярная диаграмма ---

PolarElementWindow::PolarElementWindow(const ElementSource &source, const std::function<size_t()> &stamp, const ElementSettings &settings,
                                       const std::function<void(const ElementSettings &)> &save, QWidget *parent)
    : RoundWindow(QStringLiteral("Polar chart of S"), new PolarWidget, QStringLiteral("|S| = —"), parent), m_source(source),
      m_settings(settings), m_save(save), m_chart(findChild<PolarWidget *>())
{
    setObjectName(QStringLiteral("polarElementWindow"));
    m_what = new ElementBox(this);
    m_scale = new QComboBox(this);
    m_scale->setObjectName(QStringLiteral("scale"));
    m_scale->addItems({QStringLiteral("Linear scale"), QStringLiteral("Decibels")});
    m_scale->setCurrentIndex(settings.decibels ? 1 : 0);
    m_rangeLabel = new QLabel(QStringLiteral("Range, dB:"), this);
    m_range = new tmcui::NumberBox(this);
    m_range->setObjectName(QStringLiteral("range"));
    m_range->setDecimals(0);
    m_range->setRange(5, 200);
    m_range->setSingleStep(10);
    m_range->setValue(settings.range);
    m_range->setKeyboardTracking(false);
    m_xKernel = new QCheckBox(QStringLiteral("Calculated by PlanarRT_X"), this);
    m_xKernel->setObjectName(QStringLiteral("xKernel"));
    m_xKernel->setToolTip(QStringLiteral("PlanarRT_X writes the reflection of the field H: a metal wall gives +1. The box changes the sign, "
                                         "so that a short circuit is on the left as usual"));
    controls()->addWidget(m_what, 1);
    controls()->addWidget(m_scale);
    controls()->addWidget(m_rangeLabel);
    controls()->addWidget(m_range);
    controls()->addWidget(m_xKernel);
    controls()->addStretch(1);
    m_chart->setEnds(true);

    const auto changed = [this]() {
        m_settings.decibels = m_scale->currentIndex() == 1;
        m_settings.range = m_range->value();
        rebuild();
        if (m_save)
            m_save(m_settings);
    };
    reload();
    connect(m_what, &QComboBox::currentIndexChanged, this, [this]() { rebuild(); });
    connect(m_scale, &QComboBox::currentIndexChanged, this, changed);
    connect(m_range, &QDoubleSpinBox::valueChanged, this, changed);
    connect(m_xKernel, &QCheckBox::toggled, this, [this]() { rebuild(); });
    connect(m_chart, &PolarWidget::cursorMoved, this, &PolarElementWindow::showCursor);
    followData(this, stamp, [this]() { reload(); });
}

double PolarElementWindow::radius(double m) const
{
    return m_settings.decibels ? std::max(0.0, 1 + (decibels(m) - m_rim) / m_settings.range) : m / m_rim;
}

double PolarElementWindow::modulus(double r) const
{
    return m_settings.decibels ? std::pow(10.0, (m_rim + (r - 1) * m_settings.range) / 20) : r * m_rim;
}

void PolarElementWindow::reload()
{
    m_curves = m_source();
    m_what->fill(m_curves);
    rebuild();
}

void PolarElementWindow::rebuild()
{
    const std::vector<const MatchCurve *> shown = m_what->chosen(m_curves);
    double most = 0;
    bool reflection = false;
    for (const MatchCurve *c : shown) {
        reflection = reflection || c->reflection;
        for (const Complex &s : c->s)
            if (tmcphase::calculated(s.real(), s.imag()))
                most = std::max(most, std::abs(s));
    }
    // Внешняя окружность — у наибольшего значения: слабая передача не сжимается в точку у центра.
    m_rim = m_settings.decibels ? (most > 0 ? 5 * std::ceil(decibels(most) / 5 - 1e-6) : 0) : most > 0 ? roundUp(most) : 1;
    m_rangeLabel->setVisible(m_settings.decibels);
    m_range->setVisible(m_settings.decibels);
    m_xKernel->setVisible(reflection);
    m_chart->setScale(m_settings.decibels, m_settings.decibels ? m_settings.range : 40);
    m_chart->setRim(m_rim);

    QList<RoundCurve> curves;
    for (const MatchCurve *c : shown) {
        RoundCurve r;
        r.id = c->id;
        r.name = c->name;
        r.color = c->color;
        r.param = c->freq;
        const double turn = c->reflection && m_xKernel->isChecked() ? -1 : 1;
        for (const Complex &s : c->s)
            r.point.push_back(tmcphase::calculated(s.real(), s.imag()) ? turn * radius(std::abs(s)) * std::polar(1.0, std::arg(s))
                                                                       : Complex(qQNaN(), 0));
        if (present(*c))
            curves << r;
    }
    m_chart->setCurves(curves);
    fillMarkers();
    setNote((curves.isEmpty() ? nothingText()
                              : tmci18n::tr("От центра — |S|, угол — фаза. Щелчок по кривой ставит маркер. Пустой кружок — первая частота, "
                                            "сплошной — последняя.",
                                            "Distance from the centre is |S|, the angle is the phase. Click a curve to place a marker. "
                                            "The hollow dot is the first frequency, the solid one is the last."))
            + absentText(shown));
}

QStringList PolarElementWindow::headers() const
{
    return {QStringLiteral("Curve"), QStringLiteral("f, GHz"), QStringLiteral("|S|"), QStringLiteral("|S|, dB"), QStringLiteral("Phase, deg")};
}

QStringList PolarElementWindow::cells(const RoundCurve &curve, int i, int digits) const
{
    Complex s(qQNaN(), 0);
    for (const MatchCurve &c : m_curves)
        if (c.id == curve.id && size_t(i) < c.s.size())
            s = c.reflection && m_xKernel->isChecked() ? -c.s[size_t(i)] : c.s[size_t(i)];
    QStringList out;
    for (const double v : {curve.param[size_t(i)], std::abs(s), decibels(std::abs(s)), std::arg(s) / kDegree})
        out << numberText(v, digits);
    return out;
}

void PolarElementWindow::showCursor(double re, double im)
{
    const double r = std::hypot(re, im), m = modulus(r);
    setCursorText(r > 1.0001 ? QStringLiteral("|S| = —")
                             : QStringLiteral("|S| = ") + numberText(m, 4) + QStringLiteral(" (") + numberText(decibels(m), 4) + tmci18n::tr(" дБ)", " dB)")
                                   + QStringLiteral(";  ") + tmci18n::tr("фаза ", "phase ") + numberText(std::atan2(im, re) / kDegree, 4) + QChar(0xB0));
}

// --- две оси ---

TwoAxesWindow::TwoAxesWindow(const ElementSource &source, const std::function<size_t()> &stamp, const ElementSettings &settings,
                             const std::function<void(const ElementSettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("|S| and phase on one graph"), parent), m_source(source), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("twoAxesWindow"));
    m_what = new ElementBox(this);
    m_magnitude = new QComboBox(this);
    m_magnitude->setObjectName(QStringLiteral("magnitude"));
    m_magnitude->addItems({QStringLiteral("|S|, dB"), QStringLiteral("|S|")});
    m_magnitude->setCurrentIndex(std::clamp(settings.magnitude, 0, 1));
    m_phase = new QComboBox(this);
    m_phase->setObjectName(QStringLiteral("phase"));
    m_phase->addItems({QStringLiteral("Phase -180 ... +180 deg"), QStringLiteral("Continuous phase"), QStringLiteral("Group delay, ns")});
    m_phase->setCurrentIndex(std::clamp(settings.phase, 0, 2));
    m_log = new QCheckBox(QStringLiteral("Logarithmic frequency axis"), this);
    m_log->setObjectName(QStringLiteral("logX"));
    m_log->setChecked(settings.logX);
    controls()->addWidget(m_what, 1);
    controls()->addWidget(new QLabel(QStringLiteral("Left axis:"), this));
    controls()->addWidget(m_magnitude);
    controls()->addWidget(new QLabel(QStringLiteral("Right axis:"), this));
    controls()->addWidget(m_phase);
    controls()->addWidget(m_log);
    controls()->addStretch(1);
    reload();
    connect(m_what, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    connect(m_magnitude, &QComboBox::currentIndexChanged, this, &TwoAxesWindow::settingsChanged);
    connect(m_phase, &QComboBox::currentIndexChanged, this, &TwoAxesWindow::settingsChanged);
    connect(m_log, &QCheckBox::toggled, this, &TwoAxesWindow::settingsChanged);
    // Ту же ось можно переключить в «Настройках графика»: флажок показывает, что есть.
    connect(plot(), &ChartWidget::optionsChanged, this, [this]() {
        const QSignalBlocker quiet(m_log);
        m_log->setChecked(plot()->log(ChartWidget::X));
    });
    follow(stamp, [this]() { reload(); });
}

void TwoAxesWindow::settingsChanged()
{
    m_settings.magnitude = m_magnitude->currentIndex();
    m_settings.phase = m_phase->currentIndex();
    m_settings.logX = m_log->isChecked();
    rebuild(false);
    if (m_save)
        m_save(m_settings);
}

void TwoAxesWindow::reload()
{
    m_curves = m_source();
    m_what->fill(m_curves);
    rebuild(true);
}

void TwoAxesWindow::rebuild(bool keepZoom)
{
    const std::vector<const MatchCurve *> shown = m_what->chosen(m_curves);
    const bool db = m_settings.magnitude == 0;
    const QString phaseName = m_settings.phase == 2 ? tmci18n::tr("Групповая задержка, нс", "Group delay, ns") : tmci18n::tr("Фаза, град", "Phase, deg");
    plot()->setAxisNames(tmci18n::tr("Частота, ГГц", "Frequency, GHz"), db ? tmci18n::tr("|S|, дБ", "|S|, dB") : QStringLiteral("|S|"));
    plot()->setLog(ChartWidget::X, m_settings.logX, false);
    plot()->setRightAxis(phaseName, m_settings.phase == 0 ? -180 : 0, m_settings.phase == 0 ? 180 : 0);

    QList<PlotSeries> list;
    bool coarse = false;
    for (const MatchCurve *c : shown) {
        if (!present(*c))
            continue;
        PlotSeries m, p;
        m.name = c->name;
        p.name = (m_settings.phase == 2 ? tmci18n::tr("задержка ", "delay ") : tmci18n::tr("фаза ", "phase ")) + c->name;
        m.color = p.color = c->color;
        // У одной кривой цвета разные: так видно, к какой оси она относится.
        if (shown.size() == 1)
            p.color = distinctColor({c->color});
        m.x = p.x = c->freq;
        p.right = p.dash = true;
        std::vector<double> hertz;
        for (size_t i = 0; i < c->s.size(); ++i) {
            const Complex s = c->s[i];
            const bool ok = tmcphase::calculated(s.real(), s.imag());
            m.y.push_back(!ok ? qQNaN() : db ? decibels(std::abs(s)) : std::abs(s));
            p.y.push_back(ok ? std::arg(s) / kDegree : qQNaN());
            hertz.push_back(c->freq[i] * 1e9);
        }
        if (m_settings.phase == 0) {
            p.jump = 180;
        } else {
            tmcphase::unwrap(p.y, 360);
            coarse = coarse || tmcphase::stepTooCoarse(p.y, 360);
            if (m_settings.phase == 2) {
                p.y = tmcphase::groupDelay(hertz, p.y, 360);
                for (double &v : p.y)
                    v *= 1e9;
            }
        }
        list << m << p;
    }
    plot()->setSeries(list, keepZoom);
    QString note = list.isEmpty() ? nothingText()
                                  : tmci18n::tr("Сплошная линия — левая ось, штриховая — правая.", "Solid line: left axis, dashed line: right axis.");
    if (coarse)
        note += tmci18n::tr(" Шаг по частоте велик: между точками фаза могла повернуться больше чем на пол-оборота.",
                            " The frequency step is large: the phase may turn by more than half a circle between points.");
    setNote(note + absentText(shown));
}
