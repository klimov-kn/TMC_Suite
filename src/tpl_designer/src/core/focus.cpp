/// @file focus.cpp
/// @brief Реализация focus.h.
#include "focus.h"

#include "lang.h"
#include "emitter.h"
#include "sensortools.h"
#include "sigfile.h"

#include <QFile>

#include <algorithm>
#include <cmath>
#include <complex>

namespace tpl {

namespace {

constexpr double kLight = 299.792458;   ///< мм/нс
constexpr double kPi = 3.14159265358979323846;

const Port *portById(const Project &p, int id)
{
    for (const Port &q : p.ports)
        if (q.id == id)
            return &q;
    return nullptr;
}

/// Направление, в котором вход излучает.
QPointF portAxis(const Port &port)
{
    switch (port.side) {
    case PortSide::Left: return {1, 0};
    case PortSide::Right: return {-1, 0};
    case PortSide::Top: return {0, -1};
    default: return {0, 1};
    }
}

/// Начало сигнала: по нему сравнивается, какой вход излучает раньше.
double signalStart(const Signal &s, double freq)
{
    if (s.source == SignalSource::File)
        return s.wave.kind == Waveform::Table && !s.wave.points.isEmpty() ? s.wave.points.first().x() : s.wave.start;
    return s.shape == SignalShape::Gaussian || s.shape == SignalShape::Smooth ? s.center : freq > 0 ? s.phase / (2 * kPi * freq) : 0;
}

double &signalAmplitude(Signal &s)
{
    return s.source == SignalSource::File ? s.wave.amplitude : s.amplitude;
}

/// Дополняет задержки до неотрицательных: самый далёкий вход излучает сразу.
QVector<double> latestFirst(QVector<double> way)
{
    if (way.isEmpty())
        return way;
    const double most = *std::max_element(way.begin(), way.end());
    for (double &v : way)
        v = most - v;
    return way;
}

/// Значение между отсчётами: многочлен третьей степени по четырём соседним.
double between(const std::vector<double> &u, double at)
{
    const double base = std::floor(at);
    const auto v = [&](double i) { return i >= 0 && i < double(u.size()) ? u[size_t(i)] : 0.0; };
    const double s = at - base, a = v(base - 1), b = v(base), c = v(base + 1), d = v(base + 2);
    return b + s * ((c - a) / 2 + s * (a - 2.5 * b + 2 * c - d / 2 + s * ((d - a) / 2 + 1.5 * (b - c))));
}

/// Взаимная корреляция при сдвиге `shift` отсчётов: Σ u(t + shift)·v(t).
double correlation(const FocusWave &u, const FocusWave &v, int shift)
{
    double sum = 0;
    const auto add = [&](const std::vector<double> &x, const std::vector<double> &y) {
        const int from = std::max(0, -shift), to = std::min(int(y.size()), int(x.size()) - shift);
        for (int i = from; i < to; ++i)
            sum += x[size_t(i + shift)] * y[size_t(i)];
    };
    add(u.a, v.a);
    add(u.b, v.b);
    return sum;
}

} // namespace

QVector<int> focusPorts(const Project &p)
{
    QVector<int> out;
    for (const Port &q : p.ports)
        if (q.active)
            out << q.id;
    return out.isEmpty() ? p.exciters : out;
}

QPointF portCenter(const Project &p, const Port &port)
{
    const double plane = portPlane(port, p.box), middle = (port.from + port.to) / 2;
    return port.side == PortSide::Left || port.side == PortSide::Right ? QPointF(plane, middle) : QPointF(middle, plane);
}

Signal commonPulse(const Project &p, const QVector<int> &ports)
{
    const double freq = p.freqs.value(0);
    Signal out;
    bool first = true;
    double most = 0;
    for (int id : ports)
        if (const Port *q = portById(p, id)) {
            Signal s = q->signal;
            most = std::max(most, std::fabs(signalAmplitude(s)));
            if (first || signalStart(s, freq) < signalStart(out, freq))
                out = s;
            first = false;
        }
    if (most > 0)
        signalAmplitude(out) = std::copysign(most, signalAmplitude(out));
    return out;
}

QVector<double> pointDelays(const Project &p, const QVector<int> &ports, const QPointF &target, double lead)
{
    QVector<double> way;
    for (int id : ports) {
        const Port *q = portById(p, id);
        const QPointF d = q ? target - portCenter(p, *q) - lead * portAxis(*q) : QPointF();
        way << std::hypot(d.x(), d.y()) / kLight;
    }
    return latestFirst(way);
}

QVector<double> beamDelays(const Project &p, const QVector<int> &ports, double degrees, double lead)
{
    const double fi = degrees * kPi / 180;
    QVector<double> way;
    for (int id : ports) {
        const Port *q = portById(p, id);
        const QPointF c = q ? portCenter(p, *q) + lead * portAxis(*q) : QPointF();
        way << -(c.x() * std::cos(fi) + c.y() * std::sin(fi)) / kLight;
    }
    return latestFirst(way);
}

bool delaySignal(Signal *s, double tau, double freq)
{
    if (s->source == SignalSource::File) {
        s->wave.start += tau;
        for (QPointF &q : s->wave.points)
            q.rx() += tau;
        return true;
    }
    if (s->shape == SignalShape::Expression)
        return tau == 0;
    s->center += tau;
    if (s->shape == SignalShape::Smooth)
        return true;        // несущая привязана к вершине импульса и сдвигается вместе с ней
    s->phase = std::remainder(s->phase + 2 * kPi * freq * tau, 2 * kPi);
    return true;
}

QString applyDelays(Project *p, const QVector<int> &ports, const QVector<double> &delays, const QVector<double> &weights)
{
    const Signal base = commonPulse(*p, ports);
    if (base.source == SignalSource::Formula && base.shape != SignalShape::Gaussian && base.shape != SignalShape::Smooth)
        return tr("Складывать можно импульсы: выберите у входа плавный или гауссов импульс либо сигнал из файла.",
                  "Only pulses can be summed: choose a smooth or a Gaussian pulse or a signal from a file for the port.");
    Project out = *p;
    for (Port &q : out.ports) {
        const int k = int(ports.indexOf(q.id));
        if (k < 0)
            continue;
        const double tau = delays.value(k), w = weights.isEmpty() ? 1 : weights.value(k);
        if (!std::isfinite(tau) || tau < 0 || !std::isfinite(w))
            return tr("Задержка входа %1 не найдена.", "The delay of port %1 is not known.").arg(p->portOrdinal(q.id));
        q.signal = base;
        delaySignal(&q.signal, tau, p->freqs.value(0));
        signalAmplitude(q.signal) *= w;
        q.signal.file.clear();      // у каждого входа теперь свой файл сигнала
        q.active = true;
    }
    out.exciters.clear();           // входы излучают вместе, а не по очереди
    *p = out;
    return QString();
}

Project preliminaryProject(const Project &p, const QVector<int> &ports, QString *error)
{
    Project out = p;
    out.signalSteps.clear();
    out.signalStep = 0;
    *error = applyDelays(&out, ports, QVector<double>(ports.size(), 0.0));
    const auto fail = [&](const QString &text) {
        if (error->isEmpty())
            *error = text;
    };
    if (ports.size() < 2)
        fail(tr("Нужно не меньше двух активных входов.", "At least two active ports are needed."));
    if (p.freqs.size() != 1)
        fail(tr("В задании должна быть одна частота FREQ: импульс и так содержит всю полосу.",
                "The task must have one FREQ: the pulse already covers the whole band."));
    if (!p.variants.isEmpty() || p.sweep.active())
        fail(tr("Сложение импульсов не сочетается с вариантами геометрии и поворотом объекта.",
                "Pulse summation cannot be combined with geometry variants or object rotation."));
    for (Port &q : out.ports)
        q.active = false;
    out.exciters = ports;
    out.name = p.name + QStringLiteral("_pre");
    out.output = OutputSettings();
    out.output.signalFile = out.name;
    out.output.topology = false;
    out.output.sMatrix = false;
    out.chunking = Chunking();
    return out;
}

QString stepsTaskName(const Project &p)
{
    return p.signalSteps.isEmpty() ? p.name + QStringLiteral("_steps") : p.name;
}

QString stepName(const Project &p, const QString &sensor)
{
    return (p.signalSteps.isEmpty() || p.output.signalFile.isEmpty() ? p.name : p.output.signalFile) + QLatin1Char('_') + sensor;
}

Project stepsProject(const Project &p, const QVector<int> &ports, const QVector<FocusStep> &steps, const QVector<double> &weights, QString *error)
{
    Project out = p;
    out.name = stepsTaskName(p);
    out.output = OutputSettings();
    out.output.signalFile = stepName(p, QString()).chopped(1);
    out.output.sMatrix = false;
    out.output.topology = true;
    out.output.fields = OutputSettings::Fields::AllSteps;
    out.chunking = Chunking();
    out.signalSteps.clear();
    out.signalStep = 0;
    for (const FocusStep &s : steps) {
        const auto sensor = std::find_if(p.sensors.begin(), p.sensors.end(), [&](const Sensor &q) { return q.id == s.sensor; });
        if (sensor == p.sensors.end())
            continue;
        Project one = p;
        *error = applyDelays(&one, ports, s.delays, weights);
        if (!error->isEmpty())
            return p;
        SignalStep step;
        step.name = sensor->name;
        step.file = stepName(p, sensor->name);
        step.sensors << sensor->id;
        for (const Port &q : one.ports)
            step.signalOf[q.id] = q.signal;
        if (out.signalSteps.isEmpty()) {
            out.ports = one.ports;
            out.exciters.clear();
        }
        out.signalSteps << step;
    }
    // Датчики без своего шага в таком задании не нужны: общий датчик писался бы в каждом шаге.
    out.sensors.removeIf([&](const Sensor &q) { return out.signalStepOf(q.id) < 0; });
    return out;
}

QString stepsTask(const Project &p, const QVector<int> &ports, const QVector<FocusStep> &steps, const QVector<double> &weights,
                  QMap<QString, QByteArray> *files, QString *error)
{
    const Project out = stepsProject(p, ports, steps, weights, error);
    if (!error->isEmpty() || out.signalSteps.isEmpty())
        return QString();
    files->insert(signalCompanions(out));
    return emitMono(out);
}

QVector<SideBeam> sideBeams(const Project &p, const QVector<int> &ports, const QVector<double> &delays, const QVector<double> &weights,
                            const QPointF &target, double lead, double *main, double *spacing)
{
    QVector<SideBeam> out;
    QVector<QPointF> at;
    QPointF axis, centre;
    for (int id : ports)
        if (const Port *q = portById(p, id)) {
            if (!at.isEmpty() && portAxis(*q) != axis)
                return out;             // входы смотрят в разные стороны: это не решётка
            axis = portAxis(*q);
            at << portCenter(p, *q) + lead * axis;
            centre += at.last();
        }
    const Signal pulse = commonPulse(p, ports);
    const double freq = p.freqs.value(0);
    if (at.size() < 2 || at.size() != delays.size() || pulse.source != SignalSource::Formula
        || (pulse.shape != SignalShape::Gaussian && pulse.shape != SignalShape::Smooth)
        || pulse.duration <= 0 || freq <= 0)
        return out;
    centre /= double(at.size());
    double lo = INFINITY, hi = -INFINITY;
    for (const QPointF &q : at) {
        const double along = QPointF::dotProduct(q, QPointF(-axis.y(), axis.x()));
        lo = std::min(lo, along);
        hi = std::max(hi, along);
    }
    *spacing = (hi - lo) / double(at.size() - 1);
    const QPointF way = target - centre;
    const double radius = std::hypot(way.x(), way.y()), normal = std::atan2(axis.y(), axis.x()) * 180 / kPi;
    *main = std::atan2(way.y(), way.x()) * 180 / kPi;
    const auto envelope = [&](double t) {
        if (pulse.shape == SignalShape::Gaussian)
            return std::exp(-std::pow(t / pulse.duration, 2));
        return std::fabs(t) < pulse.duration / 2 ? 0.5 + 0.5 * std::cos(2 * kPi * t / pulse.duration) : 0.0;
    };
    const auto level = [&](double degrees) {
        const QPointF q = centre + radius * QPointF(std::cos(degrees * kPi / 180), std::sin(degrees * kPi / 180));
        QVector<double> t;
        for (int i = 0; i < at.size(); ++i)
            t << std::hypot(q.x() - at[i].x(), q.y() - at[i].y()) / kLight + delays[i];
        const auto [first, last] = std::minmax_element(t.cbegin(), t.cend());
        double most = 0;
        for (double s = *first - pulse.duration; s <= *last + pulse.duration; s += pulse.duration / 12) {
            std::complex<double> sum;
            for (int i = 0; i < t.size(); ++i)
                sum += weights.value(i, 1.0) * envelope(s - t[i]) * std::polar(1.0, -2 * kPi * freq * (t[i] - *first));
            most = std::max(most, std::abs(sum));
        }
        return most;
    };
    const double top = level(*main);
    if (!(top > 0))
        return out;
    QVector<double> v;
    for (int a = -80; a <= 80; ++a)
        v << level(normal + a) / top;
    for (int k = 1; k + 1 < v.size(); ++k) {
        const double a = normal + k - 80;
        if (v[k] >= v[k - 1] && v[k] > v[k + 1] && v[k] > 0.35 && std::fabs(std::remainder(a - *main, 360.0)) > 10)
            out << SideBeam{a, v[k]};
    }
    return out;
}

QString preliminaryFile(const Project &p, int port, const QString &sensor)
{
    return QStringLiteral("%1_pre_p%2_%3.sns").arg(p.name).arg(p.portOrdinal(port)).arg(sensor);
}

bool readFocusWave(const QString &path, FocusWave *w, double *end)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    tmcsens::Sensor s;
    const QByteArray all = f.readAll();
    s.feed(all.constData(), size_t(all.size()));
    if (!s.valid() || s.kind != tmcsens::Kind::Point || s.t.size() < 8)
        return false;
    const tmcsens::Field e = tmcsens::field(s);
    if (e.t.size() < 8)
        return false;
    w->t0 = e.t.front() * 1e9;
    w->dt = (e.t.back() - e.t.front()) / double(e.t.size() - 1) * 1e9;
    w->a = s.xKernel ? e.ex : e.ez;
    w->b = s.xKernel ? e.ey : std::vector<double>();
    w->plus = {};
    for (size_t i = 0; s.xKernel && i < e.t.size(); ++i)
        w->plus += QPointF(e.ex[i], e.ey[i]) * e.hz[i];
    if (end)
        *end = e.t.back() * 1e9;
    return true;
}

