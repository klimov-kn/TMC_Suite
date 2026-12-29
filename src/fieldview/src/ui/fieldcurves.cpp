// Окна с графиками FieldView — описание в fieldcurves.h.
/// @file fieldcurves.cpp
/// @brief Профиль поля вдоль линии и сигнал в точке: поля координат, кривые, замечания.
///
/// Часть модуля FieldView (слой `ui`). Описание классов — в `fieldcurves.h`.
/// @see https://www.tamic.ru/docs/code/fieldview.html#analysis
#include "fieldcurves.h"
#include "numberinput.h"
#include "fieldpane.h"
#include "theme.h"
#include "uitext.h"

#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>

#include <algorithm>
#include <cmath>

namespace fieldview {

namespace {

/// @brief Возвращает единицу, а если она в файле не задана — 1.
/// @param[in] unit  величина единицы из заголовка
/// @return Положительное число.
double unitOr1(double unit)
{
    return unit > 0 ? unit : 1.0;
}

/// @brief Возвращает число знаков после запятой, которыми шаг записывается без остатка.
/// @param[in] step  шаг
/// @return 0 ... 6.
int decimalsFor(double step)
{
    for (int d = 0; d < 6; ++d) {
        const double v = std::fabs(step) * std::pow(10.0, d);
        if (std::fabs(v - std::round(v)) < 1e-3)
            return d;
    }
    return 6;
}

/// @brief Создаёт кнопку, которая не срабатывает от Enter в поле ввода.
/// @param[in] text    надпись
/// @param[in] name    имя объекта
/// @param[in] parent  окно
/// @return Кнопка; принадлежит окну.
QPushButton *button(const QString &text, const char *name, QWidget *parent)
{
    auto *b = new QPushButton(text, parent);
    b->setObjectName(QString::fromLatin1(name));
    b->setAutoDefault(false);
    return b;
}

/// @brief Возвращает цвета кривых.
/// @param[in] list  кривые
/// @return Цвета и цвет основной кривой.
QList<QColor> usedColors(const QList<PlotSeries> &list)
{
    QList<QColor> out{theme::accent()};
    for (const PlotSeries &s : list)
        out << s.color;
    return out;
}

} // namespace

FieldCurveWindow::FieldCurveWindow(const QString &title, FieldPane *pane)
    : CurveWindow(title, pane), m_pane(pane)
{
    plot()->setSmallestSpanY(0);   // поле бывает сколь угодно слабым
    m_keep = button(QStringLiteral("Keep for comparison"), "keep", this);
    m_clear = button(QStringLiteral("Remove kept"), "clear", this);
}

QDoubleSpinBox *FieldCurveWindow::createCoordinate(const char *name)
{
    auto *box = new tmcui::NumberBox(this);
    box->setObjectName(QString::fromLatin1(name));
    box->setKeyboardTracking(false);
    return box;
}

void FieldCurveWindow::showNode(GridNode n, QDoubleSpinBox *x, QDoubleSpinBox *y) const
{
    const FieldHeader &h = m_pane->document()->header(0);
    const double lu = unitOr1(h.longUnitValue);
    for (QDoubleSpinBox *box : {x, y}) {
        const bool alongX = box == x;
        const QSignalBlocker quiet(box);
        box->setDecimals(std::max(decimalsFor(h.delta / lu), decimalsFor((alongX ? h.xMin : h.yMin) / lu)));
        box->setRange(coordinate(0, alongX), coordinate(((alongX ? h.nX : h.nY) - 1) * h.delta, alongX));
        box->setSingleStep(h.delta / lu);
        box->setValue(coordinate((alongX ? n.j : n.i) * h.delta, alongX));
    }
}

GridNode FieldCurveWindow::readNode(const QDoubleSpinBox *x, const QDoubleSpinBox *y) const
{
    const FieldHeader &h = m_pane->document()->header(0);
    const double lu = unitOr1(h.longUnitValue);
    return {int(std::lround((x->value() * lu - h.xMin) / h.delta)), int(std::lround((y->value() * lu - h.yMin) / h.delta))};
}

double FieldCurveWindow::coordinate(double metres, bool alongX) const
{
    const FieldHeader &h = m_pane->document()->header(0);
    return (metres + (alongX ? h.xMin : h.yMin)) / unitOr1(h.longUnitValue);
}

QString FieldCurveWindow::extremes(const PlotSeries &s, const QString &axis)
{
    size_t lo = 0, hi = 0;
    bool any = false;
    for (size_t k = 0; k < s.y.size(); ++k) {
        if (!std::isfinite(s.y[k]))
            continue;
        if (!any || s.y[k] < s.y[lo])
            lo = k;
        if (!any || s.y[k] > s.y[hi])
            hi = k;
        any = true;
    }
    if (!any)
        return QString();
    return uiText("Наибольшее %1 при %3 = %2, наименьшее %4 при %3 = %5.", "Maximum %1 at %3 = %2, minimum %4 at %3 = %5.")
        .arg(numberText(s.y[hi], 5), numberText(s.x[hi], 6), axis, numberText(s.y[lo], 5), numberText(s.x[lo], 6));
}

LineProfileWindow::LineProfileWindow(FieldPane *pane)
    : FieldCurveWindow(QStringLiteral("Profile along a line"), pane)
{
    setObjectName(QStringLiteral("lineProfile"));
    const char *names[4] = {"x1", "y1", "x2", "y2"};
    const char *labels[4] = {"A:  X", "Y", "B:  X", "Y"};
    for (int k = 0; k < 4; ++k) {
        m_ends[size_t(k)] = createCoordinate(names[k]);
        controls()->addWidget(new QLabel(QString::fromLatin1(labels[k]), this));
        controls()->addWidget(m_ends[size_t(k)]);
        connect(m_ends[size_t(k)], &QDoubleSpinBox::valueChanged, this, [this]() {
            m_pane->setLine(readNode(m_ends[0], m_ends[1]), readNode(m_ends[2], m_ends[3]));
            refresh();   // точки совпали — линия прежняя, поля показывают её
        });
    }
    controls()->addWidget(new QLabel(m_pane->document()->header(0).longUnit, this));
    controls()->addStretch(1);
    QWidget *row = addControlsRow();
    QPushButton *alongX = button(QStringLiteral("Along X"), "alongX", this), *alongY = button(QStringLiteral("Along Y"), "alongY", this);
    for (QWidget *w : {alongX, alongY, m_keep, m_clear})
        row->layout()->addWidget(w);
    auto *hint = new QLabel(QStringLiteral("Ctrl + left mouse button on the field draws the line"), this);
    static_cast<QHBoxLayout *>(row->layout())->addWidget(hint, 1);

    connect(alongX, &QPushButton::clicked, this, [this]() { m_pane->setLineAlong(true); });
    connect(alongY, &QPushButton::clicked, this, [this]() { m_pane->setLineAlong(false); });
    connect(m_keep, &QPushButton::clicked, this, [this]() {
        PlotSeries s = m_shown;
        s.color = distinctColor(usedColors(m_kept));
        m_kept << s;
        m_shown = PlotSeries();
        refresh();
    });
    connect(m_clear, &QPushButton::clicked, this, [this]() {
        m_kept.clear();
        m_shown = PlotSeries();
        refresh();
    });
    connect(pane, &FieldPane::statusChanged, this, &LineProfileWindow::refresh);
    connect(this, &QDialog::finished, pane, [pane]() { pane->setLineShown(false); });
    pane->setLineShown(true);
    refresh();
}

void LineProfileWindow::refresh()
{
    const GridNode a = m_pane->lineStart(), b = m_pane->lineEnd();
    const std::vector<LinePoint> line = m_pane->lineValues();
    const FieldDocument &doc = *m_pane->document();
    if (line.empty()) {
        plot()->setSeries(m_kept, true);
        setNote(uiText("Такт не прочитан.", "The frame could not be read."));
        m_keep->setEnabled(false);
        m_shown = PlotSeries();
        return;
    }
    showNode(a, m_ends[0], m_ends[1]);
    showNode(b, m_ends[2], m_ends[3]);
    const FieldHeader &h = doc.header(m_pane->frame());
    const bool alongX = a.i == b.i, alongY = a.j == b.j;
    const QString axis = alongX ? QStringLiteral("X") : alongY ? QStringLiteral("Y") : QStringLiteral("s");
    PlotSeries s;
    s.name = QStringLiteral("nT = %1, t = %2 %3").arg(h.nT).arg(h.time / unitOr1(h.timeUnitValue), 0, 'g', 6).arg(h.timeUnit);
    s.color = theme::accent();
    s.jump = m_pane->phaseTurnInFile() / 2;
    for (const LinePoint &p : line) {
        s.x.push_back(alongX ? coordinate(p.x, true) : alongY ? coordinate(p.y, false) : p.s / unitOr1(h.longUnitValue));
        s.y.push_back(p.value);
    }
    const auto same = [](const std::vector<double> &p, const std::vector<double> &q) {   // NaN равен NaN
        return p.size() == q.size() && std::equal(p.begin(), p.end(), q.begin(), [](double u, double v) {
                   return u == v || (std::isnan(u) && std::isnan(v));
               });
    };
    const bool moved = a != m_a || b != m_b;
    // Поворот сцены мышью тоже меняет строку состояния: график из тех же чисел не перерисовывается.
    if (!moved && s.name == m_shown.name && same(s.x, m_shown.x) && same(s.y, m_shown.y))
        return;
    if (moved) {
        const bool sameAxis = !m_shown.x.empty() && alongX == (m_a.i == m_b.i) && alongY == (m_a.j == m_b.j) && (alongX || alongY);
        if (!sameAxis)
            m_kept.clear();   // абсцисса другая: прежние кривые рядом не имеют смысла
        m_a = a;
        m_b = b;
        m_low = 1;
        m_high = -1;
    }
    for (const double v : s.y) {
        if (!std::isfinite(v))
            continue;
        const bool first = m_low > m_high;
        m_low = first ? v : std::min(m_low, v);
        m_high = first ? v : std::max(m_high, v);
    }
    m_shown = s;
    plot()->setAxisNames((axis == QLatin1String("s") ? uiText("Расстояние от A, ", "Distance from A, ") : axis + QStringLiteral(", "))
                             + h.longUnit, m_pane->valueName());
    plot()->setKeptY(m_low, m_high);
    plot()->setSeries(m_kept + QList<PlotSeries>{s}, !moved);
    setNote(extremes(s, axis));
    m_keep->setEnabled(m_kept.size() < kMostKept);
    m_clear->setEnabled(!m_kept.isEmpty());
}

PointSignalWindow::PointSignalWindow(FieldPane *pane)
    : FieldCurveWindow(QStringLiteral("Signal at a point"), pane)
{
    setObjectName(QStringLiteral("pointSignal"));
    m_x = createCoordinate("x");
    m_y = createCoordinate("y");
    controls()->addWidget(new QLabel(QStringLiteral("X"), this));
    controls()->addWidget(m_x);
    controls()->addWidget(new QLabel(QStringLiteral("Y"), this));
    controls()->addWidget(m_y);
    controls()->addWidget(new QLabel(pane->document()->header(0).longUnit, this));
    controls()->addWidget(m_keep);
    controls()->addWidget(m_clear);
    auto *hint = new QLabel(QStringLiteral("Shift + click on the field chooses the point"), this);
    controls()->addWidget(hint, 1);
    for (QDoubleSpinBox *box : {m_x, m_y})
        connect(box, &QDoubleSpinBox::valueChanged, this, [this]() { m_pane->setProbeNode(readNode(m_x, m_y)); });
    connect(m_keep, &QPushButton::clicked, this, [this]() {
        if (std::find(m_points.begin(), m_points.end(), m_node) == m_points.end())
            m_points.push_back(m_node);
        refresh(true);
    });
    connect(m_clear, &QPushButton::clicked, this, [this]() {
        m_points.clear();
        refresh(true);
    });
    if (!pane->settings().probe)
        pane->toggle(pane->settings().probe);
    connect(pane, &FieldPane::statusChanged, this, [this]() { refresh(false); });
    connect(pane->document().get(), &FieldDocument::framesChanged, this, [this]() { refresh(true); });
    refresh(true);
}

PlotSeries PointSignalWindow::signalAt(GridNode n) const
{
    FieldDocument &doc = *m_pane->document();
    const FieldHeader &h = doc.header(0);
    std::vector<double> time;
    for (int k = 0; k < doc.frameCount(); ++k)
        time.push_back(doc.header(k).time);
    const std::vector<double> value = doc.nodeHistory(size_t(n.i) * size_t(h.nX) + size_t(n.j));
    PlotSeries s;
    s.name = QStringLiteral("(%1; %2) %3").arg(numberText(coordinate(n.j * h.delta, true), 6),
                                              numberText(coordinate(n.i * h.delta, false), 6), h.longUnit);
    s.jump = m_turn / 2;
    for (size_t k = lastRunStart(time); k < time.size(); ++k) {
        s.x.push_back(time[k] / unitOr1(h.timeUnitValue));
        s.y.push_back(value[k]);
    }
    return s;
}

void PointSignalWindow::refresh(bool reread)
{
    const FieldDocument &doc = *m_pane->document();
    if (!doc.hasData()) {
        m_signals.clear();
        plot()->setSeries({});
        setNote(uiText("Тактов нет.", "There are no frames."));
        return;
    }
    const FieldHeader &h = doc.header(0);
    const GridNode node = m_pane->probeNode();
    showNode(node, m_x, m_y);
    const bool moved = node != m_node;
    if (reread || moved || m_turn != m_pane->phaseTurnInFile() || m_signals.isEmpty()) {
        m_node = node;
        m_turn = m_pane->phaseTurnInFile();
        m_points.erase(std::remove_if(m_points.begin(), m_points.end(), [&h](GridNode n) { return n.j >= h.nX || n.i >= h.nY; }),
                       m_points.end());
        m_signals.clear();
        for (const GridNode &n : m_points) {
            PlotSeries s = signalAt(n);
            s.color = distinctColor(usedColors(m_signals));
            m_signals << s;
        }
        PlotSeries s = signalAt(node);
        s.color = theme::accent();
        m_signals << s;
    }
    // Показанный такт — кружок на кривой.
    const PlotSeries &shown = m_signals.last();
    const int skipped = doc.frameCount() - int(shown.x.size());
    const int at = m_pane->frame() - skipped;
    QList<PlotSeries> all = m_signals;
    if (at >= 0 && at < int(shown.x.size())) {
        PlotSeries mark;
        mark.name = QStringLiteral("nT = %1").arg(doc.header(m_pane->frame()).nT);
        mark.color = theme::accent3();
        mark.x = {shown.x[size_t(at)]};
        mark.y = {shown.y[size_t(at)]};
        mark.dots = true;
        all << mark;
    }
    plot()->setAxisNames(QStringLiteral("t, ") + h.timeUnit, m_pane->valueName());
    plot()->setSeries(all, !moved);
    QStringList note;
    if (doc.frameCount() == 1)
        note << uiText("Такт один. Сигнал строится по тактам: откройте серию .ex.frames или файл .ex во время расчёта — "
                       "такты запоминаются сами.",
                       "There is only one frame. The signal is built from frames: open an .ex.frames series, or an .ex file "
                       "during a calculation — the frames are recorded automatically.");
    else
        note << extremes(shown, QStringLiteral("t"));
    if (skipped > 0)
        note << uiText("Показан последний расчёт; тактов прежнего расчёта в памяти: %1.",
                       "The last calculation is shown; frames of the previous one in memory: %1.").arg(skipped);
    note.removeAll(QString());
    setNote(note.join(QLatin1Char(' ')));
    m_keep->setEnabled(int(m_points.size()) < kMostKept && std::find(m_points.begin(), m_points.end(), node) == m_points.end());
    m_clear->setEnabled(!m_points.empty());
}

} // namespace fieldview
