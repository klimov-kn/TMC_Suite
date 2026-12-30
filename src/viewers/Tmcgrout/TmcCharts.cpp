/// @file TmcCharts.cpp
/// @brief Графики 5.2 программы TMCGROUT: Смит, полоса и резонансы, Z/Y/ABCD, мощность, расстояние по S11.
/// Расчёт — в общих файлах viewers/common (*tools, twoport), те же, что в Qt6-версии.
#include "stdafx.h"
#include "TMCGROUT.h"
#include <tmcgrviw.h>
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "TmcCharts.h"
#include "TmcPhaseView.h"
#include "TmcPowerBalance.h"

#include "chartdata.h"
#include "matchtools.h"
#include "sensortools.h"
#include "smithtools.h"
#include "tdrtools.h"
#include "twoport.h"
#include "viewhook.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>

using namespace tmcchart;

namespace {

/// Элемент S документа.
struct Element
{
    QString name, file;
    COLORREF color;
    Values freq;                ///< ГГц
    std::vector<Complex> s;     ///< нерассчитанные — нечисло
    bool reflection;
    int input, mode;
};

std::vector<Element> elements(const TMC_GR_DOC &doc, bool reflection)
{
    std::vector<Element> out;
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (!g.OutFlag || g.nPoint <= 0 || !g.pFreq || !g.pSmatr || g.pcExpr)
            continue;
        Element e = { curveName(doc, i), QString::fromLocal8Bit(g.szFileName ? g.szFileName : ""), onWhite(COLORREF(g.LineColor)), {}, {},
                      g.nInp1 == g.nInp2 && g.nMod1 == g.nMod2, g.nInp2, g.nMod2 };
        if (reflection && !e.reflection)
            continue;
        for (int j = 0; j < g.nPoint; ++j) {
            e.freq.push_back(g.pFreq[j] * 1e-9);
            const double re = g.pSmatr[j].x, im = g.pSmatr[j].y;
            e.s.push_back(tmcphase::calculated(re, im) ? Complex(re, im) : Complex(kNone, 0));
        }
        out.push_back(e);
    }
    return out;
}

QStringList names(const std::vector<Element> &e) { QStringList n; for (const Element &x : e) n << x.name; return n; }

/// Файлы данных документа.
QStringList files(const TMC_GR_DOC &doc)
{
    QStringList out;
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        const QString f = g.pcExpr || !g.szFileName ? QString() : QString::fromLocal8Bit(g.szFileName);
        if (!f.isEmpty() && !out.contains(f))
            out << f;
    }
    return out;
}
QStringList shortNames(const QStringList &f) { QStringList n; for (const QString &x : f) n << QFileInfo(x).fileName(); return n; }

const char *const kMagnetic = "Ядро X пишет отражение поля H: металл даёт +1. Для привычной диаграммы (КЗ слева) выберите PlanarRT_X.";
QString magneticNote() { return tr(kMagnetic, "Kernel X writes the reflection of H: metal gives +1. For the usual chart (short circuit on the left) choose PlanarRT_X."); }
Option kernelOption() { return choice(tr("Ядро:", "Kernel:"), { "PlanarRT_H", "PlanarRT_X" }, 0, "Kernel"); }
QString noReflection() { return tr("Кривых отражения (S11, S22, …) с данными нет.", "There are no reflection curves (S11, S22, ...) with data."); }
QString noElements() { return tr("Элементов S с данными нет. Кривые-выражения не анализируются.", "There are no S elements with data. Expression curves are not analysed."); }

