/// @file TmcCharts.cpp
/// @brief Графики 5.2 программы TMCROS: спектр, спектрограмма, резонансы по звону, рефлектограмма, датчики поля.
/// Расчёт — в общих файлах viewers/common (*tools), те же, что в Qt6-версии.
#include "stdafx.h"
#include "TMCGROUT.h"
#include <tmcgrviw.h>
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "TmcCharts.h"
#include "TmcSignalPhase.h"

#include "chartdata.h"
#include "sensorcharts.h"
#include "sensortools.h"
#include "spectrumtools.h"
#include "tdrtools.h"
#include "timefreqtools.h"
#include "viewhook.h"

#include <QFile>
#include <QFileInfo>

using namespace tmcchart;

namespace {

struct Signal { QString name; COLORREF color; Values t, u; };

std::vector<Signal> signals(CTMCGROUTView *v)
{
    std::vector<Signal> out;
    const TMC_GR_DOC &doc = v->GetDocument()->grdoc;
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (!g.OutFlag || g.nPoint <= 0 || !g.pFreq || !g.pSmatr)
            continue;
        Signal s = { curveName(doc, i), onWhite(COLORREF(g.LineColor)), Values(g.pFreq, g.pFreq + g.nPoint), {} };
        for (int j = 0; j < g.nPoint; ++j) s.u.push_back(double(g.pSmatr[j].x));
        out.push_back(s);
    }
    return out;
}
QStringList names(const std::vector<Signal> &e) { QStringList n; for (const Signal &x : e) n << x.name; return n; }
QString noCurves() { return tr("Кривых с данными пока нет.", "There are no curves with data yet."); }

QStringList signalFiles(CTMCGROUTView *v)
{
    QStringList files;
    const TMC_GR_DOC &doc = v->GetDocument()->grdoc;
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i) {
        const char *name = doc.psGraph[i].szFileName;
        const QString path = name && *name ? QFileInfo(QString::fromLocal8Bit(name)).absoluteFilePath() : QString();
        if (!path.isEmpty() && !files.contains(path))
            files << path;
    }
    return files;
}

/// Время маркеров 1 и 2, с; first = second — маркеров нет.
std::pair<double, double> markers(CTMCGROUTView *v)
{
    const std::vector<tmcmark::Marker> &m = v->markers.list;
    return m.size() < 2 ? std::make_pair(0.0, 0.0) : std::make_pair(qMin(m[0].param, m[1].param), qMax(m[0].param, m[1].param));
}

// Участок записи: первые три параметра каждого вида.
Options part() { return { choice(tr("Участок:", "Part:"), { tr("вся запись", "whole record"), tr("между маркерами 1 и 2", "between markers 1 and 2"), tr("от - до", "from - to") }), value(tr("от, нс:", "from, ns:"), 0), value(tr("до, нс (0 - конец):", "to, ns (0 - end):"), 0) }; }
std::pair<double, double> edges(CTMCGROUTView *v, const Options &o)
{
    if (o[0].index() == 1) {
        const auto m = markers(v);
        if (m.second > m.first) return { m.first - 1e-13, m.second + 1e-13 };
    }
    if (o[0].index() == 2)
        return { o[1].value > 0 ? o[1].value * 1e-9 - 1e-13 : -INFINITY, o[2].value > 0 ? o[2].value * 1e-9 + 1e-13 : INFINITY };
    return { -INFINITY, INFINITY };
}
Options joined(Options a, const Options &b) { a.insert(a.end(), b.begin(), b.end()); return a; }
Option taper(int v, const char *key) { return choice(tr("Окно:", "Window:"), { tr("нет", "none"), "Hann", "Blackman" }, v, key); }
QString partNote(const Options &o) { return o[0].index() == 1 ? tr(" Маркеры ставятся на графике: Ctrl + щелчок по кривой.", " Markers are placed on the graph: Ctrl + click on a curve.") : QString(); }

