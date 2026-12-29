// Окно «Датчики поля» — описание в sensorwindow.h.
/// @file sensorwindow.cpp
/// @brief Реализация `sensorwindow.h`.
#include "sensorwindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"
#include "pulsewindow.h"
#include "spectrogramwindow.h"
#include "theme.h"

/// Текст на языке интерфейса. Не `tr`: внутри класса окна это имя занято функцией Qt, и она вернула бы русский текст.
static QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}
using tmcsens::Kind;
using tmcsens::Values;

namespace {

constexpr double kLight = 299792458.0;
constexpr double kNs = 1e9;
constexpr int kLines = 2048;    ///< частот на графике спектра
constexpr double kNoDirection = -181;

Values times(const Values &v, double k)
{
    Values r(v);
    for (double &x : r)
        x *= k;
    return r;
}

double largest(const Values &v)
{
    double m = 0;
    for (const double x : v)
        if (std::isfinite(x))
            m = std::max(m, std::fabs(x));
    return m;
}

QString text(double v, int digits = 5)
{
    return numberText(v, digits);
}

/// Угол с десятыми долями; ноль — без минуса.
QString degrees(double v)
{
    return std::isfinite(v) ? QString::number(std::round(v * 10) / 10 + 0.0, 'f', 1) : QStringLiteral("—");
}

/// Период, за который усредняются быстрые колебания: по средней частоте импульса, иначе по FREQ.
double period(const tmcsens::Pulse &p, double freq)
{
    const double f = p.centre > 0 ? p.centre : freq;
    return f > 0 ? 1 / f : 0;
}

} // namespace

