/// @file signalpreview.cpp
/// @brief Реализация рисования формы сигнала и предпросмотра сигнала порта со спектром.
///
/// Часть интерфейса редактора заданий.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-signals
#include "signalpreview.h"

#include "emitter.h"
#include "expr.h"
#include "physics.h"
#include "sigfile.h"
#include "dtheme.h"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QRectF>
#include <QToolButton>

#include <algorithm>
#include <cmath>
#include "lang.h"

using namespace tpl;

namespace {

/// Число pi.
constexpr double kPi = 3.14159265358979323846;

/// Сколько точек берём на график и на спектр. Больше не нужно: пикселей меньше,
/// а спектр от четырёх тысяч выборок уже гладкий.
constexpr int kSamples = 4096;
/// Число столбиков спектра на картинке.
constexpr int kBins = 256;

/// Круглое число не меньше `v`: 1, 1.2, 1.5, 2, 2.5, 3, 4, 5, 6, 8 на степень десяти.
double roundUp(double v)
{
    const double p = std::pow(10.0, std::floor(std::log10(v)));
    for (double k : {1.0, 1.2, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 8.0})
        if (k * p >= v * (1 - 1e-9))
            return k * p;
    return 10 * p;
}

/// Шаг делений оси длиной `span`, на которой помещается `count` подписей.
double tickStep(double span, int count)
{
    const double raw = span / std::max(1, count), p = std::pow(10.0, std::floor(std::log10(raw)));
    for (double k : {1.0, 2.0, 5.0})
        if (k * p >= raw * (1 - 1e-9))
            return k * p;
    return 10 * p;
}

/// Оценка сверху на |a(t)| по выборкам — по ней масштабируем график.
/// @brief Возвращает максимум модуля по массиву (масштаб графика).
/// @param[in] v  выборки.
/// @return max |v[i]|; 1, если максимум меньше 1e-12 (пустой или нулевой сигнал).
double peakOf(const QVector<double> &v)
{
    double m = 0.0;
    for (double x : v)
        m = std::max(m, std::fabs(x));
    return m > 1e-12 ? m : 1.0;
}

} // namespace

void paintWaveform(QPainter *p, const QRectF &box, const Waveshape &w, bool grid)
{
    const TimeWindow sup = waveSupport(w);
    const double len = sup.length();
    if (len <= 0.0) {
        p->setPen(dtheme::textMute());
        p->drawText(box, Qt::AlignCenter, tpl::tr("нет сигнала", "no signal"));
        return;
    }

    const ExprProgram prog = waveProgram(w);

    // Точек берём с запасом по ширине: у меандра на 3.9 ГГц за 40 нс сто пятьдесят
    // периодов, и при одной выборке на пиксель картинка превратилась бы в муар.
    const int n = std::max(400, int(box.width()) * 4);
    QVector<double> v(n + 1);
    for (int i = 0; i <= n; ++i)
        v[i] = waveValue(w, sup.tMin + len * i / n, &prog);
    const double peak = peakOf(v);

    const double midY = box.center().y();
    if (grid) {
        p->setPen(QPen(dtheme::line(), 1, Qt::DashLine));
        p->drawLine(QPointF(box.left(), midY), QPointF(box.right(), midY));
    }

    QPainterPath path;
    for (int i = 0; i <= n; ++i) {
        const QPointF pt(box.left() + box.width() * i / n,
                         midY - (v.at(i) / peak) * (box.height() / 2 - 1));
        if (i == 0)
            path.moveTo(pt);
        else
            path.lineTo(pt);
    }
    p->setPen(QPen(dtheme::accent(), grid ? 1.2 : 1.4));
    p->setBrush(Qt::NoBrush);
    p->drawPath(path);
}