Chart spectrum(CTMCGROUTView *v, Options &o)
{
    const std::vector<Signal> all = signals(v);
    if (all.empty())
        return nothing(noCurves());
    const int view = o[3].index();
    const tmcspec::Taper window = tmcspec::Taper(o[4].index());
    const auto e = edges(v, o);
    std::vector<tmcspec::Part> parts;
    double longest = 0, limit = 0;
    for (const Signal &s : all) {
        parts.push_back(tmcspec::cut(s.t, s.u, e.first, e.second));
        longest = qMax(longest, parts.back().duration());
        limit = qMax(limit, 1.2 * tmcspec::usefulLimit(parts.back(), 1e-3));
    }
    if (o[5].value > 0) limit = o[5].value * 1e9;
    const int ref = pick(o[7], names(all));
    if (!(longest > 0) || !(limit > 0))
        return nothing((longest > 0 ? tr("Сигнал на этом участке равен нулю.", "The signal is zero on this part.") : tr("На этом участке нет отсчётов сигнала.", "There are no signal samples on this part.")) + partNote(o));
    const int count = int(qMax(64.0, qMin(std::ceil(limit * longest * 8), 65536.0))) + 1;
    const double df = limit / (count - 1);
    Values freq;
    for (int k = 0; k < count; ++k) freq.push_back(k * df * 1e-9);
    std::vector<Values> amp, phase;
    double most = 0;
    const auto degrees = [](const Complex &c, double f, double start) { return std::arg(c * std::polar(1.0, -2 * kPi * std::fmod(f * start, 1.0))) * 180 / kPi; };
    for (const tmcspec::Part &p : parts) {
        Values a, q;
        int i = 0;
        for (const Complex &c : tmcspec::transform(p, window, 0, df, count)) {
            q.push_back(degrees(c, df * i, p.start));
            a.push_back(p.dt > 0 && df * i++ <= 0.5 / p.dt ? std::abs(c) : kNone);
            if (a.back() > most) most = a.back();
        }
        amp.push_back(a);
        phase.push_back(q);
    }
    Chart c;
    c.xName = frequencyName();
    c.note = tr("Участок %1 нс, разрешение по частоте 1/T = %2 МГц.", "The part is %1 ns long, frequency resolution 1/T = %2 MHz.").arg(number(longest * 1e9), number(1e-6 / longest, 4));
    if (view == 3) {
        c.yName = tr("Отношение, дБ", "Ratio, dB");
        c.header = { tr("Отношение", "Ratio"), tr("f, ГГц", "f, GHz"), tr("Модуль", "Modulus"), tr("дБ", "dB") };
        const tmcspec::Peak top = tmcspec::highest(amp[size_t(ref)], 0, df, -3);
        for (size_t k = 0; k < parts.size(); ++k) {
            if (int(k) == ref || amp[k].empty() || amp[size_t(ref)].empty()) continue;
            Values y = tmcspec::ratio(amp[k], amp[size_t(ref)], 0.01);
            for (double &q : y) q = decibels(q);
            const QString name = all[k].name + QString(" / ") + all[size_t(ref)].name;
            c.series.push_back(line(name, all[k].color, freq, y));
            const auto at = [&](size_t n) { return std::abs(tmcspec::transform(parts[n], window, top.freq, df, 1).at(0)); };
            const double q = std::isfinite(top.freq) ? at(k) / at(size_t(ref)) : kNone;
            c.rows << QStringList{ name, number(top.freq * 1e-9, 6), number(q), number(decibels(q)) };
        }
        c.note += parts.size() < 2 ? tr(" Для сравнения нужны две кривые.", " Two curves are needed for a comparison.")
                                   : tr(" Отношение показано там, где спектр кривой сравнения выше -40 дБ; в таблице — на частоте его максимума.", " The ratio is shown where the reference spectrum is above -40 dB; the table gives it at the maximum of that spectrum.");
        return c;
    }
    c.yName = view == 0 ? tr("Амплитуда", "Amplitude") : view == 1 ? tr("Амплитуда, дБ", "Amplitude, dB") : tr("Фаза от t = 0, град", "Phase from t = 0, deg");
    c.header = { tr("Кривая", "Curve"), tr("f максимума, ГГц", "f of maximum, GHz"), tr("Амплитуда", "Amplitude"), tr("дБ", "dB"), tr("Полоса от, ГГц", "Band from, GHz"), tr("до, ГГц", "to, GHz"), tr("Ширина, МГц", "Width, MHz") };
    for (size_t k = 0; k < parts.size(); ++k) {
        const tmcspec::Peak top = tmcspec::highest(amp[k], 0, df, o[6].value);
        Values y = view == 2 ? phase[k] : amp[k];
        for (size_t i = 0; i < y.size(); ++i) {
            if (view == 1) y[i] = decibels(y[i]);
            if (view == 2 && !(amp[k][i] > 0.01 * top.value)) y[i] = kNone;
        }
        c.series.push_back(line(all[k].name, all[k].color, freq, y));
        if (view == 2) breakJumps(c.series.back(), 180);
        c.rows << QStringList{ all[k].name, number(top.freq * 1e-9, 6), number(top.value), number(decibels(top.value)), number(top.low * 1e-9, 6), number(top.high * 1e-9, 6), number((top.high - top.low) * 1e-6) };
    }
    if (view == 1) { c.yHi = decibels(most) + 3; c.yLo = c.yHi - 103; }
    c.note += view == 2 ? tr(" Фаза отсчитана от t = 0: у cos(2πft) она равна 0.", " The phase is counted from t = 0: it is 0 for cos(2πft).")
                        : tr(" Установившаяся синусоида показана своей амплитудой; у импульса высота зависит от длины участка.", " A steady sine wave is shown with its amplitude; the height of a pulse depends on the length of the part.");
    c.note += partNote(o);
    return c;
}