SensorWindow::SensorWindow(std::function<QStringList()> files, const SensorSettings &settings,
                           std::function<void(const SensorSettings &)> save, QWidget *parent)
    : CurveWindow(text2("Датчики поля", "Field sensors"), parent), m_files(files), m_store(std::move(files)), m_settings(settings), m_save(std::move(save))
{
    setObjectName(QStringLiteral("sensorWindow"));
    resize(1180, 720);
    plot()->setSmallestSpanY(0);

    const auto check = [this](const char *name, const QString &label, bool on) {
        QCheckBox *b = new QCheckBox(label, this);
        b->setObjectName(QLatin1String(name));
        b->setChecked(on);
        connect(b, &QCheckBox::toggled, this, [this]() { rebuild(false); });
        return b;
    };
    const auto spin = [this](const char *name, double lo, double hi, int decimals, double value, const QString &special) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(decimals);
        b->setRange(lo, hi);
        b->setSpecialValueText(special);
        b->setValue(value);
        b->setKeyboardTracking(false);
        b->setMaximumWidth(120);
        return b;
    };

    m_plotBox = new QComboBox(this);
    m_plotBox->setObjectName(QStringLiteral("plot"));
    m_plotBox->addItems({text2("E(t) — электрическое поле", "E(t) - electric field"),
                         text2("H(t) — магнитное поле", "H(t) - magnetic field"),
                         text2("S(t) — вектор Пойнтинга", "S(t) - Poynting vector"),
                         text2("Амплитуда E от времени (огибающая)", "Amplitude of E against time (envelope)"),
                         text2("Форма импульса рядом со входом", "Pulse shape against the input"),
                         text2("Мгновенная частота", "Instantaneous frequency"),
                         text2("Накопленная энергия", "Accumulated energy"),
                         text2("Волновое сопротивление |E|/|H|", "Wave impedance |E|/|H|"),
                         text2("Направление потока энергии", "Direction of energy flow"),
                         text2("Волны вдоль направления и навстречу", "Waves along a direction and back"),
                         text2("Годограф вектора поля", "Hodograph of the field vector"),
                         text2("Спектр E, дБ", "Spectrum of E, dB"),
                         text2("Спектральная плотность энергии", "Energy spectral density"),
                         text2("Фаза спектра E", "Phase of the spectrum of E"),
                         text2("Передаточная функция «датчик / вход», дБ", "Transfer function sensor / input, dB"),
                         text2("Фаза передаточной функции", "Phase of the transfer function"),
                         text2("Групповое время", "Group delay"),
                         text2("Линия: мощность P(t)", "Line: power P(t)"),
                         text2("Линия: прошедшая энергия", "Line: energy passed"),
                         text2("Фаза E от времени", "Phase of E against time")});
    m_plotBox->setMaxVisibleItems(SENSOR_PLOT_COUNT);
    m_components = check("components", text2("Компоненты", "Components"), true);
    m_modulus = check("modulus", text2("Модуль", "Modulus"), false);
    m_normalise = check("normalise", text2("К единице", "Normalise to 1"), false);
    m_direction = spin("direction", kNoDirection, 180, 1, kNoDirection, text2("по потоку", "by flow"));
    m_limit = spin("limit", 0, 1e6, 3, 0, text2("авто", "auto"));
    m_amplitude = spin("amplitude", 0, 1e9, 6, m_settings.amplitude, text2("как в задании", "as in the task"));
    m_amplitude->setMaximumWidth(150);
    m_amplitude->setDecimals(6);
    m_amplitude->setToolTip(text2("Амплитуда падающей волны, для которой показано поле. «Как в задании» — ровно то, что посчитало ядро. 1 — мощность 1 Вт на метр по оси z.",
                               "Amplitude of the incident wave the field is shown for. As in the task - exactly what the kernel computed. 1 means 1 W per metre along z."));
    m_directionLabel = new QLabel(text2("Направление, град:", "Direction, deg:"), this);
    m_limitLabel = new QLabel(text2("До f, ГГц:", "Up to f, GHz:"), this);
    controls()->addWidget(m_plotBox);
    for (QWidget *w : {static_cast<QWidget *>(m_components), static_cast<QWidget *>(m_modulus), static_cast<QWidget *>(m_normalise),
                       static_cast<QWidget *>(m_directionLabel), static_cast<QWidget *>(m_direction),
                       static_cast<QWidget *>(m_limitLabel), static_cast<QWidget *>(m_limit)})
        controls()->addWidget(w);
    controls()->addStretch(1);
    controls()->addWidget(new QLabel(text2("Амплитуда входа:", "Input amplitude:"), this));
    controls()->addWidget(m_amplitude);

    // Справа — список датчиков и таблица, слева — график.
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("sensors"));
    m_list->setMaximumHeight(150);
    m_tableBox = new QComboBox(this);
    m_tableBox->setObjectName(QStringLiteral("tableKind"));
    m_tableBox->addItems({text2("Показатели", "Figures"), text2("Приходы и отражения", "Arrivals and echoes"),
                          text2("Сравнение датчиков", "Comparison of sensors")});
    m_floor = spin("floor", -120, -1, 0, m_settings.floor, QString());
    m_floorLabel = new QLabel(text2("Порог, дБ:", "Threshold, dB:"), this);
    m_table = addTable(8);
    m_table->setMinimumHeight(0);
    m_table->setMaximumHeight(QWIDGETSIZE_MAX);
    m_table->verticalHeader()->hide();
    QWidget *side = new QWidget(this);
    QVBoxLayout *column = new QVBoxLayout(side);
    column->setContentsMargins(0, 0, 0, 0);
    column->addWidget(m_list);
    QHBoxLayout *head = new QHBoxLayout;
    head->addWidget(m_tableBox, 1);
    head->addWidget(m_floorLabel);
    head->addWidget(m_floor);
    column->addLayout(head);
    column->addWidget(m_table, 1);
    QHBoxLayout *open = new QHBoxLayout;
    for (const auto &[name, label, run] : {std::tuple("openPulse", text2("Импульс…", "Pulse..."), &SensorWindow::openPulse),
                                           std::tuple("openSpectrum", text2("Спектр…", "Spectrum..."), &SensorWindow::openSpectrum),
                                           std::tuple("openSpectrogram", text2("Спектрограмма…", "Spectrogram..."), &SensorWindow::openSpectrogram),
                                           std::tuple("openResonances", text2("Резонансы…", "Resonances..."), &SensorWindow::openResonances)}) {
        QPushButton *b = new QPushButton(label, this);
        b->setObjectName(QLatin1String(name));
        b->setAutoDefault(false);
        open->addWidget(b);
        connect(b, &QPushButton::clicked, this, run);
    }
    column->addLayout(open);
    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    QVBoxLayout *all = static_cast<QVBoxLayout *>(layout());
    const int at = all->indexOf(plot());
    all->removeWidget(plot());
    split->addWidget(plot());
    split->addWidget(side);
    split->setStretchFactor(0, 1);
    split->setChildrenCollapsible(false);
    split->setSizes({720, 440});
    all->insertWidget(at, split, 1);

    reload();
    // График по умолчанию — по величинам, названным в задании.
    if (m_settings.plot < 0) {
        m_settings.plot = SENSOR_PLOT_E;
        if (!m_items.empty()) {
            const std::string show = m_items[0].data->show;
            m_settings.plot = m_items[0].data->kind == Kind::Line ? SENSOR_PLOT_POWER
                              : show.rfind("H", 0) == 0 ? SENSOR_PLOT_H : show.rfind("S", 0) == 0 ? SENSOR_PLOT_S : SENSOR_PLOT_E;
        }
    }
    {
        const QSignalBlocker quiet(m_plotBox);
        m_plotBox->setCurrentIndex(std::clamp(m_settings.plot, 0, SENSOR_PLOT_COUNT - 1));
    }
    rebuild(false);

    connect(m_plotBox, &QComboBox::currentIndexChanged, this, [this](int i) {
        m_settings.plot = i;
        m_save(m_settings);
        rebuild(false);
    });
    connect(m_amplitude, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        m_settings.amplitude = v;
        m_save(m_settings);
        rebuild(false);
        fillNumbers();
    });
    connect(m_floor, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        m_settings.floor = v;
        m_save(m_settings);
        fillNumbers();
    });
    connect(m_direction, &QDoubleSpinBox::valueChanged, this, [this]() { rebuild(false); });
    connect(m_limit, &QDoubleSpinBox::valueChanged, this, [this]() { rebuild(false); });
    connect(m_tableBox, &QComboBox::currentIndexChanged, this, [this]() { fillNumbers(); });
    connect(m_list, &QListWidget::itemChanged, this, [this]() {
        rebuild(false);
        fillNumbers();
    });
    follow([this]() { return m_store.refresh(); }, [this]() { reload(); });
}

