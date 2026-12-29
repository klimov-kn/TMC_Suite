/// @file profiledialog.cpp
/// @brief Окно «Профиль концентрации» (`ProfileDialog`) и его график.
/// @see https://www.tamic.ru/docs/theory/plasma.html
#include "profiledialog.h"
#include "numberinput.h"

#include "dtheme.h"
#include "expr.h"
#include "lang.h"
#include "physics.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using namespace tpl;

/// @brief График N вдоль профиля и уровни критической концентрации на краях полосы задания.
class ProfilePlot : public QWidget
{
public:
    /// Уровень с подписью.
    struct Level {
        double n = 0; ///< концентрация, м^-3
        QString text; ///< подпись
    };

    explicit ProfilePlot(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(190);
        setObjectName(QStringLiteral("profilePlot"));
    }

    QVector<QPointF> points; ///< x — координата, мм; y — N, м^-3
    QVector<Level> levels;   ///< критические концентрации
    QString xTitle;          ///< подпись оси координаты

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QFontMetricsF fm(font());
        const QRectF area(8, fm.height() + 4, width() - 16, height() - 2 * fm.height() - 12);
        p.setPen(dtheme::line());
        p.drawRect(area);
        if (points.size() < 2)
            return;
        const double x0 = points.first().x(), x1 = points.last().x();
        double top = 0;
        for (const QPointF &q : points)
            top = std::max(top, q.y());
        // Уровень выше профиля больше чем вдвое на график не ставим: он прижал бы кривую ко дну.
        const double peak = top;
        for (const Level &l : levels)
            if (l.n <= 2 * peak)
                top = std::max(top, l.n);
        top *= 1.08;
        const auto at = [&](double x, double n) {
            return QPointF(area.left() + (x - x0) / (x1 - x0) * area.width(), area.bottom() - n / top * area.height());
        };
        double lastY = -1e9;
        for (const Level &l : levels) {
            if (l.n > top)
                continue;
            const double y = at(x0, l.n).y();
            p.setPen(QPen(dtheme::warn(), 1, Qt::DashLine));
            p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
            if (std::fabs(y - lastY) > fm.height())
                p.drawText(QPointF(area.left() + 4, y - 3), l.text);
            lastY = y;
        }
        QPainterPath path(at(points[0].x(), points[0].y()));
        for (const QPointF &q : points)
            path.lineTo(at(q.x(), q.y()));
        p.setPen(QPen(dtheme::accent(), 2));
        p.drawPath(path);
        p.setPen(dtheme::textDim());
        p.drawText(QPointF(area.left(), fm.ascent()), tpl::tr("N, м^-3; верх %1", "N, m^-3; top %1").arg(top, 0, 'g', 3));
        const double base = area.bottom() + 4 + fm.ascent();
        const QString right = QString::number(x1, 'g', 5);
        p.drawText(QPointF(area.left(), base), QString::number(x0, 'g', 5));
        p.drawText(QPointF(area.right() - fm.horizontalAdvance(right), base), right);
        p.drawText(QPointF(area.center().x() - fm.horizontalAdvance(xTitle) / 2, base), xTitle);
    }
};

