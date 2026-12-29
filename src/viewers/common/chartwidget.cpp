// Основа графиков дополнительных окон — описание в chartwidget.h.
/// @file chartwidget.cpp
/// @brief Реализация `chartwidget.h`.
#include "chartwidget.h"

#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDir>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QSettings>
#include <QShortcut>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

#include "chartsettings.h"
#include "colorpicker.h"
#include "curvewindow.h"
#include "fullscreen.h"
#include "i18n/tmci18n.h"
#include "theme.h"
#include "skin/tmcskin.h"

namespace {

/// Настройки графиков — рядом с выбором языка.
QString settingsPath()
{
    QString base = qEnvironmentVariable("APPDATA");
    if (base.isEmpty())
        base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return QDir(base).filePath(QStringLiteral("TMC_Suite_Qt/Charts.ini"));
}

/// Имя ключа из произвольного текста.
QString safe(const QString &text)
{
    return QString::fromLatin1(text.toUtf8().toPercentEncoding());
}

/// Прочитанные и изменённые настройки: рисование не должно обращаться к диску.
struct Store
{
    ChartLook look;     ///< цвета тёмного оформления
    QMap<QString, QString> value;

    Store()
    {
        for (QColor ChartLook::*part : {&ChartLook::back, &ChartLook::grid, &ChartLook::axes, &ChartLook::text})
            look.*part = tmcskin::origin(look.*part);
        QSettings ini(settingsPath(), QSettings::IniFormat);
        const auto color = [&](const char *key, QColor &c) {
            const QColor v(ini.value(QStringLiteral("Look/") + QLatin1String(key)).toString());
            if (v.isValid())
                c = v;
        };
        color("Back", look.back);
        color("Grid", look.grid);
        color("Axes", look.axes);
        color("Text", look.text);
        const double w = ini.value(QStringLiteral("Look/Width")).toDouble();
        if (w >= 0.5 && w <= 10)
            look.width = w;
        for (const QString &k : ini.allKeys())
            if (!k.startsWith(QStringLiteral("Look/")))
                value.insert(k, ini.value(k).toString());
    }
    void put(const QString &key, const QString &v)
    {
        QSettings ini(settingsPath(), QSettings::IniFormat);
        if (v.isEmpty()) {
            value.remove(key);
            ini.remove(key);
        } else {
            value.insert(key, v);
            ini.setValue(key, v);
        }
    }
};
Store &store()
{
    static Store s;
    return s;
}

/// Рисование на бумаге: вид графика другой, пока рисуется файл.
bool g_paper = false;

/// Цвета бумаги; толщина линий — как на экране.
const ChartLook &paperLook()
{
    static ChartLook look;
    look.back = Qt::white;
    look.grid = QColor(210, 210, 210);
    look.axes = QColor(70, 70, 70);
    look.text = Qt::black;
    look.width = store().look.width;
    return look;
}

struct Family
{
    const char *ru, *en;
    double factor;  ///< сколько единиц СИ в одной
};
constexpr double kDegree = 3.14159265358979323846 / 180;
/// Семейства единиц; внутри одного — перевод умножением.
const QList<QList<Family>> &families()
{
    static const QList<QList<Family>> list = {
        {{"пс", "ps", 1e-12}, {"нс", "ns", 1e-9}, {"мкс", "us", 1e-6}, {"мс", "ms", 1e-3}, {"с", "s", 1}},
        {{"Гц", "Hz", 1}, {"кГц", "kHz", 1e3}, {"МГц", "MHz", 1e6}, {"ГГц", "GHz", 1e9}, {"ТГц", "THz", 1e12}},
        {{"град", "deg", kDegree}, {"рад", "rad", 1}},
        {{"мм", "mm", 1e-3}, {"см", "cm", 1e-2}, {"м", "m", 1}},
        {{"мкВ/м", "uV/m", 1e-6}, {"мВ/м", "mV/m", 1e-3}, {"В/м", "V/m", 1}, {"кВ/м", "kV/m", 1e3}},
        {{"мкА/м", "uA/m", 1e-6}, {"мА/м", "mA/m", 1e-3}, {"А/м", "A/m", 1}, {"кА/м", "kA/m", 1e3}},
        {{"мкВт/м²", "uW/m²", 1e-6}, {"мВт/м²", "mW/m²", 1e-3}, {"Вт/м²", "W/m²", 1}, {"кВт/м²", "kW/m²", 1e3}},
        {{"мкВт/м", "uW/m", 1e-6}, {"мВт/м", "mW/m", 1e-3}, {"Вт/м", "W/m", 1}, {"кВт/м", "kW/m", 1e3}},
        {{"пДж/м²", "pJ/m²", 1e-12}, {"нДж/м²", "nJ/m²", 1e-9}, {"мкДж/м²", "uJ/m²", 1e-6}, {"Дж/м²", "J/m²", 1}},
        {{"пДж/м", "pJ/m", 1e-12}, {"нДж/м", "nJ/m", 1e-9}, {"мкДж/м", "uJ/m", 1e-6}, {"Дж/м", "J/m", 1}},
        {{"Ом", "ohm", 1}, {"кОм", "kohm", 1e3}},
    };
    return list;
}

/// Место единицы в названии оси: первое слово после последней запятой.
bool unitPlace(const QString &axis, int *from, int *size)
{
    const int comma = int(axis.lastIndexOf(QStringLiteral(", ")));
    if (comma < 0)
        return false;
    *from = comma + 2;
    const int space = int(axis.indexOf(QLatin1Char(' '), *from));
    *size = (space < 0 ? int(axis.size()) : space) - *from;
    return *size > 0;
}

/// Семейство времени — у него показывается и 1/Δt.
bool isTime(const QList<AxisUnit> &units)
{
    return !units.isEmpty() && (units[0].name == QStringLiteral("ns") || units[0].name == QStringLiteral("нс"));
}

QString shown(double v)
{
    return numberText(v, 6);
}

} // namespace