FocusTimes measuredDelays(const QVector<FocusWave> &waves, const QVector<double> &weights)
{
    FocusTimes out;
    const int n = int(waves.size());
    if (n == 0)
        return out;
    // Опорный импульс — самый сильный: у него наименьшая доля отражений.
    int best = 0;
    double most = -1;
    QVector<double> top;
    for (int i = 0; i < n; ++i) {
        const std::vector<double> env = tmcsens::envelope(focusValues(waves[i]));
        const auto it = std::max_element(env.begin(), env.end());
        top << (it == env.end() ? 0.0 : waves[i].t0 + double(it - env.begin()) * waves[i].dt);
        const double level = (it == env.end() ? 0 : *it) * std::fabs(weights.value(i, 1.0));
        if (level > most) {
            most = level;
            best = i;
        }
    }
    const FocusWave &ref = waves[best];
    // Огибающая ошибается меньше чем на период несущей: дальше искать не нужно.
    const std::vector<double> u = focusValues(ref);
    tmcsens::Values t(u.size());
    for (size_t i = 0; i < t.size(); ++i)
        t[i] = double(i) * ref.dt * 1e-9;
    const double centre = tmcsens::pulse(t, u, ref.dt * 1e-9).centre;
    const double period = centre > 0 ? std::min(1e9 / centre, 2.0) : 0.5;
    for (int i = 0; i < n; ++i) {
        const FocusWave &w = waves[i];
        // Грубый сдвиг — по огибающим, точный — по наибольшей корреляции рядом с ним. Несущая повторяется через
        // период, а не через полпериода с переворотом: берётся наибольшее, а не наибольшее по модулю.
        const int guess = int(std::lround((top[i] - top[best] - w.t0 + ref.t0) / w.dt));
        const int reach = std::max(8, int(std::lround(period / w.dt)));
        int at = guess;
        double value = -INFINITY;
        for (int k = guess - reach; k <= guess + reach; ++k) {
            const double c = correlation(w, ref, k);
            if (c > value) {
                value = c;
                at = k;
            }
        }
        // Доля шага — по параболе через три точки.
        const double l = correlation(w, ref, at - 1), r = correlation(w, ref, at + 1), bend = l - 2 * value + r;
        const double part = bend < 0 ? std::clamp(0.5 * (l - r) / bend, -0.5, 0.5) : 0;
        out.arrival << top[best] + (at + part) * w.dt + w.t0 - ref.t0;
    }
    out.delay = latestFirst(out.arrival);
    return out;
}

