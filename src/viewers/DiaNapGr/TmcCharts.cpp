/// @file TmcCharts.cpp
/// @brief Графики 5.2 программы TMC_DN: полярная ДН и лепестки, частота–угол, КНД, фаза, излучатели, ЭПР, дальний датчик.
/// Расчёт — в общих файлах viewers/common (*tools), те же, что в Qt6-версии.
#include "stdafx.h"
#include "TMCGROUT.h"
#include <tmcgrviw.h>
#include "..\\DiaNapr\\c2DArray.h"
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "TmcCharts.h"
#include "TmcFileCharts.h"
#include "echoseries.h"
#include "freqset.h"

#include "chartdata.h"
#include "echotools.h"
#include "fartools.h"
#include "lobetools.h"
#include "sensortools.h"
#include "spectrumtools.h"
#include "viewhook.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <cfloat>
#include <memory>

using namespace tmcchart;

extern volatile LONG g_lTmcDnCalcRunning;

namespace {

/// Рассчитанная диаграмма документа.
struct Pattern
{
    QString name;
    COLORREF color = 0;
    double freq = 0, top = 0, directivity = kNone;  ///< ГГц; |F| в максимуме; КНД в разах
    Values angle, modulus, phase;                   ///< градусы; доли максимума; градусы
    Values x, y, amplitude, excitation;             ///< излучатели
};

std::vector<Pattern> patterns(CTMCGROUTView *v)
{
    std::vector<Pattern> out;
    CTMCGROUTDoc *doc = v->GetDocument();
    if (g_lTmcDnCalcRunning != 0 || !doc->pcDirectionalPattern)
        return out;
    for (int i = 0; i < doc->grdoc.nGraph; ++i) {
        const auto &g = doc->grdoc.psGraph[i];
        c2DArray &a = doc->pcDirectionalPattern[i];
        if (!g.OutFlag || g.nPoint <= 0 || g.pcExpr || a.IsError())
            continue;
        Pattern d;
        d.name = curveName(doc->grdoc, i);
        d.color = onWhite(COLORREF(g.LineColor));
        d.freq = a.GetdFreqGHz();
        d.top = a.GetdMax();
        d.directivity = a.GetKnd() > FLT_MIN ? a.GetKnd() : kNone;
        for (int k = 0; k < a.GetnAngle(); ++k) {
            d.angle.push_back(a.GetdAngle(k) * 180 / kPi);
            d.modulus.push_back(a.GetdAmplitudeDiagrNapr(k));
            d.phase.push_back(a.GetdAmplitudeDiagrNapr(k) > 1e-9 ? a.GetdFazaDiagrNapr(k) : kNone);
        }
        for (int k = 0; k < a.GetnIzl(); ++k) {
            double x = 0, y = 0, amplitude = 0, phase = 0;
            a.GetIzl(k, &x, &y, &amplitude, &phase);
            d.x.push_back(x);
            d.y.push_back(y);
            d.amplitude.push_back(amplitude);
            d.excitation.push_back(phase);
        }
        out.push_back(d);
    }
    return out;
}
QString noPatterns() { return tr("Рассчитанных диаграмм нет.", "There are no calculated patterns."); }

QStringList lobeHeader() { return { tr("Главный лепесток, град", "Main lobe, deg"), tr("Ширина, град", "Width, deg"), tr("Границы, град", "Limits, deg"), tr("Боковой, дБ", "Side lobe, dB"), tr("Направление бокового, град", "Side lobe direction, deg") }; }
QStringList lobeCells(const tmclobe::Report &r)
{
    QStringList at, width, limits;
    for (const tmclobe::Lobe &l : r.main) {
        at << number(l.angle, 4);
        width << QString(l.openLow || l.openHigh ? "> " : "") + number(l.high - l.low, 4);
        limits << QString(l.openLow ? "< " : "") + number(l.low, 4) + QString(l.openHigh ? " … > " : " … ") + number(l.high, 4);
    }
    return { at.join("; "), width.join("; "), limits.join("; "), r.hasSide ? number(r.side.level, 4) : QString("-"), r.hasSide ? number(r.side.angle, 4) : QString("-") };
}

Chart polarPattern(CTMCGROUTView *v, Options &o)
{
    const std::vector<Pattern> all = patterns(v);
    if (all.empty())
        return nothing(noPatterns());
    const bool db = o[0].index() == 0;
    const double depth = o[1].value > 0 ? o[1].value : 40;
    Chart c;
    QStringList rings;
    for (int i = 1; i <= 4; ++i) rings << (db ? number(-depth * (4 - i) / 4, 4) + tr(" дБ", " dB") : number(i / 4.0));
    polarGrid(c, rings);
    c.xName = angleName();
    c.header << tr("Кривая", "Curve") << lobeHeader();
    for (const Pattern &p : all) {
        const double most = largest(p.modulus);
        Values r;
        for (const double m : p.modulus) r.push_back(!(most > 0) ? 0 : db ? qMax(0.0, 1 + 20 * std::log10(m / most + 1e-30) / depth) : m / most);
        c.series.push_back(polar(p.name, p.color, p.angle, r));
        QStringList row{ p.name };
        row << lobeCells(tmclobe::analyse(p.angle, p.modulus, o[2].value));
        c.rows << row;
    }
    c.note = tr("Каждая кривая отнесена к своему максимуму. 0° — ось X задания. Знаки < и > — луч обрезан краем диапазона углов.", "Each curve is normalized to its own maximum. 0° is the X axis of the task. The signs < and >: the beam is cut by the edge of the angle range.");
    return c;
}

double levelAt(const Pattern &a, double angle)
{
    const size_t n = a.angle.size();
    for (size_t i = 1; i < n; ++i) {
        const double p = a.angle[i - 1], q = a.angle[i];
        if ((angle - p) * (angle - q) <= 0 && p != q) return a.modulus[i - 1] + (angle - p) / (q - p) * (a.modulus[i] - a.modulus[i - 1]);
    }
    return kNone;
}

Chart byFrequency(CTMCGROUTView *v, Options &o)
{
    std::vector<Pattern> all = patterns(v);
    std::stable_sort(all.begin(), all.end(), [](const Pattern &a, const Pattern &b) { return a.freq < b.freq; });
    all.erase(std::unique(all.begin(), all.end(), [](const Pattern &a, const Pattern &b) { return std::fabs(a.freq - b.freq) <= 1e-9 * b.freq; }), all.end());
    if (all.size() < 2)
        return nothing(tr("Нужны диаграммы хотя бы двух частот: меню «Графики» → «Открыть все частоты…».", "Patterns of at least two frequencies are needed: menu Charts - Open all frequencies..."));
    const int view = o[0].index();
    double most = 0;
    for (const Pattern &p : all) most = qMax(most, largest(p.modulus) * p.top);
    const auto factor = [&](const Pattern &p) { return o[1].index() == 0 ? 1 / qMax(1e-300, largest(p.modulus)) : p.top / most; };
    Chart c;
    c.xName = frequencyName();
    Values f;
    for (const Pattern &p : all) f.push_back(p.freq);
    if (view == 0) {
        c.xName = angleName();
        c.yName = frequencyName();
        double lo = INFINITY, hi = -INFINITY, gap = INFINITY;
        size_t points = 2;
        for (size_t i = 0; i < all.size(); ++i) {
            for (const double a : all[i].angle) { lo = qMin(lo, a); hi = qMax(hi, a); }
            points = qMax(points, all[i].angle.size());
            if (i) gap = qMin(gap, all[i].freq - all[i - 1].freq);
        }
        const int nx = int(qMin(points, size_t(1441))), ny = qMax(2, qMin(801, int(std::lround((f.back() - f.front()) / gap)) + 1));
        c.map = { nx, ny, lo, (hi - lo) / (nx - 1), f.front(), (f.back() - f.front()) / (ny - 1), {}, 0, 1, tr("дБ", "dB") };
        for (int j = 0; j < ny; ++j) {
            const double at = c.map.y0 + c.map.dy * j;
            size_t best = 0;
            for (size_t i = 1; i < all.size(); ++i) if (std::fabs(all[i].freq - at) < std::fabs(all[best].freq - at)) best = i;
            const bool have = std::fabs(all[best].freq - at) <= 0.501 * qMax(gap, c.map.dy);
            for (int i = 0; i < nx; ++i) {
                const double m = have ? levelAt(all[best], qMin(hi, c.map.x0 + c.map.dx * i)) * factor(all[best]) : kNone;
                c.map.v.push_back(std::isfinite(m) ? float(20 * std::log10(m + 1e-12)) : std::numeric_limits<float>::quiet_NaN());
            }
        }
        range(c.map, o[2].value > 0 ? o[2].value : 40);
    } else if (view == 1) {
        c.yName = angleName();
        Values at, low, high, width;
        for (const Pattern &p : all) {
            const tmclobe::Report r = tmclobe::analyse(p.angle, p.modulus, o[3].value);
            const tmclobe::Lobe l = r.main.empty() ? tmclobe::Lobe() : r.main[0];
            const bool one = !r.main.empty();
            at.push_back(one ? l.angle : kNone);
            low.push_back(one && !l.openLow ? l.low : kNone);
            high.push_back(one && !l.openHigh ? l.high : kNone);
            width.push_back(one && !l.openLow && !l.openHigh ? l.high - l.low : kNone);
        }
        c.series = { line(tr("направление", "direction"), color(0), f, at), line(tr("край луча", "beam edge"), color(1), f, low), line(tr("другой край", "other edge"), color(1), f, high), line(tr("ширина", "width"), color(2), f, width) };
        c.series[1].dashed = c.series[2].dashed = true;
    } else if (view == 2) {
        c.yName = tr("КНД, дБ", "Directivity, dB");
        Values d;
        for (const Pattern &p : all) d.push_back(p.directivity > 0 ? 10 * std::log10(p.directivity) : kNone);
        c.series.push_back(line(tr("КНД", "directivity"), color(0), f, d));
        c.note = tr("КНД двумерной задачи: во сколько раз поток в главном направлении больше среднего по кругу. Размер антенны поперёк плоскости расчёта в него не входит.",
                    "Directivity of the two-dimensional problem: the flux in the main direction over the average around the circle. The antenna size across the calculation plane is not included.");
    } else {
        c.yName = tr("Уровень, дБ", "Level, dB");
        Values d;
        for (const Pattern &p : all) d.push_back(decibels(levelAt(p, o[4].value) * factor(p)));
        c.series.push_back(line(number(o[4].value) + QString("°"), color(0), f, d));
    }
    c.header << frequencyName() << lobeHeader() << tr("КНД, дБ", "Directivity, dB");
    for (const Pattern &p : all) {
        QStringList row{ number(p.freq, 6) };
        row << lobeCells(tmclobe::analyse(p.angle, p.modulus, o[3].value)) << (p.directivity > 0 ? number(10 * std::log10(p.directivity), 4) : QString("-"));
        c.rows << row;
    }
    return c;
}

Chart phasePattern(CTMCGROUTView *v, Options &o)
{
    const std::vector<Pattern> all = patterns(v);
    if (all.empty())
        return nothing(noPatterns());
    Chart c;
    c.xName = angleName();
    c.yName = tr("Фаза ДН, град", "Pattern phase, deg");
    bool coarse = false;
    for (const Pattern &p : all) {
        Values y = p.phase;
        for (double &q : y) q *= 180 / kPi;
        if (o[0].index()) { tmcphase::unwrap(y, 360); coarse = coarse || tmcphase::stepTooCoarse(y, 360); }
        else for (double &q : y) q = tmcphase::wrapSigned(q, 360);
        c.series.push_back(line(p.name, p.color, p.angle, y));
        if (!o[0].index()) breakJumps(c.series.back(), 180);
    }
    c.note = coarse ? tr("Сетка углов слишком редка для непрерывной фазы: сузьте диапазон углов.", "The angle grid is too coarse for the continuous phase: narrow the angle range.")
                    : tr("Фаза отсчитывается от начала координат файла решётки: перенос решётки меняет её.", "The phase refers to the coordinate origin of the array file: moving the array changes it.");
    return c;
}

Chart emitters(CTMCGROUTView *v, Options &o)
{
    const std::vector<Pattern> all = patterns(v);
    if (all.empty())
        return nothing(noPatterns());
    const int value = o[0].index(), axis = o[1].index();
    Chart c;
    c.xName = axis == 0 ? tr("Номер излучателя", "Emitter number") : axis == 1 ? tr("X, мм", "X, mm") : tr("Y, мм", "Y, mm");
    c.yName = value == 2 ? tr("Амплитуда", "Amplitude") : tr("Фаза, град", "Phase, deg");
    for (const Pattern &p : all) {
        // У излучателя с нулевой амплитудой фазы нет: в счёт фазы он не идёт.
        std::vector<size_t> on;
        const double least = value == 2 ? -1 : 1e-9 * largest(p.amplitude);
        for (size_t k = 0; k < p.amplitude.size(); ++k) if (p.amplitude[k] > least) on.push_back(k);
        Values x, y;
        for (const size_t k : on) y.push_back(value == 2 ? p.amplitude[k] : p.excitation[k]);
        if (value == 0) for (double &q : y) q = tmcphase::wrapSigned(q, 360);
        if (value == 1) tmcphase::unwrap(y, 360);
        for (const size_t k : on) x.push_back(axis == 0 ? double(k + 1) : axis == 1 ? p.x[k] : p.y[k]);
        c.series.push_back(line(p.name, p.color, x, y));
        c.series.back().dots = true;
    }
    return c;
}

// --- ЭПР -----------------------------------------------------------------------------------------

Chart echo(EchoSeries &series, Options &o)
{
    series.refresh();
    const int view = o[0].index();
    const bool db = o[1].index() == 0;
    const auto shown = [&](double s) { return db ? tmcecho::decibels(s) : s; };
    Values freqs, angles;
    for (const EchoTarget &t : series.targets()) {
        freqs.insert(freqs.end(), t.freq.begin(), t.freq.end());
        for (const double a : t.angle) if (!std::isnan(a)) angles.push_back(a);
    }
    std::sort(freqs.begin(), freqs.end());
    std::sort(angles.begin(), angles.end());
    angles.erase(std::unique(angles.begin(), angles.end()), angles.end());
    QStringList list{ tr("среднее по углам", "mean over angles") };
    for (const double a : angles) list << number(a) + QString("°");
    const int one = pick(o[4], list) - 1;
    Chart c;
    if (freqs.empty())
        return nothing(tr("Готовых расчётов пока нет.", "There are no finished calculations yet."));
    const double from = o[2].value > 0 ? o[2].value : freqs.front(), to = o[3].value > 0 ? o[3].value : freqs.back();
    struct Curve { QString name; Values x, sigma; };
    std::vector<Curve> curves;
    int unfinished = 0, unusable = 0;
    QStringList scenes;
    for (const EchoTarget &t : series.targets()) {
        Curve k;
        k.name = t.name;
        unfinished += t.unfinished;
        unusable += t.unusable;
        if (!scenes.contains(t.emptyName + QString(".t"))) scenes << t.emptyName + QString(".t");
        if (view != 1) {
            for (size_t i = 0; i < t.angle.size(); ++i)
                if (!std::isnan(t.angle[i])) { k.x.push_back(t.angle[i]); k.sigma.push_back(tmcecho::mean(t.freq, t.sigma[i], from - 5e-5, to + 5e-5)); }
        } else {
            for (size_t f = 0; f < t.freq.size(); ++f) {
                Values s, zero;
                for (size_t i = 0; i < t.angle.size(); ++i)
                    if (one < 0 || std::isnan(t.angle[i]) || t.angle[i] == angles[size_t(one)]) { s.push_back(t.sigma[i][f]); zero.push_back(0); }
                k.x.push_back(t.freq[f]);
                k.sigma.push_back(tmcecho::mean(zero, s, 0, 0));
            }
        }
        curves.push_back(k);
    }
    const QString unit = db ? tr("дБ·м", "dB·m") : tr("м", "m");
    double top = 0;
    for (const Curve &k : curves) for (const double s : k.sigma) if (s > top) top = s;
    const double depth = o[5].value > 0 ? o[5].value : 40, rim = db ? 5 * std::ceil(shown(top) / 5) : top;
    if (view == 2) {
        QStringList rings;
        for (int i = 1; i <= 4; ++i) rings << (db ? number(rim - depth * (4 - i) / 4, 4) : number(rim * i / 4, 3)) + QString(" ") + unit;
        polarGrid(c, rings);
        c.xName = angleName();
    } else {
        c.xName = view == 0 ? angleName() : frequencyName();
        c.yName = tr("Погонная ЭПР, ", "RCS per unit length, ") + unit;
    }
    c.header = { tr("Цель", "Target"), tr("Наибольшая, ", "Maximum, ") + unit, c.xName, tr("Ширина по -3 дБ, град", "Width at -3 dB, deg"), tr("Средняя, ", "Mean, ") + unit, tr("Наименьшая, ", "Minimum, ") + unit };
    for (size_t n = 0; n < curves.size(); ++n) {
        const Curve &k = curves[n];
        Values y, amplitude, good, x;
        for (size_t i = 0; i < k.x.size(); ++i) {
            const double s = k.sigma[i], q = shown(s);
            y.push_back(view == 2 ? qMax(0.0, db ? 1 + (q - rim) / depth : s / rim) : std::isfinite(q) ? q : kNone);
            if (std::isfinite(s)) { x.push_back(k.x[i]); good.push_back(s); amplitude.push_back(std::sqrt(s)); }
        }
        c.series.push_back(view == 2 ? polar(k.name, color(int(n)), k.x, y) : line(k.name, color(int(n)), k.x, y));
        if (good.empty()) continue;
        const size_t hi = size_t(std::max_element(good.begin(), good.end()) - good.begin());
        QString width = "-";
        if (view != 1)
            for (const tmclobe::Lobe &l : tmclobe::analyse(x, amplitude).main)
                if (l.low - 1e-6 <= x[hi] && x[hi] <= l.high + 1e-6) width = QString(l.openLow || l.openHigh ? "> " : "") + number(l.high - l.low, 4);
        c.rows << QStringList{ k.name, number(shown(good[hi]), 4), number(x[hi]), width, number(shown(tmcecho::mean(x, good, x.front(), x.back())), 4), number(shown(*std::min_element(good.begin(), good.end())), 4) };
    }
    c.note = tr("Погонная (двумерная) ЭПР назад, к источнику. Вычтена пустая сцена: %1. Угол — поворот объекта в задании.", "Backscattering RCS per unit length (two-dimensional). The empty scene is subtracted: %1. The angle is the rotation of the object in the task.").arg(scenes.join(", "));
    if (unfinished) c.note += tr(" Не показано файлов: %1 — запись не той же длины, что у пустой сцены.", " Files not shown: %1; the record length differs from the empty scene.").arg(unfinished);
    if (unusable) c.note += tr(" Не подошло файлов: %1 — другой вход или нет пустой сцены на этой частоте.", " Unsuitable files: %1; another port or no empty scene at this frequency.").arg(unusable);
    return c;
}

// --- дальний датчик ------------------------------------------------------------------------------

struct FarData
{
    std::vector<tmcfar::Array> arrays;
    tmcsens::Ports ports;
    double x = 0, y = 0;    ///< середина контура, м
};

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

Chart farField(const FarData &d, Options &o)
{
    const double r = o[0].value, fi = o[1].value * kPi / 180;
    const double *box = d.arrays.front().box;
    double reach = 0;
    for (const double x : { box[0], box[1] })
        for (const double y : { box[2], box[3] }) reach = qMax(reach, std::hypot(x - d.x, y - d.y));
    const double wave = 299792458.0 / d.arrays.front().freq;
    if (r < reach + wave)
        return nothing(tr("Датчик должен стоять за контуром ДН хотя бы на длину волны: расстояние не меньше %1 м. Ближе — обычный датчик в задании (SENSOR).",
                          "The sensor must be at least a wavelength outside the pattern contour: the distance is %1 m or more. Closer, use a sensor in the task (SENSOR).").arg(number(reach + wave, 4)));
    tmcfar::Job job;
    for (const tmcfar::Array &a : d.arrays) job.freq.push_back(a.freq);
    job.df = tmcfar::step(job.freq);
    job.pulse = o[4].index() == 1 ? tmcfar::Pulse::Gaussian : tmcfar::Pulse::AsCalculated;
    job.xKernel = o[5].index() == 1;
    const tmcsens::Port &port = d.ports.port[size_t(d.ports.source())];
    double from = o[2].value * 1e-9, to = o[3].value * 1e-9;
    if (to > from) to = tmcfar::windowEnd(from, to, 0, job.freq);
    else { from = 0; to = d.ports.t.back(); }
    job.window = to - from;
    for (const double f : job.freq) {
        job.incident.push_back(tmcfar::tone(d.ports.t, port.up, f, from, to));
        job.reflected.push_back(tmcfar::tone(d.ports.t, port.uo, f, from, to));
    }
    tmcfar::Far place;
    place.name = "far";
    place.xc = d.x;
    place.yc = d.y;
    place.r = r;
    place.angle = { o[1].value };
    std::vector<std::vector<Complex>> field;
    for (const tmcfar::Array &a : d.arrays) field.push_back({ tmcfar::fieldAt(a, d.x + r * std::cos(fi), d.y + r * std::sin(fi)) });
    const std::string text = tmcfar::sensorFile(job, place, field, qMax(0.0, (r - reach) / 299792458.0));
    tmcsens::Sensor s;
    s.feed(text.data(), text.size());
    if (!s.valid() || s.t.empty())
        return nothing(tr("На частотах файлов ДН падающей волны нет.", "There is no incident wave at the frequencies of the pattern files."));
    const tmcsens::Field f = tmcsens::field(s);
    const Values e = s.xKernel ? tmcsens::principal(f.ex, f.ey, nullptr, &f.hz) : f.ez;
    const tmcsens::Pulse p = tmcsens::pulse(f.t, e, s.dt);
    Chart c;
    if (o[6].index() == 0) {
        c.xName = timeName();
        c.yName = tr("E, В/м", "E, V/m");
        c.series = { line("E", color(0), scaled(f.t, 1e9), e), line(tr("огибающая", "envelope"), color(1), scaled(f.t, 1e9), tmcsens::envelope(e)) };
        c.series[1].dashed = true;
    } else {
        c.xName = frequencyName();
        c.yName = tr("Спектр E, дБ от 1 В/м/Гц", "Spectrum of E, dB re 1 V/m/Hz");
        const tmcsens::Spectrum q = tmcsens::spectrum(f.t[0], e, s.dt, 1.3 * job.freq.back(), 1201);
        Values x, y;
        for (size_t k = 0; k < q.value.size(); ++k) { x.push_back(double(k) * q.df * 1e-9); y.push_back(decibels(std::abs(q.value[k]))); }
        c.yHi = *std::max_element(y.begin(), y.end()) + 3;
        c.yLo = c.yHi - 83;
        c.series.push_back(line("E", color(0), x, y));
    }
    c.header = { tr("Приход, нс", "Arrival, ns"), tr("Пик |E|, В/м", "Peak |E|, V/m"), tr("Длительность, нс", "Duration, ns"), tr("Средняя частота, ГГц", "Mean frequency, GHz") };
    c.rows << QStringList{ number(p.arrival * 1e9), number(p.peak), number(p.width * 1e9), number(p.centre * 1e-9) };
    c.note = tr("Поле за пределами задания, по контуру ДН на %1 частотах (%2–%3 ГГц). Запись повторяется через %4 нс. Окно — то же, что у строки ДН задания; 0 и 0 — вся запись. Угол — от оси X, центр — середина контура.",
                "The field outside the task, from the pattern contour at %1 frequencies (%2-%3 GHz). The record repeats every %4 ns. The window is that of the pattern line of the task; 0 and 0 mean the whole record. The angle is from the X axis, the centre is the middle of the contour.")
                 .arg(QString::number(int(job.freq.size())), number(job.freq.front() * 1e-9), number(job.freq.back() * 1e-9), number(job.period() * 1e9, 4));
    return c;
}

QString askFile(const QString &title, const wchar_t *filter)
{
    wchar_t name[2048] = L"";
    OPENFILENAMEW o = { sizeof o };
    o.hwndOwner = AfxGetMainWnd()->GetSafeHwnd();
    o.lpstrTitle = title.w();
    o.lpstrFilter = filter;
    o.lpstrFile = name;
    o.nMaxFile = 2048;
    o.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    return ::GetOpenFileNameW(&o) ? QString(std::wstring(name)) : QString();
}
void warn(const QString &text) { ::MessageBoxW(AfxGetMainWnd()->GetSafeHwnd(), text.w(), L"TMC_DN", MB_OK | MB_ICONWARNING); }
const wchar_t *const kDat = L"PlanarRT (*MHz.dat)\0*MHz.dat\0";
const wchar_t *const kT = L"PlanarRT (*.t)\0*.t\0";

} // namespace

