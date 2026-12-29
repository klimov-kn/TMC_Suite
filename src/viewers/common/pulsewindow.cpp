// Окно «Импульс в датчике» — описание в pulsewindow.h.
/// @file pulsewindow.cpp
/// @brief Реализация `pulsewindow.h`.
#include "pulsewindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"
#include "taskinfo.h"
#include "theme.h"

using tmcsens::Kind;
using tmcsens::Values;

namespace {

constexpr int kLines = 2048;        ///< частот на графике
constexpr int kMostSensors = 8;     ///< датчиков сразу: больше на графике не различить

/// Текст на языке интерфейса (имя `tr` внутри класса окна занято функцией Qt).
QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

double largest(const Values &v)
{
    double m = 0;
    for (const double x : v)
        if (std::isfinite(x))
            m = std::max(m, std::fabs(x));
    return m;
}

/// Значения на множитель.
Values times(Values v, double k)
{
    for (double &x : v)
        x *= k;
    return v;
}

/// Полоса «от … до» в ГГц.
QString range(double from, double to)
{
    return numberText(from * 1e-9, 4) + QStringLiteral(" … ") + numberText(to * 1e-9, 4);
}

/// Кривая окна: вход или датчик, с посчитанными показателями.
struct Wave
{
    QString name;
    QColor color;
    bool input = false;
    double t0 = 0, dt = 0;      ///< с
    double impedance = 0;       ///< волновое сопротивление среды датчика, Ом
    Values u;                   ///< сигнал
    double top = 0;             ///< частота, выше которой спектра нет, Гц
    tmcsens::Pulse pulse;
    tmcsens::Band band;
    tmcsens::Match shape;       ///< сходство со входом
    TaskPulse task;             ///< вход: импульс из задания
    double scale = 1;           ///< вход: во сколько раз он показан больше записанного
};

/// Считает показатели; полоса — всегда по всему спектру, что бы ни показывал график.
void measure(Wave &w)
{
    Values t(w.u.size());
    for (size_t i = 0; i < t.size(); ++i)
        t[i] = w.t0 + w.dt * double(i);
    w.pulse = tmcsens::pulse(t, w.u, w.dt);
    w.top = 1.2 * tmcspec::usefulLimit(tmcspec::cut(t, w.u, -INFINITY, INFINITY), 0.003);
    w.band = tmcsens::band(tmcsens::spectrum(w.t0, w.u, w.dt, w.top, kLines));
}

} // namespace

