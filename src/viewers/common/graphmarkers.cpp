// Маркеры обычного графика — описание в graphmarkers.h.
/// @file graphmarkers.cpp
/// @brief Действия с маркерами и окно таблицы.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `graphmarkers.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#markers
#include "graphmarkers.h"

#include <QAbstractScrollArea>
#include <QAction>
#include <QClipboard>
#include <QComboBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHashFunctions>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "curvewindow.h"
#include "i18n/tmci18n.h"

namespace {

/// Расстояние до кривой, с которого щелчок относится к ней, пиксели.
constexpr double kReach = 15;

/// Строк таблицы, видимых без прокрутки.
constexpr int kRows = 6;

/// @brief Частота, соответствующая промежутку времени.
/// @param[in] dt  промежуток, с
/// @return 1/|dt|, ГГц; NaN — промежуток нулевой.
double gigahertz(double dt)
{
    return dt != 0 ? 1e-9 / std::fabs(dt) : qQNaN();
}

} // namespace

GraphMarkers::GraphMarkers(QAbstractScrollArea *area, tmcmark::Set *set, Source source)
    : QObject(area), m_area(area), m_set(set), m_source(std::move(source))
{
    area->installEventFilter(this);
    area->viewport()->installEventFilter(this);
}

QList<QAction *> GraphMarkers::createActions(QWidget *window, std::function<GraphMarkers *()> active)
{
    QAction *table = new QAction(QStringLiteral("Marker table..."), window);
    window->addAction(table);   // в меню команды нет, сочетание клавиш действует во всём окне
    table->setObjectName(QStringLiteral("actionMarkerTable"));
    table->setShortcut(QKeySequence(QStringLiteral("Ctrl+M")));
    connect(table, &QAction::triggered, window, [window, active]() {
        GraphMarkers *m = active();
        if (!m)
            return;
        for (MarkerWindow *w : window->findChildren<MarkerWindow *>()) {
            if (w->markers() == m) {
                w->raise();
                w->activateWindow();
                return;
            }
        }
        (new MarkerWindow(m, window))->show();
    });
    QAction *clear = new QAction(QStringLiteral("Remove all markers"), window);
    clear->setObjectName(QStringLiteral("actionClearMarkers"));
    connect(clear, &QAction::triggered, window, [active]() {
        if (GraphMarkers *m = active())
            m->clear();
    });
    return {table, clear};
}

QList<MarkerReading> GraphMarkers::readings(const MarkerGraph &g) const
{
    QList<MarkerReading> out;
    for (const tmcmark::Marker &m : m_set->list) {
        MarkerReading r;
        const tmcmark::Curve *c = tmcmark::find(g.curves, m.curve);
        const int i = c ? tmcmark::nearestParam(*c, m.param) : -1;
        if (i >= 0) {
            r.valid = true;
            r.name = g.names.value(int(c - g.curves.data()));
            r.x = c->x(i);
            r.y = c->y(i);
            r.param = c->param[i];
        }
        out << r;
    }
    return out;
}

void GraphMarkers::add(int curve, double param)
{
    const auto same = std::find_if(m_set->list.begin(), m_set->list.end(),
                                   [&](const tmcmark::Marker &m) { return m.curve == curve && m.param == param; });
    m_set->nSelected = int(same - m_set->list.begin());
    if (same == m_set->list.end())
        m_set->list.push_back({curve, param});
    update();
}

bool GraphMarkers::addExtreme(int curve, bool maximum)
{
    const MarkerGraph g = graph();
    const tmcmark::Curve *c = tmcmark::find(g.curves, curve);
    const int i = c ? tmcmark::extreme(*c, g.frame.xmin, g.frame.xmax, maximum) : -1;
    if (i < 0)
        return false;
    add(curve, c->param[i]);
    return true;
}

void GraphMarkers::select(int index)
{
    if (index < 0 || index >= count() || index == m_set->nSelected)
        return;
    m_set->nSelected = index;
    update();
}

void GraphMarkers::remove(int index)
{
    if (index < 0 || index >= count())
        return;
    m_set->list.erase(m_set->list.begin() + index);
    if (m_set->nSelected > index || m_set->nSelected >= count())
        --m_set->nSelected;
    update();
}

void GraphMarkers::clear()
{
    m_set->list.clear();
    m_set->nSelected = -1;
    update();
}

void GraphMarkers::moveSelected(double param)
{
    tmcmark::Marker &m = m_set->list[size_t(m_set->nSelected)];
    if (m.param == param)
        return;
    m.param = param;
    update();
}