std::vector<Kind> TmcCharts(CTMCGROUTView *v)
{
    const auto of = [v](Chart (*f)(CTMCGROUTView *, Options &)) { return [v, f](Options &o) { return f(v, o); }; };
    const Option level = value(tr("Уровень ширины, дБ:", "Width level, dB:"), -3, "LobeLevel"), depth = value(tr("Глубина, дБ:", "Depth, dB:"), 40, "PolarRange");
    return {
        { 0, tr("Полярная диаграмма и лепестки", "Polar pattern and lobes"), { choice(tr("Радиус:", "Radius:"), { tr("дБ", "dB"), tr("доли максимума", "relative") }, 0, "PolarScale"), depth, level }, of(polarPattern) },
        { 1, tr("Диаграмма по частоте: карта, луч, КНД", "Pattern versus frequency: map, beam, directivity"),
          { choice(tr("Показать:", "Show:"), { tr("карта: угол - частота", "map: angle - frequency"), tr("направление и ширина луча", "beam direction and width"), tr("КНД", "directivity"), tr("уровень под углом", "level at an angle") }, 0, "FreqMapView"),
            choice(tr("0 дБ:", "0 dB:"), { tr("максимум каждой частоты", "maximum of each frequency"), tr("максимум всех частот", "maximum of all frequencies") }), depth, level, value(tr("Угол, град:", "Angle, deg:"), 0) }, of(byFrequency) },
        { 2, tr("Фазовая диаграмма", "Phase pattern"), { choice(tr("Фаза:", "Phase:"), { "±180°", tr("непрерывная", "continuous") }) }, of(phasePattern) },
        { 3, tr("Фазы и амплитуды излучателей", "Emitter phases and amplitudes"),
          { choice(tr("Показать:", "Show:"), { tr("фаза ±180°", "phase ±180°"), tr("фаза непрерывная", "continuous phase"), tr("амплитуда", "amplitude") }), choice(tr("По оси:", "Axis:"), { tr("номер", "number"), "X", "Y" }) }, of(emitters) },
    };
}