ChartLook::ChartLook() : back(theme::surface()), grid(theme::line()), axes(theme::textDim()), text(theme::text()) {}

const ChartLook &chartLook()
{
    if (g_paper)
        return paperLook();
    // Хранятся цвета тёмного оформления: выбранное действует в обоих.
    static ChartLook shown;
    const ChartLook &own = store().look;
    shown.back = tmcskin::color(own.back);
    shown.grid = tmcskin::color(own.grid);
    shown.axes = tmcskin::color(own.axes);
    shown.text = tmcskin::color(own.text);
    shown.width = own.width;
    return shown;
}

void setChartLook(const ChartLook &look)
{
    ChartLook own = look;
    for (QColor ChartLook::*part : {&ChartLook::back, &ChartLook::grid, &ChartLook::axes, &ChartLook::text})
        own.*part = tmcskin::origin(look.*part);
    store().look = own;
    QSettings ini(settingsPath(), QSettings::IniFormat);
    ini.setValue(QStringLiteral("Look/Back"), own.back.name());
    ini.setValue(QStringLiteral("Look/Grid"), own.grid.name());
    ini.setValue(QStringLiteral("Look/Axes"), own.axes.name());
    ini.setValue(QStringLiteral("Look/Text"), own.text.name());
    ini.setValue(QStringLiteral("Look/Width"), look.width);
    for (QWidget *w : QApplication::allWidgets())
        if (auto *c = qobject_cast<ChartWidget *>(w)) {
            c->update();
            emit c->optionsChanged();
        }
}

QList<AxisUnit> axisUnits(const QString &axis)
{
    int from = 0, size = 0;
    if (unitPlace(axis, &from, &size)) {
        const QString own = axis.mid(from, size);
        for (const QList<Family> &f : families())
            for (const Family &u : f) {
                const bool ru = own == QString::fromUtf8(u.ru);
                if (!ru && own != QString::fromUtf8(u.en))
                    continue;
                QList<AxisUnit> out{{own, 1}};
                for (const Family &v : f)
                    if (&v != &u)
                        out << AxisUnit{QString::fromUtf8(ru ? v.ru : v.en), u.factor / v.factor};
                return out;
            }
    }
    if (axis.contains(QStringLiteral("elative to")) || axis.contains(QStringLiteral(" долях ")))
        return {{QStringLiteral("1"), 1}, {QStringLiteral("%"), 100}};
    return {{QString(), 1}};
}

QString axisWithUnit(const QString &axis, const QString &unit)
{
    int from = 0, size = 0;
    if (unit == QStringLiteral("1") || unit.isEmpty())
        return axis;
    if (unit == QStringLiteral("%") || !unitPlace(axis, &from, &size))
        return axis + QStringLiteral(", ") + unit;
    return axis.left(from) + unit + axis.mid(from + size);
}

double chartTickStep(double span, int count)
{
    if (!(span > 0) || !std::isfinite(span))
        return 0;
    const double raw = span / std::max(1, count), power = std::pow(10.0, std::floor(std::log10(raw))), m = raw / power;
    return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * power;
}