Chart smith(const TMC_GR_DOC &doc, Options &o)
{
    const std::vector<Element> all = elements(doc, true);
    if (all.empty())
        return nothing(noReflection());
    Chart c;
    c.round = true;
    c.xName = tr("f, ГГц", "f, GHz");
    const double levels[] = { 0, 0.2, 0.5, 1, 2, 5 };
    const auto grid = [&](std::vector<Complex> p, double sign, bool dashed) {
        Series s;
        s.grid = true;
        s.dashed = dashed;
        for (const Complex &v : p) { s.x.push_back(sign * v.real()); s.y.push_back(sign * v.imag()); }
        c.series.push_back(s);
    };
    for (const bool admittance : { false, true }) {
        if (o[0].index() != 2 && (o[0].index() == 1) != admittance)
            continue;
        const double sign = admittance ? -1 : 1;
        const bool dashed = admittance && o[0].index() == 2;
        for (const double v : levels) {
            grid(tmcsmith::resistanceLine(v), sign, dashed);
            if (v > 0) {
                grid(tmcsmith::reactanceLine(v), sign, dashed);
                grid(tmcsmith::reactanceLine(-v), sign, dashed);
            }
            if (dashed)
                continue;
            const Complex r = sign * tmcsmith::reflection(v);
            c.labels.push_back({ r.real(), r.imag(), QString::number(v) });
            if (v > 0)
                for (const double q : { v, -v }) {
                    const Complex x = sign * tmcsmith::reflection(Complex(0, q));
                    c.labels.push_back({ x.real() * 1.05, x.imag() * 1.05, QString(q > 0 ? "+j" : "-j") + QString::number(v) });
                }
        }
    }
    if (o[1].value > 1) {
        Series s;
        s.name = tr("КСВ ", "VSWR ") + number(o[1].value);
        s.color = RGB(140, 138, 130);
        s.dashed = true;
        const double r = tmcsmith::magnitudeOfVswr(o[1].value);
        for (int a = 0; a <= 360; a += 3) { s.x.push_back(r * std::cos(a * kPi / 180)); s.y.push_back(r * std::sin(a * kPi / 180)); }
        c.series.push_back(s);
    }
    const double sign = o[3].index() ? -1 : 1, z0 = o[2].value > 0 ? o[2].value : 1;
    c.header = { tr("Кривая", "Curve"), c.xName, "|S|", tr("Фаза, град", "Phase, deg"), o[2].value > 0 ? tr("R, Ом", "R, ohm") : QString("r"),
                 o[2].value > 0 ? tr("X, Ом", "X, ohm") : QString("x"), tr("КСВ", "VSWR"), tr("Возвратные потери, дБ", "Return loss, dB") };
    for (const Element &e : all) {
        Series s;
        s.name = e.name;
        s.color = e.color;
        s.param = e.freq;
        for (size_t i = 0; i < e.s.size(); ++i) {
            const Complex g = sign * e.s[i], z = tmcsmith::impedance(g);
            s.x.push_back(g.real());
            s.y.push_back(g.imag());
            if (std::isfinite(g.real()))
                c.rows << QStringList{ e.name, number(e.freq[i], 7), number(std::abs(g)), number(std::arg(g) * 180 / kPi), number(z.real() * z0), number(z.imag() * z0),
                                       number(tmcsmith::vswr(std::abs(g))), number(tmcsmith::returnLoss(std::abs(g))) };
        }
        c.series.push_back(s);
    }
    c.note = magneticNote();
    return c;
}

Chart band(const TMC_GR_DOC &doc, Options &o)
{
    const std::vector<Element> all = elements(doc, false);
    const int k = pick(o[0], names(all));
    if (k < 0)
        return nothing(noElements());
    const Element &e = all[size_t(k)];
    const double level = e.reflection ? o[1].value : o[2].value;
    Chart c;
    c.xName = frequencyName();
    c.yName = tr("|S|, дБ", "|S|, dB");
    Values y;
    for (const Complex &s : e.s) y.push_back(decibels(std::abs(s)));
    c.series = { line(e.name, e.color, e.freq, y), line(tr("уровень ", "level ") + number(level) + tr(" дБ", " dB"), RGB(140, 138, 130), { e.freq.front(), e.freq.back() }, { level, level }) };
    c.series[1].dashed = true;
    c.header = { "f0, " + tr("ГГц", "GHz"), c.yName, tr("КСВ", "VSWR"), tr("Полоса от, ГГц", "Band from, GHz"), tr("до, ГГц", "to, GHz"), tr("Ширина, МГц", "Width, MHz"),
                 tr("Ширина, %", "Width, %"), "Q" };
    for (const tmcmatch::Resonance &r : tmcmatch::resonances(e.freq, e.s, e.reflection, level)) {
        const double w = r.high - r.low;
        const QString more = r.openLow || r.openHigh ? QString("> ") : QString();
        c.rows << QStringList{ number(r.f0, 7), number(decibels(r.magnitude)), e.reflection ? number(tmcsmith::vswr(r.magnitude)) : QString("-"),
                               (r.openLow ? QString("< ") : QString()) + number(r.low, 7), (r.openHigh ? QString("> ") : QString()) + number(r.high, 7),
                               more + number(1000 * w), more + number(200 * w / (r.high + r.low), 4), number(r.q, 4) };
    }
    c.note = c.rows.isEmpty() ? tr("Резонансов нет, уровень полосы не достигнут.", "There are no resonances and the band level is not reached.")
             : e.reflection   ? tr("Полоса — где |S| не больше уровня. Q — нагруженная добротность по половине поглощённой мощности. Знаки < и > — полоса выходит за край графика.",
                                   "The band is where |S| does not exceed the level. Q is the loaded quality factor at half of the absorbed power. The signs < and >: the band goes beyond the graph.")
                              : tr("Полоса — где |S| не меньше уровня. Q — нагруженная добротность по половине прошедшей мощности. Знаки < и > — полоса выходит за край графика.",
                                   "The band is where |S| is not below the level. Q is the loaded quality factor at half of the transmitted power. The signs < and >: the band goes beyond the graph.");
    return c;
}