/// Выбранный сигнал и его участок.
bool chosen(CTMCGROUTView *v, Options &o, size_t option, Signal &s, tmcspec::Part &p, double &fMax, QString &why, double limit, bool ring = false)
{
    const std::vector<Signal> all = signals(v);
    const int k = pick(o[option], names(all));
    if (k < 0) { why = noCurves(); return false; }
    s = all[size_t(k)];
    auto e = edges(v, o);
    if (ring && std::isinf(e.first)) e.first = tmcspec::ringStart(s.t, s.u);
    p = tmcspec::cut(s.t, s.u, e.first, e.second);
    fMax = limit > 0 ? limit * 1e9 : p.duration() > 0 ? 1.2 * tmcspec::usefulLimit(p, 1e-3) : 0;
    if (p.duration() > 0 && fMax > 0) return true;
    why = (p.duration() > 0 ? tr("Сигнал на этом участке равен нулю.", "The signal is zero on this part.") : tr("На этом участке нет отсчётов сигнала.", "There are no signal samples on this part.")) + partNote(o);
    return false;
}

Chart spectrogram(CTMCGROUTView *v, Options &o)
{
    Signal s;
    tmcspec::Part p;
    double fMax;
    QString why;
    if (!chosen(v, o, 3, s, p, fMax, why, o[7].value))
        return nothing(why);
    const double frame = o[5].value > 0 ? qMin(o[5].value * 1e-9, p.duration()) : tmcspec::autoFrame(p);
    const tmcspec::Spectrogram g = tmcspec::spectrogram(p, tmcspec::Taper(o[4].index()), frame, 0.75, fMax, 400, 1200);
    Chart c;
    c.xName = timeName();
    c.yName = frequencyName();
    c.map = { g.frames, g.bins, g.t0 * 1e9, g.hop * 1e9, 0, g.df * 1e-9, {}, 0, 1, tr("дБ", "dB") };
    for (int j = 0; j < g.bins; ++j)
        for (int i = 0; i < g.frames; ++i) c.map.v.push_back(float(qMax(-300.0, 20 * std::log10(g.at(i, j) + 1e-300))));
    range(c.map, o[6].value > 0 ? o[6].value : 60);
    c.note = tr("Кадр %1 нс (линия шириной около %2 МГц), шаг кадров %3 нс. Цвет — уровень в дБ относительно единичной амплитуды. Резонанс — горизонтальная полоса, которая гаснет; дисперсия — наклонная кривая.",
                "Frame %1 ns (line about %2 MHz wide), frame step %3 ns. The colour is the level in dB relative to unit amplitude. A resonance is a horizontal band that fades; dispersion is a slanted curve.")
                 .arg(number(g.window * 1e9, 4), number(1e-6 / g.window, 4), number(g.hop * 1e9, 4)) + partNote(o);
    return c;
}