ProfileDialog::ProfileDialog(const Shape &shape, const QVector<double> &freqs, QWidget *parent)
    : QDialog(parent), m_shape(shape), m_freqs(freqs)
{
    std::sort(m_freqs.begin(), m_freqs.end());
    setWindowTitle(tpl::tr("Профиль концентрации N", "Density profile N"));
    setMinimumWidth(480);
    auto *root = new QVBoxLayout(this);
    m_form = new QFormLayout;
    root->addLayout(m_form);

    m_kind = new QComboBox;
    m_kind->setObjectName(QStringLiteral("profileKind"));
    m_kind->addItem(tpl::tr("Линейный", "Linear"), int(ProfileKind::Linear));
    m_kind->addItem(tpl::tr("Параболический", "Parabolic"), int(ProfileKind::Parabolic));
    m_kind->addItem(tpl::tr("Экспоненциальный", "Exponential"), int(ProfileKind::Exponential));
    m_kind->addItem(tpl::tr("Гауссов", "Gaussian"), int(ProfileKind::Gaussian));
    m_kind->addItem(tpl::tr("Эпштейн, плавная граница", "Epstein, smooth boundary"), int(ProfileKind::EpsteinStep));
    m_kind->addItem(tpl::tr("Эпштейн, симметричный слой", "Epstein, symmetric layer"), int(ProfileKind::EpsteinLayer));
    m_kind->setCurrentIndex(1);
    m_form->addRow(tpl::tr("Вид:", "Kind:"), m_kind);

    m_axis = new QComboBox;
    m_axis->setObjectName(QStringLiteral("profileAxis"));
    m_axis->addItem(tpl::tr("вдоль X", "along X"), int(ProfileAxis::X));
    m_axis->addItem(tpl::tr("вдоль Y", "along Y"), int(ProfileAxis::Y));
    m_axis->addItem(tpl::tr("от центра фигуры", "from the shape center"), int(ProfileAxis::Radius));
    m_axis->setCurrentIndex(shape.kind == ShapeKind::Circle ? 2 : 0);
    m_form->addRow(tpl::tr("Направление:", "Direction:"), m_axis);
    m_reversed = new QCheckBox(tpl::tr("максимум с другой стороны", "maximum on the other side"));
    m_reversed->setObjectName(QStringLiteral("profileReversed"));
    m_form->addRow(QString(), m_reversed);

    const double old = shape.plasma.nFormula.trimmed().isEmpty() ? shape.plasma.n : 0.0;
    m_peak = new QLineEdit(QString::number(old > 0 ? old : 1e18, 'g', 6));
    tmcui::watchNumber(m_peak);
    m_peak->setObjectName(QStringLiteral("profilePeak"));
    m_form->addRow(tpl::tr("Наибольшая N, м^-3:", "Highest N, m^-3:"), m_peak);
    m_edge = new QLineEdit(QStringLiteral("0"));
    tmcui::watchNumber(m_edge);
    m_edge->setObjectName(QStringLiteral("profileEdge"));
    m_form->addRow(tpl::tr("Наименьшая N, м^-3:", "Lowest N, m^-3:"), m_edge);
    m_width = new tmcui::NumberBox;
    m_width->setObjectName(QStringLiteral("profileWidth"));
    m_width->setRange(0, 1e5);
    m_width->setDecimals(3);
    m_width->setSuffix(tpl::tr(" мм", " mm"));
    m_width->setSpecialValueText(tpl::tr("четверть фигуры", "a quarter of the shape"));
    m_form->addRow(tpl::tr("Ширина w:", "Width w:"), m_width);

    m_plot = new ProfilePlot;
    root->addWidget(m_plot, 1);
    m_note = new QLabel;
    m_note->setObjectName(QStringLiteral("profileNote"));
    m_note->setProperty("mute", true);
    m_note->setWordWrap(true);
    root->addWidget(m_note);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    m_ok->setText(tpl::tr("Поставить в поле N", "Put into field N"));
    m_ok->setProperty("accent", true);
    buttons->button(QDialogButtonBox::Cancel)->setText(tpl::tr("Отмена", "Cancel"));
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    for (QComboBox *c : {m_kind, m_axis})
        connect(c, &QComboBox::currentIndexChanged, this, &ProfileDialog::refresh);
    for (QLineEdit *e : {m_peak, m_edge})
        connect(e, &QLineEdit::textChanged, this, &ProfileDialog::refresh);
    connect(m_reversed, &QCheckBox::toggled, this, &ProfileDialog::refresh);
    connect(m_width, &QDoubleSpinBox::valueChanged, this, &ProfileDialog::refresh);
    refresh();
}

