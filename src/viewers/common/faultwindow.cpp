// Расстояние до неоднородности — описание в faultwindow.h.
/// @file faultwindow.cpp
/// @brief Реализация `faultwindow.h`.
#include "faultwindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"

using tmctdr::Values;

namespace {

constexpr int kPoints = 1201;
/// Меньше точек — ни полосы, ни дальности.
constexpr size_t kFewest = 5;
constexpr double kLowest = -80;

QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

double decibels(double v)
{
    return v > 0 ? 20 * std::log10(v) : -INFINITY;
}

double vswr(double g)
{
    return g < 1 ? (1 + g) / (1 - g) : INFINITY;
}

} // namespace

FaultWindow::FaultWindow(const Source &source, const std::function<size_t()> &stamp, const FaultSettings &settings,
                         const std::function<void(const FaultSettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Distance to a discontinuity (from S11)"), parent), m_source(source), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("faultWindow"));
    plot()->setSmallestSpanY(1e-6);
    const auto label = [this](const char *text) { return new QLabel(QString::fromLatin1(text), this); };
    const auto spin = [this](const char *name, double lo, double hi, double value, double step) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(3);
        b->setRange(lo, hi);
        b->setSingleStep(step);
        b->setValue(value);
        b->setKeyboardTracking(false);
        return b;
    };
    m_curve = new QComboBox(this);
    m_curve->setObjectName(QStringLiteral("curve"));
    m_scale = new QComboBox(this);
    m_scale->setObjectName(QStringLiteral("scale"));
    m_scale->addItems({QStringLiteral("Reflection coefficient"), QStringLiteral("VSWR"), QStringLiteral("Return loss, dB")});
    m_scale->setCurrentIndex(std::clamp(settings.scale, 0, int(FAULT_DECIBELS)));
    m_smooth = new QCheckBox(QStringLiteral("Suppress side lobes"), this);
    m_smooth->setObjectName(QStringLiteral("smooth"));
    m_smooth->setToolTip(QStringLiteral("On: false peaks next to a strong reflection are 31 dB below it. Off: peaks are narrower, false ones are only 13 dB below"));
    m_smooth->setChecked(settings.smooth);
    controls()->addWidget(label("Curve:"));
    controls()->addWidget(m_curve, 1);
    controls()->addWidget(m_scale);
    controls()->addWidget(m_smooth);

    QHBoxLayout *row = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_mode = new tmcui::CountBox(this);
    m_mode->setObjectName(QStringLiteral("mode"));
    m_mode->setRange(0, 20);
    m_mode->setToolTip(QStringLiteral("0 - TEM wave (no dispersion), 1 - Hm0 with m = 1, and so on"));
    m_width = spin("width", 0, 1e6, settings.width, 1);
    m_eps = spin("eps", 1, 1000, settings.eps, 0.1);
    row->addWidget(label("Feeding line: mode"));
    row->addWidget(m_mode);
    row->addWidget(label("width, mm:"));
    row->addWidget(m_width);
    row->addWidget(label("eps:"));
    row->addWidget(m_eps);
    row->addStretch(1);
    m_table = addTable(5);

    reload();
    connect(m_curve, &QComboBox::currentIndexChanged, this, [this]() {
        fillLine();
        rebuild(false);
    });
    connect(m_scale, &QComboBox::currentIndexChanged, this, &FaultWindow::settingsChanged);
    connect(m_smooth, &QCheckBox::toggled, this, &FaultWindow::settingsChanged);
    const auto lineChanged = [this]() {
        m_lineChosen = true;
        settingsChanged();
    };
    connect(m_mode, &QSpinBox::valueChanged, this, lineChanged);
    connect(m_width, &QDoubleSpinBox::valueChanged, this, lineChanged);
    connect(m_eps, &QDoubleSpinBox::valueChanged, this, lineChanged);
    follow(stamp, [this]() { reload(); });
}

void FaultWindow::settingsChanged()
{
    m_settings.scale = m_scale->currentIndex();
    m_settings.smooth = m_smooth->isChecked();
    if (m_lineChosen) {
        m_settings.width = m_width->value();
        m_settings.eps = m_eps->value();
    }
    rebuild(false);
    if (m_save)
        m_save(m_settings);
}