void SensorWindow::reload()
{
    m_store.refresh();
    m_items.clear();
    for (const SensorItem &i : m_store.items())
        if (i.data->kind != Kind::Arc)
            m_items.push_back(i);
    {
        // Новые датчики отмечаются сами, пока их немного; снятая отметка остаётся снятой.
        const QSignalBlocker quiet(m_list);
        std::map<QString, Qt::CheckState> marks;
        for (int i = 0; i < m_list->count(); ++i)
            marks[m_list->item(i)->toolTip()] = m_list->item(i)->checkState();
        m_list->clear();
        for (size_t i = 0; i < m_items.size(); ++i) {
            const SensorItem &s = m_items[i];
            QListWidgetItem *row = new QListWidgetItem(s.data->kind == Kind::Line ? text2("%1 (линия)", "%1 (line)").arg(s.label) : s.label, m_list);
            row->setToolTip(s.path);
            const auto mark = marks.find(s.path);
            row->setCheckState(mark != marks.end() ? mark->second : i < 4 ? Qt::Checked : Qt::Unchecked);
        }
    }
    rebuild(true);
    fillNumbers();
}

std::vector<int> SensorWindow::chosen() const
{
    std::vector<int> v;
    for (int i = 0; i < m_list->count() && i < int(m_items.size()); ++i)
        if (m_list->item(i)->checkState() == Qt::Checked)
            v.push_back(i);
    return v;
}

double SensorWindow::factor(const SensorItem &item) const
{
    return amplitudeFactor(m_amplitude->value(), item.run->peak);
}

const SensorWindow::Ready &SensorWindow::ready(int index)
{
    const SensorItem &item = m_items[size_t(index)];
    const tmcsens::Sensor &s = *item.data;
    Ready &r = m_ready[item.path];
    const double k = factor(item);
    if (r.data == item.data && r.samples == s.t.size() && r.factor == k)
        return r;
    r = Ready();
    r.data = item.data;
    r.samples = s.t.size();
    r.factor = k;
    if (item.run->source >= 0 && !s.t.empty()) {
        // Вход нужен целиком, а не с прихода волны на датчик.
        const Values &up = item.run->ports.port[size_t(item.run->source)].up;
        r.input = times(tmcsens::resample(item.run->ports.t, up, 0, s.dt, size_t(std::max(2.0, s.t.back() / s.dt + 1))), k);
    }
    if (s.kind != Kind::Point || s.t.empty())
        return r;
    r.field = tmcsens::field(s, k);
    const tmcsens::Field &f = r.field;
    r.main = s.xKernel ? tmcsens::principal(f.ex, f.ey, &r.axis, &f.hz) : f.ez;
    const Values h = s.xKernel ? f.hz : tmcsens::principal(f.hx, f.hy, nullptr, &f.ez);
    r.e = tmcsens::pulse(f.t, r.main, s.dt);
    r.h = tmcsens::pulse(f.t, h, s.dt);
    const Values flow = tmcsens::magnitude(f.sx, f.sy);
    for (size_t i = 0; i < flow.size(); ++i)
        if (!(flow[i] <= r.s.peak)) {
            r.s.peak = flow[i];
            r.s.peakTime = f.t[i];
        }
    r.flow = tmcsens::flowAngle(f, &r.energy);
    r.shape = tmcsens::match(f.t[0], r.main, 0, r.input, s.dt);
    r.slope = tmcsens::match(f.t[0], r.main, 0, tmcsens::derivative(r.input, s.dt), s.dt);
    return r;
}