void GraphMarkers::update()
{
    m_area->viewport()->update();
    const MarkerGraph g = graph();
    const QList<MarkerReading> all = readings(g);
    QString text;
    if (selected() >= 0 && all[selected()].valid) {
        const MarkerReading &r = all[selected()], &first = all[0];
        text = tmci18n::tr("Маркер %1 (%2): %3 = %4; %5 = %6", "Marker %1 (%2): %3 = %4; %5 = %6")
                   .arg(selected() + 1).arg(r.name, g.xName, numberText(r.x, 7), g.yName, numberText(r.y, 6));
        if (selected() > 0 && first.valid) {
            text += tmci18n::tr("; от маркера 1: %1; %2", "; from marker 1: %1; %2").arg(numberText(r.x - first.x, 6), numberText(r.y - first.y, 6));
            if (g.time && r.param != first.param)
                text += tmci18n::tr("; 1/Δt = %1 ГГц", "; 1/Δt = %1 GHz").arg(numberText(gigahertz(r.param - first.param), 6));
        }
    }
    emit reported(text);
    emit changed();
}

void GraphMarkers::compare()
{
    m_pending = false;
    const MarkerGraph g = graph();
    size_t h = qHashMulti(1, g.xName, g.yName);
    for (const MarkerReading &r : readings(g))
        h = qHashMulti(h, r.valid, r.name, r.x, r.y);
    if (h != m_shown) {
        m_shown = h;
        emit changed();
    }
}

QPointF GraphMarkers::toPicture(const QPointF &p) const
{
    return p + QPointF(m_area->horizontalScrollBar()->value(), m_area->verticalScrollBar()->value());
}

int GraphMarkers::markerAt(const MarkerGraph &g, const QPointF &p) const
{
    const QList<MarkerReading> all = readings(g);
    for (int k = count() - 1; k >= 0; --k) {
        if (!all[k].valid || all[k].x < g.frame.xmin || all[k].x > g.frame.xmax)
            continue;
        // Треугольник стоит вершиной на точке кривой: 3 мм в высоту.
        const double dx = p.x() - g.frame.px(all[k].x), dy = p.y() - g.frame.py(all[k].y);
        if (std::fabs(dx) <= 8 && dy >= -16 && dy <= 6)
            return k;
    }
    return -1;
}

bool GraphMarkers::press(const QPointF &p, bool left, bool ctrl)
{
    if (!left && !count())
        return false;
    const MarkerGraph g = graph();
    const int hit = markerAt(g, p);
    if (!left) {
        remove(hit);
        return hit >= 0;
    }
    if (hit >= 0) {
        m_drag = true;
        m_set->nSelected = hit;
        update();
        return true;
    }
    if (!ctrl || !g.frame.contains(p.x(), p.y()))
        return false;
    int point = -1;
    const int k = tmcmark::pick(g.curves, g.frame, p.x(), p.y(), kReach, &point);
    if (k < 0)
        return false;
    add(g.curves[size_t(k)].id, g.curves[size_t(k)].param[point]);
    m_drag = true;
    return true;
}

bool GraphMarkers::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::Paint:
        if (watched != m_area && count() && !m_pending) {
            m_pending = true;
            QTimer::singleShot(0, this, &GraphMarkers::compare);
        }
        return false;
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        if (watched == m_area)
            return false;
        const QMouseEvent *e = static_cast<QMouseEvent *>(event);
        const bool left = e->button() == Qt::LeftButton;
        return (left || e->button() == Qt::RightButton) && press(toPicture(e->position()), left, e->modifiers() & Qt::ControlModifier);
    }
    case QEvent::MouseMove: {
        if (watched == m_area || !m_drag)
            return false;
        const MarkerGraph g = graph();
        const tmcmark::Curve *c = selected() >= 0 ? tmcmark::find(g.curves, m_set->list[size_t(selected())].curve) : nullptr;
        const double x = g.frame.toX(toPicture(static_cast<QMouseEvent *>(event)->position()).x());
        const int i = c ? tmcmark::nearestX(*c, std::clamp(x, g.frame.xmin, g.frame.xmax)) : -1;
        if (i >= 0)
            moveSelected(c->param[i]);
        return true;
    }
    case QEvent::MouseButtonRelease: {
        if (watched == m_area || !m_drag)
            return false;
        m_drag = false;
        return true;
    }
    case QEvent::KeyPress: {
        const QKeyEvent *e = static_cast<QKeyEvent *>(event);
        if (watched != m_area || selected() < 0)
            return false;
        if (e->key() == Qt::Key_Delete) {
            remove(selected());
            return true;
        }
        if (!(e->modifiers() & Qt::ControlModifier) || (e->key() != Qt::Key_Left && e->key() != Qt::Key_Right))
            return false;
        const MarkerGraph g = graph();
        const tmcmark::Curve *c = tmcmark::find(g.curves, m_set->list[size_t(selected())].curve);
        const int i = c ? tmcmark::nearestParam(*c, m_set->list[size_t(selected())].param) : -1;
        if (i >= 0)
            moveSelected(c->param[tmcmark::neighbour(*c, i, e->key() == Qt::Key_Right ? 1 : -1)]);
        return true;
    }
    default:
        return false;
    }
}

