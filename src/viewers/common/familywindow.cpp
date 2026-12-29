// Семейство кривых — описание в familywindow.h.
/// @file familywindow.cpp
/// @brief Реализация `familywindow.h`.
#include "familywindow.h"
#include "numberinput.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QTableWidget>

#include <algorithm>
#include <cmath>
#include <map>

#include "i18n/tmci18n.h"
#include "mapwidget.h"
#include "physics.h"

namespace {

constexpr double kDegrees = 57.29577951308232;
/// Ниже этого уровня шкала карты не опускается.
constexpr double kDeepest = 40;
constexpr int kMapColumns = 240, kMapRows = 120;

/// Параметры; порядок — порядок автоматического выбора.
enum Param { PARAM_N, PARAM_NU, PARAM_B, PARAM_EPS, PARAM_DELTA, PARAMS };

QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

double valueOf(const TaskInfo &t, int param)
{
    if (t.path.isEmpty())
        return NAN;
    switch (param) {
    case PARAM_N:   return std::isfinite(t.n) ? t.n : 0;
    // Без столкновений в плазме — тоже значение, ноль.
    case PARAM_NU:  return std::isfinite(t.nu) ? t.nu : std::isfinite(t.n) ? 0 : NAN;
    case PARAM_B:   return std::isfinite(t.b) ? t.b : std::isfinite(t.n) ? 0 : NAN;
    case PARAM_EPS: return t.eps;
    default:        return t.delta;
    }
}

QString nameOf(int param)
{
    switch (param) {
    case PARAM_N:   return text2("N, м⁻³", "N, m⁻³");
    case PARAM_NU:  return text2("ν, 1/с", "ν, 1/s");
    case PARAM_B:   return text2("B, Тл", "B, T");
    case PARAM_EPS: return QStringLiteral("eps");
    default:        return QStringLiteral("DELTA, ") + text2("мм", "mm");
    }
}

} // namespace

double FamilyWindow::Line::at(double f) const
{
    const std::vector<double> &x = file->freq;
    if (x.empty() || f < x.front() - 1e-9 || f > x.back() + 1e-9)
        return NAN;
    const size_t i = size_t(std::lower_bound(x.begin(), x.end(), f - 1e-9) - x.begin());
    if (i >= x.size())
        return NAN;
    if (i == 0 || std::fabs(x[i] - f) < 1e-9)
        return y[i];
    return y[i - 1] + (y[i] - y[i - 1]) * (f - x[i - 1]) / (x[i] - x[i - 1]);
}