ChartWidget::ChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    for (AxisState &a : m_axis)
        a.units = {{QString(), 1}};
}

// --- рисование ---

void ChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    paintChart(p);
}

bool ChartWidget::onPaper()
{
    return g_paper;
}

void ChartWidget::paintPaper(QPainter &p)
{
    g_paper = true;
    paintChart(p);
    g_paper = false;
}

VectorPicture ChartWidget::vectorPicture()
{
    return {QSizeF(size()), [this](QPainter &p, QPaintDevice *, double scale) {
        p.scale(scale, scale);
        // Размер в точках экрана: у файла другое разрешение, а место подписей рассчитано по экрану.
        QFont f = font();
        const int pixels = fontInfo().pixelSize();
        f.setPixelSize(pixels > 0 ? pixels : qRound(f.pointSizeF() * logicalDpiY() / 72));
        p.setFont(f);
        paintPaper(p);
    }};
}

// --- оси ---

void ChartWidget::setAxisNames(const QString &x, const QString &y)
{
    for (const Axis a : {X, Y}) {
        const QString &name = a == X ? x : y;
        if (m_axis[a].name == name)
            continue;
        m_axis[a].name = name;
        m_axis[a].units = axisUnits(name);
        m_axis[a].unit = 0;
        const QString chosen = store().value.value(QStringLiteral("Units/") + safe(name));
        for (int i = 0; i < m_axis[a].units.size(); ++i)
            if (m_axis[a].units[i].name == chosen)
                m_axis[a].unit = i;
        m_axis[a].log = store().value.contains(QStringLiteral("Log/") + safe(name));
    }
    update();
    emit optionsChanged();
}

QString ChartWidget::axisName(Axis a) const
{
    return m_axis[a].unit ? axisWithUnit(m_axis[a].name, unitName(a)) : m_axis[a].name;
}

void ChartWidget::setUnit(Axis a, int index)
{
    if (index < 0 || index >= m_axis[a].units.size() || index == m_axis[a].unit)
        return;
    m_axis[a].unit = index;
    store().put(QStringLiteral("Units/") + safe(m_axis[a].name), index ? unitName(a) : QString());
    update();
    emit optionsChanged();
    emit markersChanged();
}

void ChartWidget::setLog(Axis a, bool on, bool remember)
{
    if (m_axis[a].log == on)
        return;
    m_axis[a].log = on;
    if (remember)
        store().put(QStringLiteral("Log/") + safe(m_axis[a].name), on ? QStringLiteral("1") : QString());
    resetRange();
    emit optionsChanged();
}

void ChartWidget::setLimits(Axis a, double lo, double hi)
{
    if (!std::isfinite(lo) || !std::isfinite(hi) || !(lo < hi))
        return;
    m_axis[a].limits.insert(m_axis[a].name, {lo, hi});
    resetRange();
    emit optionsChanged();
}

void ChartWidget::clearLimits(Axis a)
{
    m_axis[a].limits.remove(m_axis[a].name);
    resetRange();
    emit optionsChanged();
}

// --- кривые ---

QString ChartWidget::curveKey(const QString &name)
{
    static const QRegularExpression tail(QStringLiteral("\\s\\([-+0-9.e]+\\)$|:\\s*[-−]?[0-9].*$"));
    return QString(name).remove(tail);
}

QString ChartWidget::colorKey(int curve) const
{
    return QStringLiteral("Curves/") + window()->objectName() + QLatin1Char('_') + safe(curveKey(curveNames().value(curve)));
}

QColor ChartWidget::shownColor(int curve) const
{
    const QColor own(store().value.value(colorKey(curve)));
    QColor c = own.isValid() ? own : ownColor(curve);
    if (!g_paper)
        return tmcskin::current(c);
    c = tmcskin::origin(c);
    // Цвета подобраны для тёмного фона: на белом светлая линия не видна.
    while (g_paper && 0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue() > 140)
        c = c.darker(120);
    return c;
}

void ChartWidget::setCurveColor(int curve, const QColor &color)
{
    store().put(colorKey(curve), color.isValid() ? tmcskin::origin(color).name() : QString());
    // В окне может быть несколько графиков одних и тех же кривых.
    for (ChartWidget *c : window()->findChildren<ChartWidget *>()) {
        c->update();
        emit c->optionsChanged();
    }
}

bool ChartWidget::curveHidden(int curve) const
{
    return !m_hidden.isEmpty() && m_hidden.contains(curveKey(curveNames().value(curve)));
}