QPixmap waveformIcon(const Waveshape &w, const QSize &size, bool selected)
{
    QPixmap pm(size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(QPointF(0, 0), QSizeF(size)).adjusted(1, 1, -1, -1);
    p.setPen(QPen(selected ? dtheme::accent() : dtheme::line(), 1));
    p.setBrush(dtheme::bg());
    p.drawRoundedRect(r, 6, 6);
    paintWaveform(&p, r.adjusted(4, 4, -4, -4), w, false);
    return pm;
}

SignalPreview::SignalPreview(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(150);
    m_whole = new QToolButton(this);
    m_whole->setObjectName(QStringLiteral("signalWhole"));
    m_whole->setText(tpl::tr("весь расчёт", "whole run"));
    m_whole->setToolTip(tpl::tr("Показать всё время счёта, а не только участок с импульсом", "Show the whole run time, not only the part with the pulse"));
    m_whole->setCheckable(true);
    m_whole->setStyleSheet(QStringLiteral("QToolButton{border:1px solid %1;border-radius:4px;padding:0 6px;color:%2;background:transparent;}"
                                          "QToolButton:checked{border-color:%3;color:%3;}")
                               .arg(dtheme::line().name(), dtheme::textMute().name(), dtheme::accent().name()));
    m_whole->setFocusPolicy(Qt::NoFocus);
    m_whole->hide();
    connect(m_whole, &QToolButton::toggled, this, [this] {
        chooseSpan();
        update();
    });
}

void SignalPreview::resizeEvent(QResizeEvent *)
{
    m_whole->adjustSize();
    m_whole->move(width() - m_whole->width() - 9, 6);
}

void SignalPreview::chooseSpan()
{
    // Ось начинается с нуля: сдвиг импульса по времени должен быть виден.
    m_shown = m_project.timeMax;
    int last = int(m_samples.size()) - 1;
    while (last > 0 && std::fabs(m_samples.at(last)) < 0.005 * m_peak && !(m_guide.valid() && std::fabs(m_guide.samples.at(last)) > 0.05 * m_guide.peak))
        --last;
    const double end = m_samples.size() > 1 ? m_project.timeMax * last / (m_samples.size() - 1) : m_project.timeMax;
    const bool part = end > 0 && roundUp(1.15 * end) < 0.8 * m_project.timeMax;
    if (part && !m_whole->isChecked())
        m_shown = roundUp(1.15 * end);
    m_whole->setVisible(part);
}



void SignalPreview::setPort(const Port &port, const Project &project)
{
    m_port = port;
    m_project = project;
    if (m_project.timeMax <= 0.0)
        m_project.timeMax = 1.0;
    if (m_project.freqs.isEmpty())
        m_project.freqs = {4.0};
    resample();
    update();
}

/// Повторяет формулу ядра. Держать в согласии с ampExpression() и waveValue(): если
/// разойдутся, график начнёт врать — а он тут именно для того, чтобы не врал.
double SignalPreview::sampleAt(double t) const
{
    const TimeWindow w = portWindow(m_port, m_project.timeMax);
    if (t < w.tMin || t > w.tMax)
        return 0.0; // окно режет резко — без фронтов

    if (m_port.signal.source == SignalSource::File) {
        // Значение из файла. Программу формулы разбирать на каждую выборку нельзя —
        // она разобрана один раз в resample(), поэтому здесь путь без неё, а с ней
        // считает resample().
        return waveValue(m_port.signal.wave, t);
    }

    // Ядро излучает Amp·sin(2πft − Faza): Faza — запаздывание.
    // t в нс, f в ГГц: 2*pi*f*t даёт радианы без множителей.
    // У плавного импульса гребень несущей стоит на вершине огибающей — как в задании.
    const double f = m_project.freqs.first();
    const double crest = m_port.signal.shape == SignalShape::Smooth ? 2 * kPi * f * m_port.signal.center - kPi / 2 : 0.0;
    return envelopeAt(t) * std::sin(2 * kPi * f * t - crest - m_port.signal.phase);
}

double SignalPreview::envelopeAt(double t) const
{
    double amp = m_port.signal.amplitude;
    if (m_port.signal.shape == SignalShape::Gaussian && m_port.signal.duration > 0.0) {
        const double x = (t - m_port.signal.center) / m_port.signal.duration;
        amp *= std::exp(-x * x);
    } else if (m_port.signal.shape == SignalShape::Smooth && m_port.signal.duration > 0.0) {
        const double x = (t - m_port.signal.center) / m_port.signal.duration;
        amp *= std::fabs(x) < 0.5 ? 0.5 + 0.5 * std::cos(2 * kPi * x) : 0.0;
    } else if (m_port.signal.shape == SignalShape::Expression) {
        amp = m_amp.eval({{QStringLiteral("t"), t},
                          {QStringLiteral("f"), m_project.freqs.first()}}).value_or(0.0);
    }
    return amp;
}

void SignalPreview::resample()
{
    m_samples.clear();
    m_spec.clear();
    m_peak = 1.0;
    m_specMax = 1.0;
    m_scale = 1.0;
    m_guide = GuideWave();
    m_specGuide.clear();

    m_whole->hide();
    if (!m_port.active)
        return;

    const bool file = m_port.signal.source == SignalSource::File;
    const ExprProgram prog = file ? waveProgram(m_port.signal.wave) : ExprProgram();
    m_amp = ExprProgram::compile(m_port.signal.ampExpr); // разбираем один раз на график
    const TimeWindow win = portWindow(m_port, m_project.timeMax);

    // Выборок — не меньше четырёх на период верхней частоты сигнала.
    //
    // ⚠️ Раньше их всегда было 4096, и гребёнка до 100 ГГц на 20 нс шла почти по
    // частоте Найквиста: верхний тон рисовался как попало, а спектр за ним не значил
    // ничего. Потолок 65536 — дальше картинке уже нечего добавить.
    double fTopWave = 2.0 * m_project.freqs.first();
    if (file) {
        const Band b = waveBand(m_port.signal.wave);
        if (b.known)
            fTopWave = std::max(fTopWave, 1.3 * b.hi);
    }
    int nSamples = kSamples;
    while (nSamples < 65536 && nSamples < m_project.timeMax * fTopWave * 4.0)
        nSamples *= 2;
    m_samples.resize(nSamples);
    const double dt = m_project.timeMax / (nSamples - 1);
    for (int i = 0; i < nSamples; ++i) {
        const double t = dt * i;
        double a = 0.0;
        if (t >= win.tMin && t <= win.tMax)
            a = file ? waveValue(m_port.signal.wave, t, &prog) : sampleAt(t);
        m_samples[i] = a;
    }
    m_peak = peakOf(m_samples);
    // Вершина импульса может попасть между выборками, а подпись должна назвать заданную амплитуду.
    if (!file && m_port.signal.shape == SignalShape::Smooth && m_port.signal.center >= win.tMin && m_port.signal.center <= win.tMax)
        m_peak = std::max(m_peak, std::fabs(sampleAt(m_port.signal.center)));
    m_scale = m_peak;
    chooseSpan();

    // До какой частоты смотреть. С запасом за полосу: важно ВИДЕТЬ, что гармоники
    // уехали за одномодовый диапазон, а не догадываться об этом.
    const double carrier = m_project.freqs.first();
    double top = 2.0 * carrier;
    if (file) {
        const Band b = waveBand(m_port.signal.wave);
        if (b.known && b.hi > 0.0)
            top = std::max(top, 1.3 * b.hi);
    }
    // Выше частоты Найквиста наших выборок спектр всё равно не значит ничего.
    m_fMax = std::min(top, 0.5 / dt);
    if (m_fMax <= 0.0)
        m_fMax = 1.0;

    // БПФ с двукратным дополнением нулями, а в каждый столбик картинки — МАКСИМУМ по
    // попавшим в него частотам.
    //
    // ⚠️ Раньше спектр считался в 256 точках, по одной на столбик. Линия гребёнки
    // шириной 1/TIME (0.05 ГГц при 20 нс) уже шага между точками (0.4 ГГц на полосе
    // до 100 ГГц), и половина тонов проскакивала между ними: десять тонов рисовались
    // шестью пиками. Максимум по столбику узкую линию не теряет никогда.
    m_spec = binned(m_samples, dt);
    m_specMax = peakOf(m_spec);

    // Волна внутри волновода: только у H10 и только у сигнала с полосой — одну частоту волновод не искажает.
    const double aperture = m_port.to - m_port.from, eps = portEps(m_project, m_port);
    const Band band = signalBand(m_port.signal, carrier, m_project.timeMax);
    if (m_port.mode != PortMode::H10 || !(aperture > 0.0) || !(eps > 0.0) || (band.known && band.width() < 0.05 * carrier))
        return;
    m_guide = guideWave(m_samples, dt, carrier, cutoffH10(aperture, eps), aperture, eps, file && !waveTones(m_port.signal.wave).isEmpty());
    if (!m_guide.valid())
        return;
    m_specGuide = binned(m_guide.samples, dt);
    m_specMax = std::max(m_specMax, peakOf(m_specGuide));
    m_scale = std::max(m_peak, m_guide.peak);
    chooseSpan();
}

QVector<double> SignalPreview::binned(const QVector<double> &a, double dt) const
{
    QVector<double> re, im, spec(kBins, 0.0);
    signalSpectrum(a, &re, &im);
    const int nfft = int(re.size());
    const double df = 1.0 / (nfft * dt); // ГГц на отсчёт БПФ
    for (int k = 1; k < nfft / 2; ++k) {
        const double f = k * df;
        if (f >= m_fMax)
            break;
        const int bin = std::min(kBins - 1, int(f / m_fMax * kBins));
        spec[bin] = std::max(spec.at(bin), std::hypot(re.at(k), im.at(k)));
    }
    // Короткий счёт: отсчётов БПФ меньше, чем столбиков. Пустые столбики — между соседними отсчётами.
    if (m_fMax / kBins < df) {
        for (int bin = 0; bin < kBins; ++bin) {
            const double at = (bin + 0.5) * m_fMax / kBins / df;
            const int k = std::min(int(at), nfft / 2 - 2);
            const double a = std::hypot(re.at(k), im.at(k)), b = std::hypot(re.at(k + 1), im.at(k + 1));
            spec[bin] = std::max(spec.at(bin), a + (b - a) * (at - k));
        }
    }
    return spec;
}

void SignalPreview::paintTime(QPainter *p, const QRectF &box) const
{
    // Подписям — своя полоса сверху. Без неё кривая перечёркивала текст: у меандра
    // она заполняет всю высоту, у импульса лезет ровно в левый верхний угол, где
    // стоит «a(t), пик». Читать такое нельзя.
    const double head = 14.0;
    p->setPen(dtheme::textMute());
    p->drawText(QRectF(box.left() + 2, box.top(), box.width() - 4, head),
                Qt::AlignLeft | Qt::AlignVCenter,
                tpl::tr("Сигнал a(t), пик %1", "Signal a(t), peak %1").arg(m_peak, 0, 'g', 3));
    if (m_guide.valid()) {
        p->setPen(dtheme::warn());
        p->drawText(QRectF(box.left() + 2, box.top() + head, box.width() - 4, head), Qt::AlignLeft | Qt::AlignVCenter,
                    tpl::tr("Внутри волновода, %1 мм от входа: пик %2", "Inside the waveguide, %1 mm from the port: peak %2")
                        .arg(m_port.to - m_port.from, 0, 'g', 4).arg(m_guide.peak, 0, 'g', 3));
    }

    const QFontMetricsF fm(p->font());
    const double left = fm.horizontalAdvance(QStringLiteral("-0.000")) + 4;
    const QRectF plot = box.adjusted(left, (m_guide.valid() ? 2 : 1) * head + 6, -2, -fm.height() - 2);
    const double midY = plot.center().y();
    const TimeWindow win = portWindow(m_port, m_project.timeMax);
    const auto xOf = [&](double t) { return plot.left() + plot.width() * t / m_shown; };
    const auto yOf = [&](double a) { return midY - (a / m_scale) * (plot.height() / 2 - 1); };

    // Деления: время в нс и амплитуда.
    const double step = tickStep(m_shown, std::max(2, int(plot.width() / 60)));
    for (int k = 0; k * step <= m_shown * (1 + 1e-9); ++k) {
        const double x = xOf(k * step);
        const QString text = k == 0 ? QStringLiteral("0") : QString::number(k * step, 'g', 5);
        p->setPen(QPen(dtheme::line(), 1));
        p->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        p->setPen(dtheme::textMute());
        const double w = fm.horizontalAdvance(text);
        if (x + w / 2 < plot.right() - fm.horizontalAdvance(tpl::tr("нс", "ns")) - 6)
            p->drawText(QPointF(std::max(plot.left(), x - w / 2), plot.bottom() + fm.ascent() + 2), text);
    }
    p->drawText(QRectF(plot.left(), plot.bottom() + 2, plot.width(), fm.height()), Qt::AlignRight | Qt::AlignTop, tpl::tr("нс", "ns"));
    for (double a : {m_scale, 0.0, -m_scale}) {
        p->setPen(QPen(dtheme::line(), 1, a == 0.0 ? Qt::DashLine : Qt::SolidLine));
        p->drawLine(QPointF(plot.left(), yOf(a)), QPointF(plot.right(), yOf(a)));
        p->setPen(dtheme::textMute());
        p->drawText(QRectF(box.left(), yOf(a) - fm.height() / 2, left - 4, fm.height()), Qt::AlignRight | Qt::AlignVCenter, QString::number(a, 'g', 3));
    }
    p->save();
    p->setClipRect(plot.adjusted(-1, -1, 1, 1));

    // Огибающая и центр импульса, заданного формулой.
    const SignalShape shape = m_port.signal.shape;
    if (m_port.signal.source == SignalSource::Formula && (shape == SignalShape::Gaussian || shape == SignalShape::Smooth || shape == SignalShape::Expression)) {
        QPainterPath up, down;
        for (int i = 0; i <= 400; ++i) {
            const double t = m_shown * i / 400, a = envelopeAt(t);
            i ? up.lineTo(xOf(t), yOf(a)) : up.moveTo(xOf(t), yOf(a));
            i ? down.lineTo(xOf(t), yOf(-a)) : down.moveTo(xOf(t), yOf(-a));
        }
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(dtheme::textMute(), 1, Qt::DashLine));
        p->drawPath(up);
        p->drawPath(down);
        if (shape != SignalShape::Expression)
            p->drawLine(QPointF(xOf(m_port.signal.center), plot.top()), QPointF(xOf(m_port.signal.center), plot.bottom()));
    }

    // Границы окна — там сигнал обрывается резко, и это надо видеть.
    if (win.tMin > 0.0 || win.tMax < m_project.timeMax) {
        p->setPen(QPen(dtheme::warn(), 1, Qt::DotLine));
        if (win.tMin > 0.0)
            p->drawLine(QPointF(xOf(win.tMin), plot.top()), QPointF(xOf(win.tMin), plot.bottom()));
        if (win.tMax < m_project.timeMax) {
            p->drawLine(QPointF(xOf(win.tMax), plot.top()), QPointF(xOf(win.tMax), plot.bottom()));
            // «Дальше ноль» — заливкой, чтобы зануление читалось без подписи.
            QColor shade = dtheme::warn();
            shade.setAlpha(18);
            p->fillRect(QRectF(xOf(win.tMax), plot.top(), plot.right() - xOf(win.tMax),
                               plot.height()),
                        shade);
        }
    }

    const int n = std::max(2, int(std::ceil((m_samples.size() - 1) * m_shown / m_project.timeMax)) + 1);
    const int px = std::max(1, int(plot.width()));
    p->setBrush(Qt::NoBrush);
    const auto curve = [&](const QVector<double> &a, const QColor &color) {
        p->setPen(QPen(color, 1.2));
        if (n > 2 * px) {
            // Выборок больше, чем пикселей: по столбику — вертикаль от минимума до
            // максимума. Ломаная через все точки дала бы ложный «узор биений» — муар от
            // того, что десятки периодов ложатся в один пиксель.
            for (int x = 0; x < px; ++x) {
                // С последней выборкой прошлого столбика: иначе кривая рвётся на штрихи.
                const int i0 = std::max(0, int(qint64(n) * x / px) - 1), i1 = std::max(i0 + 1, int(qint64(n) * (x + 1) / px));
                double lo = a.at(i0), hi = lo;
                for (int i = i0; i < std::min(i1, n); ++i) {
                    lo = std::min(lo, a.at(i));
                    hi = std::max(hi, a.at(i));
                }
                const double xx = plot.left() + x + 0.5;
                p->drawLine(QPointF(xx, yOf(hi)), QPointF(xx, yOf(lo)));
            }
            return;
        }
        QPainterPath path;
        for (int i = 0; i < n; ++i) {
            const QPointF pt(xOf(m_project.timeMax * i / (m_samples.size() - 1)), yOf(a.at(i)));
            i ? path.lineTo(pt) : path.moveTo(pt);
        }
        p->drawPath(path);
    };
    curve(m_samples, dtheme::accent());
    if (m_guide.valid())
        curve(m_guide.samples, dtheme::warn());
    p->restore();
}