void ProfileDialog::refresh()
{
    DensityProfile prof;
    prof.kind = ProfileKind(m_kind->currentData().toInt());
    prof.axis = ProfileAxis(m_axis->currentData().toInt());
    prof.reversed = m_reversed->isChecked();
    prof.width = m_width->value();
    const bool okPeak = tmcui::readNumber(m_peak->text(), &prof.peak), okEdge = tmcui::readNumber(m_edge->text(), &prof.edge);
    m_form->setRowVisible(m_width, profileHasWidth(prof.kind));
    m_form->setRowVisible(m_reversed, !profileSymmetric(prof.kind));

    const bool valid = okPeak && okEdge && prof.peak > 0 && prof.edge >= 0 && prof.edge < prof.peak;
    m_formula = valid ? profileFormula(prof, m_shape) : QString();
    m_ok->setEnabled(!m_formula.isEmpty());
    m_plot->points.clear();
    m_plot->levels.clear();
    if (m_formula.isEmpty()) {
        m_note->setText(tpl::tr("Нужны числа: наибольшая N больше нуля, наименьшая — от нуля и меньше наибольшей.",
                                "Numbers are needed: the highest N above zero, the lowest from zero and below the highest."));
        m_plot->update();
        return;
    }

    // График — по той же формуле, что уйдёт в задание.
    double xLo = 0, xHi = 0, yLo = 0, yHi = 0;
    m_shape.bounds(&xLo, &xHi, &yLo, &yHi);
    const bool circle = m_shape.kind == ShapeKind::Circle;
    const QPointF c = circle ? m_shape.center : QPointF((xLo + xHi) / 2, (yLo + yHi) / 2);
    const QPointF o = plasmaOrigin(m_shape);
    const bool radial = prof.axis == ProfileAxis::Radius, alongY = prof.axis == ProfileAxis::Y;
    double from = alongY ? yLo : xLo, to = alongY ? yHi : xHi;
    if (radial) {
        from = circle ? m_shape.rMin : 0.0;
        to = circle ? m_shape.rMax : std::hypot(xHi - xLo, yHi - yLo) / 2;
    }
    m_plot->xTitle = radial ? tpl::tr("от центра, мм", "from the center, mm") : alongY ? tpl::tr("Y, мм", "Y, mm") : tpl::tr("X, мм", "X, mm");
    const ExprProgram prog = ExprProgram::compile(m_formula);
    const double crit = m_freqs.isEmpty() ? 0.0 : concentrationForFreqGHz(m_freqs.first());
    double above = 0;
    const int n = 200;
    for (int i = 0; i <= n; ++i) {
        const double u = from + (to - from) * i / n;
        const QPointF at = (radial ? QPointF(c.x() + u, c.y()) : alongY ? QPointF(c.x(), u) : QPointF(u, c.y())) - o;
        const double v = prog.evalEps(at.x(), at.y()).value_or(0.0);
        m_plot->points << QPointF(u, v);
        above += v > crit;
    }
    const auto level = [&](double f) {
        m_plot->levels << ProfilePlot::Level{concentrationForFreqGHz(f),
                                             tpl::tr("критическая на %1 ГГц", "critical at %1 GHz").arg(f, 0, 'g', 5)};
    };
    if (!m_freqs.isEmpty())
        level(m_freqs.first());
    if (m_freqs.size() > 1 && m_freqs.last() > m_freqs.first())
        level(m_freqs.last());

    QString note = tpl::tr("f_p в максимуме %1 ГГц.", "f_p at the maximum: %1 GHz.").arg(plasmaFreqGHz(prof.peak), 0, 'g', 4);
    if (crit > 0)
        note += QLatin1Char(' ')
                + (above > 0 ? tpl::tr("На %1 ГГц без поля B плазма плотнее критической на %2 % пути.",
                                       "At %1 GHz without field B the plasma is above critical over %2 % of the path.")
                                   .arg(m_freqs.first(), 0, 'g', 5).arg(100.0 * above / (n + 1), 0, 'f', 0)
                             : tpl::tr("На %1 ГГц без поля B плазма всюду прозрачна.",
                                       "At %1 GHz without field B the plasma is transparent everywhere.")
                                   .arg(m_freqs.first(), 0, 'g', 5));
    if (prof.edge < profileFloor(prof.peak))
        note += tpl::tr("\nНоль ядро не принимает: на краю будет миллионная доля максимума, %1 м^-3.",
                        "\nThe kernel does not accept zero: the edge gets one millionth of the maximum, %1 m^-3.")
                    .arg(profileFloor(prof.peak), 0, 'g', 3);
    m_note->setText(note);
    m_plot->update();
}

QString ProfileDialog::ask(const Shape &shape, const QVector<double> &freqs, QWidget *parent)
{
    ProfileDialog d(shape, freqs, parent);
    return d.exec() == QDialog::Accepted ? d.formula() : QString();
}