Chart ringing(CTMCGROUTView *v, Options &o)
{
    Signal s;
    tmcspec::Part p;
    double fMax;
    QString why;
    if (!chosen(v, o, 3, s, p, fMax, why, o[5].value, true))
        return nothing(why);
    const int count = int(qMax(64.0, qMin(std::ceil(fMax * p.duration() * 8), 65536.0))) + 1;
    const double df = fMax / (count - 1);
    Values x, y;
    int i = 0;
    for (const Complex &q : tmcspec::transform(p, tmcspec::TAPER_BLACKMAN, 0, df, count)) { x.push_back(df * i++ * 1e-9); y.push_back(decibels(std::abs(q))); }
    Chart c;
    c.xName = frequencyName();
    c.yName = tr("Спектр участка, дБ", "Spectrum of the part, dB");
    c.series.push_back(line(s.name, s.color, x, y));
    double top = -400;
    for (const double q : y) if (q > top) top = q;
    c.yHi = top + 5;
    c.yLo = top - 100;
    c.header = { tr("f, ГГц", "f, GHz"), "Q", tr("Время спада, нс", "Decay time, ns"), tr("Уровень, дБ", "Level, dB"), tr("Замечание", "Remark") };
    for (const tmcspec::Resonance &r : tmcspec::resonances(p, fMax, o[4].value < 0 ? o[4].value : -40, 20)) {
        c.rows << QStringList{ number(r.freq * 1e-9, 7), !r.steady && r.decay > 0 ? number(r.q, 4) : QString("-"), !r.steady && r.decay > 0 ? number(1e9 / r.decay, 4) : QString("-"), number(decibels(r.level), 4),
                               r.steady ? tr("не затухает", "does not decay") : r.rough ? tr("оценка: нужна запись %1 нс", "estimate: a record of %1 ns is needed").arg(number(r.needed * 1e9, 3)) : QString() };
        const size_t k = size_t(qMin(double(count - 1), r.freq / df + 0.5));
        c.labels.push_back({ r.freq * 1e-9, y[k], number(r.freq * 1e-9, 5) });
    }
    c.note = tr("Добротность — по скорости затухания каждого пика. Без заданного участка звон берётся после максимума сигнала.", "Q is found from the decay rate of each peak. Unless a part is set, the ringing after the signal maximum is used.") + partNote(o);
    return c;
}

