// Окно «Датчики поля» — описание в sensorwindow.h.
/// @file sensorwindow.cpp
/// @brief Реализация `sensorwindow.h`.
#include "sensorwindow.h"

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
#include "spectrogramwindow.h"
#include "theme.h"

using tmci18n::tr;
using tmcsens::Kind;
using tmcsens::Values;

namespace {

constexpr double kLight = 299792458.0;
constexpr double kNs = 1e9;
constexpr int kLines = 2048;    ///< частот на графике спектра
constexpr double kNoDirection = -181;

/// Цвета кривых по порядку.
QColor curveColor(int i)
{
    static const QColor c[] = {QColor(0x34, 0xe3, 0xc4), QColor(0xe3, 0xb3, 0x41), QColor(0x6c, 0xa8, 0xff), QColor(0xe0, 0x6c, 0xc8),
                               QColor(0xff, 0x7a, 0x59), QColor(0x9b, 0xe3, 0x5c), QColor(0xb3, 0x9d, 0xff), QColor(0xe7, 0xee, 0xf7)};
    return c[i % 8];
}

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
    : CurveWindow(tr("Датчики поля", "Field sensors"), parent), m_store(std::move(files)), m_settings(settings), m_save(std::move(save))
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
        QDoubleSpinBox *b = new QDoubleSpinBox(this);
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
    m_plotBox->addItems({tr("E(t) — электрическое поле", "E(t) - electric field"),
                         tr("H(t) — магнитное поле", "H(t) - magnetic field"),
                         tr("S(t) — вектор Пойнтинга", "S(t) - Poynting vector"),
                         tr("Огибающая E", "Envelope of E"),
                         tr("Форма импульса рядом со входом", "Pulse shape against the input"),
                         tr("Мгновенная частота", "Instantaneous frequency"),
                         tr("Накопленная энергия", "Accumulated energy"),
                         tr("Волновое сопротивление |E|/|H|", "Wave impedance |E|/|H|"),
                         tr("Направление потока энергии", "Direction of energy flow"),
                         tr("Волны вдоль направления и навстречу", "Waves along a direction and back"),
                         tr("Годограф вектора поля", "Hodograph of the field vector"),
                         tr("Спектр E, дБ", "Spectrum of E, dB"),
                         tr("Спектральная плотность энергии", "Energy spectral density"),
                         tr("Фаза спектра E", "Phase of the spectrum of E"),
                         tr("Передаточная функция «датчик / вход», дБ", "Transfer function sensor / input, dB"),
                         tr("Фаза передаточной функции", "Phase of the transfer function"),
                         tr("Групповое время", "Group delay"),
                         tr("Линия: мощность P(t)", "Line: power P(t)"),
                         tr("Линия: прошедшая энергия", "Line: energy passed")});
    m_plotBox->setMaxVisibleItems(SENSOR_PLOT_COUNT);
    m_components = check("components", tr("Компоненты", "Components"), true);
    m_modulus = check("modulus", tr("Модуль", "Modulus"), false);
    m_normalise = check("normalise", tr("К единице", "Normalise to 1"), false);
    m_direction = spin("direction", kNoDirection, 180, 1, kNoDirection, tr("по потоку", "by flow"));
    m_limit = spin("limit", 0, 1e6, 3, 0, tr("авто", "auto"));
    m_amplitude = spin("amplitude", 1e-9, 1e9, 6, m_settings.amplitude, QString());
    m_amplitude->setDecimals(6);
    m_amplitude->setToolTip(tr("Наибольшее значение падающей волны, для которого показано поле. 1 — мощность 1 Вт на метр по оси z.",
                               "Peak of the incident wave the field is shown for. 1 means 1 W per metre along z."));
    m_directionLabel = new QLabel(tr("Направление, град:", "Direction, deg:"), this);
    m_limitLabel = new QLabel(tr("До f, ГГц:", "Up to f, GHz:"), this);
    controls()->addWidget(m_plotBox);
    for (QWidget *w : {static_cast<QWidget *>(m_components), static_cast<QWidget *>(m_modulus), static_cast<QWidget *>(m_normalise),
                       static_cast<QWidget *>(m_directionLabel), static_cast<QWidget *>(m_direction),
                       static_cast<QWidget *>(m_limitLabel), static_cast<QWidget *>(m_limit)})
        controls()->addWidget(w);
    controls()->addStretch(1);
    controls()->addWidget(new QLabel(tr("Амплитуда входа:", "Input amplitude:"), this));
    controls()->addWidget(m_amplitude);