void ChartWidget::setCurveHidden(int curve, bool on)
{
    if (curveHidden(curve) == on)
        return;
    const QString key = curveKey(curveNames().value(curve));
    if (on)
        m_hidden.insert(key);
    else
        m_hidden.remove(key);
    resetRange();
    emit optionsChanged();
    emit markersChanged();
}

// --- маркеры ---

void ChartWidget::selectMarker(int index)
{
    m_selected = index >= 0 && index < m_markers.size() ? index : -1;
    update();
}

void ChartWidget::removeMarker(int index)
{
    if (index < 0 || index >= m_markers.size())
        return;
    m_markers.removeAt(index);
    m_selected = std::min(m_selected, int(m_markers.size()) - 1);
    m_drag = false;
    update();
    emit markersChanged();
}

void ChartWidget::clearMarkers()
{
    m_markers.clear();
    m_selected = -1;
    m_drag = false;
    update();
    emit markersChanged();
}

bool ChartWidget::placeMarker(const QPointF &at, int index)
{
    ChartMarker m;
    if (!hasMarkers() || !findPoint(at, &m))
        return false;
    m.quantity = quantity();
    if (index >= 0 && index < m_markers.size())
        m_markers[index] = m;
    else {
        index = int(m_markers.size());
        m_markers << m;
    }
    m_selected = index;
    update();
    emit markersChanged();
    return true;
}

bool ChartWidget::addExtreme(int curve, bool maximum)
{
    ChartMarker m;
    if (!hasMarkers() || !findExtreme(curve, maximum, &m))
        return false;
    m.quantity = quantity();
    m_markers << m;
    m_selected = int(m_markers.size()) - 1;
    update();
    emit markersChanged();
    return true;
}

QList<ChartReading> ChartWidget::readings() const
{
    QList<ChartReading> out;
    for (const ChartMarker &m : m_markers) {
        ChartReading r;
        if (m.quantity == quantity())
            r = read(m);
        r.x *= factor(X);
        r.y *= r.right ? 1 : factor(Y);
        out << r;
    }
    return out;
}

QStringList ChartWidget::markerLines() const
{
    QStringList out;
    const QList<ChartReading> all = readings();
    const bool map = curveNames().isEmpty();
    const auto unit = [this](Axis a, bool right = false) {
        const QString n = right ? rightUnit() : unitName(a);
        return n.isEmpty() || n == QStringLiteral("1") ? QString() : QLatin1Char(' ') + n;
    };
    for (int i = 0; i < all.size(); ++i) {
        const ChartReading &r = all[i];
        if (!r.valid)
            continue;
        QString line = QStringLiteral("%1:  ").arg(i + 1);
        if (!map)
            line += r.curve + QStringLiteral(";  ");
        line += QStringLiteral("X = ") + shown(r.x) + unit(X) + QStringLiteral(";  Y = ") + shown(r.y) + unit(Y, r.right);
        if (map)
            line += QStringLiteral(";  ") + shown(r.value);
        if (i > 0 && all[0].valid) {
            const double dx = r.x - all[0].x;
            line += QStringLiteral("   |   ΔX = ") + shown(dx) + unit(X);
            if (r.right == all[0].right)    // децибелы из градусов не вычитаются
                line += QStringLiteral(";  ΔY = ") + shown(r.y - all[0].y) + unit(Y, r.right);
            if (map)
                line += QStringLiteral(";  Δ = ") + shown(r.value - all[0].value);
            if (isTime(m_axis[X].units) && dx != 0)
                line += QStringLiteral(";  1/Δt = ") + shown(std::fabs(factor(X) / dx)) + QLatin1Char(' ') + tmci18n::tr("ГГц", "GHz");
        }
        out << line;
    }
    return out;
}

int ChartWidget::markerAt(const QPointF &at) const
{
    int best = -1;
    double reach = 11;
    for (int i = 0; i < m_markers.size(); ++i) {
        QPointF p;
        if (m_markers[i].quantity != quantity() || !markerPoint(m_markers[i], &p))
            continue;
        const double d = std::hypot(p.x() - at.x(), p.y() - at.y());
        if (d < reach) {
            reach = d;
            best = i;
        }
    }
    return best;
}

int ChartWidget::markerRows() const
{
    if (m_markers.isEmpty())
        return 0;
    int n = 0;
    for (const ChartReading &r : readings())
        n += r.valid;
    return std::min({n, 8, std::max(1, height() / 4 / fontMetrics().height())});
}