Chart reflections(CTMCGROUTView *v, Options &o)
{
    QStringList use;
    std::vector<tmcsens::Ports> read;
    for (const QString &path : signalFiles(v)) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray text = f.readAll();
        tmcsens::Ports p = tmcsens::readPorts(text.constData(), size_t(text.size()));
        if (p.source() < 0 || p.t.size() < 8) continue;
        use << QFileInfo(path).fileName();
        read.push_back(p);
    }
    const int k = pick(o[3], use);
    if (k < 0)
        return nothing(tr("В документе нет файла .t с падающей волной.", "The document has no .t file with an incident wave."));
    const tmcsens::Ports &p = read[size_t(k)];
    const int source = p.source();
    QStringList ports;
    for (int i = 0; i < int(p.port.size()); ++i)
        ports << (i == source ? tr("отражённый, блок %1", "reflected, block %1") : tr("прошедший, блок %1", "transmitted, block %1")).arg(p.port[size_t(i)].block);
    const bool fresh = o[4].items.size() == 1 && o[4].items[0] == QString("-");
    int port = pick(o[4], ports);
    if (fresh) { port = source; o[4].value = source; }
    const Values &up = p.port[size_t(source)].up, &uo = p.port[size_t(port)].uo;
    const double width = o[7].value > 0 ? o[7].value * 1e-3 : p.port[size_t(source)].width;
    tmctdr::Line l = { width, o[6].index() - 1, o[8].value };
    if (l.mode < 0) {
        const tmctdr::Line guide = { width, 1, o[8].value };
        l.mode = width > 0 && tmcsens::pulse(p.t, up, p.t[1] - p.t[0]).centre > guide.cutoff() ? 1 : 0;
    }
    tmctdr::Gate gate;
    const auto e = edges(v, o);
    if (o[0].index() && std::isfinite(e.first + e.second)) { gate = { e.first, e.second, 0.05 * (e.second - e.first) }; }
    const int n = port == source ? 2 : 1, view = o[5].index();
    Chart c;
    if (view == 1) {
        c.xName = frequencyName();
        c.yName = QString("|S%1%2|, ").arg(QString::number(port + 1), QString::number(source + 1)) + tr("дБ", "dB");
        const auto add = [&](const tmctdr::Gate &g, const QString &name) {
            const tmctdr::Response r = tmctdr::response(p.t, up, uo, l, g, -20);
            Values x, y;
            for (size_t i = 0; i < r.value.size(); ++i) { x.push_back(r.at(i) * 1e-9); y.push_back(decibels(std::abs(r.value[i]))); }
            if (!x.empty()) c.series.push_back(line(name, color(int(c.series.size())), x, y));
        };
        add({}, tr("весь сигнал", "whole signal"));
        if (gate.on()) add(gate, tr("в окне", "in the gate"));
        c.note = c.series.empty() ? tr("В полосе падающего импульса волна этого типа не распространяется.", "A wave of this type does not propagate in the band of the incident pulse.")
                                  : tr("Отношение спектров отклика и падающей волны. Если к концу записи сигнал не затух, кривая «весь сигнал» волнистая.", "The ratio of the response spectrum to the incident one. If the signal has not decayed by the end of the record, the whole-signal curve has ripples.");
        return c;
    }
    const tmctdr::Response all = tmctdr::response(p.t, up, uo, l, {}, -20);
    if (all.value.empty())
        return nothing(tr("В полосе падающего импульса волна этого типа не распространяется или полоса слишком узкая: проверьте волну и ширину линии.", "A wave of this type does not propagate in the band of the incident pulse, or the band is too narrow: check the mode and the line width."));
    const double step = tmctdr::resolution(all, l, n, true), centre = 0.5 * (all.at(0) + all.upper()), floor = tmctdr::echoFloor(true);
    const auto grid = [](double last) { Values z(2001); for (size_t i = 0; i < z.size(); ++i) z[i] = last * double(i) / 2000; return z; };
    double reach = l.velocity(centre) * (p.t.back() - p.t.front()) / n;
    Values z = grid(reach);
    const auto rough = tmctdr::echoes(z, tmctdr::profile(all, l, z, n, true), floor, step);
    if (!rough.empty()) z = grid(qMin(reach, 1.3 * rough.back().z + 2 * step));
    Values shown;
    c.xName = n == 2 ? tr("Расстояние от порта, мм", "Distance from the port, mm") : tr("Длина пути, мм", "Path length, mm");
    c.yName = n == 2 ? tr("Коэффициент отражения", "Reflection coefficient") : tr("Коэффициент передачи", "Transmission coefficient");
    const auto add = [&](const tmctdr::Response &r, const QString &name) {
        shown = tmctdr::profile(r, l, z, n, true);
        c.series.push_back(line(name, color(int(c.series.size())), scaled(z, 1000), shown));
    };
    add(all, tr("весь сигнал", "whole signal"));
    if (gate.on()) add(tmctdr::response(p.t, up, uo, l, gate, -20), tr("в окне", "in the gate"));
    c.header = { c.xName, tr("Задержка, нс", "Delay, ns"), tr("Модуль", "Magnitude"), tr("Уровень, дБ", "Level, dB") };
    for (const tmctdr::Echo &q : tmctdr::echoes(z, shown, floor, step)) {
        c.rows << QStringList{ number(q.z * 1000, 4), number(n * q.z / l.velocity(centre) * 1e9, 4), number(q.level, 4), number(decibels(q.level), 4) };
        c.labels.push_back({ q.z * 1000, q.level, number(q.z * 1000, 4) });
    }
    c.note = tr("Полоса %1–%2 ГГц. Порознь видны неоднородности дальше %3 мм друг от друга. Отклик у нуля — рассогласование порта: ядро согласует его только на частоте FREQ. Участок сигнала выбирает одно из отражений.",
                "Band %1-%2 GHz. Discontinuities more than %3 mm apart are seen separately. The response at zero is the port mismatch: the kernel matches the port only at FREQ. The part of the signal selects one of the reflections.")
                 .arg(number(all.at(0) * 1e-9, 4), number(all.upper() * 1e-9, 4), number(step * 1000, 3)) + partNote(o);
    return c;
}