FocusWave superpose(const QVector<FocusWave> &waves, const QVector<double> &delays, const QVector<double> &weights)
{
    FocusWave out;
    if (waves.isEmpty())
        return out;
    // Запись датчика начинается с приходом волны, поэтому начала и концы у импульсов разные.
    out.dt = waves[0].dt;
    double from = INFINITY, to = -INFINITY;
    for (int i = 0; i < waves.size(); ++i) {
        from = std::min({from, waves[i].t0, waves[i].t0 + delays.value(i)});
        to = std::max(to, waves[i].t0 + double(waves[i].a.size()) * waves[i].dt);
    }
    out.t0 = from;
    const size_t n = size_t(std::max(1.0, std::round((to - from) / out.dt)));
    out.a.assign(n, 0);
    if (!waves[0].b.empty())
        out.b.assign(n, 0);
    for (int i = 0; i < waves.size(); ++i) {
        const FocusWave &w = waves[i];
        const double k = weights.value(i, 1.0);
        out.plus += std::fabs(k) * w.plus;
        for (size_t j = 0; j < n; ++j) {
            const double at = (out.t0 + double(j) * out.dt - delays.value(i) - w.t0) / w.dt;
            out.a[j] += k * between(w.a, at);
            if (!out.b.empty())
                out.b[j] += k * between(w.b, at);
        }
    }
    return out;
}

