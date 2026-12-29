// Карта «частота – угол» — описание в freqmapwindow.h.
/// @file freqmapwindow.cpp
/// @brief Реализация `freqmapwindow.h`.
#include "freqmapwindow.h"
#include "numberinput.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"
#include "lobetools.h"

namespace {

/// Нуль диаграммы на карте, дБ: бесконечность на цветной шкале не показать.
constexpr double kNull = -200;
constexpr int kColumns = 1441, kRows = 801;

QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

double decibels(double v)
{
    return v > 0 ? std::max(kNull, 20 * std::log10(v)) : kNull;
}

/// Значение диаграммы под углом: между точками — по прямой; вне диаграммы — NaN.
double valueAt(const ArrayData &a, double angle)
{
    const size_t n = std::min(a.angle.size(), a.modulus.size());
    if (n < 2)
        return qQNaN();
    const bool up = a.angle[n - 1] > a.angle[0];
    const double eps = 1e-6;
    if (angle < std::min(a.angle[0], a.angle[n - 1]) - eps || angle > std::max(a.angle[0], a.angle[n - 1]) + eps)
        return qQNaN();
    size_t lo = 0, hi = n - 1;
    while (hi - lo > 1) {
        const size_t mid = (lo + hi) / 2;
        ((a.angle[mid] <= angle) == up ? lo : hi) = mid;
    }
    const double w = std::clamp((angle - a.angle[lo]) / (a.angle[hi] - a.angle[lo]), 0.0, 1.0);
    return a.modulus[lo] + w * (a.modulus[hi] - a.modulus[lo]);
}

double largest(const ArrayData &a)
{
    return a.modulus.empty() ? 0 : *std::max_element(a.modulus.begin(), a.modulus.end());
}

/// Множитель, после которого 1 — это 0 дБ.
double factor(const std::vector<ArrayData> &arrays, const ArrayData &a, int reference)
{
    double most = 0;
    for (const ArrayData &b : arrays)
        most = std::max(most, largest(b) * b.top);
    const double top = reference == 0 ? largest(a) : a.top > 0 ? most / a.top : 0;
    return top > 0 ? 1 / top : 0;
}

} // namespace

tmcsens::Grid frequencyAngleGrid(const std::vector<ArrayData> &arrays, int reference)
{
    tmcsens::Grid g;
    if (arrays.size() < 2)
        return g;
    std::vector<double> gap;
    double lo = INFINITY, hi = -INFINITY;
    size_t points = 2;
    for (size_t i = 0; i < arrays.size(); ++i) {
        if (i)
            gap.push_back(arrays[i].freq - arrays[i - 1].freq);
        for (const double a : arrays[i].angle) {
            lo = std::min(lo, a);
            hi = std::max(hi, a);
        }
        points = std::max(points, arrays[i].angle.size());
    }
    std::sort(gap.begin(), gap.end());
    const double span = arrays.back().freq - arrays.front().freq, usual = gap[gap.size() / 2];
    if (!(hi > lo) || !(gap.front() > 0))
        return g;
    g.nx = int(std::min<size_t>(points, kColumns));
    g.ny = std::clamp(int(std::lround(span / gap.front())) + 1, 2, kRows);
    g.x0 = lo;
    g.dx = (hi - lo) / (g.nx - 1);
    g.y0 = arrays.front().freq;
    g.dy = span / (g.ny - 1);
    g.v.assign(size_t(g.nx) * size_t(g.ny), std::numeric_limits<float>::quiet_NaN());
    for (int j = 0; j < g.ny; ++j) {
        const double f = g.y0 + g.dy * j;
        size_t best = 0;
        for (size_t i = 1; i < arrays.size(); ++i)
            if (std::fabs(arrays[i].freq - f) < std::fabs(arrays[best].freq - f))
                best = i;
        // Далеко от рассчитанных частот — пусто: диаграмма между ними неизвестна.
        if (std::fabs(arrays[best].freq - f) > 0.501 * std::max(usual, g.dy))
            continue;
        const double k = factor(arrays, arrays[best], reference);
        for (int i = 0; i < g.nx; ++i) {
            const double v = valueAt(arrays[best], g.x0 + g.dx * i);
            if (std::isfinite(v))
                g.v[size_t(j) * size_t(g.nx) + size_t(i)] = float(decibels(v * k));
        }
    }
    return g;
}