size_t TmcChartStamp(CTMCGROUTView *v)
{
    if (g_lTmcDnCalcRunning != 0)
        return 0;
    size_t h = tmcDocStamp(v->GetDocument()->grdoc);
    for (const Pattern &p : patterns(v))
        h = qHashBits(p.phase.data(), p.phase.size() * sizeof(double), qHashBits(p.excitation.data(), p.excitation.size() * sizeof(double), h));
    return h ? h : 1;
}

void TmcOpenAllFrequencies()
{
    const QString path = askFile(tr("Выберите файл любой частоты", "Choose the file of any frequency"), kDat);
    if (path.isEmpty())
        return;
    const QList<FrequencyFile> files = frequencyFiles(path);
    QString error = tr("Это не файл многочастотного расчёта: ядро называет такие файлы <имя>_<частота>MHz.DAT.", "This is not a file of a multi-frequency calculation: the kernel names them <name>_<frequency>MHz.DAT.");
    const QString document = files.isEmpty() ? QString() : writeFrequencyDocument(path, files, &error);
    if (document.isEmpty())
        warn(error);
    else
        AfxGetApp()->OpenDocumentFile(QDir::toNativeSeparators(document).toLocal8Bit().constData());
}

void TmcOpenEcho(const QString &file)
{
    const QString path = file.isEmpty() ? askFile(tr("Файл .t расчёта с объектом", "The .t file of the calculation with the object"), kT) : file;
    if (path.isEmpty())
        return;
    const auto series = std::make_shared<EchoSeries>();
    EchoSeries::Result r = series->add(path);
    if (r == EchoSeries::NeedsEmpty) {
        const QString empty = askFile(tr("Файл .t такого же расчёта без объекта (пустая сцена)", "The .t file of the same calculation without the object (empty scene)"), kT);
        if (empty.isEmpty())
            return;
        r = series->add(path, empty);
    }
    if (r == EchoSeries::NotEcho) {
        warn(tr("В файле нет падающей волны и ширины входа: ЭПР по нему не считается.", "The file has no incident wave or port width: the RCS cannot be found from it."));
        return;
    }
    Kind k = { 0, tr("ЭПР объекта", "Radar cross-section"),
               { choice(tr("Показать:", "Show:"), { tr("от угла", "against angle"), tr("от частоты", "against frequency"), tr("полярная", "polar") }, 0, "EchoView"), choice(tr("Единицы:", "Units:"), { tr("дБ·м", "dB·m"), tr("м", "m") }, 0, "EchoUnit"),
                 value(tr("Частоты от, ГГц:", "Frequencies from, GHz:"), 0), value(tr("до:", "to:"), 0), choice(tr("Угол:", "Angle:"), { "-" }), value(tr("Глубина, дБ:", "Depth, dB:"), 40, "PolarRange") },
               [series](Options &o) { return echo(*series, o); } };
    show(AfxGetMainWnd(), nullptr, k, QFileInfo(path).fileName(), [series] { return series->stamp(); });
}