void SensorWindow::rebuild(bool keepZoom)
{
    const int kind = m_plotBox->currentIndex();
    const bool vector = kind == SENSOR_PLOT_E || kind == SENSOR_PLOT_H || kind == SENSOR_PLOT_S;
    const bool spectral = kind >= SENSOR_PLOT_SPECTRUM && kind <= SENSOR_PLOT_DELAY;
    const bool line = kind == SENSOR_PLOT_POWER || kind == SENSOR_PLOT_LINE_ENERGY;
    m_components->setVisible(vector);
    m_modulus->setVisible(vector);
    m_normalise->setVisible(vector || kind == SENSOR_PLOT_ENVELOPE || kind == SENSOR_PLOT_SPECTRUM || kind == SENSOR_PLOT_DENSITY || line);
    m_directionLabel->setVisible(kind == SENSOR_PLOT_WAVES);
    m_direction->setVisible(kind == SENSOR_PLOT_WAVES);
    m_limitLabel->setVisible(spectral);
    m_limit->setVisible(spectral);

    const std::vector<int> use = chosen();
    QList<PlotSeries> series;
    QStringList notes;
    QString xName = text2("Время, нс", "Time, ns"), yName;
    bool waiting = false, suitable = false, medium = false, noInput = false;

    const auto add = [&](const QString &name, Values x, Values y, double jump = 0) {
        PlotSeries s;
        s.name = name;
        s.color = seriesColor(int(series.size()));
        s.x = std::move(x);
        s.y = std::move(y);
        s.jump = jump;
        series << s;
    };

    // Верхняя частота — общая для всех кривых.
    double top = m_limit->value() * 1e9;
    if (spectral && !(top > 0))
        for (const int i : use)
            if (m_items[size_t(i)].data->kind == Kind::Point && !m_items[size_t(i)].data->t.empty())
                top = std::max(top, 1.2 * tmcspec::usefulLimit(tmcspec::cut(ready(i).field.t, ready(i).main, -INFINITY, INFINITY), 0.003));

    double reference = 0;   // 0 дБ спектра — у сильнейшего датчика
    for (const int i : use) {
        const SensorItem &item = m_items[size_t(i)];
        const tmcsens::Sensor &s = *item.data;
        if ((s.kind == Kind::Line) != line)
            continue;
        suitable = true;
        if (s.t.empty()) {
            waiting = true;
            continue;
        }
        const Ready &r = ready(i);
        const tmcsens::Field &f = r.field;
        const QString n = item.label;
        const Values t = times(s.t, kNs);
        medium = medium || (s.xKernel && s.kind == Kind::Point && !s.places[0].medium.IsVacuum());
        const auto unit = [&](const Values &v, double most) { return m_normalise->isChecked() && most > 0 ? times(v, 1 / most) : v; };

        switch (kind) {
        case SENSOR_PLOT_E:
        case SENSOR_PLOT_H:
        case SENSOR_PLOT_S: {
            const char *name = kind == SENSOR_PLOT_E ? "E" : kind == SENSOR_PLOT_H ? "H" : "S";
            const Values &x = kind == SENSOR_PLOT_E ? f.ex : kind == SENSOR_PLOT_H ? f.hx : f.sx;
            const Values &y = kind == SENSOR_PLOT_E ? f.ey : kind == SENSOR_PLOT_H ? f.hy : f.sy;
            const Values &z = kind == SENSOR_PLOT_E ? f.ez : f.hz;
            // Поперечная к плоскости величина одна: у H-ядра Ez, у X-ядра Hz.
            const bool single = kind == SENSOR_PLOT_E ? !s.xKernel : kind == SENSOR_PLOT_H && s.xKernel;
            const Values whole = single ? tmcsens::magnitude(z, Values(z.size(), 0.0)) : tmcsens::magnitude(x, y);
            const double most = largest(whole);
            if (m_components->isChecked() && single) {
                add(n + QStringLiteral(": ") + QLatin1String(name) + QStringLiteral("z"), t, unit(z, most));
            } else if (m_components->isChecked()) {
                add(n + QStringLiteral(": ") + QLatin1String(name) + QStringLiteral("x"), t, unit(x, most));
                add(n + QStringLiteral(": ") + QLatin1String(name) + QStringLiteral("y"), t, unit(y, most));
            }
            if (m_modulus->isChecked())
                add(n + QStringLiteral(": |") + QLatin1String(name) + QStringLiteral("|"), t, unit(whole, most));
            yName = kind == SENSOR_PLOT_E ? text2("E, В/м", "E, V/m") : kind == SENSOR_PLOT_H ? text2("H, А/м", "H, A/m")
                                                                                            : text2("S, Вт/м²", "S, W/m²");
            break;
        }
        case SENSOR_PLOT_ENVELOPE: {
            const Values e = tmcsens::envelope(r.main);
            add(n, t, unit(e, largest(e)));
            yName = text2("Огибающая E, В/м", "Envelope of E, V/m");
            break;
        }
        case SENSOR_PLOT_TIME_PHASE:
            add(n, t, tmcsens::instantPhase(r.main), 180);
            yName = text2("Фаза E, град (0 — на гребне)", "Phase of E, deg (0 at the crest)");
            break;
        case SENSOR_PLOT_SHAPE: {
            // Импульс датчика сдвинут назад на найденную задержку и приведён к единице.
            const double most = largest(r.main), in = largest(r.input), shift = std::isnan(r.shape.delay) ? 0 : r.shape.delay;
            noInput = noInput || !(in > 0);
            if (series.isEmpty() && in > 0) {
                Values x(r.input.size());
                for (size_t k = 0; k < x.size(); ++k)
                    x[k] = double(k) * s.dt * kNs;
                add(text2("вход", "input"), x, times(r.input, 1 / in));
            }
            Values x(t);
            for (double &v : x)
                v -= shift * kNs;
            add(QStringLiteral("%1 (%2)").arg(n, text(r.shape.fidelity, 4)), x, times(r.main, most > 0 ? (r.shape.inverted ? -1 : 1) / most : 0));
            yName = text2("Сигнал в долях наибольшего", "Signal relative to its peak");
            break;
        }
        case SENSOR_PLOT_FREQUENCY:
            add(n, t, times(tmcsens::instantFrequency(r.main, s.dt), 1e-9));
            yName = text2("Мгновенная частота, ГГц", "Instantaneous frequency, GHz");
            break;
        case SENSOR_PLOT_ENERGY: {
            const Values x = tmcsens::accumulate(f.sx, s.dt), y = tmcsens::accumulate(f.sy, s.dt);
            add(n, t, tmcsens::magnitude(x, y));
            yName = text2("Энергия через площадку, Дж/м²", "Energy density passed, J/m²");
            break;
        }
        case SENSOR_PLOT_IMPEDANCE: {
            const Values a = tmcsens::envelope(r.main), b = tmcsens::envelope(s.xKernel ? f.hz : tmcsens::principal(f.hx, f.hy));
            const double am = largest(a), bm = largest(b);
            Values z(a.size(), NAN);
            for (size_t k = 0; k < z.size(); ++k)
                if (a[k] > 0.03 * am && b[k] > 0.03 * bm)
                    z[k] = a[k] / b[k];
            add(n, t, z);
            yName = text2("|E|/|H| по огибающим, Ом", "|E|/|H| by envelopes, ohm");
            break;
        }
        case SENSOR_PLOT_DIRECTION: {
            const double T = period(r.e, s.freq);
            const Values x = tmcsens::smooth(f.sx, s.dt, T), y = tmcsens::smooth(f.sy, s.dt, T), m = tmcsens::magnitude(x, y);
            const double most = largest(m);
            Values a(m.size(), NAN);
            for (size_t k = 0; k < a.size(); ++k)
                if (m[k] > 0.01 * most)
                    a[k] = std::atan2(y[k], x[k]) * 180 / 3.14159265358979323846;
            add(n, t, a, 180);
            yName = text2("Направление среднего потока, град от оси X", "Direction of mean flow, deg from X axis");
            break;
        }
        case SENSOR_PLOT_WAVES: {
            const double a = m_direction->value() > kNoDirection ? m_direction->value() : r.flow;
            Values forward, backward;
            tmcsens::split(f, std::isnan(a) ? 0 : a, forward, backward);
            add(QStringLiteral("%1: %2°").arg(n, degrees(a)), t, forward);
            add(text2("навстречу", "opposite"), t, backward);
            yName = text2("E волны, В/м", "E of the wave, V/m");
            break;
        }
        case SENSOR_PLOT_HODOGRAPH:
            add(s.xKernel ? n + QStringLiteral(": E") : n + QStringLiteral(": H"), s.xKernel ? f.ex : f.hx, s.xKernel ? f.ey : f.hy);
            xName = s.xKernel ? text2("Ex, В/м", "Ex, V/m") : text2("Hx, А/м", "Hx, A/m");
            yName = s.xKernel ? text2("Ey, В/м", "Ey, V/m") : text2("Hy, А/м", "Hy, A/m");
            break;
        case SENSOR_PLOT_SPECTRUM:
        case SENSOR_PLOT_DENSITY:
        case SENSOR_PLOT_PHASE:
        case SENSOR_PLOT_GAIN:
        case SENSOR_PLOT_GAIN_PHASE:
        case SENSOR_PLOT_DELAY: {
            xName = text2("Частота, ГГц", "Frequency, GHz");
            const tmcsens::Spectrum q = tmcsens::spectrum(f.t[0], r.main, s.dt, top, kLines);
            Values x(q.value.size()), y(q.value.size(), NAN);
            double most = 0;
            for (size_t k = 0; k < x.size(); ++k) {
                x[k] = double(k) * q.df * 1e-9;
                most = std::max(most, std::abs(q.value[k]));
            }
            if (kind == SENSOR_PLOT_SPECTRUM) {
                const double zero = m_normalise->isChecked() ? most : 1;
                reference = std::max(reference, most / zero);
                for (size_t k = 0; k < y.size(); ++k)
                    y[k] = 20 * std::log10(std::max(std::abs(q.value[k]) / zero, 1e-300));
                yName = m_normalise->isChecked() ? text2("Спектр E, дБ от максимума", "Spectrum of E, dB from the peak")
                                                 : text2("Спектр E, дБ от 1 В/м/Гц", "Spectrum of E, dB re 1 V/m/Hz");
            } else if (kind == SENSOR_PLOT_DENSITY) {
                // Односторонняя плотность: интеграл по частоте от нуля равен энергии E^2/Z.
                for (size_t k = 0; k < y.size(); ++k)
                    y[k] = 2 * std::norm(q.value[k]) / f.impedance;
                y = unit(y, largest(y));
                yName = m_normalise->isChecked() ? text2("Плотность энергии в долях наибольшей", "Energy density relative to its peak")
                                                 : text2("Плотность энергии, Дж/м²/Гц", "Energy density, J/m²/Hz");
            } else if (kind == SENSOR_PLOT_PHASE) {
                for (size_t k = 0; k < y.size(); ++k)
                    if (std::abs(q.value[k]) > 0.01 * most)
                        y[k] = std::arg(q.value[k]) * 180 / 3.14159265358979323846;
                yName = text2("Фаза E от t = 0, град", "Phase of E from t = 0, deg");
            } else {
                noInput = noInput || !(largest(r.input) > 0);
                const tmcsens::Transfer h = tmcsens::transfer(q, tmcsens::spectrum(0, r.input, s.dt, top, kLines));
                if (!h.gain.empty())
                    y = kind == SENSOR_PLOT_GAIN ? h.gain : kind == SENSOR_PLOT_GAIN_PHASE ? h.phase : times(h.delay, kNs);
                yName = kind == SENSOR_PLOT_GAIN ? text2("E / вход, дБ (В/м на корень из Вт/м)", "E / input, dB (V/m per square root of W/m)")
                        : kind == SENSOR_PLOT_GAIN_PHASE ? text2("Фаза E / вход, град", "Phase of E / input, deg")
                                                         : text2("Групповое время, нс", "Group delay, ns");
            }
            add(n, x, y, kind == SENSOR_PLOT_PHASE ? 180 : 0);
            break;
        }
        case SENSOR_PLOT_POWER: {
            const Values p = times(s.column[0], r.factor * r.factor);
            add(n, t, unit(p, largest(p)));
            if (s.freq > 0)
                add(text2("%1: среднее за период", "%1: mean over a period").arg(n), t, unit(tmcsens::smooth(p, s.dt, 1 / s.freq), largest(p)));
            yName = text2("Мощность через линию, Вт/м", "Power through the line, W/m");
            break;
        }
        case SENSOR_PLOT_LINE_ENERGY: {
            const Values p = tmcsens::accumulate(times(s.column[0], r.factor * r.factor), s.dt);
            double in = 0;
            for (const double v : r.input)
                in += v * v * s.dt;
            const bool share = m_normalise->isChecked() && in > 0;
            add(n, t, share ? times(p, 100 / in) : p);
            yName = share ? text2("Прошедшая энергия, % падающей", "Energy passed, % of incident")
                          : text2("Прошедшая энергия, Дж/м", "Energy passed, J/m");
            break;
        }
        default:
            break;
        }
    }
    // Ниже -80 дБ спектр импульса — шум округления: он не должен сжимать шкалу.
    if (kind == SENSOR_PLOT_SPECTRUM && reference > 0)
        for (PlotSeries &s : series)
            for (double &v : s.y)
                if (v < 20 * std::log10(reference) - 80)
                    v = NAN;

    plot()->setAxisNames(xName, yName);
    plot()->setSeries(series, keepZoom);

    if (m_items.empty())
        notes << text2("Датчиков нет. Они задаются строками SENSOR и SENSOR_LINE раздела #OUTPUT; ядро пишет их в файлы «задание_имя.sns».",
                    "There are no sensors. They are set by SENSOR and SENSOR_LINE lines of the #OUTPUT section; the kernel writes them to "
                    "task_name.sns files.");
    else if (use.empty())
        notes << text2("Отметьте датчик в списке справа.", "Check a sensor in the list on the right.");
    else if (!suitable)
        notes << (line ? text2("Этот график — для датчика-линии: отметьте его в списке.", "This plot is for a line sensor: check one in the list.")
                       : text2("Этот график — для датчика-точки: отметьте его в списке.", "This plot is for a point sensor: check one in the list."));
    if (waiting)
        notes << text2("До датчика волна ещё не дошла: запись начинается с её приходом.",
                    "The wave has not reached the sensor yet: recording starts when it arrives.");
    if (noInput)
        notes << text2("В файле сигналов нет падающей волны: сравнить не с чем.", "The signal file has no incident wave to compare with.");
    if (medium)
        notes << text2("Датчик X-ядра стоит в среде: поток энергии верен, а E и H по отдельности — предварительные.",
                    "An X-kernel sensor is inside a medium: the energy flow is right, E and H taken separately are preliminary.");
    if (kind == SENSOR_PLOT_SHAPE && suitable && !noInput)
        notes << text2("Импульсы совмещены по задержке; в скобках — верность формы: 1 — форма входа сохранена.",
                    "The pulses are aligned by delay; in brackets - shape fidelity: 1 means the input shape is kept.");
    if (kind == SENSOR_PLOT_WAVES && suitable)
        notes << text2("Разделение точно для плоской волны вдоль заданного направления.",
                    "The separation is exact for a plane wave along the given direction.");
    if (kind == SENSOR_PLOT_LINE_ENERGY && suitable)
        notes << text2("Плюс — поток вправо от направления линии (для линии снизу вверх — вдоль +X). «К единице» — в процентах падающей энергии.",
                    "Plus is the flow to the right of the line direction (+X for a bottom-to-top line). Normalised - per cent of the incident energy.");
    setNote(notes.join(QLatin1Char(' ')));
}

