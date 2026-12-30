/// @file sensorcharts.cpp
/// @brief Построители графиков датчиков; расчёт — sensortools, общий с Qt6-версией.
#include "stdafx.h"
#include "sensorcharts.h"

#include "chartdata.h"
#include "lobetools.h"
#include "spectrumtools.h"

namespace tmcchart {


using SensorKind = tmcsens::Kind;

namespace {

constexpr double kNs = 1e9, kLight = 299792458.0;
constexpr int kLines = 1201;

double period(const tmcsens::Pulse &p, double freq)
{
    const double f = freq > 0 ? freq : p.centre;
    return f > 0 ? 1 / f : 0;
}

/// Поле датчика и его величины.
struct Ready
{
    tmcsens::Field field;
    Values main, h, input;
    tmcsens::Pulse e, m;
    double axis = kNone, flow = kNone, energy = kNone, peakS = 0, factor = 1;
    tmcsens::Match shape, slope;
};

Ready ready(const SensorItem &item, double amplitude)
{
    const tmcsens::Sensor &s = *item.data;
    Ready r;
    r.factor = amplitudeFactor(amplitude, item.run->peak);
    if (item.run->source >= 0 && !s.t.empty())
        r.input = scaled(tmcsens::resample(item.run->ports.t, item.run->ports.port[size_t(item.run->source)].up, 0, s.dt, size_t(qMax(2.0, s.t.back() / s.dt + 1))), r.factor);
    if (s.kind != SensorKind::Point || s.t.empty())
        return r;
    r.field = tmcsens::field(s, r.factor);
    const tmcsens::Field &f = r.field;
    r.main = s.xKernel ? tmcsens::principal(f.ex, f.ey, &r.axis, &f.hz) : f.ez;
    r.h = s.xKernel ? f.hz : tmcsens::principal(f.hx, f.hy, nullptr, &f.ez);
    r.e = tmcsens::pulse(f.t, r.main, s.dt);
    r.m = tmcsens::pulse(f.t, r.h, s.dt);
    r.peakS = largest(tmcsens::magnitude(f.sx, f.sy));
    r.flow = tmcsens::flowAngle(f, &r.energy);
    r.shape = tmcsens::match(f.t[0], r.main, 0, r.input, s.dt);
    r.slope = tmcsens::match(f.t[0], r.main, 0, tmcsens::derivative(r.input, s.dt), s.dt);
    return r;
}

enum Plot { E, H, S, ENVELOPE, SHAPE, FREQUENCY, ENERGY, IMPEDANCE, DIRECTION, WAVES, HODOGRAPH, SPECTRUM, DENSITY, PHASE, GAIN, GAIN_PHASE, DELAY, POWER, LINE_ENERGY, TIME_PHASE };

Chart sensorChart(SensorStore &store, Options &o)
{
    store.refresh();
    std::vector<SensorItem> items;
    QStringList labels{ tr("все точки", "all points") };
    for (const SensorItem &i : store.items())
        if (i.data->kind != SensorKind::Arc) {
            items.push_back(i);
            labels << i.label;
        }
    if (items.empty())
        return nothing(tr("Датчиков нет. Они задаются строками SENSOR и SENSOR_LINE раздела #OUTPUT; ядро пишет их в файлы «задание_имя.sns».",
                          "There are no sensors. They are set by SENSOR and SENSOR_LINE lines of the #OUTPUT section; the kernel writes them to task_name.sns files."));
    const int one = pick(o[0], labels) - 1, plot = o[1].index();
    const bool needLine = plot == POWER || plot == LINE_ENERGY, unit = o[2].index() == 1;
    std::vector<const SensorItem *> use;
    for (int i = 0; i < int(items.size()); ++i)
        if ((one < 0 || one == i) && (items[size_t(i)].data->kind == SensorKind::Line) == needLine)
            use.push_back(&items[size_t(i)]);
    if (use.empty())
        return nothing(needLine ? tr("Этот график — для датчика-линии (SENSOR_LINE).", "This plot is for a line sensor (SENSOR_LINE).")
                                : tr("Этот график — для датчика-точки (SENSOR).", "This plot is for a point sensor (SENSOR)."));
    std::vector<Ready> all;
    double top = o[4].value * 1e9, start = 0;
    bool waiting = false, medium = false;
    for (const SensorItem *i : use) {
        all.push_back(ready(*i, o[3].value));
        const Ready &r = all.back();
        waiting = waiting || i->data->t.empty();
        medium = medium || (i->data->xKernel && !needLine && !i->data->places[0].medium.IsVacuum());
        if (!(o[4].value > 0) && !r.main.empty())
            top = qMax(top, 1.2 * tmcspec::usefulLimit(tmcspec::cut(r.field.t, r.main, -INFINITY, INFINITY), 0.003));
    }
    Chart c;
    c.xName = timeName();
    const auto add = [&](const QString &name, const Values &x, const Values &y, double jump = 0) {
        c.series.push_back(line(name, color(int(c.series.size())), x, y));
        if (jump > 0) breakJumps(c.series.back(), jump);
    };
    bool noInput = false;
    for (size_t q = 0; q < use.size(); ++q) {
        const tmcsens::Sensor &s = *use[q]->data;
        const Ready &r = all[q];
        const tmcsens::Field &f = r.field;
        const QString n = use[q]->label;
        if (s.t.empty())
            continue;
        const Values t = scaled(s.t, kNs);
        const auto norm = [&](const Values &v, double most) { return unit && most > 0 ? scaled(v, 1 / most) : v; };
        switch (plot) {
        case E: case H: case S: {
            const QString name = plot == E ? "E" : plot == H ? "H" : "S";
            const Values &x = plot == E ? f.ex : plot == H ? f.hx : f.sx, &y = plot == E ? f.ey : plot == H ? f.hy : f.sy, &z = plot == E ? f.ez : f.hz;
            const bool single = plot == E ? !s.xKernel : plot == H && s.xKernel;
            if (single) {
                add(n + QString(": ") + name + QString("z"), t, norm(z, largest(z)));
            } else {
                const Values whole = tmcsens::magnitude(x, y);
                add(n + QString(": ") + name + QString("x"), t, norm(x, largest(whole)));
                add(n + QString(": ") + name + QString("y"), t, norm(y, largest(whole)));
                if (use.size() == 1) add(n + QString(": |") + name + QString("|"), t, norm(whole, largest(whole)));
            }
            c.yName = plot == E ? tr("E, В/м", "E, V/m") : plot == H ? tr("H, А/м", "H, A/m") : tr("S, Вт/м²", "S, W/m²");
            break;
        }
        case ENVELOPE: {
            const Values e = tmcsens::envelope(r.main);
            add(n, t, norm(e, largest(e)));
            c.yName = tr("Огибающая E, В/м", "Envelope of E, V/m");
            break;
        }
        case TIME_PHASE:
            add(n, t, tmcsens::instantPhase(r.main), 180);
            c.yName = tr("Фаза E, град (0 — на гребне)", "Phase of E, deg (0 at the crest)");
            break;
        case SHAPE: {
            const double most = largest(r.main), in = largest(r.input), shift = std::isnan(r.shape.delay) ? 0 : r.shape.delay;
            noInput = noInput || !(in > 0);
            if (c.series.empty() && in > 0) {
                Values x(r.input.size());
                for (size_t k = 0; k < x.size(); ++k) x[k] = double(k) * s.dt * kNs;
                add(tr("вход", "input"), x, scaled(r.input, 1 / in));
            }
            Values x = t;
            for (double &v : x) v -= shift * kNs;
            add(QString("%1 (%2)").arg(n, number(r.shape.fidelity, 4)), x, scaled(r.main, most > 0 ? (r.shape.inverted ? -1 : 1) / most : 0));
            c.yName = tr("Сигнал в долях наибольшего", "Signal relative to its peak");
            break;
        }
        case FREQUENCY:
            add(n, t, scaled(tmcsens::instantFrequency(r.main, s.dt), 1e-9));
            c.yName = tr("Мгновенная частота, ГГц", "Instantaneous frequency, GHz");
            break;
        case ENERGY:
            add(n, t, tmcsens::magnitude(tmcsens::accumulate(f.sx, s.dt), tmcsens::accumulate(f.sy, s.dt)));
            c.yName = tr("Энергия через площадку, Дж/м²", "Energy density passed, J/m²");
            break;
        case IMPEDANCE: {
            const Values a = tmcsens::envelope(r.main), b = tmcsens::envelope(r.h);
            const double am = largest(a), bm = largest(b);
            Values z(a.size(), kNone);
            for (size_t k = 0; k < z.size(); ++k) if (a[k] > 0.03 * am && b[k] > 0.03 * bm) z[k] = a[k] / b[k];
            add(n, t, z);
            c.yName = tr("|E|/|H| по огибающим, Ом", "|E|/|H| by envelopes, ohm");
            break;
        }
        case DIRECTION: {
            const double T = period(r.e, s.freq);
            const Values x = tmcsens::smooth(f.sx, s.dt, T), y = tmcsens::smooth(f.sy, s.dt, T), m = tmcsens::magnitude(x, y);
            Values a(m.size(), kNone);
            for (size_t k = 0; k < a.size(); ++k) if (m[k] > 0.01 * largest(m)) a[k] = std::atan2(y[k], x[k]) * 180 / kPi;
            add(n, t, a, 180);
            c.yName = tr("Направление среднего потока, град от оси X", "Direction of mean flow, deg from X axis");
            break;
        }
        case WAVES: {
            Values forward, backward;
            tmcsens::split(f, std::isnan(r.flow) ? 0 : r.flow, forward, backward);
            add(QString("%1: %2°").arg(n, number(r.flow, 4)), t, forward);
            add(tr("%1: навстречу", "%1: opposite").arg(n), t, backward);
            c.yName = tr("E волны, В/м", "E of the wave, V/m");
            break;
        }
        case HODOGRAPH:
            add(n, s.xKernel ? f.ex : f.hx, s.xKernel ? f.ey : f.hy);
            c.xName = s.xKernel ? tr("Ex, В/м", "Ex, V/m") : tr("Hx, А/м", "Hx, A/m");
            c.yName = s.xKernel ? tr("Ey, В/м", "Ey, V/m") : tr("Hy, А/м", "Hy, A/m");
            break;
        case SPECTRUM: case DENSITY: case PHASE: case GAIN: case GAIN_PHASE: case DELAY: {
            c.xName = frequencyName();
            const tmcsens::Spectrum p = tmcsens::spectrum(f.t[0], r.main, s.dt, top, kLines);
            Values x(p.value.size()), y(p.value.size(), kNone);
            double most = 0;
            for (size_t k = 0; k < x.size(); ++k) { x[k] = double(k) * p.df * 1e-9; most = qMax(most, std::abs(p.value[k])); }
            if (plot == SPECTRUM) {
                for (size_t k = 0; k < y.size(); ++k) y[k] = decibels(std::abs(p.value[k]) / (unit ? most : 1));
                start = c.series.empty() ? decibels(unit ? 1 : most) : qMax(start, decibels(unit ? 1 : most));
                c.yName = unit ? tr("Спектр E, дБ от максимума", "Spectrum of E, dB from the peak") : tr("Спектр E, дБ от 1 В/м/Гц", "Spectrum of E, dB re 1 V/m/Hz");
            } else if (plot == DENSITY) {
                for (size_t k = 0; k < y.size(); ++k) y[k] = 2 * std::norm(p.value[k]) / f.impedance;
                y = norm(y, largest(y));
                c.yName = tr("Плотность энергии, Дж/м²/Гц", "Energy density, J/m²/Hz");
            } else if (plot == PHASE) {
                for (size_t k = 0; k < y.size(); ++k) if (std::abs(p.value[k]) > 0.01 * most) y[k] = std::arg(p.value[k]) * 180 / kPi;
                c.yName = tr("Фаза E от t = 0, град", "Phase of E from t = 0, deg");
            } else {
                noInput = noInput || !(largest(r.input) > 0);
                const tmcsens::Transfer h = tmcsens::transfer(p, tmcsens::spectrum(0, r.input, s.dt, top, kLines));
                if (!h.gain.empty()) y = plot == GAIN ? h.gain : plot == GAIN_PHASE ? h.phase : scaled(h.delay, kNs);
                c.yName = plot == GAIN ? tr("E / вход, дБ (В/м на корень из Вт/м)", "E / input, dB (V/m per square root of W/m)")
                          : plot == GAIN_PHASE ? tr("Фаза E / вход, град", "Phase of E / input, deg") : tr("Групповое время, нс", "Group delay, ns");
            }
            add(n, x, y, plot == PHASE ? 180 : 0);
            break;
        }
        case POWER: {
            const Values p = scaled(s.column[0], r.factor * r.factor);
            add(n, t, norm(p, largest(p)));
            if (s.freq > 0) add(tr("%1: среднее за период", "%1: mean over a period").arg(n), t, norm(tmcsens::smooth(p, s.dt, 1 / s.freq), largest(p)));
            c.yName = tr("Мощность через линию, Вт/м", "Power through the line, W/m");
            break;
        }
        default: {
            double in = 0;
            for (const double v : r.input) in += v * v * s.dt;
            const bool share = unit && in > 0;
            const Values p = tmcsens::accumulate(scaled(s.column[0], r.factor * r.factor), s.dt);
            add(n, t, share ? scaled(p, 100 / in) : p);
            c.yName = share ? tr("Прошедшая энергия, % падающей", "Energy passed, % of incident") : tr("Прошедшая энергия, Дж/м", "Energy passed, J/m");
        }
        }
    }
    if (plot == SPECTRUM) { c.yLo = start - 80; c.yHi = start + 3; }

    c.header << tr("Величина", "Quantity");
    for (const SensorItem *i : use) c.header << i->label;
    const auto row = [&](const QString &name, const std::function<QString(size_t)> &v) {
        QStringList r{ name };
        for (size_t q = 0; q < use.size(); ++q) r << (use[q]->data->t.empty() ? QString("-") : v(q));
        c.rows << r;
    };
    const auto ns = [](double v) { return number(v * kNs); };
    if (needLine) {
        const auto power = [&](size_t q) { return scaled(use[q]->data->column[0], all[q].factor * all[q].factor); };
        const auto total = [&](size_t q) { return tmcsens::accumulate(power(q), use[q]->data->dt).back(); };
        row(tr("Пик мощности, Вт/м", "Peak power, W/m"), [&](size_t q) { return number(largest(power(q))); });
        row(tr("Энергия, Дж/м", "Energy, J/m"), [&](size_t q) { return number(total(q)); });
        row(tr("Доля падающей, %", "Share of incident, %"), [&](size_t q) {
            double in = 0;
            for (const double v : all[q].input) in += v * v * use[q]->data->dt;
            return number(in > 0 ? 100 * total(q) / in : kNone, 4);
        });
        c.note = tr("Плюс — поток вправо от направления линии (для линии снизу вверх — вдоль +X).", "Plus is the flow to the right of the line direction (+X for a bottom-to-top line).");
    } else {
        row(tr("x; y, мм", "x; y, mm"), [&](size_t q) { return number(use[q]->data->places[0].x * 1e3) + QString("; ") + number(use[q]->data->places[0].y * 1e3); });
        row(tr("Приход волны, нс", "Wave arrival, ns"), [&](size_t q) { return ns(all[q].e.arrival); });
        row(tr("Пик |E|, В/м", "Peak |E|, V/m"), [&](size_t q) { return number(all[q].e.peak); });
        row(tr("Пик |H|, А/м", "Peak |H|, A/m"), [&](size_t q) { return number(all[q].m.peak); });
        row(tr("Пик |S|, Вт/м²", "Peak |S|, W/m²"), [&](size_t q) { return number(all[q].peakS); });
        row(tr("|E|/|H| в пиках, Ом", "|E|/|H| at peaks, ohm"), [&](size_t q) { return number(all[q].e.top / all[q].m.top, 4); });
        row(tr("Энергия, Дж/м²", "Energy, J/m²"), [&](size_t q) { return number(all[q].energy); });
        row(tr("Поток направлен, град", "Flow direction, deg"), [&](size_t q) { return number(std::round(all[q].flow * 1e6) * 1e-6, 4); });
        row(tr("Длительность на половине высоты, нс", "Duration at half height, ns"), [&](size_t q) { return ns(all[q].e.width); });
        row(tr("Фронт 10–90 %, нс", "Rise 10-90 %, ns"), [&](size_t q) { return ns(all[q].e.rise); });
        row(tr("Средняя частота, ГГц", "Mean frequency, GHz"), [&](size_t q) { return number(all[q].e.centre * 1e-9); });
        row(tr("Полоса -10 дБ, ГГц", "Band -10 dB, GHz"), [&](size_t q) { return (std::isnan(all[q].e.low) ? QString("0") : number(all[q].e.low * 1e-9, 4)) + QString(" … ") + number(all[q].e.high * 1e-9, 4); });
        row(tr("Задержка от входа, нс", "Delay from input, ns"), [&](size_t q) { return ns(all[q].shape.delay); });
        row(tr("Верность формы входу", "Shape fidelity to input"), [&](size_t q) { return number(all[q].shape.fidelity, 4); });
        row(tr("Верность производной входа", "Fidelity to input derivative"), [&](size_t q) { return number(all[q].slope.fidelity, 4); });
        row(tr("Энергия после импульса, %", "Energy after the pulse, %"), [&](size_t q) { return number(100 * all[q].e.tail, 3); });
        for (size_t q = 1; q < use.size(); ++q) {
            const tmcsens::Sensor &a = *use[0]->data, &b = *use[q]->data;
            if (a.t.empty() || b.t.empty() || std::fabs(a.dt / b.dt - 1) > 1e-9) continue;
            const tmcsens::Match m = tmcsens::match(b.t[0], all[q].main, a.t[0], all[0].main, a.dt);
            const double d = std::hypot(b.places[0].x - a.places[0].x, b.places[0].y - a.places[0].y);
            c.rows << QStringList{ use[0]->label + QString(" → ") + use[q]->label, tr("задержка, нс: ", "delay, ns: ") + ns(m.delay),
                                   tr("скорость, доли c: ", "speed, of c: ") + number(m.delay != 0 ? d / std::fabs(m.delay) / kLight : kNone, 4) };
        }
    }
    if (waiting) c.note += tr(" До датчика волна ещё не дошла: запись начинается с её приходом.", " The wave has not reached the sensor yet: recording starts when it arrives.");
    if (noInput) c.note += tr(" В файле сигналов нет падающей волны: сравнить не с чем.", " The signal file has no incident wave to compare with.");
    if (medium) c.note += tr(" Датчик X-ядра стоит в среде: поток энергии верен, а E и H по отдельности — предварительные.", " An X-kernel sensor is inside a medium: the energy flow is right, E and H taken separately are preliminary.");
    if (plot == SHAPE) c.note += tr(" Импульсы совмещены по задержке; в скобках — верность формы: 1 — форма входа сохранена.", " The pulses are aligned by delay; in brackets - shape fidelity: 1 means the input shape is kept.");
    return c;
}

Values relative(const Values &v, bool energy)
{
    const double most = largest(v);
    Values r;
    for (const double x : v) r.push_back(most > 0 ? (energy ? std::sqrt(x / most) : x / most) : 0);
    return r;
}

Chart arcChart(SensorStore &store, Options &o)
{
    store.refresh();
    std::vector<SensorItem> items;
    QStringList labels;
    for (const SensorItem &i : store.items())
        if (i.data->kind == SensorKind::Arc) { items.push_back(i); labels << i.label; }
    const int at = pick(o[0], labels);
    if (at < 0)
        return nothing(tr("Дуг датчиков нет. Дуга задаётся строкой SENSOR_ARC раздела #OUTPUT; ядро пишет её в файл «задание_имя.sns».",
                          "There are no sensor arcs. An arc is set by a SENSOR_ARC line of the #OUTPUT section; the kernel writes it to a task_name.sns file."));
    const tmcsens::Sensor &s = *items[size_t(at)].data;
    const double k = amplitudeFactor(o[2].value, items[size_t(at)].run->peak);
    const tmcsens::ArcProfile a = tmcsens::arcProfile(s, k);
    if (a.best < 0)
        return nothing(tr("До дуги волна ещё не дошла: запись начинается с её приходом.", "The wave has not reached the arc yet: recording starts when it arrives."));
    const int view = o[1].index();
    const double depth = o[3].value > 0 ? o[3].value : 40, freq = o[4].value > 0 ? o[4].value * 1e9 : s.freq;
    const QString field = s.xKernel ? "Z0·Hz" : "Ez";
    const std::vector<Complex> front = freq > 0 ? tmcsens::patternAt(s, a, freq) : std::vector<Complex>();
    Values pattern;
    for (const Complex &v : front) pattern.push_back(std::abs(v));
    Chart c;
    c.xName = angleName();
    const auto one = [&](const QString &name, const Values &y) { c.series.push_back(line(name, color(int(c.series.size())), a.angle, y)); c.yName = name; };
    switch (view) {
    case 0:
    case 1: {
        QStringList rings;
        for (int i = 1; i <= 4; ++i) rings << number(-depth * (4 - i) / 4, 4) + tr(" дБ", " dB");
        polarGrid(c, rings);
        const auto round = [&](const QString &name, Values v) {
            for (double &x : v) x = x > 0 ? qMax(0.0, 1 + 20 * std::log10(x) / depth) : 0;
            c.series.push_back(polar(name, color(view == 1 ? 0 : int(c.series.size()) % 2), a.angle, v));
        };
        if (view == 0) {
            round(tr("пик |E|", "peak |E|"), relative(a.peak, false));
            c.series.back().color = color(0);
            round(tr("энергия", "energy"), relative(a.energy, true));
            c.series.back().color = color(1);
        } else if (!pattern.empty()) {
            round(tr("%1 ГГц", "%1 GHz").arg(number(freq * 1e-9)), relative(pattern, false));
        }
        break;
    }
    case 2: one(tr("Пик ", "Peak ") + field + tr(", В/м", ", V/m"), a.peak); break;
    case 3: one(tr("Плотность энергии, Дж/м²", "Energy density, J/m²"), a.energy); break;
    case 4: one(tr("Длительность по полувысоте огибающей, нс", "Width at half the envelope peak, ns"), scaled(a.width, kNs)); break;
    case 5: one(tr("Приход волны, нс", "Wave arrival, ns"), scaled(a.arrival, kNs)); break;
    case 6: one(tr("Средняя частота энергии, ГГц", "Mean frequency of energy, GHz"), scaled(a.centre, 1e-9)); break;
    case 7: one(tr("Сходство формы с направлением максимума", "Shape likeness to the direction of maximum"), a.fidelity); break;
    default: {
        tmcsens::Grid g;
        if (view == 8) {
            g = tmcsens::timeAngle(s, a, k, tmcsens::Show::Decibels, s.t.front(), s.t.back(), 900);
            g.y0 *= kNs;
            g.dy *= kNs;
            c.yName = timeName();
        } else {
            const double upper = qMin(0.5 / s.dt, 1.2 * tmcspec::usefulLimit(tmcspec::cut(s.t, s.column[size_t(a.index[size_t(a.best)])], -INFINITY, INFINITY), 0.01));
            g = tmcsens::frequencyAngle(s, a, upper, 400);
            g.y0 *= 1e-9;
            g.dy *= 1e-9;
            c.yName = frequencyName();
        }
        c.map = { g.nx, g.ny, g.x0, g.dx, g.y0, g.dy, g.v, 0, 1, tr("дБ", "dB") };
        range(c.map, depth);
    }
    }
    c.header = { tr("Диаграмма", "Pattern"), tr("Направление, град", "Direction, deg"), tr("Ширина -3 дБ, град", "Width -3 dB, deg"), tr("Боковой, дБ", "Side lobe, dB"), tr("его угол, град", "its angle, deg") };
    const auto lobe = [&](const QString &name, const Values &v) {
        const tmclobe::Report r = v.empty() ? tmclobe::Report() : tmclobe::analyse(a.angle, v, -3);
        if (r.main.empty()) return;
        const tmclobe::Lobe &m = r.main[0];
        c.rows << QStringList{ name, number(m.angle, 4), QString(m.openLow || m.openHigh ? "> " : "") + number(m.high - m.low, 4), r.hasSide ? number(r.side.level, 4) : QString("-"), r.hasSide ? number(r.side.angle, 4) : QString("-") };
    };
    lobe(tr("Пик |E|", "Peak |E|"), a.peak);
    lobe(tr("Энергия", "Energy"), relative(a.energy, true));
    lobe(tr("На %1 ГГц", "At %1 GHz").arg(number(freq * 1e-9)), pattern);
    if (s.xKernel) c.note = tr("X-ядро на дуге пишет Hz; показано Z0·Hz — E бегущей волны. ", "The X kernel writes Hz on an arc; Z0·Hz, E of a travelling wave, is shown. ");
    const tmcsens::Centre centre = tmcsens::phaseCentre(s, a, front, freq);
    if (centre.found)
        c.note += tr("Фазовый центр на %1 ГГц: x = %2, y = %3 мм (отклонение фронта от окружности %4 мм).", "Phase centre at %1 GHz: x = %2, y = %3 mm (deviation of the front from a circle %4 mm).")
                      .arg(number(freq * 1e-9), number(centre.x * 1e3, 4), number(centre.y * 1e3, 4), number(centre.error * 1e3, 2));
    return c;
}

} // namespace

tmcchart::Kind sensorKind(int id, const std::function<QStringList()> &files)
{
    const auto store = std::make_shared<SensorStore>(files);
    tmcchart::Kind k;
    k.id = id;
    k.title = tr("Датчики поля: точки и линии", "Field sensors: points and lines");
    k.options = { choice(tr("Датчик:", "Sensor:"), { "-" }),
                  choice(tr("График:", "Plot:"),
                         { tr("E(t) — электрическое поле", "E(t) - electric field"), tr("H(t) — магнитное поле", "H(t) - magnetic field"), tr("S(t) — вектор Пойнтинга", "S(t) - Poynting vector"),
                           tr("Амплитуда E от времени (огибающая)", "Amplitude of E against time (envelope)"), tr("Форма импульса рядом со входом", "Pulse shape against the input"),
                           tr("Мгновенная частота", "Instantaneous frequency"), tr("Накопленная энергия", "Accumulated energy"), tr("Волновое сопротивление |E|/|H|", "Wave impedance |E|/|H|"),
                           tr("Направление потока энергии", "Direction of energy flow"), tr("Волны вдоль потока и навстречу", "Waves along the flow and back"), tr("Годограф вектора поля", "Hodograph of the field vector"),
                           tr("Спектр E, дБ", "Spectrum of E, dB"), tr("Спектральная плотность энергии", "Energy spectral density"), tr("Фаза спектра E", "Phase of the spectrum of E"),
                           tr("Передаточная функция «датчик / вход», дБ", "Transfer function sensor / input, dB"), tr("Фаза передаточной функции", "Phase of the transfer function"), tr("Групповое время", "Group delay"),
                           tr("Линия: мощность P(t)", "Line: power P(t)"), tr("Линия: прошедшая энергия", "Line: energy passed"), tr("Фаза E от времени", "Phase of E against time") }, 0, "SensorPlot"),
                  choice(tr("Масштаб:", "Scale:"), { tr("значения", "values"), tr("к единице", "normalised") }), value(tr("Пик на входе (0 - как в расчёте):", "Input peak (0 - as calculated):"), 0, "SensorInput"),
                  value(tr("До, ГГц (0 - авто):", "Up to, GHz (0 - auto):"), 0) };
    k.build = [store](Options &o) { return sensorChart(*store, o); };
    k.stamp = [store] { return store->refresh(); };
    return k;
}

tmcchart::Kind arcKind(int id, const std::function<QStringList()> &files)
{
    const auto store = std::make_shared<SensorStore>(files);
    tmcchart::Kind k;
    k.id = id;
    k.title = tr("Датчики поля: дуга", "Field sensors: arc");
    k.options = { choice(tr("Дуга:", "Arc:"), { "-" }),
                  choice(tr("График:", "Plot:"), { tr("Пик и энергия по направлениям", "Peak and energy by direction"), tr("Диаграмма на частоте", "Pattern at a frequency"), tr("Пик поля от угла", "Peak field against angle"),
                                                   tr("Энергия от угла", "Energy against angle"), tr("Длительность от угла", "Duration against angle"), tr("Приход волны от угла", "Arrival against angle"),
                                                   tr("Средняя частота от угла", "Mean frequency against angle"), tr("Сходство формы от угла", "Shape likeness against angle"), tr("Карта: угол - время", "Map: angle - time"),
                                                   tr("Карта: угол - частота", "Map: angle - frequency") }, 0, "ArcPlot"),
                  value(tr("Пик на входе (0 - как в расчёте):", "Input peak (0 - as calculated):"), 0, "SensorInput"), value(tr("Глубина, дБ:", "Depth, dB:"), 40, "ArcDepth"),
                  value(tr("Частота, ГГц (0 - из задания):", "Frequency, GHz (0 - of the task):"), 0) };
    k.build = [store](Options &o) { return arcChart(*store, o); };
    k.stamp = [store] { return store->refresh(); };
    return k;
}

} // namespace tmcchart
