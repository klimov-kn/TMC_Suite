/// @file plasmabandstrip.cpp
/// @brief Рисование полосы частот с зонами плазмы (`PlasmaBandStrip`).
/// @see https://www.tamic.ru/docs/theory/plasma.html#cutoffs
#include "plasmabandstrip.h"

#include "dtheme.h"
#include "lang.h"

#include <QPainter>

#include <algorithm>

PlasmaBandStrip::PlasmaBandStrip(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("plasmaBandStrip"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QVector<PlasmaBandStrip::Zone> PlasmaBandStrip::zones(const tpl::PlasmaBands &pb, double lo, double hi)
{
    QVector<Zone> out;
    if (!(hi > lo))
        return out;
    QVector<double> cut{lo, hi};
    for (double f : {pb.fL, pb.fUH, pb.fR})
        if (pb.fp > 0.0 && f > lo && f < hi)
            cut << f;
    std::sort(cut.begin(), cut.end());
    for (int i = 0; i + 1 < cut.size(); ++i) {
        if (!(cut[i + 1] > cut[i]))
            continue; // B = 0: f_L = f_UH = f_R, зона между ними пустая
        const bool opaque = tpl::isPlasmaOpaque(pb, (cut[i] + cut[i + 1]) / 2.0);
        if (!out.isEmpty() && out.last().opaque == opaque)
            out.last().hi = cut[i + 1];
        else
            out << Zone{cut[i], cut[i + 1], opaque};
    }
    return out;
}

void PlasmaBandStrip::setData(const tpl::PlasmaBands &pb, double lo, double hi, double f)
{
    m_pb = pb;
    m_lo = lo;
    m_hi = hi;
    m_f = f;
    update();
}

void PlasmaBandStrip::paintEvent(QPaintEvent *)
{
    if (!(m_hi > m_lo))
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QFontMetricsF fm(font());
    const QRectF bar(8, 4, width() - 16, 26);
    const auto x = [&](double f) { return bar.left() + (f - m_lo) / (m_hi - m_lo) * bar.width(); };

    double textEnd = -1e9; // правый край последней подписи под полосой
    const auto under = [&](double f, const QString &t, const QColor &c) {
        const double w = fm.horizontalAdvance(t);
        const double left = std::clamp(x(f) - w / 2.0, bar.left(), std::max(bar.left(), bar.right() - w));
        if (left < textEnd + 6)
            return; // место занято соседней подписью
        p.setPen(c);
        p.drawText(QPointF(left, bar.bottom() + 6 + fm.ascent()), t);
        textEnd = left + w;
    };

    const QVector<Zone> zs = zones(m_pb, m_lo, m_hi);
    for (const Zone &z : zs) {
        const QRectF r(x(z.lo), bar.top(), x(z.hi) - x(z.lo), bar.height());
        QColor c = z.opaque ? dtheme::danger() : dtheme::ok();
        c.setAlpha(z.opaque ? 90 : 70);
        p.fillRect(r, c);
        if (z.opaque) {
            c.setAlpha(150);
            p.fillRect(r, QBrush(c, Qt::BDiagPattern));
        }
        const QString t = z.opaque ? tpl::tr("не проходит", "blocked") : tpl::tr("проходит", "passes");
        if (fm.horizontalAdvance(t) + 8 < r.width()) {
            p.setPen(dtheme::text());
            p.drawText(r, Qt::AlignCenter, t);
        }
    }
    p.setPen(QPen(dtheme::line(), 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawRect(bar);

    // Резонанс есть только с полем B: без него f_UH = f_p — обычная отсечка.
    const bool resonance = m_pb.fce > 0.0 && m_pb.fUH > m_lo && m_pb.fUH < m_hi;
    if (resonance) {
        p.setPen(QPen(dtheme::warn(), 2.5));
        p.drawLine(QPointF(x(m_pb.fUH), bar.top() - 2), QPointF(x(m_pb.fUH), bar.bottom() + 2));
    }
    if (m_f >= m_lo && m_f <= m_hi) {
        p.setPen(QPen(dtheme::text(), 1.6, Qt::DashLine));
        p.drawLine(QPointF(x(m_f), bar.top() - 2), QPointF(x(m_f), bar.bottom() + 2));
    }

    under(m_lo, QString::number(m_lo, 'g', 4), dtheme::textDim());
    QVector<QPair<double, QString>> marks;
    if (m_pb.fp > 0.0) {
        if (m_pb.fce > 0.0) {
            marks << qMakePair(m_pb.fL, QStringLiteral("f_L")) << qMakePair(m_pb.fR, QStringLiteral("f_R"));
            marks << qMakePair(m_pb.fUH, tpl::tr("резонанс", "resonance"));
        } else {
            marks << qMakePair(m_pb.fp, QStringLiteral("f_p"));
        }
    }
    std::sort(marks.begin(), marks.end());
    const QString end = tpl::tr("%1 ГГц", "%1 GHz").arg(QString::number(m_hi, 'g', 4));
    const double endLeft = bar.right() - fm.horizontalAdvance(end);
    for (const auto &m : std::as_const(marks)) {
        const QString t = QStringLiteral("%1 %2").arg(m.second, QString::number(m.first, 'g', 4));
        if (m.first > m_lo && m.first < m_hi && x(m.first) + fm.horizontalAdvance(t) / 2.0 < endLeft - 6)
            under(m.first, t, m.second.startsWith(QLatin1String("f_")) ? dtheme::textDim() : dtheme::warn());
    }
    under(m_hi, end, dtheme::textDim());
}