void SensorWindow::fillNumbers()
{
    const int mode = m_tableBox->currentIndex();
    m_floor->setVisible(mode == 1);
    m_floorLabel->setVisible(mode == 1);
    const std::vector<int> use = chosen();
    QStringList head;
    QList<QStringList> rows;

    if (mode == 0) {
        head << QString();
        bool points = false, lines = false;
        for (const int i : use) {
            head << m_items[size_t(i)].label;
            (m_items[size_t(i)].data->kind == Kind::Line ? lines : points) = true;
        }
        const auto row = [&](const QString &name, bool forLine, const std::function<QString(const SensorItem &, const Ready &)> &value) {
            if (forLine ? !lines : !points)
                return;
            QStringList r{name};
            for (const int i : use) {
                const SensorItem &s = m_items[size_t(i)];
                r << ((s.data->kind == Kind::Line) == forLine && !s.data->t.empty() ? value(s, ready(i)) : QStringLiteral("—"));
            }
            rows << r;
        };
        const auto ns = [](double v) { return text(v * kNs); };
        using I = const SensorItem &;
        using R = const Ready &;
        row(text2("x; y, мм", "x; y, mm"), false, [](I s, R) { return text(s.data->places[0].x * 1e3) + QStringLiteral("; ") + text(s.data->places[0].y * 1e3); });
        row(text2("Приход волны, нс", "Wave arrival, ns"), false, [&](I, R r) { return ns(r.e.arrival); });
        row(text2("Пик |E|, В/м", "Peak |E|, V/m"), false, [](I, R r) { return text(r.e.peak); });
        row(text2("его время, нс", "its time, ns"), false, [&](I, R r) { return ns(r.e.peakTime); });
        row(text2("Пик |H|, А/м", "Peak |H|, A/m"), false, [](I, R r) { return text(r.h.peak); });
        row(text2("его время, нс", "its time, ns"), false, [&](I, R r) { return ns(r.h.peakTime); });
        row(text2("Пик |S|, Вт/м²", "Peak |S|, W/m²"), false, [](I, R r) { return text(r.s.peak); });
        row(text2("его время, нс", "its time, ns"), false, [&](I, R r) { return ns(r.s.peakTime); });
        row(text2("|E|/|H| в пиках, Ом", "|E|/|H| at peaks, ohm"), false, [](I, R r) { return text(r.e.top / r.h.top, 4); });
        row(text2("Энергия, Дж/м²", "Energy, J/m²"), false, [](I, R r) { return text(r.energy); });
        row(text2("Поток направлен, град", "Flow direction, deg"), false, [](I, R r) { return degrees(r.flow); });
        row(text2("Поляризация E, град", "Polarisation of E, deg"), false, [](I s, R r) { return s.data->xKernel ? degrees(r.axis) : text2("вдоль z", "along z"); });
        row(text2("Длительность на половине высоты, нс", "Duration at half height, ns"), false, [&](I, R r) { return ns(r.e.width); });
        row(text2("Фронт 10–90 %, нс", "Rise 10-90 %, ns"), false, [&](I, R r) { return ns(r.e.rise); });
        row(text2("Средняя частота, ГГц", "Mean frequency, GHz"), false, [](I, R r) { return text(r.e.centre * 1e-9); });
        row(text2("Полоса −10 дБ, ГГц", "Band -10 dB, GHz"), false, [](I, R r) {
            return (std::isnan(r.e.low) ? QStringLiteral("0") : text(r.e.low * 1e-9, 4)) + QStringLiteral(" … ") + text(r.e.high * 1e-9, 4);
        });
        row(text2("Задержка от входа, нс", "Delay from input, ns"), false, [&](I, R r) { return ns(r.shape.delay); });
        row(text2("Верность формы входу", "Shape fidelity to input"), false, [](I, R r) { return text(r.shape.fidelity, 4); });
        row(text2("Верность производной входа", "Fidelity to input derivative"), false, [](I, R r) { return text(r.slope.fidelity, 4); });
        row(text2("Энергия после импульса, %", "Energy after the pulse, %"), false, [](I, R r) { return text(100 * r.e.tail, 3); });
        row(text2("Остаток в конце записи, дБ", "Left at the end, dB"), false, [](I, R r) { return text(20 * std::log10(r.e.left), 3); });
        const auto power = [](I s, R r) { return times(s.data->column[0], r.factor * r.factor); };
        row(text2("Линия: пик мощности, Вт/м", "Line: peak power, W/m"), true, [&](I s, R r) { return text(largest(power(s, r))); });
        row(text2("Линия: энергия, Дж/м", "Line: energy, J/m"), true, [&](I s, R r) { return text(tmcsens::accumulate(power(s, r), s.data->dt).back()); });
        row(text2("Линия: доля падающей, %", "Line: share of incident, %"), true, [&](I s, R r) {
            double in = 0;
            for (const double v : r.input)
                in += v * v * s.data->dt;
            return text(in > 0 ? 100 * tmcsens::accumulate(power(s, r), s.data->dt).back() / in : NAN, 4);
        });
    } else if (mode == 1) {
        head << text2("Датчик", "Sensor") << text2("Время, нс", "Time, ns") << text2("Уровень, дБ", "Level, dB") << text2("После первого, нс", "After the first, ns")
             << text2("Путь длиннее на, мм", "Path longer by, mm");
        for (const int i : use) {
            const SensorItem &s = m_items[size_t(i)];
            if (s.data->kind != Kind::Point || s.data->t.empty())
                continue;
            const Ready &r = ready(i);
            const double apart = std::isnan(r.e.width) ? period(r.e, s.data->freq) : r.e.width;
            const std::vector<tmcsens::Arrival> a = tmcsens::arrivals(r.field.t, tmcsens::envelope(r.main), m_floor->value(), apart);
            for (const tmcsens::Arrival &v : a)
                rows << QStringList{s.label, text(v.time * kNs), text(20 * std::log10(v.level / r.e.top), 4), text((v.time - a[0].time) * kNs),
                                    text((v.time - a[0].time) * kLight * 1e3)};
        }
    } else {
        head << text2("Датчики", "Sensors") << text2("Расстояние, мм", "Distance, mm") << text2("Задержка, нс", "Delay, ns") << text2("Скорость, доли c", "Speed, of c")
             << text2("Уровень, дБ", "Level, dB") << text2("Верность формы", "Shape fidelity");
        int first = -1;
        for (const int i : use) {
            if (m_items[size_t(i)].data->kind != Kind::Point || m_items[size_t(i)].data->t.empty())
                continue;
            if (first < 0) {
                first = i;
                continue;
            }
            const tmcsens::Sensor &a = *m_items[size_t(first)].data, &b = *m_items[size_t(i)].data;
            const Ready ra = ready(first);
            const Ready &rb = ready(i);
            // Разный шаг времени возможен у датчиков разных расчётов.
            const Values u = std::fabs(a.dt / b.dt - 1) < 1e-9
                                 ? rb.main : tmcsens::resample(b.t, rb.main, b.t[0], a.dt, size_t((b.t.back() - b.t[0]) / a.dt) + 1);
            const tmcsens::Match m = tmcsens::match(b.t[0], u, a.t[0], ra.main, a.dt);
            const double d = std::hypot(b.places[0].x - a.places[0].x, b.places[0].y - a.places[0].y);
            rows << QStringList{m_items[size_t(first)].label + QStringLiteral(" → ") + m_items[size_t(i)].label, text(d * 1e3), text(m.delay * kNs),
                                text(m.delay != 0 ? d / std::fabs(m.delay) / kLight : NAN, 4), text(20 * std::log10(rb.e.top / ra.e.top), 4),
                                text(m.fidelity, 4)};
        }
        if (rows.isEmpty())
            rows << QStringList{text2("Отметьте два датчика", "Check two sensors")};
    }
    fillTable(m_table, head, rows);
}