MarkerWindow::MarkerWindow(GraphMarkers *markers, QWidget *parent)
    : QDialog(parent), m_markers(markers)
{
    setObjectName(QStringLiteral("markerWindow"));
    setWindowTitle(QStringLiteral("Markers"));
    setAttribute(Qt::WA_DeleteOnClose);
    QVBoxLayout *all = new QVBoxLayout(this);
    QHBoxLayout *top = new QHBoxLayout, *bottom = new QHBoxLayout;
    const auto button = [this](QHBoxLayout *row, const char *name, const QString &text, auto action) {
        QPushButton *b = new QPushButton(text, this);
        b->setObjectName(QLatin1String(name));
        b->setAutoDefault(false);
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, action);
    };
    m_curve = new QComboBox(this);
    m_curve->setObjectName(QStringLiteral("curve"));
    top->addWidget(new QLabel(QStringLiteral("Curve:"), this));
    top->addWidget(m_curve, 1);
    button(top, "maximum", QStringLiteral("Marker at maximum"), [this]() { m_markers->addExtreme(m_curve->currentData().toInt(), true); });
    button(top, "minimum", QStringLiteral("Marker at minimum"), [this]() { m_markers->addExtreme(m_curve->currentData().toInt(), false); });
    m_table = createTable(kRows, this);
    QLabel *hint = new QLabel(QStringLiteral("Ctrl + click on a curve adds a marker, dragging moves it along the curve, Ctrl + arrow keys move it "
                                             "by one point, right click or Delete removes it. Differences are from marker 1."), this);
    hint->setWordWrap(true);
    button(bottom, "remove", QStringLiteral("Remove"), [this]() { m_markers->remove(m_table->currentRow()); });
    button(bottom, "clear", QStringLiteral("Remove all"), [this]() { m_markers->clear(); });
    bottom->addStretch(1);
    button(bottom, "copyTable", QStringLiteral("Copy table"), [this]() { QGuiApplication::clipboard()->setText(tableAsText(m_table)); });
    button(bottom, "close", QStringLiteral("Close"), [this]() { close(); });
    all->addLayout(top);
    all->addWidget(m_table);
    all->addWidget(hint);
    all->addLayout(bottom);
    reload();
    resize(760, sizeHint().height());
    connect(m_table, &QTableWidget::currentCellChanged, this, [this](int row) { m_markers->select(row); });
    connect(markers, &GraphMarkers::changed, this, &MarkerWindow::reload);
    connect(markers, &QObject::destroyed, this, &QWidget::close);
}

void MarkerWindow::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::LanguageChange)
        reload();
}

void MarkerWindow::reload()
{
    const MarkerGraph g = m_markers->graph();
    {
        const QSignalBlocker quiet(m_curve);
        const QVariant chosen = m_curve->currentData();
        m_curve->clear();
        for (size_t k = 0; k < g.curves.size(); ++k)
            if (g.curves[k].count > 0)
                m_curve->addItem(g.names.value(int(k)), g.curves[k].id);
        m_curve->setCurrentIndex(m_curve->count() ? std::max(0, m_curve->findData(chosen)) : -1);
    }
    QStringList head{tmci18n::tr("Кривая", "Curve"), g.xName, g.yName, QStringLiteral("Δ ") + g.xName, QStringLiteral("Δ ") + g.yName};
    if (g.time)
        head << tmci18n::tr("1/Δt, ГГц", "1/Δt, GHz");
    const QList<MarkerReading> all = m_markers->readings(g);
    QList<QStringList> rows;
    for (const MarkerReading &r : all) {
        QStringList row;
        if (r.valid) {
            row << r.name << numberText(r.x, 7) << numberText(r.y, 6);
            if (!rows.isEmpty() && all[0].valid) {
                row << numberText(r.x - all[0].x, 6) << numberText(r.y - all[0].y, 6);
                if (g.time)
                    row << numberText(gigahertz(r.param - all[0].param), 6);
            }
        }
        rows << row;
    }
    const QSignalBlocker quiet(m_table);
    fillTable(m_table, head, rows);
    if (m_markers->selected() >= 0)
        m_table->setCurrentCell(m_markers->selected(), 0);
}