Chart reIm(const TMC_GR_DOC &doc, Options &o)
{
    const bool z = o[1].index() == 1;
    const std::vector<Element> all = elements(doc, z);
    const int k = pick(o[0], names(all));
    if (k < 0)
        return nothing(z ? noReflection() : noElements());
    const Element &e = all[size_t(k)];
    Values re, im;
    for (const Complex &s : e.s) {
        const Complex v = z ? tmcsmith::impedance(o[2].index() ? -s : s) : s;
        re.push_back(v.real());
        im.push_back(std::isfinite(v.real()) ? v.imag() : kNone);
    }
    Chart c;
    c.xName = frequencyName();
    c.yName = z ? tr("Сопротивление в долях сопротивления входа", "Impedance relative to that of the port") : QString("S");
    c.series = { line(QString(z ? "r " : "Re ") + e.name, color(0), e.freq, re), line(QString(z ? "x " : "Im ") + e.name, color(1), e.freq, im) };
    c.note = z ? tr("z = r + jx в плоскости входа. Согласование: r = 1, x = 0. ", "z = r + jx in the port plane. Matched: r = 1, x = 0. ") + magneticNote()
               : tr("Значения — как в файле .s.", "The values are as in the .s file.");
    return c;
}

Chart matching(const TMC_GR_DOC &doc, Options &o)
{
    const std::vector<Element> all = elements(doc, true);
    const int k = pick(o[0], names(all));
    if (k < 0)
        return nothing(noReflection());
    const Element &e = all[size_t(k)];
    Chart c;
    c.xName = frequencyName();
    c.yName = tr("|S|, дБ", "|S|, dB");
    std::vector<Complex> gamma;
    Values before;
    int at = -1;
    const double f = o[1].value > 0 ? o[1].value : e.freq[e.freq.size() / 2];
    for (size_t i = 0; i < e.s.size(); ++i) {
        gamma.push_back(o[4].index() ? -e.s[i] : e.s[i]);
        before.push_back(decibels(std::abs(gamma[i])));
        if (std::isfinite(gamma[i].real()) && (at < 0 || std::fabs(e.freq[i] - f) < std::fabs(e.freq[size_t(at)] - f)))
            at = int(i);
    }
    c.series.push_back(line(e.name, e.color, e.freq, before));
    if (at < 0)
        return nothing(tr("Элемент не рассчитан: вход не возбуждался.", "The element is not calculated: the port was not excited."));
    const double f0 = e.freq[size_t(at)];
    const auto beta = [&](double ghz) { return tmcmatch::lineBeta(ghz * 1e9, o[2].value * 1e-3, e.mode, o[3].value); };
    const double beta0 = beta(f0), wave = 2000 * kPi / beta0;
    c.header = { tr("Цепь", "Network"), tr("До цепи, λ", "To network, λ"), tr("До цепи, мм", "To network, mm"), tr("Параметр", "Parameter"), tr("Длина, λ", "Length, λ"),
                 tr("Длина, мм", "Length, mm") };
    int n = 0;
    for (const tmcmatch::Solution &s : tmcmatch::solutions(gamma[size_t(at)])) {
        Values y;
        for (size_t i = 0; i < gamma.size(); ++i)
            y.push_back(std::isfinite(beta0) ? qMax(-80.0, 20 * std::log10(std::abs(tmcmatch::matched(gamma[i], s, beta(e.freq[i]) / beta0)) + 1e-12)) : kNone);
        const bool quarter = s.kind == tmcmatch::NETWORK_TRANSFORMER;
        const QString name = QString::number(++n) + QString(". ")
                             + (quarter ? tr("Трансформатор λ/4", "λ/4 transformer")
                                : s.kind == tmcmatch::NETWORK_STUB_SHORT ? tr("Шлейф КЗ параллельно", "Shorted shunt stub") : tr("Шлейф ХХ параллельно", "Open shunt stub"));
        c.series.push_back(line(name, color(n), e.freq, y));
        c.rows << QStringList{ name, number(s.line, 4), number(s.line * wave), QString(quarter ? "Z/Z0 = " : "b = ") + number(s.value, 4), number(s.length, 4), number(s.length * wave) };
    }
    const Complex z = tmcsmith::impedance(gamma[size_t(at)]);
    c.note = tr("f = %1 ГГц: z = %2 %3 j%4. ", "f = %1 GHz: z = %2 %3 j%4. ").arg(number(f0, 7), number(z.real(), 4), QString(z.imag() < 0 ? "-" : "+"), number(std::fabs(z.imag()), 4));
    if (c.rows.isEmpty())
        c.note += std::abs(gamma[size_t(at)]) < 1 ? tr("Вход уже согласован.", "The port is already matched.")
                                                  : tr("Мощность отражается полностью: цепь без потерь её не согласует.", "All the power is reflected: a lossless network cannot match it.");
    else if (!std::isfinite(beta0))
        c.note += tr("Частота не выше критической для заданного волновода: длины в мм и кривые недоступны.", "The frequency is not above the cutoff of this waveguide: lengths in mm and the curves are unavailable.");
    else
        c.note += tr("Длина волны в линии %1 мм. Отрезок отсчитывается от входа к генератору; цепь без потерь; сопротивление шлейфа равно сопротивлению линии.",
                     "Wavelength in the line %1 mm. The line runs from the port towards the generator; the network is lossless; the stub has the impedance of the line.").arg(number(wave));
    return c;
}