std::vector<SignalCurve> SensorWindow::signalSource()
{
    std::vector<SignalCurve> v;
    for (const int i : chosen()) {
        const SensorItem &s = m_items[size_t(i)];
        if (s.data->kind != Kind::Point || s.data->t.empty())
            continue;
        SignalCurve c;
        c.id = i;
        c.name = s.label + QStringLiteral(": E");
        c.color = seriesColor(int(v.size()));
        c.t = s.data->t;
        c.u = ready(i).main;
        v.push_back(c);
    }
    return v;
}

void SensorWindow::openPulse()
{
    QString path;
    for (const int i : chosen())
        if (path.isEmpty() && m_items[size_t(i)].data->kind == Kind::Point)
            path = m_items[size_t(i)].path;
    PulseSettings settings;
    settings.amplitude = m_amplitude->value();
    (new PulseWindow(m_files, settings, [](const PulseSettings &) {}, path, this))->show();
}

void SensorWindow::openSpectrum()
{
    (new SpectrumWindow([this]() { return signalSource(); }, [this]() { return m_store.refresh(); },
                        []() { return std::pair(0.0, 0.0); }, SpectrumSettings(), [](const SpectrumSettings &) {}, this))->show();
}

void SensorWindow::openSpectrogram()
{
    (new SpectrogramWindow([this]() { return signalSource(); }, [this]() { return m_store.refresh(); },
                           []() { return std::pair(0.0, 0.0); }, SpectrogramSettings(), [](const SpectrogramSettings &) {}, this))->show();
}

void SensorWindow::openResonances()
{
    (new ResonanceWindow([this]() { return signalSource(); }, [this]() { return m_store.refresh(); },
                         []() { return std::pair(0.0, 0.0); }, RingSettings(), [](const RingSettings &) {}, this))->show();
}