FrequencyMapWindow::FrequencyMapWindow(const ArraySource &source, const std::function<size_t()> &stamp, const FrequencyMapSettings &settings,
                                       const std::function<void(const FrequencyMapSettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Pattern versus frequency"), parent), m_source(source), m_settings(settings), m_save(save), m_map(addMap())
{
    setObjectName(QStringLiteral("frequencyMapWindow"));
    const auto spin = [this](const char *name, double lo, double hi, int digits, double value) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(digits);
        b->setRange(lo, hi);
        b->setValue(value);
        b->setKeyboardTracking(false);
        return b;
    };
    m_view = new QComboBox(this);
    m_view->setObjectName(QStringLiteral("view"));
    m_view->addItems({QStringLiteral("Map: angle - frequency"), QStringLiteral("Surface: angle - frequency"),
                      QStringLiteral("Beam direction and width"), QStringLiteral("Level in one direction"),
                      QStringLiteral("Directivity")});
    m_view->setCurrentIndex(std::clamp(settings.view, 0, int(FREQ_VIEW_DIRECTIVITY)));
    m_reference = new QComboBox(this);
    m_reference->setObjectName(QStringLiteral("reference"));
    m_reference->addItems({QStringLiteral("0 dB - maximum of each frequency"), QStringLiteral("0 dB - maximum of all frequencies")});
    m_reference->setCurrentIndex(std::clamp(settings.reference, 0, 1));
    m_depth = spin("depth", 5, 120, 0, settings.depth);
    m_depth->setSingleStep(5);
    m_level = spin("level", -40, -0.1, 1, settings.level);
    m_angle = spin("angle", -360, 360, 2, 0);
    controls()->addWidget(m_view);
    controls()->addWidget(m_reference);
    controls()->addWidget(m_depthLabel = new QLabel(QStringLiteral("Range, dB:"), this));
    controls()->addWidget(m_depth);
    controls()->addWidget(m_angleLabel = new QLabel(QStringLiteral("Angle, deg:"), this));
    controls()->addWidget(m_angle);
    controls()->addWidget(new QLabel(QStringLiteral("Beam width at, dB:"), this));
    controls()->addWidget(m_level);
    controls()->addStretch(1);
    m_table = addTable(4);

    reload();
    connect(m_view, &QComboBox::currentIndexChanged, this, &FrequencyMapWindow::settingsChanged);
    connect(m_reference, &QComboBox::currentIndexChanged, this, &FrequencyMapWindow::settingsChanged);
    connect(m_depth, &QDoubleSpinBox::valueChanged, this, &FrequencyMapWindow::settingsChanged);
    connect(m_level, &QDoubleSpinBox::valueChanged, this, &FrequencyMapWindow::settingsChanged);
    connect(m_angle, &QDoubleSpinBox::valueChanged, this, [this]() { rebuild(false); });
    connect(m_map, &MapWidget::cursorMoved, this, [this](double angle, double f, double v) {
        setCursorText(text2("Угол %1°;  %2 ГГц;  %3 дБ", "Angle %1 deg;  %2 GHz;  %3 dB").arg(numberText(angle, 5), numberText(f, 6), numberText(v, 4)));
    });
    // Щелчок по карте выбирает направление для вида «Уровень в одном направлении».
    connect(m_map, &MapWidget::picked, this, [this](double angle, double) {
        const QSignalBlocker quiet(m_angle);
        m_angle->setValue(angle);
        m_view->setCurrentIndex(FREQ_VIEW_ANGLE);
    });
    follow(stamp, [this]() { reload(); });
}

void FrequencyMapWindow::settingsChanged()
{
    m_settings.view = m_view->currentIndex();
    m_settings.reference = m_reference->currentIndex();
    m_settings.depth = m_depth->value();
    m_settings.level = m_level->value();
    rebuild(false);
    if (m_save)
        m_save(m_settings);
}

void FrequencyMapWindow::reload()
{
    m_arrays = m_source();
    std::stable_sort(m_arrays.begin(), m_arrays.end(), [](const ArrayData &a, const ArrayData &b) { return a.freq < b.freq; });
    const auto end = std::unique(m_arrays.begin(), m_arrays.end(), [](const ArrayData &a, const ArrayData &b) { return std::fabs(a.freq - b.freq) <= 1e-9 * b.freq; });
    m_repeated = end != m_arrays.end();
    m_arrays.erase(end, m_arrays.end());
    rebuild(true);
}

void FrequencyMapWindow::rebuild(bool keepZoom)
{
    const int view = m_settings.view;
    const bool map = view == FREQ_VIEW_MAP || view == FREQ_VIEW_SURFACE;
    showMap(map);
    m_reference->setVisible(map || view == FREQ_VIEW_ANGLE);
    m_depthLabel->setVisible(map);
    m_depth->setVisible(map);
    m_angleLabel->setVisible(view == FREQ_VIEW_ANGLE);
    m_angle->setVisible(view == FREQ_VIEW_ANGLE);
    fillBeams();

    const QString angle = text2("Угол, град", "Angle, deg"), frequency = text2("Частота, ГГц", "Frequency, GHz");
    QString note;
    if (map) {
        m_map->setSurface(view == FREQ_VIEW_SURFACE);
        m_map->setAxisNames(angle, frequency, text2("Уровень, дБ", "Level, dB"));
        m_map->setData(frequencyAngleGrid(m_arrays, m_settings.reference), MapWidget::Scale::Levels, m_settings.depth);
        note = view == FREQ_VIEW_MAP ? text2("Щелчок по карте показывает уровень в этом направлении по частоте.", "Click the map to see the level in that direction versus frequency.")
                                     : text2("Поверхность вращается мышью.", "Rotate the surface with the mouse.");
    } else if (view == FREQ_VIEW_BEAM) {
        plot()->setAxisNames(frequency, angle);
        plot()->setRightAxis(text2("Ширина луча, град", "Beam width, deg"));
        PlotSeries at, low, high, width;
        at.name = text2("направление", "direction");
        low.name = text2("левый край луча", "left edge of the beam");
        high.name = text2("правый край луча", "right edge of the beam");
        width.name = text2("ширина", "width");
        for (const ArrayData &a : m_arrays) {
            const tmclobe::Report r = tmclobe::analyse(a.angle, a.modulus, m_settings.level);
            const bool one = !r.main.empty();
            const tmclobe::Lobe l = one ? r.main[0] : tmclobe::Lobe();
            for (PlotSeries *s : {&at, &low, &high, &width})
                s->x.push_back(a.freq);
            at.y.push_back(one ? l.angle : qQNaN());
            low.y.push_back(one && !l.openLow ? l.low : qQNaN());
            high.y.push_back(one && !l.openHigh ? l.high : qQNaN());
            width.y.push_back(one && !l.openLow && !l.openHigh ? l.high - l.low : qQNaN());
        }
        int i = 0;
        for (PlotSeries *s : {&at, &low, &high, &width}) {
            s->color = seriesColor(i++);
            s->jump = s == &width ? 0 : 180;
        }
        low.dash = high.dash = width.dash = width.right = true;
        plot()->setSeries({at, low, high, width}, keepZoom);
        note = text2("Ширина — по правой оси. Если главных лепестков несколько, показан первый.", "The width is on the right axis. If there are several main lobes, the first one is shown.");
    } else if (view == FREQ_VIEW_DIRECTIVITY) {
        plot()->setAxisNames(frequency, text2("КНД, дБ", "Directivity, dB"));
        plot()->setRightAxis(QString());
        PlotSeries s;
        s.name = text2("КНД", "directivity");
        s.color = seriesColor(0);
        s.dots = true;
        for (const ArrayData &a : m_arrays) {
            s.x.push_back(a.freq);
            s.y.push_back(a.directivity > 0 ? 10 * std::log10(a.directivity) : qQNaN());
        }
        plot()->setSeries({s}, keepZoom);
        note = text2("КНД двумерной задачи: 2π·max|F|² / ∫|F|²dφ — во сколько раз поток в главном направлении больше среднего по кругу. Тот же, что в подписях "
                     "главного графика. Размер антенны поперёк плоскости расчёта в него не входит.",
                     "Directivity of the two-dimensional problem: 2π·max|F|² / ∫|F|²dφ, the flux in the main direction over the average around the circle. The same as in the "
                     "labels of the main graph. The antenna size across the calculation plane is not included.");
    } else {
        plot()->setAxisNames(frequency, text2("Уровень, дБ", "Level, dB"));
        plot()->setRightAxis(QString());
        PlotSeries s;
        s.name = numberText(m_angle->value(), 5) + QChar(0xB0);
        s.color = seriesColor(0);
        for (const ArrayData &a : m_arrays) {
            const double v = valueAt(a, m_angle->value());
            s.x.push_back(a.freq);
            s.y.push_back(std::isfinite(v) ? decibels(v * factor(m_arrays, a, m_settings.reference)) : qQNaN());
        }
        plot()->setSeries({s}, keepZoom);
        note = text2("Уровень диаграммы под одним углом на всех частотах.", "Pattern level at one angle on all frequencies.");
    }
    if (m_settings.reference == 1 && (map || view == FREQ_VIEW_ANGLE))
        note += text2(" Частоты сравниваются по той же величине |F|, что и на главном графике без нормировки.",
                      " Frequencies are compared by the same |F| as on the main graph without normalisation.");
    if (m_arrays.size() < 2)
        note = text2("Нужны диаграммы хотя бы двух частот: откройте их командой «Файл» → «Открыть все частоты…».",
                     "Patterns of at least two frequencies are needed: open them with File - Open all frequencies...");
    else if (m_repeated)
        note += text2(" У документа несколько диаграмм одной частоты: показана первая.", " The document has several patterns of one frequency: the first one is shown.");
    setNote(note);
}

void FrequencyMapWindow::fillBeams()
{
    QList<QStringList> rows;
    for (const ArrayData &a : m_arrays) {
        const tmclobe::Report r = tmclobe::analyse(a.angle, a.modulus, m_settings.level);
        QStringList row{numberText(a.freq, 6)};
        if (r.main.empty()) {
            row << QString() << QString() << QString() << QString();
        } else {
            const tmclobe::Lobe &l = r.main[0];
            row << numberText(l.angle, 4)
                << (l.openLow || l.openHigh ? QStringLiteral("> ") : QString()) + numberText(l.high - l.low, 4)
                << (r.hasSide ? numberText(r.side.level, 4) : QString()) << (r.hasSide ? numberText(r.side.angle, 4) : QString());
        }
        const bool known = a.directivity > 0;
        row << (known ? numberText(10 * std::log10(a.directivity), 4) : QString()) << (known ? numberText(a.directivity, 4) : QString());
        rows << row;
    }
    fillTable(m_table, {text2("Частота, ГГц", "Frequency, GHz"), text2("Направление, град", "Direction, deg"), text2("Ширина, град", "Width, deg"),
                        text2("Боковой, дБ", "Side lobe, dB"), text2("Направление бокового, град", "Side lobe direction, deg"),
                        text2("КНД, дБ", "Directivity, dB"), text2("КНД, раз", "Directivity, times")}, rows);
}