Chart phaseDifference(CTMCGROUTView *v, Options &o)
{
    const TMC_GR_DOC &doc = v->GetDocument()->grdoc;
    QStringList n;
    std::vector<int> id;
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i)
        if (doc.psGraph[i].OutFlag && doc.psGraph[i].nPoint > 0 && doc.psGraph[i].pFreq && doc.psGraph[i].pSmatr) { n << curveName(doc, i); id.push_back(i); }
    if (id.size() < 2)
        return nothing(tr("Нужны две кривые с данными.", "Two curves with data are needed."));
    const bool fresh = o[1].items.size() < 2;
    const int a = pick(o[0], n);
    int b = pick(o[1], n);
    if (fresh) { b = 1; o[1].value = 1; }
    const auto time = [&](int k) { const TMC_GR_DOC1 &g = doc.psGraph[id[size_t(k)]]; return scaled(Values(g.pFreq, g.pFreq + g.nPoint), 1e9); };
    Chart c;
    c.xName = timeName();
    c.yName = tr("Разность фаз, град", "Phase difference, deg");
    const Values ta = time(a);
    c.series.push_back(line(n[a] + QString(" - ") + n[b], color(0), ta, tmcphase::difference(ta, TmcSignalPhaseCurve(doc.psGraph[id[size_t(a)]]), time(b), TmcSignalPhaseCurve(doc.psGraph[id[size_t(b)]]), 360)));
    breakJumps(c.series[0], 180);
    c.note = tr("Фаза A минус фаза B, знак — как на графике фазы TMCROS. Плюс: сигнал A запаздывает.", "Phase of A minus phase of B, signed as on the TMCROS phase graph. Positive: signal A lags.");
    return c;
}

} // namespace

std::vector<Kind> TmcCharts(CTMCGROUTView *v)
{
    const auto of = [v](Chart (*f)(CTMCGROUTView *, Options &)) { return [v, f](Options &o) { return f(v, o); }; };
    const auto files = [v] { return signalFiles(v); };
    const Option curve = choice(tr("Сигнал:", "Signal:"), { "-" }), limit = value(tr("До, ГГц (0 - авто):", "Up to, GHz (0 - auto):"), 0);
    return {
        { 0, tr("Спектр сигнала", "Signal spectrum"),
          joined(part(), { choice(tr("Показать:", "Show:"), { tr("амплитуда", "amplitude"), tr("дБ", "dB"), tr("фаза", "phase"), tr("отношение двух сигналов, дБ", "ratio of two signals, dB") }, 1, "SpectrumView"), taper(1, "SpectrumTaper"), limit,
                           value(tr("Уровень полосы, дБ:", "Band level, dB:"), -3, "SpectrumLevel"), choice(tr("Делить на:", "Divide by:"), { "-" }) }), of(spectrum) },
        { 1, tr("Спектрограмма: частота от времени", "Spectrogram: frequency against time"),
          joined(part(), { curve, taper(1, "SpectrogramTaper"), value(tr("Кадр, нс (0 - авто):", "Frame, ns (0 - auto):"), 0), value(tr("Глубина, дБ:", "Depth, dB:"), 60, "SpectrogramDepth"), limit }), of(spectrogram) },
        { 2, tr("Резонансы по звону", "Resonances from ringing"), joined(part(), { curve, value(tr("Порог, дБ:", "Threshold, dB:"), -40, "RingFloor"), limit }), of(ringing) },
        { 3, tr("Отражения по расстоянию и S в окне", "Reflections by distance and gated S"),
          joined(part(), { choice(tr("Файл:", "File:"), { "-" }), choice(tr("Отклик:", "Response:"), { "-" }), choice(tr("Показать:", "Show:"), { tr("по расстоянию", "by distance"), tr("|S| от частоты", "|S| against frequency") }),
                           choice(tr("Волна:", "Mode:"), { tr("авто", "auto"), tr("ТЕМ", "TEM"), "1", "2", "3" }), value(tr("Ширина, мм (0 - из файла):", "Width, mm (0 - from the file):"), 0), value("eps:", 1) }), of(reflections) },
        sensorKind(4, files),
        arcKind(5, files),
        { 6, tr("Разность фаз двух сигналов", "Phase difference of two signals"), { choice("A:", { "-" }), choice("B:", { "-" }) }, of(phaseDifference) },
    };
}

size_t TmcChartStamp(CTMCGROUTView *v)
{
    const auto m = markers(v);
    size_t h = qHashMulti(tmcDocStamp(v->GetDocument()->grdoc), m.first, m.second);
    return h ? h : 1;
}