void FaultWindow::reload()
{
    const QVariant id = m_curve->currentData();
    m_curves = m_source();
    {
        const QSignalBlocker quiet(m_curve);
        m_curve->clear();
        m_curve->addItem(text2("Все кривые отражения документа", "All reflection curves of the document"), -1);
        for (const FaultCurve &c : m_curves)
            m_curve->addItem(c.curve.name, c.curve.id);
        m_curve->setCurrentIndex(std::max(0, id.isValid() ? m_curve->findData(id) : 0));
    }
    fillLine();
    rebuild(true);
}

std::vector<const MatchCurve *> FaultWindow::chosen() const
{
    std::vector<const MatchCurve *> own, extra;
    const int id = m_curve->currentData().toInt();
    for (const FaultCurve &c : m_curves) {
        if (c.curve.id == id)
            return {&c.curve};
        (c.curve.extra ? extra : own).push_back(&c.curve);
    }
    // Документ показывает только S21: отражение берётся из его файла.
    return own.empty() ? extra : own;
}

void FaultWindow::fillLine()
{
    const std::vector<const MatchCurve *> list = chosen();
    if (m_lineChosen || list.empty())
        return;
    double width = m_settings.width, lowest = INFINITY;
    m_widthKnown = false;
    for (const FaultCurve &c : m_curves)
        if (&c.curve == list.front() && c.width > 0) {
            width = c.width;
            m_widthKnown = true;
        }
    for (const double f : list.front()->freq)
        lowest = std::min(lowest, f * 1e9);
    // Ниже отсечки распространяется только ТЕМ; номер моды в `.s` — номер волны Hm0.
    const tmctdr::Line guide{width * 1e-3, list.front()->mode, m_settings.eps};
    const QSignalBlocker a(m_mode), b(m_width);
    m_width->setValue(width);
    m_mode->setValue(width > 0 && lowest > guide.cutoff() ? guide.mode : 0);
}

double FaultWindow::scaled(double magnitude) const
{
    if (m_settings.scale == FAULT_VSWR)
        return vswr(std::min(magnitude, 0.999));
    return m_settings.scale == FAULT_DECIBELS ? std::max(kLowest, decibels(magnitude)) : magnitude;
}