/// Прочитанный файл .s; -1 — нечего показывать.
int chooseFile(const TMC_GR_DOC &doc, Option &o, TmcMatrixFile &f)
{
    QStringList use;
    std::vector<TmcMatrixFile> read;
    for (const QString &p : files(doc)) {
        TmcMatrixFile m = TmcReadMatrixFile(p.toLocal8Bit().constData());
        if (m.freq.empty())
            continue;
        use << p;
        read.push_back(m);
    }
    const int k = pick(o, shortNames(use));
    if (k >= 0)
        f = read[size_t(k)];
    return k;
}
QString noFile() { return tr("В документе нет файла .s программ PlanarRT с данными.", "The document has no .s file of the PlanarRT programs with data."); }
QStringList portNames(const TmcMatrixFile &f)
{
    QStringList n;
    for (const auto &p : f.ports)
        n << QString::number(p.first) + (p.second > 1 ? tr(" (мода %1)", " (mode %1)").arg(p.second) : QString());
    return n;
}

Chart balance(const TMC_GR_DOC &doc, Options &o)
{
    TmcMatrixFile f;
    if (chooseFile(doc, o[0], f) < 0)
        return nothing(noFile());
    const int in = pick(o[1], portNames(f));
    const size_t dim = f.ports.size();
    Values x, back, through, rest;
    double most = 0;
    for (size_t i = 0; i < f.freq.size(); ++i) {
        const auto power = [&](size_t row) { return 100 * std::norm(f.s[i][row * dim + size_t(in)]); };
        x.push_back(f.freq[i] * 1e-9);
        back.push_back(power(size_t(in)));
        through.push_back(0);
        for (size_t r = 0; r < dim; ++r)
            if (r != size_t(in)) through.back() += power(r);
        rest.push_back(100 - back.back() - through.back());
        if (std::isfinite(rest.back())) most = qMax(most, -rest.back());
    }
    Chart c;
    c.xName = frequencyName();
    c.yName = tr("Доля падающей мощности, %", "Part of the incident power, %");
    c.series.push_back(line(tr("Отражено", "Reflected"), color(0), x, back));
    if (dim > 1)
        c.series.push_back(line(tr("Прошло в другие входы", "Passed to other ports"), color(1), x, through));
    c.series.push_back(line(tr("Поглощено и излучено", "Absorbed and radiated"), color(2), x, rest));
    c.header << c.xName;
    for (const Series &s : c.series) c.header << s.name + QString(", %");
    for (size_t i = 0; i < x.size(); ++i) {
        QStringList r{ number(x[i], 7) };
        for (const Series &s : c.series) r << number(s.y[i]);
        c.rows << r;
    }
    if (most > 1)
        c.note = tr("ВНИМАНИЕ: сумма больше падающей мощности на %1 %. Окно накопления S слишком раннее. ", "WARNING: the sum exceeds the incident power by %1 %. The averaging window of S starts too early. ").arg(number(most, 3));
    c.note += tr("Остаток — всё, что не вышло через входы: потери в средах и уход в поглотитель на границе. Пустая кривая — вход не возбуждался.",
                 "The rest is everything that did not leave through the ports: losses in the media and absorption at the boundary. An empty curve: the port was not excited.");
    return c;
}