    // Справа — список датчиков и таблица, слева — график.
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("sensors"));
    m_list->setMaximumHeight(150);
    m_tableBox = new QComboBox(this);
    m_tableBox->setObjectName(QStringLiteral("tableKind"));
    m_tableBox->addItems({tr("Показатели", "Figures"), tr("Приходы и отражения", "Arrivals and echoes"),
                          tr("Сравнение датчиков", "Comparison of sensors")});
    m_floor = spin("floor", -120, -1, 0, m_settings.floor, QString());
    m_floorLabel = new QLabel(tr("Порог, дБ:", "Threshold, dB:"), this);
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
    for (const auto &[name, label, run] : {std::tuple("openSpectrum", tr("Спектр…", "Spectrum..."), &SensorWindow::openSpectrum),
                                           std::tuple("openSpectrogram", tr("Спектрограмма…", "Spectrogram..."), &SensorWindow::openSpectrogram),
                                           std::tuple("openResonances", tr("Резонансы…", "Resonances..."), &SensorWindow::openResonances)}) {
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
            QListWidgetItem *row = new QListWidgetItem(s.data->kind == Kind::Line ? tr("%1 (линия)", "%1 (line)").arg(s.label) : s.label, m_list);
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
    return item.run->peak > 0 ? m_amplitude->value() / item.run->peak : m_amplitude->value();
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
    r.main = s.xKernel ? tmcsens::principal(f.ex, f.ey, &r.axis) : f.ez;
    const Values h = s.xKernel ? f.hz : tmcsens::principal(f.hx, f.hy);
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
    QString xName = tr("Время, нс", "Time, ns"), yName;
    bool waiting = false, suitable = false, medium = false, noInput = false;

    const auto add = [&](const QString &name, Values x, Values y, double jump = 0) {
        PlotSeries s;
        s.name = name;
        s.color = curveColor(int(series.size()));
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
            yName = kind == SENSOR_PLOT_E ? tr("E, В/м", "E, V/m") : kind == SENSOR_PLOT_H ? tr("H, А/м", "H, A/m")
                                                                                            : tr("S, Вт/м²", "S, W/m²");
            break;
        }
        case SENSOR_PLOT_ENVELOPE: {
            const Values e = tmcsens::envelope(r.main);
            add(n, t, unit(e, largest(e)));
            yName = tr("Огибающая E, В/м", "Envelope of E, V/m");
            break;
        }
        case SENSOR_PLOT_SHAPE: {
            // Импульс датчика сдвинут назад на найденную задержку и приведён к единице.
            const double most = largest(r.main), in = largest(r.input), shift = std::isnan(r.shape.delay) ? 0 : r.shape.delay;
            noInput = noInput || !(in > 0);
            if (series.isEmpty() && in > 0) {
                Values x(r.input.size());
                for (size_t k = 0; k < x.size(); ++k)
                    x[k] = double(k) * s.dt * kNs;
                add(tr("вход", "input"), x, times(r.input, 1 / in));
            }
            Values x(t);
            for (double &v : x)
                v -= shift * kNs;
            add(QStringLiteral("%1 (%2)").arg(n, text(r.shape.fidelity, 4)), x, times(r.main, most > 0 ? (r.shape.inverted ? -1 : 1) / most : 0));
            yName = tr("Сигнал в долях наибольшего", "Signal relative to its peak");
            break;
        }
        case SENSOR_PLOT_FREQUENCY:
            add(n, t, times(tmcsens::instantFrequency(r.main, s.dt), 1e-9));
            yName = tr("Мгновенная частота, ГГц", "Instantaneous frequency, GHz");
            break;
        case SENSOR_PLOT_ENERGY: {
            const Values x = tmcsens::accumulate(f.sx, s.dt), y = tmcsens::accumulate(f.sy, s.dt);
            add(n, t, tmcsens::magnitude(x, y));
            yName = tr("Энергия через площадку, Дж/м²", "Energy density passed, J/m²");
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
            yName = tr("|E|/|H| по огибающим, Ом", "|E|/|H| by envelopes, ohm");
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
            yName = tr("Направление среднего потока, град от оси X", "Direction of mean flow, deg from X axis");
            break;
        }
        case SENSOR_PLOT_WAVES: {
            const double a = m_direction->value() > kNoDirection ? m_direction->value() : r.flow;
            Values forward, backward;
            tmcsens::split(f, std::isnan(a) ? 0 : a, forward, backward);
            add(QStringLiteral("%1: %2°").arg(n, degrees(a)), t, forward);
            add(tr("навстречу", "opposite"), t, backward);
            yName = tr("E волны, В/м", "E of the wave, V/m");
            break;
        }
        case SENSOR_PLOT_HODOGRAPH:
            add(s.xKernel ? n + QStringLiteral(": E") : n + QStringLiteral(": H"), s.xKernel ? f.ex : f.hx, s.xKernel ? f.ey : f.hy);
            xName = s.xKernel ? tr("Ex, В/м", "Ex, V/m") : tr("Hx, А/м", "Hx, A/m");
            yName = s.xKernel ? tr("Ey, В/м", "Ey, V/m") : tr("Hy, А/м", "Hy, A/m");
            break;
        case SENSOR_PLOT_SPECTRUM:
        case SENSOR_PLOT_DENSITY:
        case SENSOR_PLOT_PHASE:
        case SENSOR_PLOT_GAIN:
        case SENSOR_PLOT_GAIN_PHASE:
        case SENSOR_PLOT_DELAY: {
            xName = tr("Частота, ГГц", "Frequency, GHz");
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
                yName = m_normalise->isChecked() ? tr("Спектр E, дБ от максимума", "Spectrum of E, dB from the peak")
                                                 : tr("Спектр E, дБ от 1 В/м/Гц", "Spectrum of E, dB re 1 V/m/Hz");
            } else if (kind == SENSOR_PLOT_DENSITY) {
                // Односторонняя плотность: интеграл по частоте от нуля равен энергии E^2/Z.
                for (size_t k = 0; k < y.size(); ++k)
                    y[k] = 2 * std::norm(q.value[k]) / f.impedance;
                y = unit(y, largest(y));
                yName = m_normalise->isChecked() ? tr("Плотность энергии в долях наибольшей", "Energy density relative to its peak")
                                                 : tr("Плотность энергии, Дж/м²/Гц", "Energy density, J/m²/Hz");
            } else if (kind == SENSOR_PLOT_PHASE) {
                for (size_t k = 0; k < y.size(); ++k)
                    if (std::abs(q.value[k]) > 0.01 * most)
                        y[k] = std::arg(q.value[k]) * 180 / 3.14159265358979323846;
                yName = tr("Фаза E от t = 0, град", "Phase of E from t = 0, deg");
            } else {
                noInput = noInput || !(largest(r.input) > 0);
                const tmcsens::Transfer h = tmcsens::transfer(q, tmcsens::spectrum(0, r.input, s.dt, top, kLines));
                if (!h.gain.empty())
                    y = kind == SENSOR_PLOT_GAIN ? h.gain : kind == SENSOR_PLOT_GAIN_PHASE ? h.phase : times(h.delay, kNs);
                yName = kind == SENSOR_PLOT_GAIN ? tr("E / вход, дБ (В/м на корень из Вт/м)", "E / input, dB (V/m per square root of W/m)")
                        : kind == SENSOR_PLOT_GAIN_PHASE ? tr("Фаза E / вход, град", "Phase of E / input, deg")
                                                         : tr("Групповое время, нс", "Group delay, ns");
            }
            add(n, x, y, kind == SENSOR_PLOT_PHASE ? 180 : 0);
            break;
        }
        case SENSOR_PLOT_POWER: {
            const Values p = times(s.column[0], r.factor * r.factor);
            add(n, t, unit(p, largest(p)));
            if (s.freq > 0)
                add(tr("%1: среднее за период", "%1: mean over a period").arg(n), t, unit(tmcsens::smooth(p, s.dt, 1 / s.freq), largest(p)));
            yName = tr("Мощность через линию, Вт/м", "Power through the line, W/m");
            break;
        }
        case SENSOR_PLOT_LINE_ENERGY: {
            const Values p = tmcsens::accumulate(times(s.column[0], r.factor * r.factor), s.dt);
            double in = 0;
            for (const double v : r.input)
                in += v * v * s.dt;
            const bool share = m_normalise->isChecked() && in > 0;
            add(n, t, share ? times(p, 100 / in) : p);
            yName = share ? tr("Прошедшая энергия, % падающей", "Energy passed, % of incident")
                          : tr("Прошедшая энергия, Дж/м", "Energy passed, J/m");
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
        notes << tr("Датчиков нет. Они задаются строками SENSOR и SENSOR_LINE раздела #OUTPUT; ядро пишет их в файлы «задание_имя.sns».",
                    "There are no sensors. They are set by SENSOR and SENSOR_LINE lines of the #OUTPUT section; the kernel writes them to "
                    "task_name.sns files.");
    else if (use.empty())
        notes << tr("Отметьте датчик в списке справа.", "Check a sensor in the list on the right.");
    else if (!suitable)
        notes << (line ? tr("Этот график — для датчика-линии: отметьте его в списке.", "This plot is for a line sensor: check one in the list.")
                       : tr("Этот график — для датчика-точки: отметьте его в списке.", "This plot is for a point sensor: check one in the list."));
    if (waiting)
        notes << tr("До датчика волна ещё не дошла: запись начинается с её приходом.",
                    "The wave has not reached the sensor yet: recording starts when it arrives.");
    if (noInput)
        notes << tr("В файле сигналов нет падающей волны: сравнить не с чем.", "The signal file has no incident wave to compare with.");
    if (medium)
        notes << tr("Датчик X-ядра стоит в среде: поток энергии верен, а E и H по отдельности — предварительные.",
                    "An X-kernel sensor is inside a medium: the energy flow is right, E and H taken separately are preliminary.");
    if (kind == SENSOR_PLOT_SHAPE && suitable && !noInput)
        notes << tr("Импульсы совмещены по задержке; в скобках — верность формы: 1 — форма входа сохранена.",
                    "The pulses are aligned by delay; in brackets - shape fidelity: 1 means the input shape is kept.");
    if (kind == SENSOR_PLOT_WAVES && suitable)
        notes << tr("Разделение точно для плоской волны вдоль заданного направления.",
                    "The separation is exact for a plane wave along the given direction.");
    if (kind == SENSOR_PLOT_LINE_ENERGY && suitable)
        notes << tr("Плюс — поток вправо от направления линии (для линии снизу вверх — вдоль +X). «К единице» — в процентах падающей энергии.",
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
        row(tr("x; y, мм", "x; y, mm"), false, [](I s, R) { return text(s.data->places[0].x * 1e3) + QStringLiteral("; ") + text(s.data->places[0].y * 1e3); });
        row(tr("Приход волны, нс", "Wave arrival, ns"), false, [&](I, R r) { return ns(r.e.arrival); });
        row(tr("Пик |E|, В/м", "Peak |E|, V/m"), false, [](I, R r) { return text(r.e.peak); });
        row(tr("его время, нс", "its time, ns"), false, [&](I, R r) { return ns(r.e.peakTime); });
        row(tr("Пик |H|, А/м", "Peak |H|, A/m"), false, [](I, R r) { return text(r.h.peak); });
        row(tr("его время, нс", "its time, ns"), false, [&](I, R r) { return ns(r.h.peakTime); });
        row(tr("Пик |S|, Вт/м²", "Peak |S|, W/m²"), false, [](I, R r) { return text(r.s.peak); });
        row(tr("его время, нс", "its time, ns"), false, [&](I, R r) { return ns(r.s.peakTime); });
        row(tr("|E|/|H| в пиках, Ом", "|E|/|H| at peaks, ohm"), false, [](I, R r) { return text(r.e.top / r.h.top, 4); });
        row(tr("Энергия, Дж/м²", "Energy, J/m²"), false, [](I, R r) { return text(r.energy); });
        row(tr("Поток направлен, град", "Flow direction, deg"), false, [](I, R r) { return degrees(r.flow); });
        row(tr("Поляризация E, град", "Polarisation of E, deg"), false, [](I s, R r) { return s.data->xKernel ? degrees(r.axis) : tr("вдоль z", "along z"); });
        row(tr("Длительность (0,5), нс", "Width (0.5), ns"), false, [&](I, R r) { return ns(r.e.width); });
        row(tr("Фронт 10–90 %, нс", "Rise 10-90 %, ns"), false, [&](I, R r) { return ns(r.e.rise); });
        row(tr("Средняя частота, ГГц", "Mean frequency, GHz"), false, [](I, R r) { return text(r.e.centre * 1e-9); });
        row(tr("Полоса −10 дБ, ГГц", "Band -10 dB, GHz"), false, [](I, R r) {
            return (std::isnan(r.e.low) ? QStringLiteral("0") : text(r.e.low * 1e-9, 4)) + QStringLiteral(" … ") + text(r.e.high * 1e-9, 4);
        });
        row(tr("Задержка от входа, нс", "Delay from input, ns"), false, [&](I, R r) { return ns(r.shape.delay); });
        row(tr("Верность формы входу", "Shape fidelity to input"), false, [](I, R r) { return text(r.shape.fidelity, 4); });
        row(tr("Верность производной входа", "Fidelity to input derivative"), false, [](I, R r) { return text(r.slope.fidelity, 4); });
        row(tr("Энергия после импульса, %", "Energy after the pulse, %"), false, [](I, R r) { return text(100 * r.e.tail, 3); });
        row(tr("Остаток в конце записи, дБ", "Left at the end, dB"), false, [](I, R r) { return text(20 * std::log10(r.e.left), 3); });
        const auto power = [](I s, R r) { return times(s.data->column[0], r.factor * r.factor); };
        row(tr("Линия: пик мощности, Вт/м", "Line: peak power, W/m"), true, [&](I s, R r) { return text(largest(power(s, r))); });
        row(tr("Линия: энергия, Дж/м", "Line: energy, J/m"), true, [&](I s, R r) { return text(tmcsens::accumulate(power(s, r), s.data->dt).back()); });
        row(tr("Линия: доля падающей, %", "Line: share of incident, %"), true, [&](I s, R r) {
            double in = 0;
            for (const double v : r.input)
                in += v * v * s.data->dt;
            return text(in > 0 ? 100 * tmcsens::accumulate(power(s, r), s.data->dt).back() / in : NAN, 4);
        });
    } else if (mode == 1) {
        head << tr("Датчик", "Sensor") << tr("Время, нс", "Time, ns") << tr("Уровень, дБ", "Level, dB") << tr("После первого, нс", "After the first, ns")
             << tr("Путь длиннее на, мм", "Path longer by, mm");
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
        head << tr("Датчики", "Sensors") << tr("Расстояние, мм", "Distance, mm") << tr("Задержка, нс", "Delay, ns") << tr("Скорость, доли c", "Speed, of c")
             << tr("Уровень, дБ", "Level, dB") << tr("Верность формы", "Shape fidelity");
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
            rows << QStringList{tr("Отметьте два датчика", "Check two sensors")};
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
        c.color = curveColor(int(v.size()));
        c.t = s.data->t;
        c.u = ready(i).main;
        v.push_back(c);
    }
    return v;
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