PulseWindow::PulseWindow(std::function<QStringList()> files, const PulseSettings &settings,
                         std::function<void(const PulseSettings &)> save, const QString &path, QWidget *parent)
    : CurveWindow(text2("Импульс в датчике", "Pulse at the sensor"), parent), m_store(std::move(files)), m_settings(settings),
      m_save(std::move(save)), m_path(path)
{
    setObjectName(QStringLiteral("pulseWindow"));
    resize(1180, 760);
    plot()->setSmallestSpanY(0);
    m_time = new PlotWidget(this);
    m_time->setObjectName(QStringLiteral("timePlot"));
    m_time->setSmallestSpanY(0);
    addChart([this]() { return m_time->axisName(ChartWidget::X); }, m_time);

    m_sensor = new QComboBox(this);
    m_sensor->setObjectName(QStringLiteral("sensor"));
    m_kind = new QComboBox(this);
    m_kind->setObjectName(QStringLiteral("spectrumKind"));
    m_kind->addItems({text2("Амплитуда от частоты", "Amplitude against frequency"),
                      text2("Амплитуда от частоты, дБ", "Amplitude against frequency, dB"),
                      text2("Плотность энергии от частоты", "Energy density against frequency"),
                      text2("Доля энергии ниже частоты", "Share of energy below the frequency"),
                      text2("Отношение спектров «датчик / вход», дБ", "Ratio of spectra sensor / input, dB"),
                      text2("Фаза от частоты", "Phase against frequency"),
                      text2("Амплитуда от времени (огибающая)", "Amplitude against time (envelope)"),
                      text2("Фаза от времени", "Phase against time")});
    m_kind->setCurrentIndex(std::clamp(m_settings.plot, 0, PULSE_PLOT_COUNT - 1));
    m_input = new QCheckBox(text2("Вместе со входом", "With the input"), this);
    m_input->setObjectName(QStringLiteral("input"));
    m_input->setToolTip(text2("Добавляет импульс на входе: на графике времени — в его настоящей величине, по правой оси; спектры — в долях своего наибольшего.",
                              "Adds the pulse at the input: in time - with its actual value, on the right axis; spectra - relative to their peaks."));
    m_input->setChecked(m_settings.input);
    const auto spin = [this](const char *name, double lo, double hi, int decimals, double value) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(decimals);
        b->setRange(lo, hi);
        b->setValue(value);
        b->setKeyboardTracking(false);
        b->setMaximumWidth(120);
        return b;
    };
    m_limit = spin("limit", 0, 1e6, 3, 0);
    m_limit->setSpecialValueText(text2("авто", "auto"));
    m_amplitude = spin("amplitude", 0, 1e9, 6, m_settings.amplitude);
    m_amplitude->setSpecialValueText(text2("как в задании", "as in the task"));
    m_amplitude->setMaximumWidth(150);
    m_amplitude->setToolTip(text2("Амплитуда падающей волны, для которой показано поле. «Как в задании» — ровно то, что посчитало ядро. 1 — мощность 1 Вт на метр по оси z.",
                                  "Amplitude of the incident wave the field is shown for. As in the task - exactly what the kernel computed. 1 means 1 W per metre along z."));
    controls()->addWidget(new QLabel(text2("Датчик:", "Sensor:"), this));
    controls()->addWidget(m_sensor);
    controls()->addWidget(m_kind);
    controls()->addWidget(m_input);
    controls()->addWidget(new QLabel(text2("До f, ГГц:", "Up to f, GHz:"), this));
    controls()->addWidget(m_limit);
    controls()->addStretch(1);
    controls()->addWidget(new QLabel(text2("Амплитуда входа:", "Input amplitude:"), this));
    controls()->addWidget(m_amplitude);

    // Слева — импульс и под ним спектр, справа — показатели.
    m_table = addTable(8);
    m_table->setMinimumHeight(0);
    m_table->setMaximumHeight(QWIDGETSIZE_MAX);
    m_table->verticalHeader()->hide();
    QVBoxLayout *all = static_cast<QVBoxLayout *>(layout());
    const int at = all->indexOf(plot());
    all->removeWidget(plot());
    all->removeWidget(m_table);
    QSplitter *graphs = new QSplitter(Qt::Vertical, this);
    graphs->addWidget(m_time);
    graphs->addWidget(plot());
    graphs->setChildrenCollapsible(false);
    graphs->setStretchFactor(0, 2);
    graphs->setStretchFactor(1, 3);
    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    split->addWidget(graphs);
    split->addWidget(m_table);
    split->setStretchFactor(0, 1);
    split->setChildrenCollapsible(false);
    split->setSizes({720, 430});
    all->insertWidget(at, split, 1);

    reload();

    connect(m_sensor, &QComboBox::currentIndexChanged, this, [this](int i) {
        m_path = m_sensor->itemData(i).toString();
        rebuild(false);
    });
    const auto changed = [this]() {
        m_settings = PulseSettings{m_kind->currentIndex(), m_input->isChecked(), m_amplitude->value()};
        if (m_save)
            m_save(m_settings);
        rebuild(false);
    };
    connect(m_kind, &QComboBox::currentIndexChanged, this, changed);
    connect(m_input, &QCheckBox::toggled, this, changed);
    connect(m_amplitude, &QDoubleSpinBox::valueChanged, this, changed);
    connect(m_limit, &QDoubleSpinBox::valueChanged, this, [this]() { rebuild(false); });
    follow([this]() { return m_store.refresh(); }, [this]() { reload(); });
}