double focusPeak(const FocusWave &w, double *time)
{
    const auto at = [&](size_t i) { return w.b.empty() ? std::fabs(w.a[i]) : std::hypot(w.a[i], w.b[i]); };
    double most = 0, part = 0;
    size_t top = 0;
    for (size_t i = 0; i < w.a.size(); ++i)
        if (at(i) > most) {
            most = at(i);
            top = i;
        }
    // Вершина между отсчётами — парабола по трём точкам: иначе сумма могла бы превысить «предел».
    if (top > 0 && top + 1 < w.a.size()) {
        const double l = at(top - 1), r = at(top + 1), bend = l - 2 * most + r;
        if (bend < 0) {
            part = 0.5 * (l - r) / bend;
            most -= 0.25 * (l - r) * part;
        }
    }
    if (time)
        *time = w.t0 + (double(top) + part) * w.dt;
    return most;
}

std::vector<double> focusValues(const FocusWave &w)
{
    if (w.b.empty())
        return w.a;
    double axis = 0;
    std::vector<double> u = tmcsens::principal(w.a, w.b, &axis);
    axis = qDegreesToRadians(axis);
    if (std::cos(axis) * w.plus.x() + std::sin(axis) * w.plus.y() < 0)
        for (double &v : u)
            v = -v;
    return u;
}

} // namespace tpl