void ChartWidget::drawMarkers(QPainter &p) const
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < m_markers.size(); ++i) {
        QPointF at;
        if (m_markers[i].quantity != quantity() || !markerPoint(m_markers[i], &at))
            continue;
        p.setPen(QPen(chartLook().text, i == m_selected ? 2.4 : 1.4));
        p.setBrush(chartLook().back);
        p.drawEllipse(at, 4.5, 4.5);
        const QString n = QString::number(i + 1);
        const double w = fontMetrics().horizontalAdvance(n) + 8, h = fontMetrics().height();
        // Номер — над точкой; у верхнего края — под ней.
        const double top = at.y() - h - 8 < 0 ? at.y() + 8 : at.y() - h - 7;
        p.setBrush(QColor(chartLook().back.red(), chartLook().back.green(), chartLook().back.blue(), 190));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(at.x() - w / 2, top, w, h), 3, 3);
        p.setPen(chartLook().text);
        p.drawText(QRectF(at.x() - w / 2, top, w, h), Qt::AlignCenter, n);
    }
    p.restore();
}

void ChartWidget::drawReadings(QPainter &p, double x, double y, double width) const
{
    const QStringList lines = markerLines();
    const int rows = std::min(int(lines.size()), markerRows()), line = fontMetrics().height();
    p.setPen(chartLook().text);
    for (int i = 0; i < rows; ++i) {
        const QString text = i == rows - 1 && rows < lines.size()
            ? tmci18n::tr("… ещё маркеров: %1 — см. «Настройки графика»", "… %1 more markers - see Chart settings").arg(lines.size() - rows + 1)
            : lines[i];
        p.drawText(QRectF(x, y + i * line, width, line), Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(text, Qt::ElideRight, int(width)));
    }
}

void ChartWidget::dataChanged()
{
    update();
    emit optionsChanged();
    if (!m_markers.isEmpty())
        emit markersChanged();
}

// --- мышь, клавиши, меню ---

bool ChartWidget::pressed(QMouseEvent *e)
{
    if (!hasMarkers())
        return false;
    const int hit = markerAt(e->position());
    if (e->button() == Qt::LeftButton) {
        if (hit >= 0)
            selectMarker(hit);
        else if (!(e->modifiers() & Qt::ControlModifier) || !placeMarker(e->position()))
            return false;
        m_drag = true;
        return true;
    }
    if (e->button() == Qt::RightButton) {
        if (hit >= 0) {
            removeMarker(hit);
        } else {
            QMenu *menu = createMenu(e->position());
            menu->setAttribute(Qt::WA_DeleteOnClose);
            menu->popup(e->globalPosition().toPoint());
        }
        return true;
    }
    return false;
}

bool ChartWidget::moved(QMouseEvent *e)
{
    if (!m_drag || !(e->buttons() & Qt::LeftButton))
        return false;
    // Маркер ведут по своей кривой: на соседнюю он не перескакивает.
    ChartMarker m = m_markers.value(m_selected);
    if (m_selected >= 0 && findPoint(e->position(), &m)) {
        m.quantity = quantity();
        m_markers[m_selected] = m;
        update();
        emit markersChanged();
    }
    return true;
}

void ChartWidget::mouseReleaseEvent(QMouseEvent *)
{
    m_drag = false;
}

void ChartWidget::mouseDoubleClickEvent(QMouseEvent *e)
{
    const int curve = legendAt(e->position());
    QColor c;
    if (curve < 0) {
        if (markerAt(e->position()) < 0)
            resetRange();
    } else if (tmcPickColor(window(), shownColor(curve), &c)) {
        setCurveColor(curve, c);
    }
}

void ChartWidget::keyPressEvent(QKeyEvent *e)
{
    const int dx = e->key() == Qt::Key_Left ? -1 : e->key() == Qt::Key_Right ? 1 : 0;
    const int dy = e->key() == Qt::Key_Down ? -1 : e->key() == Qt::Key_Up ? 1 : 0;
    if (hasMarkers() && m_selected >= 0 && m_selected < m_markers.size()) {
        if (e->key() == Qt::Key_Delete) {
            removeMarker(m_selected);
            return;
        }
        if ((dx || dy) && m_markers[m_selected].quantity == quantity() && stepPoint(&m_markers[m_selected], dx, dy)) {
            update();
            emit markersChanged();
            return;
        }
    }
    QWidget::keyPressEvent(e);
}