void PulseWindow::reload()
{
    m_store.refresh();
    {
        const QSignalBlocker quiet(m_sensor);
        // Сначала — первый датчик: одна кривая читается лучше, чем все сразу.
        const bool first = m_sensor->count() == 0 && m_path.isEmpty();
        m_sensor->clear();
        for (const SensorItem &i : m_store.items())
            if (i.data->kind == Kind::Point)
                m_sensor->addItem(i.label, i.path);
        if (m_sensor->count() > 1)
            m_sensor->addItem(text2("Все датчики", "All sensors"), QString());
        const int found = first ? 0 : m_sensor->findData(m_path);
        m_sensor->setCurrentIndex(found >= 0 ? found : 0);
        m_path = m_sensor->currentData().toString();
    }
    rebuild(true);
}

void PulseWindow::rebuild(bool keepZoom)
{
    const int kind = m_kind->currentIndex();
    const bool inTime = kind == PULSE_PLOT_TIME_AMPLITUDE || kind == PULSE_PLOT_TIME_PHASE;
    const bool gain = kind == PULSE_PLOT_GAIN, relative = m_input->isChecked();
    std::vector<Wave> waves;
    Wave in;
    QStringList notes;
    bool waiting = false, noInput = false, changed = false;
    int skipped = 0;

    for (const SensorItem &item : m_store.items()) {
        const tmcsens::Sensor &s = *item.data;
        if (s.kind != Kind::Point || (!m_path.isEmpty() && item.path != m_path))
            continue;
        if (s.t.size() < 4) {
            waiting = true;
            continue;
        }
        if (int(waves.size()) >= kMostSensors) {
            ++skipped;
            continue;
        }
        const double k = amplitudeFactor(m_amplitude->value(), item.run->peak);
        Wave input;
        if (item.run->source >= 0) {
            // Вход нужен целиком, а не с прихода волны на датчик.
            const Values &up = item.run->ports.port[size_t(item.run->source)].up;
            input.u = times(tmcsens::resample(item.run->ports.t, up, 0, s.dt, size_t(std::max(4.0, s.t.back() / s.dt + 1))), k);
            input.dt = s.dt;
        }
        const tmcsens::Field f = tmcsens::field(s, k);
        Wave w;
        w.name = item.label;
        w.color = seriesColor(int(waves.size()));
        w.t0 = f.t[0];
        w.dt = s.dt;
        w.impedance = f.impedance;
        w.u = s.xKernel ? tmcsens::principal(f.ex, f.ey, nullptr, &f.hz) : f.ez;
        measure(w);
        if (largest(input.u) > 0)
            w.shape = tmcsens::match(w.t0, w.u, 0, input.u, w.dt);
        else
            noInput = true;
        waves.push_back(std::move(w));
        // Вход рисуется один — первого из показанных расчётов.
        if (in.u.empty() && largest(input.u) > 0) {
            in = std::move(input);
            in.name = text2("вход", "input");
            in.color = seriesColor(7);
            in.input = true;
            in.scale = k;
            measure(in);
            const tmcsens::Port &port = item.run->ports.port[size_t(item.run->source)];
            in.task = taskPulse(item.run->signalFile, port.block, item.run->ports.t, port.up, &changed);
        }
    }

    QList<PlotSeries> above, below;
    double top = m_limit->value() * 1e9;
    if (!(top > 0))
        for (const Wave &w : waves)
            top = std::max(top, w.top);
    const tmcsens::Spectrum inSpectrum = in.u.empty() ? tmcsens::Spectrum() : tmcsens::spectrum(0, in.u, in.dt, top, kLines);

    const auto draw = [&](const Wave &w) {
        PlotSeries s;
        s.name = w.name;
        s.color = w.color;
        s.right = w.input;
        s.y = w.u;
        s.x.resize(w.u.size());
        for (size_t i = 0; i < s.x.size(); ++i)
            s.x[i] = (w.t0 + w.dt * double(i)) * 1e9;
        above << s;
        if (gain && w.input)
            return;
        if (inTime) {
            const bool phase = kind == PULSE_PLOT_TIME_PHASE;
            s.right = false;
            s.y = phase ? tmcsens::instantPhase(w.u) : tmcsens::envelope(w.u);
            s.jump = phase ? 180 : 0;
            // Вход и поле — разные величины: вместе они показаны в долях наибольшего.
            if (!phase && relative && largest(s.y) > 0)
                s.y = times(s.y, 1 / largest(s.y));
            below << s;
            return;
        }

        const tmcsens::Spectrum q = w.input ? inSpectrum : tmcsens::spectrum(w.t0, w.u, w.dt, top, kLines);
        const size_t n = q.value.size();
        s.x.resize(n);
        s.y.assign(n, NAN);
        double peak = 0;
        for (size_t i = 0; i < n; ++i) {
            s.x[i] = q.df * double(i) * 1e-9;
            peak = std::max(peak, std::abs(q.value[i]));
        }
        if (!(peak > 0))
            return;
        // Амплитуда — В/м на ГГц: у импульса в 1 нс числа тогда порядка самого поля.
        const double unit = relative ? 1 / peak : 1e9;
        const auto level = [&](double a) { return kind == PULSE_PLOT_DECIBELS ? 20 * std::log10(std::max(a * unit, 1e-300)) : a * unit; };
        if (kind == PULSE_PLOT_AMPLITUDE || kind == PULSE_PLOT_DECIBELS) {
            for (size_t i = 0; i < n; ++i)
                // Ниже -80 дБ — шум округления: он не должен сжимать шкалу.
                if (kind == PULSE_PLOT_AMPLITUDE || std::abs(q.value[i]) > 1e-4 * peak)
                    s.y[i] = level(std::abs(q.value[i]));
        } else if (kind == PULSE_PLOT_DENSITY) {
            const double k = relative || w.input ? 1 / (peak * peak) : 2e9 / w.impedance;
            for (size_t i = 0; i < n; ++i)
                s.y[i] = std::norm(q.value[i]) * k;
        } else if (kind == PULSE_PLOT_SHARE) {
            double whole = 0;
            for (const double u : w.u)
                whole += u * u * w.dt;
            double sum = 0;
            for (size_t i = 0; i < n; ++i) {
                if (i)
                    sum += (std::norm(q.value[i - 1]) + std::norm(q.value[i])) * q.df;
                s.y[i] = 100 * sum / whole;
            }
        } else if (kind == PULSE_PLOT_PHASE) {
            for (size_t i = 0; i < n; ++i)
                // Там, где амплитуды почти нет, фаза случайна.
                if (std::abs(q.value[i]) > 0.01 * peak)
                    s.y[i] = std::arg(q.value[i]) * 180 / 3.14159265358979323846;
            s.jump = 180;
        } else {
            const tmcsens::Transfer h = tmcsens::transfer(q, inSpectrum);
            if (h.gain.size() == n)
                s.y = h.gain;
        }
        s.right = false;
        below << s;

        // У одного датчика отмечены максимум и полоса.
        if (w.input || waves.size() != 1 || (kind != PULSE_PLOT_AMPLITUDE && kind != PULSE_PLOT_DECIBELS) || !(w.band.peak <= top))
            return;
        PlotSeries dot;
        dot.name = text2("максимум: %1 ГГц", "maximum: %1 GHz").arg(numberText(w.band.peak * 1e-9, 4));
        dot.color = theme::danger();
        dot.dots = true;
        dot.x = {w.band.peak * 1e-9};
        dot.y = {level(peak)};
        below << dot;
        if (w.band.high10 <= top) {
            PlotSeries line;
            line.name = text2("−10 дБ: %1 ГГц", "-10 dB: %1 GHz").arg(range(w.band.low10, w.band.high10));
            line.color = seriesColor(1);
            line.x = {w.band.low10 * 1e-9, w.band.high10 * 1e-9};
            line.y = {level(peak * std::pow(10, -0.5)), level(peak * std::pow(10, -0.5))};
            below << line;
        }
    };
    if (relative && !in.u.empty() && !waves.empty())
        draw(in);
    for (const Wave &w : waves)
        draw(w);

    m_time->setAxisNames(text2("Время, нс", "Time, ns"), text2("E, В/м", "E, V/m"));
    if (relative && !in.u.empty() && !waves.empty()) {
        // Вход и поле датчика — разные величины: у каждой своя ось, а нули осей совпадают.
        double field = 0, wave = largest(in.u), low = 0, high = 0;
        for (const Wave &w : waves)
            field = std::max(field, largest(w.u));
        const double k = field > 0 ? wave / field : 1;
        for (const double v : in.u) {
            low = std::min(low, v);
            high = std::max(high, v);
        }
        for (const Wave &w : waves)
            for (const double v : w.u) {
                low = std::min(low, v * k);
                high = std::max(high, v * k);
            }
        m_time->setKeptY(low / k, high / k);
        m_time->setRightAxis(text2("Вход, √(Вт/м)", "Input, √(W/m)"), low, high);
    } else {
        m_time->setKeptY(1, -1);
        m_time->setRightAxis(QString());
    }
    m_time->setSeries(above, keepZoom);
    QString y;
    switch (kind) {
    case PULSE_PLOT_AMPLITUDE:
        y = relative ? text2("Амплитуда в долях наибольшей", "Amplitude relative to its peak") : text2("Амплитуда E, В/м/ГГц", "Amplitude of E, V/m/GHz");
        break;
    case PULSE_PLOT_DECIBELS:
        y = relative ? text2("Амплитуда, дБ от максимума", "Amplitude, dB from the peak")
                     : text2("Амплитуда E, дБ от 1 В/м/ГГц", "Amplitude of E, dB re 1 V/m/GHz");
        break;
    case PULSE_PLOT_DENSITY:
        y = relative ? text2("Плотность энергии в долях наибольшей", "Energy density relative to its peak")
                     : text2("Плотность энергии, Дж/м²/ГГц", "Energy density, J/m²/GHz");
        break;
    case PULSE_PLOT_SHARE:
        y = text2("Энергия ниже частоты, %", "Energy below the frequency, %");
        break;
    case PULSE_PLOT_PHASE:
        y = text2("Фаза от t = 0, град", "Phase from t = 0, deg");
        break;
    case PULSE_PLOT_TIME_AMPLITUDE:
        y = relative ? text2("Амплитуда в долях наибольшей", "Amplitude relative to its peak") : text2("Амплитуда E, В/м", "Amplitude of E, V/m");
        break;
    case PULSE_PLOT_TIME_PHASE:
        y = text2("Фаза, град (0 — на гребне)", "Phase, deg (0 at the crest)");
        break;
    default:
        y = text2("E / вход, дБ (В/м на корень из Вт/м)", "E / input, dB (V/m per square root of W/m)");
        break;
    }
    plot()->setAxisNames(inTime ? text2("Время, нс", "Time, ns") : text2("Частота, ГГц", "Frequency, GHz"), y);
    plot()->setSeries(below, keepZoom);

    // Показатели: столбец на кривую.
    std::vector<const Wave *> columns;
    if (!in.u.empty() && !waves.empty())
        columns.push_back(&in);
    for (const Wave &w : waves)
        columns.push_back(&w);
    QStringList head{QString()};
    for (const Wave *w : columns)
        head << w->name;
    QList<QStringList> rows;
    const auto row = [&](const QString &name, const std::function<QString(const Wave &)> &value) {
        QStringList r{name};
        for (const Wave *w : columns)
            r << value(*w);
        rows << r;
    };
    const auto ghz = [](double v) { return numberText(v * 1e-9, 4); };
    const QString none = QStringLiteral("—");
    if (!columns.empty()) {
        row(text2("Частота максимума, ГГц", "Frequency of maximum, GHz"), [&](const Wave &w) { return ghz(w.band.peak); });
        row(text2("Средняя частота по энергии, ГГц", "Mean frequency by energy, GHz"), [&](const Wave &w) { return ghz(w.band.centre); });
        row(text2("90 % энергии, ГГц", "90 % of energy, GHz"), [&](const Wave &w) { return range(w.band.low90, w.band.high90); });
        row(text2("Полоса −3 дБ, ГГц", "Band -3 dB, GHz"), [&](const Wave &w) { return range(w.band.low3, w.band.high3); });
        row(text2("её ширина, ГГц", "its width, GHz"), [&](const Wave &w) { return ghz(w.band.high3 - w.band.low3); });
        row(text2("Полоса −10 дБ, ГГц", "Band -10 dB, GHz"), [&](const Wave &w) { return range(w.band.low10, w.band.high10); });
        row(text2("её ширина, ГГц", "its width, GHz"), [&](const Wave &w) { return ghz(w.band.high10 - w.band.low10); });
        row(text2("ширина −10 дБ, % от середины", "-10 dB width, % of the middle"),
            [&](const Wave &w) { return numberText(200 * (w.band.high10 - w.band.low10) / (w.band.high10 + w.band.low10), 3); });
        // У входа числа — из задания: ровно те, что введены.
        const auto given = [&](double task, double measured) { return numberText(std::isfinite(task) ? task : measured, 4); };
        row(text2("Амплитуда (у датчика — В/м)", "Amplitude (V/m at the sensor)"),
            [&](const Wave &w) { return given(std::fabs(w.task.amplitude) * w.scale, w.pulse.peak); });
        row(text2("Начало импульса, нс", "Pulse start, ns"), [&](const Wave &w) { return std::isfinite(w.task.start) ? numberText(w.task.start, 4) : none; });
        row(text2("Длительность от начала до конца, нс", "Duration, start to end, ns"),
            [&](const Wave &w) { return std::isfinite(w.task.length) ? numberText(w.task.length, 4) : none; });
        row(text2("Длительность на половине высоты, нс", "Duration at half height, ns"), [&](const Wave &w) { return given(w.task.half, w.pulse.width * 1e9); });
        row(text2("Длительность × полоса −3 дБ", "Width x band -3 dB"),
            [&](const Wave &w) { return numberText(w.pulse.width * (w.band.high3 - w.band.low3), 3); });
        row(text2("Энергия, Дж/м²", "Energy, J/m²"), [&](const Wave &w) { return w.input ? none : numberText(w.pulse.energy / w.impedance, 4); });
        row(text2("Задержка от входа, нс", "Delay from input, ns"), [&](const Wave &w) { return w.input ? none : numberText(w.shape.delay * 1e9, 5); });
        row(text2("Верность формы входу", "Shape fidelity to input"), [&](const Wave &w) { return w.input ? none : numberText(w.shape.fidelity, 4); });
    }
    fillTable(m_table, head, rows);

    if (!in.task.text.isEmpty() && !waves.empty())
        notes << text2("Вход по заданию: %1.", "Input as set in the task: %1.").arg(in.task.text);
    if (changed)
        notes << text2("Задание рядом с файлом уже другое: числа входа измерены по записанному сигналу.",
                       "The task next to the file has changed: the input numbers are measured on the recorded signal.");

    for (size_t i = 0; i < waves.size() && i < 3; ++i)
        if (std::isfinite(waves[i].band.high90))
            notes << text2("%1: наибольшая амплитуда — на %2 ГГц, 90 % энергии — от %3 до %4 ГГц.",
                           "%1: the amplitude is highest at %2 GHz, 90 % of the energy lies from %3 to %4 GHz.")
                         .arg(waves[i].name, ghz(waves[i].band.peak), ghz(waves[i].band.low90), ghz(waves[i].band.high90));
    if (waves.empty() && !waiting)
        notes << text2("Датчиков-точек нет. Они задаются строкой SENSOR раздела #OUTPUT; ядро пишет их в файлы «задание_имя.sns».",
                       "There are no point sensors. They are set by SENSOR lines of the #OUTPUT section; the kernel writes them to "
                       "task_name.sns files.");
    if (waiting)
        notes << text2("До датчика волна ещё не дошла: запись начинается с её приходом.",
                       "The wave has not reached the sensor yet: recording starts when it arrives.");
    if (noInput)
        notes << text2("В файле сигналов нет падающей волны: сравнить не с чем.", "The signal file has no incident wave to compare with.");
    if (skipped)
        notes << text2("Показаны первые %1 датчиков.", "The first %1 sensors are shown.").arg(kMostSensors);
    setNote(notes.join(QLatin1Char('\n')));
}