Chart network(const TMC_GR_DOC &doc, Options &o)
{
    TmcMatrixFile f;
    if (chooseFile(doc, o[0], f) < 0)
        return nothing(noFile());
    if (f.ports.size() < 2)
        return nothing(tr("В файле один вход: матрицы определены для двух.", "The file has one port; the matrices need two."));
    const bool fresh = o[3].items.size() < 2;
    const int a = pick(o[2], portNames(f));
    int b = pick(o[3], portNames(f));
    if (fresh) { b = 1; o[3].value = 1; }
    if (a == b)
        return nothing(tr("Выберите два разных входа.", "Choose two different ports."));
    const size_t dim = f.ports.size();
    const auto at = [&](size_t i, int row, int col) { return f.s[i][size_t(row) * dim + size_t(col)]; };
    const auto finite = [](Complex v) { return std::isfinite(v.real()) && std::isfinite(v.imag()); };
    bool second = false, first = false;
    for (size_t i = 0; i < f.freq.size(); ++i) {
        first = first || finite(at(i, a, a));
        second = second || finite(at(i, b, b));
    }
    if (!first)
        return nothing(tr("Вход 1 в этом файле не возбуждался: поменяйте входы местами.", "Port 1 was not excited in this file: swap the ports."));
    const int view = o[1].index(), fill = o[4].index();
    if (!second && (fill == 0 || view == 3))
        return nothing(tr("S12 и S22 в файле не рассчитаны: вход 2 не возбуждался. Выберите, чем их заменить, или рассчитайте задание со вторым входом.",
                          "S12 and S22 are not calculated in the file: port 2 was not excited. Choose how to replace them, or calculate the task with port 2 excited."));
    const double z0 = o[5].value > 0 ? o[5].value : 1;
    Values x, y[8];
    for (size_t i = 0; i < f.freq.size(); ++i) {
        tmcport::Matrix m = { { at(i, a, a), at(i, a, b), at(i, b, a), at(i, b, b) } };
        if (!second)
            m = tmcport::filled(m, tmcport::Fill(fill));
        if (o[6].index())
            m = tmcport::fromMagnetic(m);
        x.push_back(f.freq[i] * 1e-9);
        if (view == 3) {
            y[0].push_back(decibels(std::abs(m.v[2])));
            y[1].push_back(decibels(std::abs(m.v[1])));
            continue;
        }
        const tmcport::Matrix r = view == 0 ? tmcport::impedance(m, z0) : view == 1 ? tmcport::admittance(m, z0) : tmcport::chain(m, z0);
        for (int k = 0; k < 4; ++k) {
            y[2 * k].push_back(finite(r.v[k]) ? r.v[k].real() : kNone);
            y[2 * k + 1].push_back(finite(r.v[k]) ? r.v[k].imag() : kNone);
        }
    }
    Chart c;
    c.xName = frequencyName();
    if (view == 3) {
        c.yName = tr("|S|, дБ", "|S|, dB");
        c.series = { line("S21", color(0), x, y[0]), line("S12", color(1), x, y[1]) };
        c.note = tr("У взаимного устройства S21 = S12. Различие даёт только подмагниченная среда.", "A reciprocal device has S21 = S12. Only a magnetised medium makes them differ.");
    } else {
        static const char *const n[3][4] = { { "Z11", "Z12", "Z21", "Z22" }, { "Y11", "Y12", "Y21", "Y22" }, { "A", "B", "C", "D" } };
        const bool ohm = o[5].value > 0;
        c.yName = view == 2 ? QString("A, B, C, D") : view == 0 ? (ohm ? tr("Z, Ом", "Z, ohm") : QString("Z / Z0")) : ohm ? tr("Y, См", "Y, S") : QString("Y · Z0");
        const int only = o[7].index();
        for (int k = 0; k < 4; ++k) {
            if (only && only != k + 1)
                continue;
            c.series.push_back(line(QString("Re ") + n[view][k], color(k), x, y[2 * k]));
            c.series.push_back(line(QString("Im ") + n[view][k], color(k), x, y[2 * k + 1]));
            c.series.back().dashed = true;
        }
        c.note = tr("Плоскости отсчёта — плоскости входов. Z0 = 0 — значения в долях сопротивления входа. ", "The reference planes are the port planes. Z0 = 0: values relative to the port impedance. ") + magneticNote();
    }
    if (!second)
        c.note = tr("S12 и S22 не рассчитаны, вместо них принято допущение из списка. ", "S12 and S22 are not calculated; the assumption from the list is used. ") + c.note;
    c.header << c.xName;
    for (const Series &s : c.series) c.header << s.name;
    for (size_t i = 0; i < x.size(); ++i) {
        QStringList r{ number(x[i], 7) };
        for (const Series &s : c.series) r << number(s.y[i]);
        c.rows << r;
    }
    return c;
}