QMenu *ChartWidget::createMenu(const QPointF &at)
{
    QMenu *menu = new QMenu(this);
    const auto item = [this](QMenu *to, const char *name, const QString &text, auto run) {
        QAction *a = to->addAction(text);
        a->setObjectName(QLatin1String(name));
        connect(a, &QAction::triggered, this, run);
        return a;
    };
    if (hasMarkers()) {
        ChartMarker m;
        item(menu, "markerHere", tmci18n::tr("Поставить маркер здесь (Ctrl + щелчок)", "Place a marker here (Ctrl + click)"),
             [this, at]() { placeMarker(at); })->setEnabled(findPoint(at, &m));
        const QStringList names = curveNames();
        for (const bool most : {true, false}) {
            const QString text = most ? tmci18n::tr("Маркер в наибольшее значение", "Marker at the maximum")
                                      : tmci18n::tr("Маркер в наименьшее значение", "Marker at the minimum");
            const char *name = most ? "markerMax" : "markerMin";
            if (names.size() < 2) {
                item(menu, name, text, [this, most]() { addExtreme(0, most); });
                continue;
            }
            QMenu *of = menu->addMenu(text);
            of->setObjectName(QLatin1String(name));
            for (int i = 0; i < names.size(); ++i)
                if (!curveHidden(i))
                    item(of, name, names[i], [this, i, most]() { addExtreme(i, most); })->setProperty("tmcNoTranslate", true);
        }
        item(menu, "removeMarkers", tmci18n::tr("Убрать все маркеры", "Remove all markers"), [this]() { clearMarkers(); })->setEnabled(markerCount() > 0);
        menu->addSeparator();
    }
    item(menu, "chartSettings", tmci18n::tr("Настройки графика…", "Chart settings..."), [this]() { openSettings(); });
    if (hasAxes())
        item(menu, "wholeChart", tmci18n::tr("Показать целиком (двойной щелчок)", "Show the whole chart (double click)"), [this]() { resetRange(); });
    if (const FullScreen *f = FullScreen::of(window()))
        item(menu, "fullScreen", f->active() ? tmci18n::tr("Выйти из полного экрана (F11 или Esc)", "Leave full screen (F11 or Esc)")
                                             : tmci18n::tr("Во весь экран (F11)", "Full screen (F11)"), [this]() { toggleFullScreen(); });
    menu->addSeparator();
    item(menu, "saveImage", tmci18n::tr("Сохранить рисунок (PNG, SVG, PDF)…", "Save image (PNG, SVG, PDF)..."), [this]() { saveChart(this); });
    item(menu, "copyImage", tmci18n::tr("Копировать рисунок", "Copy image"), [this]() { QApplication::clipboard()->setPixmap(grab()); });
    item(menu, "copyData", tmci18n::tr("Копировать данные", "Copy data"), [this]() { QApplication::clipboard()->setText(dataAsText()); });
    return menu;
}

QString ChartWidget::cursorText(double x, double y) const
{
    const auto part = [this](Axis a, double v, int digits) {
        const QString n = unitName(a);
        return QString::number(v * factor(a), 'g', digits) + (n.isEmpty() || n == QStringLiteral("1") ? QString() : QLatin1Char(' ') + n);
    };
    return QStringLiteral("X = ") + part(X, x, 7) + QStringLiteral(";  Y = ") + part(Y, y, 6);
}

void ChartWidget::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    QWidget *w = window();
    if (!qobject_cast<QDialog *>(w) || FullScreen::of(w))
        return;
    // Графиков в окне может быть несколько: на экран идёт тот, на который показывает мышь, иначе — самый большой.
    auto *full = new FullScreen(w, [w]() -> QWidget * {
        ChartWidget *best = nullptr;
        for (ChartWidget *c : w->findChildren<ChartWidget *>()) {
            if (!c->isVisible())
                continue;
            if (c->underMouse())
                return c;
            if (!best || c->width() * c->height() > best->width() * best->height())
                best = c;
        }
        return best;
    });
    QObject::connect(new QShortcut(QKeySequence(Qt::Key_F11), w), &QShortcut::activated, full, &FullScreen::toggle);
}

void ChartWidget::toggleFullScreen()
{
    if (FullScreen *f = FullScreen::of(window()))
        f->active() ? f->setActive(false) : f->open(this);
}

void ChartWidget::openSettings()
{
    ChartSettings *s = nullptr;
    for (ChartSettings *open : window()->findChildren<ChartSettings *>())
        if (open->chart() == this)
            s = open;
    if (!s)
        s = new ChartSettings(this);
    s->show();
    s->raise();
    s->activateWindow();
}