void SignalPreview::paintSpectrum(QPainter *p, const QRectF &box) const
{
    const double head = 14.0;
    p->setPen(dtheme::textMute());
    p->drawText(QRectF(box.left() + 2, box.top(), box.width() - 4, head),
                Qt::AlignLeft | Qt::AlignVCenter, tpl::tr("спектр", "spectrum"));
    p->drawText(QRectF(box.left() + 2, box.top(), box.width() - 4, head),
                Qt::AlignRight | Qt::AlignVCenter,
                tpl::tr("ГГц", "GHz"));

    const QFontMetricsF fm(p->font());
    const double left = fm.horizontalAdvance(QStringLiteral("-0.000")) + 4;     // под временем, вровень с ним
    const QRectF plot = box.adjusted(left, head, -2, -fm.height() - 2);
    const auto xOf = [&](double f) { return plot.left() + plot.width() * f / m_fMax; };

    const double step = tickStep(m_fMax, std::max(2, int(plot.width() / 60)));
    p->setPen(dtheme::textMute());
    for (int k = 0; k * step <= m_fMax * (1 + 1e-9); ++k) {
        const QString text = QString::number(k * step, 'g', 5);
        const double w = fm.horizontalAdvance(text);
        p->drawText(QPointF(std::clamp(xOf(k * step) - w / 2, plot.left(), plot.right() - w), plot.bottom() + fm.ascent() + 2), text);
    }

    // Одномодовый диапазон апертуры: между отсечками H10 и H20 порт одномодовый, и
    // только там матрица рассеяния означает то, что от неё ждут.
    const double a = m_port.to - m_port.from;
    if (a > 0.0 && m_port.mode == PortMode::H10) {
        const double fc10 = cutoffH10(a, m_port.eps);
        const double fc20 = cutoffH20(a, m_port.eps);
        QColor good = dtheme::ok();
        good.setAlpha(22);
        p->fillRect(QRectF(xOf(std::min(fc10, m_fMax)), plot.top(),
                           xOf(std::min(fc20, m_fMax)) - xOf(std::min(fc10, m_fMax)),
                           plot.height()),
                    good);
        p->setPen(QPen(dtheme::textMute(), 1, Qt::DotLine));
        for (double f : {fc10, fc20}) {
            if (f < m_fMax)
                p->drawLine(QPointF(xOf(f), plot.top()), QPointF(xOf(f), plot.bottom()));
        }
    }

    // FREQ — частота согласования порта.
    const double f0 = m_project.freqs.first();
    if (f0 > 0.0 && f0 < m_fMax) {
        p->setPen(QPen(dtheme::accent(), 1, Qt::DashLine));
        p->drawLine(QPointF(xOf(f0), plot.top()), QPointF(xOf(f0), plot.bottom()));
    }

    QPainterPath path;
    path.moveTo(plot.bottomLeft());
    const int n = m_spec.size();
    for (int k = 0; k < n; ++k) {
        const double x = plot.left() + plot.width() * (k + 0.5) / n;
        const double y = plot.bottom() - (m_spec.at(k) / m_specMax) * (plot.height() - 2);
        path.lineTo(QPointF(x, y));
    }
    path.lineTo(plot.bottomRight());
    path.closeSubpath();
    QColor fill = dtheme::accent();
    fill.setAlpha(60);
    p->setPen(QPen(dtheme::accent(), 1.0));
    p->setBrush(fill);
    p->drawPath(path);

    if (!m_guide.valid())
        return;
    QPainterPath inside;
    for (int k = 0; k < m_specGuide.size(); ++k) {
        const QPointF pt(plot.left() + plot.width() * (k + 0.5) / m_specGuide.size(), plot.bottom() - m_specGuide.at(k) / m_specMax * (plot.height() - 2));
        k ? inside.lineTo(pt) : inside.moveTo(pt);
    }
    p->setPen(QPen(dtheme::warn(), 1.2));
    p->setBrush(Qt::NoBrush);
    p->drawPath(inside);
}

void SignalPreview::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = rect().adjusted(1, 1, -1, -1);
    p.setPen(QPen(dtheme::line(), 1));
    p.setBrush(dtheme::bg());
    p.drawRoundedRect(r, 10, 10);

    if (!m_port.active || m_samples.isEmpty()) {
        p.setPen(dtheme::textMute());
        p.drawText(r, Qt::AlignCenter,
                   m_port.active ? tpl::tr("сигнала нет", "no signal")
                                 : tpl::tr("порт пассивный — не возбуждается", "passive port — not excited"));
        return;
    }

    const double pad = 8.0;
    const QRectF area = r.adjusted(pad, pad, -pad, -pad);
    if (!m_spectrum || area.height() < 90) {
        paintTime(&p, area);
        return;
    }

    // Времени — две трети, спектру — треть: смотрят чаще на форму.
    const double gap = 6.0;
    const double hTime = (area.height() - gap) * 0.62;
    paintTime(&p, QRectF(area.left(), area.top(), area.width(), hTime));
    paintSpectrum(&p, QRectF(area.left(), area.top() + hTime + gap, area.width(),
                             area.height() - hTime - gap));
}