void FaultWindow::rebuild(bool keepZoom)
{
    const tmctdr::Line line{m_width->value() * 1e-3, m_mode->value(), m_eps->value()};
    const bool smooth = m_settings.smooth;
    const double floor = tmctdr::echoFloor(smooth);
    plot()->setAxisNames(text2("Расстояние от входа, мм", "Distance from the input, mm"),
                         m_settings.scale == FAULT_VSWR ? text2("КСВ", "VSWR")
                         : m_settings.scale == FAULT_DECIBELS ? text2("Уровень отражения (возвратные потери с минусом), дБ", "Reflection level (minus return loss), dB")
                                                              : text2("Коэффициент отражения", "Reflection coefficient"));
    struct Item
    {
        const MatchCurve *curve;
        tmctdr::Response r;
        double step, reach;
    };
    std::vector<Item> items;
    const std::vector<const MatchCurve *> list = chosen();
    int skipped = 0;
    double to = 0;
    const auto grid = [](double last) {
        Values z(kPoints);
        for (int i = 0; i < kPoints; ++i)
            z[size_t(i)] = last * i / (kPoints - 1);
        return z;
    };
    for (const MatchCurve *c : list) {
        Values hz;
        for (const double f : c->freq)
            hz.push_back(f * 1e9);
        Item it{c, tmctdr::sampled(hz, c->s, line), 0, 0};
        if (it.r.value.size() < kFewest) {
            ++skipped;
            continue;
        }
        it.step = tmctdr::resolution(it.r, line, 2, smooth);
        // Последний участок занят подъёмом повторной картины: отражение у самого входа видно и там.
        it.reach = tmctdr::reach(it.r, line, 2) - it.step;
        if (it.reach <= it.step) {
            ++skipped;
            continue;
        }
        // Длина оси — до последнего заметного отражения.
        const Values z = grid(it.reach);
        const std::vector<tmctdr::Echo> e = tmctdr::echoes(z, tmctdr::profile(it.r, line, z, 2, smooth), floor, it.step);
        to = std::max(to, e.empty() ? it.reach : std::min(it.reach, 1.3 * e.back().z + 2 * it.step));
        items.push_back(std::move(it));
    }
    if (items.empty()) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(list.empty() ? text2("В документе и его файлах нет отражения (S11, S22…).", "There is no reflection (S11, S22...) in the document and its files.")
                             : text2("Нужны хотя бы пять частот с близким шагом, на которых волна в подводящей линии распространяется: проверьте волну и ширину.",
                                     "At least five closely spaced frequencies are needed at which the wave propagates in the feeding line: check the mode and the width."));
        return;
    }

    QList<PlotSeries> series;
    QList<QStringList> rows;
    QStringList limits;
    for (const Item &it : items) {
        const Values z = grid(std::min(to, it.reach)), p = tmctdr::profile(it.r, line, z, 2, smooth);
        const double v = line.velocity(0.5 * (it.r.at(0) + it.r.upper()));
        PlotSeries s;
        s.name = it.curve->name;
        s.color = it.curve->color;
        for (size_t i = 0; i < z.size(); ++i) {
            s.x.push_back(z[i] * 1000);
            s.y.push_back(scaled(p[i]));
        }
        for (const tmctdr::Echo &e : tmctdr::echoes(z, p, floor, it.step)) {
            s.tags.emplace_back(size_t(std::lround(e.z / (z[1] - z[0]))), text2("%1 мм", "%1 mm").arg(numberText(e.z * 1000, 4)));
            rows << QStringList{it.curve->name, numberText(e.z * 1000, 4), numberText(2 * e.z / v * 1e9, 4), numberText(e.level, 4),
                                numberText(vswr(e.level), 4), numberText(-decibels(e.level), 4)};
        }
        series << s;
        const QString limit = text2("полоса %1–%2 ГГц, %3 частот: порознь видны места дальше %4 мм друг от друга, дальность %5 мм",
                                    "band %1-%2 GHz, %3 frequencies: places more than %4 mm apart are seen separately, range %5 mm")
                                  .arg(numberText(it.r.at(0) * 1e-9, 4), numberText(it.r.upper() * 1e-9, 4), QString::number(it.r.value.size()),
                                       numberText(it.step * 1000, 3), numberText(it.reach * 1000, 4));
        if (!limits.contains(limit))
            limits << limit;
    }
    plot()->setSeries(series, keepZoom);
    fillTable(m_table, {text2("Кривая", "Curve"), text2("Расстояние, мм", "Distance, mm"), text2("Задержка, нс", "Delay, ns"), text2("Модуль", "Magnitude"),
                        text2("КСВ", "VSWR"), text2("Возвратные потери, дБ", "Return loss, dB")}, rows);
    QString note = limits.join(QStringLiteral("; "));
    note[0] = note[0].toUpper();
    note += text2(". Отражения с большего расстояния накладываются на ближние: дальность растёт при меньшем шаге частоты. Расстояние — по подводящей линии: "
                  "за диэлектриком оно больше настоящего. Часть дальних пиков — многократные отражения.",
                  ". Reflections from farther away fold onto the near ones: a smaller frequency step gives a longer range. The distance is along the feeding line: "
                  "behind a dielectric it is larger than the real one. Some of the far peaks are multiple reflections.");
    if (!m_widthKnown && !m_lineChosen)
        note = text2("ВНИМАНИЕ: рядом с файлом .s нет файла .t, ширина входа неизвестна. Для волновода введите ширину и номер волны, иначе расстояния неверны. ",
                     "WARNING: there is no .t file next to the .s file, so the input width is unknown. For a waveguide enter the width and the mode, otherwise the distances are wrong. ")
               + note;
    if (m_mode->value() > 0)
        note += text2(" Для ядра X с волной ТЕМ поставьте волну 0.", " For kernel X with a TEM wave set mode 0.");
    if (skipped)
        note += text2(" Не показано кривых: %1 — частот, на которых волна распространяется, меньше пяти или они стоят слишком редко.", " Curves not shown: %1 - fewer than five frequencies at which the wave propagates, or they are too far apart.").arg(skipped);
    setNote(note);
}