FamilyWindow::FamilyWindow(const Source &source, const std::function<size_t()> &stamp, const FamilySettings &settings,
                           const std::function<void(const FamilySettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Family of curves over N, B, nu"), parent), m_source(source), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("familyWindow"));
    const auto list = [this](const char *name) {
        QComboBox *b = new QComboBox(this);
        b->setObjectName(QLatin1String(name));
        return b;
    };
    m_param = list("param");
    m_element = list("element");
    m_quantity = list("quantity");
    m_quantity->addItems({QStringLiteral("|S|, dB"), QStringLiteral("|S|"), QStringLiteral("Phase, deg")});
    m_quantity->setCurrentIndex(std::clamp(settings.quantity, 0, 2));
    m_view = list("view");
    m_view->addItems({QStringLiteral("Curves over frequency"), QStringLiteral("Over the parameter at one frequency"), QStringLiteral("Color map")});
    m_view->setCurrentIndex(std::clamp(settings.view, 0, int(FAMILY_VIEW_MAP)));
    m_freqLabel = new QLabel(QStringLiteral("Frequency, GHz:"), this);
    m_freq = new tmcui::NumberBox(this);
    m_freq->setObjectName(QStringLiteral("freq"));
    m_freq->setDecimals(4);
    m_freq->setRange(0, 1e6);
    m_freq->setKeyboardTracking(false);
    controls()->addWidget(new QLabel(QStringLiteral("Parameter:"), this));
    controls()->addWidget(m_param);
    controls()->addWidget(m_element);
    controls()->addWidget(m_quantity);
    controls()->addWidget(m_view, 1);
    controls()->addWidget(m_freqLabel);
    controls()->addWidget(m_freq);
    m_table = addTable(6);
    m_table->setObjectName(QStringLiteral("family"));
    m_mapView = addMap();
    m_mapView->setSmooth(true);
    connect(m_mapView, &MapWidget::cursorMoved, this, [this](double x, double y, double v) {
        setCursorText(text2("частота %1 ГГц, %2 = %3: %4", "frequency %1 GHz, %2 = %3: %4").arg(numberText(x, 5), nameOf(m_param->currentData().toInt()),
                                                                                              numberText(y, 4), numberText(v, 4)));
    });
    connect(m_param, &QComboBox::activated, this, [this]() { m_paramChosen = true; });
    connect(m_param, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    connect(m_element, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    const auto changed = [this]() {
        m_settings.view = m_view->currentIndex();
        m_settings.quantity = m_quantity->currentIndex();
        rebuild(false);
        if (m_save)
            m_save(m_settings);
    };
    connect(m_quantity, &QComboBox::currentIndexChanged, this, changed);
    connect(m_view, &QComboBox::currentIndexChanged, this, changed);
    connect(m_freq, &QDoubleSpinBox::valueChanged, this, [this]() {
        m_freqChosen = true;
        rebuild(false);
    });
    resize(900, 680);
    reload();
    follow(stamp, [this]() { reload(); });
}

void FamilyWindow::reload()
{
    const QVariant param = m_param->currentData(), element = m_element->currentText();
    m_files = m_source();
    {
        const QSignalBlocker a(m_param), b(m_element), c(m_freq);
        // Сам выбирается параметр, у которого больше всего разных значений.
        size_t most = 0;
        int best = PARAM_N;
        m_param->clear();
        for (int p = 0; p < PARAMS; ++p) {
            m_param->addItem(nameOf(p), p);
            std::map<double, int> seen;
            for (const FamilyFile &f : m_files)
                if (std::isfinite(valueOf(f.task, p)))
                    ++seen[valueOf(f.task, p)];
            if (seen.size() > most) {
                most = seen.size();
                best = p;
            }
        }
        m_param->setCurrentIndex(m_paramChosen ? param.toInt() : best);

        m_element->clear();
        if (!m_files.empty()) {
            const NetworkFile &f = m_files.front().file;
            const size_t dim = size_t(f.ports.size());
            for (size_t n = 0; n < dim * dim; ++n) {
                const size_t to = n % dim, from = n / dim;      // по столбцам: S11, S21, …
                if (std::any_of(f.s.begin(), f.s.end(), [=](const auto &s) { return std::isfinite(s[to * dim + from].real()); }))
                    m_element->addItem(QStringLiteral("S%1%2%3").arg(f.ports[qsizetype(to)], dim > 9 ? QStringLiteral(",") : QString(), f.ports[qsizetype(from)]),
                                       int(to * dim + from));
            }
            // Прохождение нагляднее отражения.
            const int kept = m_element->findText(element.toString());
            m_element->setCurrentIndex(kept >= 0 ? kept : std::min(1, m_element->count() - 1));
            if (!m_freqChosen && !f.freq.empty())
                m_freq->setValue(f.freq[f.freq.size() / 2]);
            if (f.freq.size() > 1)
                m_freq->setSingleStep((f.freq.back() - f.freq.front()) / double(f.freq.size() - 1));
        }
    }
    rebuild(true);
}

double FamilyWindow::shown(tmcport::Complex s) const
{
    const double m = std::abs(s);
    return m_settings.quantity == 0 ? (m > 0 ? std::max(-200.0, 20 * std::log10(m)) : NAN) : m_settings.quantity == 1 ? m : std::arg(s) * kDegrees;
}

std::vector<FamilyWindow::Line> FamilyWindow::lines() const
{
    std::vector<Line> out;
    const int param = m_param->currentData().toInt(), n = m_element->currentData().toInt();
    for (const FamilyFile &f : m_files) {
        const double v = valueOf(f.task, param);
        if (!std::isfinite(v) || f.file.ports != m_files.front().file.ports)
            continue;
        Line l{v, &f.file, {}};
        for (const auto &s : f.file.s)
            l.y.push_back(shown(s[size_t(n)]));
        out.push_back(std::move(l));
    }
    std::stable_sort(out.begin(), out.end(), [](const Line &a, const Line &b) { return a.value < b.value; });
    return out;
}

void FamilyWindow::rebuild(bool keepZoom)
{
    const int view = m_settings.view;
    m_freqLabel->setVisible(view == FAMILY_VIEW_PARAMETER);
    m_freq->setVisible(view == FAMILY_VIEW_PARAMETER);
    const std::vector<Line> all = m_element->count() ? lines() : std::vector<Line>();
    std::vector<double> values;
    for (const Line &l : all)
        if (values.empty() || l.value != values.back())
            values.push_back(l.value);
    if (values.size() < 2) {
        showMap(false);
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(m_files.empty() ? text2("В документе нет файлов .s программ PlanarRT с данными.", "The document has no .s files of the PlanarRT programs with data.")
                                : text2("Нужны хотя бы два файла .s с разными значениями параметра и задания .tpl рядом с ними. Серию строит TPL Designer: "
                                        "«Что считать» → «Серия по N, B, ν или eps…».",
                                        "At least two .s files with different values of the parameter and their .tpl tasks are needed. TPL Designer builds a series: "
                                        "What to compute, Series over N, B, ν or eps."));
        return;
    }
    showMap(view == FAMILY_VIEW_MAP);
    setNote(QString());
    if (view == FAMILY_VIEW_FREQUENCY)
        showCurves(all, keepZoom);
    else if (view == FAMILY_VIEW_PARAMETER)
        showParameter(all, keepZoom);
    else
        showMapOf(all);

    // Сколько у чего получилось: наименьшее и наибольшее по полосе.
    const int param = m_param->currentData().toInt();
    QStringList head{nameOf(param)};
    if (param == PARAM_N)
        head << text2("f_p, ГГц", "f_p, GHz");
    if (param == PARAM_B)
        head << text2("f_ce, ГГц", "f_ce, GHz");
    const QString q = m_quantity->currentText();
    head << text2("Наименьшее", "Smallest") << text2("на частоте, ГГц", "at, GHz") << text2("Наибольшее", "Largest") << text2("на частоте, ГГц", "at, GHz")
         << text2("Файл", "File");
    QList<QStringList> rows;
    for (const Line &l : all) {
        size_t lo = l.y.size(), hi = l.y.size();
        for (size_t i = 0; i < l.y.size(); ++i) {
            if (!std::isfinite(l.y[i]))
                continue;
            lo = lo == l.y.size() || l.y[i] < l.y[lo] ? i : lo;
            hi = hi == l.y.size() || l.y[i] > l.y[hi] ? i : hi;
        }
        QStringList r{numberText(l.value, 4)};
        if (param == PARAM_N)
            r << numberText(tpl::plasmaFreqGHz(l.value), 4);
        if (param == PARAM_B)
            r << numberText(std::fabs(tpl::cyclotronFreqGHz(l.value)), 4);
        for (const size_t i : {lo, hi})
            r << (i < l.y.size() ? numberText(l.y[i], 4) : QString()) << (i < l.y.size() ? numberText(l.file->freq[i], 5) : QString());
        rows << (r << l.file->name);
    }
    fillTable(m_table, head, rows);
}

void FamilyWindow::showCurves(const std::vector<Line> &all, bool keepZoom)
{
    const QString name = nameOf(m_param->currentData().toInt()).section(QLatin1Char(','), 0, 0);
    QList<PlotSeries> series;
    for (size_t i = 0; i < all.size(); ++i) {
        PlotSeries s;
        s.name = QStringLiteral("%1 = %2").arg(name, numberText(all[i].value, 4));
        // Цвет — по порядку параметра: от синего к красному.
        s.color = QColor::fromHsvF(float(0.62 * (1 - double(i) / double(std::max<size_t>(1, all.size() - 1)))), 0.75f, 0.95f);
        s.x = all[i].file->freq;
        s.y = all[i].y;
        s.jump = m_settings.quantity == 2 ? 180 : 0;
        series << s;
    }
    plot()->setAxisNames(text2("Частота, ГГц", "Frequency, GHz"), m_element->currentText() + QStringLiteral(": ") + m_quantity->currentText());
    plot()->setSeries(series, keepZoom);
}

void FamilyWindow::showParameter(const std::vector<Line> &all, bool keepZoom)
{
    const double f = m_freq->value();
    PlotSeries s;
    s.name = QStringLiteral("%1, %2 ").arg(m_element->currentText(), numberText(f, 5)) + text2("ГГц", "GHz");
    s.color = seriesColor(0);
    s.dots = all.size() < 60;
    s.jump = m_settings.quantity == 2 ? 180 : 0;
    for (const Line &l : all) {
        s.x.push_back(l.value);
        s.y.push_back(l.at(f));
    }
    plot()->setAxisNames(nameOf(m_param->currentData().toInt()), m_quantity->currentText());
    plot()->setSeries({s}, keepZoom);
    if (std::none_of(s.y.begin(), s.y.end(), [](double v) { return std::isfinite(v); }))
        setNote(text2("Частота вне полосы файлов.", "The frequency is outside the band of the files."));
}

void FamilyWindow::showMapOf(const std::vector<Line> &all)
{
    double f0 = -INFINITY, f1 = INFINITY;
    for (const Line &l : all) {
        f0 = std::max(f0, l.file->freq.front());
        f1 = std::min(f1, l.file->freq.back());
    }
    const double p0 = all.front().value, p1 = all.back().value;
    tmcsens::Grid g;
    if (f1 > f0) {
        g.nx = kMapColumns;
        g.ny = kMapRows;
        g.x0 = f0;
        g.dx = (f1 - f0) / (g.nx - 1);
        g.y0 = p0;
        g.dy = (p1 - p0) / (g.ny - 1);
        g.v.assign(size_t(g.nx) * size_t(g.ny), NAN);
        size_t k = 1;
        for (int j = 0; j < g.ny; ++j) {
            const double p = p0 + g.dy * j;
            while (k + 1 < all.size() && all[k].value < p)
                ++k;
            const Line &a = all[k - 1], &b = all[k];
            const double t = b.value > a.value ? std::clamp((p - a.value) / (b.value - a.value), 0.0, 1.0) : 0;
            for (int i = 0; i < g.nx; ++i) {
                const double f = std::min(f1, f0 + g.dx * i), u = a.at(f), v = b.at(f);
                // Фаза между кривыми не усредняется: переход через 180° дал бы ложные значения.
                g.v[size_t(j) * size_t(g.nx) + size_t(i)] = float(m_settings.quantity == 2 ? (t < 0.5 ? u : v) : u + (v - u) * t);
            }
        }
    }
    double lo = INFINITY, hi = -INFINITY;
    for (const float v : g.v)
        if (std::isfinite(v)) {
            lo = std::min(lo, double(v));
            hi = std::max(hi, double(v));
        }
    m_mapView->setAxisNames(text2("Частота, ГГц", "Frequency, GHz"), nameOf(m_param->currentData().toInt()),
                            m_element->currentText() + QStringLiteral(": ") + m_quantity->currentText());
    if (m_settings.quantity == 0)
        m_mapView->setData(g, MapWidget::Scale::Levels, std::clamp(std::ceil((hi - lo) / 5) * 5, 5.0, kDeepest), hi);
    else
        m_mapView->setData(g, m_settings.quantity == 1 ? MapWidget::Scale::Positive : MapWidget::Scale::Cyclic, 180);
    setNote(g.nx ? text2("Между рассчитанными значениями параметра — линейный переход: настоящий ход виден только при частом шаге серии.",
                         "Between the calculated values of the parameter the map is interpolated linearly; only a fine series shows the real behavior.")
                 : text2("Для карты нужны файлы с несколькими общими частотами.", "The map needs files with several common frequencies."));
}