/// Ширина входа из файла .t рядом с файлом .s, мм; 0 — неизвестна.
double inputWidth(const QString &smatrix, int input)
{
    const QFileInfo s(smatrix);
    QFile f(s.dir().filePath(s.completeBaseName() + QString(".t")));
    if (!f.open(QIODevice::ReadOnly))
        return 0;
    const QByteArray head = f.read(65536);
    const tmcsens::Ports p = tmcsens::readPorts(head.constData(), size_t(head.size()));
    return input >= 1 && input <= int(p.port.size()) ? p.port[size_t(input - 1)].width * 1000 : 0;
}

Chart fault(const TMC_GR_DOC &doc, Options &o)
{
    const std::vector<Element> all = elements(doc, true);
    const int k = pick(o[0], names(all));
    if (k < 0)
        return nothing(noReflection());
    const Element &e = all[size_t(k)];
    const double width = o[2].value > 0 ? o[2].value : inputWidth(e.file, e.input);
    Values hz;
    for (const double f : e.freq) hz.push_back(f * 1e9);
    tmctdr::Line l = { width * 1e-3, o[1].index() - 1, o[3].value };
    if (l.mode < 0) {
        l.mode = e.mode;
        if (!(width > 0) || hz.front() <= l.cutoff()) l.mode = 0;
    }
    const bool smooth = true;
    const tmctdr::Response r = tmctdr::sampled(hz, e.s, l);
    const double step = r.value.size() < 5 ? 0 : tmctdr::resolution(r, l, 2, smooth), reach = r.value.size() < 5 ? 0 : tmctdr::reach(r, l, 2) - step;
    if (!(reach > step))
        return nothing(tr("Нужны хотя бы пять частот с близким шагом, на которых волна в подводящей линии распространяется: проверьте волну и ширину.",
                          "At least five closely spaced frequencies are needed at which the wave propagates in the feeding line: check the mode and the width."));
    const auto grid = [](double last) { Values z(2001); for (size_t i = 0; i < z.size(); ++i) z[i] = last * double(i) / 2000; return z; };
    const double floor = tmctdr::echoFloor(smooth);
    Values z = grid(reach);
    std::vector<tmctdr::Echo> found = tmctdr::echoes(z, tmctdr::profile(r, l, z, 2, smooth), floor, step);
    if (!found.empty())
        z = grid(qMin(reach, 1.3 * found.back().z + 2 * step));
    const Values p = tmctdr::profile(r, l, z, 2, smooth);
    found = tmctdr::echoes(z, p, floor, step);
    Chart c;
    c.xName = tr("Расстояние от входа, мм", "Distance from the input, mm");
    const int scale = o[4].index();
    c.yName = scale == 0 ? tr("Коэффициент отражения", "Reflection coefficient") : scale == 1 ? tr("Уровень отражения, дБ", "Reflection level, dB") : tr("КСВ", "VSWR");
    Values y;
    for (const double v : p) y.push_back(scale == 0 ? v : scale == 1 ? qMax(-80.0, 20 * std::log10(v + 1e-12)) : tmcsmith::vswr(qMin(v, 0.999)));
    c.series.push_back(line(e.name, e.color, scaled(z, 1000), y));
    c.header = { tr("Расстояние, мм", "Distance, mm"), tr("Задержка, нс", "Delay, ns"), tr("Модуль", "Magnitude"), tr("КСВ", "VSWR"), tr("Возвратные потери, дБ", "Return loss, dB") };
    const double v = l.velocity(0.5 * (r.at(0) + r.upper()));
    for (const tmctdr::Echo &q : found) {
        c.rows << QStringList{ number(q.z * 1000, 4), number(2 * q.z / v * 1e9, 4), number(q.level, 4), number(tmcsmith::vswr(q.level), 4), number(tmcsmith::returnLoss(q.level), 4) };
        c.labels.push_back({ q.z * 1000, y[size_t(std::lround(q.z / (z[1] - z[0])))], number(q.z * 1000, 4) });
    }
    c.note = !(width > 0) && o[1].index() == 0 ? tr("ВНИМАНИЕ: рядом с файлом .s нет файла .t, ширина входа неизвестна. Для волновода введите ширину и волну, иначе расстояния неверны. ",
                                                    "WARNING: there is no .t file next to the .s file, so the input width is unknown. For a waveguide enter the width and the mode, otherwise the distances are wrong. ") : QString();
    c.note += tr("Полоса %1–%2 ГГц: порознь видны места дальше %3 мм друг от друга, дальность %4 мм. Отражения с большего расстояния накладываются на ближние. "
                 "Расстояние — по подводящей линии: за диэлектриком оно больше настоящего.",
                 "Band %1-%2 GHz: places more than %3 mm apart are seen separately, range %4 mm. Reflections from farther away fold onto the near ones. "
                 "The distance is along the feeding line: behind a dielectric it is larger than the real one.")
                  .arg(number(r.at(0) * 1e-9, 4), number(r.upper() * 1e-9, 4), number(step * 1000, 3), number(reach * 1000, 4));
    return c;
}