void TmcOpenFar()
{
    const QString path = askFile(tr("Выберите файл ДН любой частоты", "Choose the pattern file of any frequency"), kDat);
    if (path.isEmpty())
        return;
    const QFileInfo chosen(path);
    const QList<FrequencyFile> files = frequencyFiles(path);
    const auto d = std::make_shared<FarData>();
    for (const FrequencyFile &f : files) {
        const QByteArray text = readAll(chosen.dir().filePath(f.name));
        tmcfar::Array a = tmcfar::readArray(text.constData(), size_t(text.size()));
        if (!a.valid) {
            warn(tr("Файл не прочитан: %1", "The file was not read: %1").arg(f.name));
            return;
        }
        a.freq = f.mhz * 1e6;
        d->arrays.push_back(a);
    }
    if (d->arrays.size() < 2) {
        warn(tr("Нужны файлы ДН хотя бы двух частот.", "Pattern files of at least two frequencies are needed."));
        return;
    }
    QString signal = chosen.dir().filePath(chosen.completeBaseName().remove(QRegularExpression("_\\d+(?:\\.\\d+)?MHz$", QRegularExpression::CaseInsensitiveOption)) + QString(".t"));
    if (!QFileInfo(signal).isFile())
        signal = askFile(tr("Файл сигналов .t этого расчёта", "The .t signal file of this calculation"), kT);
    const QByteArray text = readAll(signal);
    d->ports = tmcsens::readPorts(text.constData(), size_t(text.size()));
    if (d->ports.source() < 0) {
        warn(tr("В файле сигналов нет падающей волны.", "There is no incident wave in the signal file."));
        return;
    }
    const double *box = d->arrays.front().box;
    d->x = 0.5 * (box[0] + box[1]);
    d->y = 0.5 * (box[2] + box[3]);
    Kind k = { 0, tr("Датчик на большом расстоянии", "Far sensor"),
               { value(tr("Расстояние, м:", "Distance, m:"), 10, "FarDistance"), value(tr("Угол, град:", "Angle, deg:"), 0, "FarAngle"), value(tr("Окно ДН от, нс:", "Pattern window from, ns:"), 0), value(tr("до, нс:", "to, ns:"), 0),
                 choice(tr("Импульс:", "Pulse:"), { tr("как в расчёте", "as calculated"), tr("гауссов", "Gaussian") }), choice(tr("Ядро:", "Kernel:"), { "PlanarRT_H", "PlanarRT_X" }, 0, "Kernel"),
                 choice(tr("Показать:", "Show:"), { "E(t)", tr("спектр", "spectrum") }) },
               [d](Options &o) { return farField(*d, o); } };
    show(AfxGetMainWnd(), nullptr, k, chosen.fileName(), [] { return size_t(1); });
}