Chart polarElements(const TMC_GR_DOC &doc, Options &o)
{
    const std::vector<Element> all = elements(doc, false);
    if (all.empty())
        return nothing(noElements());
    const bool db = o[0].index() == 1;
    const double range = o[1].value > 0 ? o[1].value : 40;
    double most = 0;
    for (const Element &e : all)
        for (const Complex &s : e.s) if (std::abs(s) > most) most = std::abs(s);
    const double top = db ? 5 * std::ceil(decibels(most) / 5 - 1e-6) : most;
    Chart c;
    QStringList rings;
    for (int i = 1; i <= 4; ++i) rings << (db ? number(top - range * (4 - i) / 4, 4) + tr(" дБ", " dB") : number(top * i / 4, 3));
    polarGrid(c, rings);
    c.xName = tr("f, ГГц", "f, GHz");
    c.header = { tr("Кривая", "Curve"), c.xName, "|S|", tr("|S|, дБ", "|S|, dB"), tr("Фаза, град", "Phase, deg") };
    for (const Element &e : all) {
        Series s;
        s.name = e.name;
        s.color = e.color;
        s.param = e.freq;
        for (size_t i = 0; i < e.s.size(); ++i) {
            const double m = std::abs(e.s[i]), r = db ? qMax(0.0, 1 + (decibels(m) - top) / range) : m / top;
            const Complex p = std::isfinite(m) ? std::polar(r, std::arg(e.s[i])) : Complex(kNone, 0);
            s.x.push_back(p.real());
            s.y.push_back(p.imag());
            if (std::isfinite(m)) c.rows << QStringList{ e.name, number(e.freq[i], 7), number(m), number(decibels(m)), number(std::arg(e.s[i]) * 180 / kPi) };
        }
        c.series.push_back(s);
    }
    c.note = tr("От центра — |S|, угол — фаза.", "The distance from the centre is |S|, the angle is the phase.");
    return c;
}

Chart phaseDifference(const TMC_GR_DOC &doc, Options &o)
{
    QStringList n;
    std::vector<int> id;
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i)
        if (doc.psGraph[i].OutFlag && doc.psGraph[i].nPoint > 0 && doc.psGraph[i].pFreq) { n << curveName(doc, i); id.push_back(i); }
    if (id.size() < 2)
        return nothing(tr("Нужны две кривые с данными.", "Two curves with data are needed."));
    const bool fresh = o[1].items.size() < 2;
    const int a = pick(o[0], n);
    int b = pick(o[1], n);
    if (fresh) { b = 1; o[1].value = 1; }
    const auto phase = [&](int k, Values &x) {
        const TMC_GR_DOC1 &g = doc.psGraph[id[size_t(k)]];
        for (int j = 0; j < g.nPoint; ++j) x.push_back(g.pFreq[j] * 1e-9);
        return TmcPhaseCurve(g, g.nPoint, false, false);
    };
    Values xa, xb;
    const Values pa = phase(a, xa), pb = phase(b, xb);
    Chart c;
    c.xName = frequencyName();
    c.yName = tr("Разность фаз, град", "Phase difference, deg");
    c.series.push_back(line(n[a] + QString(" - ") + n[b], color(0), xa, tmcphase::difference(xa, pa, xb, pb, 360)));
    breakJumps(c.series[0], 180);
    c.note = tr("arg A - arg B. Плюс: фаза A опережает фазу B (множитель времени exp(+jwt)).", "arg A - arg B. Positive: the phase of A leads that of B (time factor exp(+jwt)).");
    return c;
}

} // namespace

std::vector<Kind> TmcCharts(CTMCGROUTView *v)
{
    const TMC_GR_DOC *doc = v ? &v->GetDocument()->grdoc : nullptr;
    const auto of = [doc](Chart (*f)(const TMC_GR_DOC &, Options &)) { return [doc, f](Options &o) { return f(*doc, o); }; };
    const Option curve = choice(tr("Кривая:", "Curve:"), { "-" }), file = choice(tr("Файл:", "File:"), { "-" });
    return {
        { 0, tr("Диаграмма Смита", "Smith chart"),
          { choice(tr("Сетка:", "Grid:"), { tr("сопротивления", "impedance"), tr("проводимости", "admittance"), tr("обе", "both") }, 0, "SmithGrid"), value(tr("Круг КСВ:", "VSWR circle:"), 2, "SmithVswr"),
            value(tr("Z0, Ом (0 - в долях):", "Z0, ohm (0 - relative):"), 0, "SmithZ0"), kernelOption() }, of(smith) },
        { 1, tr("Полоса и резонансы", "Band and resonances"),
          { curve, value(tr("Уровень отражения, дБ:", "Reflection level, dB:"), -10, "BandReflection"), value(tr("передачи, дБ:", "transmission, dB:"), -3, "BandTransmission") }, of(band) },
        { 2, tr("Re и Im S, сопротивление входа", "Re and Im of S, input impedance"),
          { curve, choice(tr("Показать:", "Show:"), { "S", tr("сопротивление z = r + jx", "impedance z = r + jx") }), kernelOption() }, of(reIm) },
        { 3, tr("Согласующие цепи", "Matching networks"),
          { curve, value(tr("f, ГГц (0 - середина):", "f, GHz (0 - middle):"), 0), value(tr("Ширина волновода, мм (0 - ТЕМ):", "Waveguide width, mm (0 - TEM):"), 0, "MatchWidth"), value("eps:", 1, "MatchEps"), kernelOption() }, of(matching) },
        { 4, tr("Матрицы Z, Y, ABCD, невзаимность", "Z, Y, ABCD, non-reciprocity"),
          { file, choice(tr("Матрица:", "Matrix:"), { "Z", "Y", "ABCD", tr("S21 и S12", "S21 and S12") }, 0, "NetworkView"), choice(tr("Вход 1:", "Port 1:"), { "-" }), choice(tr("Вход 2:", "Port 2:"), { "-" }),
            choice(tr("Нет расчёта S12, S22:", "S12, S22 not calculated:"), { tr("не показывать", "do not show"), tr("взаимно и симметрично", "reciprocal and symmetric"), tr("взаимно и без потерь", "reciprocal and lossless") }, 1, "NetworkFill"),
            value(tr("Z0, Ом:", "Z0, ohm:"), 0, "NetworkZ0"), kernelOption(), choice(tr("Элемент:", "Element:"), { tr("все", "all"), "11 / A", "12 / B", "21 / C", "22 / D" }) }, of(network) },
        { 5, tr("Баланс мощности", "Power balance"), { file, choice(tr("Возбуждён вход:", "Excited port:"), { "-" }) }, of(balance) },
        { 6, tr("Расстояние до неоднородности по S11", "Distance to a discontinuity from S11"),
          { curve, choice(tr("Волна:", "Mode:"), { tr("авто", "auto"), tr("ТЕМ", "TEM"), "1", "2", "3" }), value(tr("Ширина, мм (0 - из файла .t):", "Width, mm (0 - from the .t file):"), 0), value("eps:", 1),
            choice(tr("Показать:", "Show:"), { tr("коэффициент отражения", "reflection coefficient"), tr("дБ", "dB"), tr("КСВ", "VSWR") }, 0, "FaultScale") }, of(fault) },
        { 7, tr("S на полярном графике", "S on a polar graph"), { choice(tr("Радиус:", "Radius:"), { "|S|", tr("|S|, дБ", "|S|, dB") }, 0, "PolarDb"), value(tr("Глубина, дБ:", "Depth, dB:"), 40, "PolarRange") }, of(polarElements) },
        { 8, tr("Разность фаз двух кривых", "Phase difference of two curves"), { choice("A:", { "-" }), choice("B:", { "-" }) }, of(phaseDifference) },
    };
}
size_t TmcChartStamp(CTMCGROUTView *v) { return tmcDocStamp(v->GetDocument()->grdoc); }
