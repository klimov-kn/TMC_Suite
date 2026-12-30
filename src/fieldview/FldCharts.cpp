/// @file FldCharts.cpp
/// @brief Графики поля 5.2 для FieldView (MFC): профиль вдоль линии, сигнал в точке, карта максимумов, разность, плазма, потери.
/// Чтение серии и расчёт профиля — файлы fieldfile и fieldtools, те же, что в Qt6-версии.
#include "stdmfc.h"
#include "FldView.h"
#include "FldViewDoc.h"
#include "FldViewView.h"
#include "FldCharts.h"
#include "TmcBlockTpl.h"
#include "fieldtools.h"
#include "chartdata.h"

#include <QDir>
#include <QFileInfo>

#include <memory>

using namespace tmcchart;
using namespace fieldview;

namespace {

/// Кадр, который сейчас показан в окне поля.
struct Shown
{
    FieldHeader h;
    Values v;
    QString path;
};

bool shown(CFldViewView *view, Shown &s)
{
    CFldViewDoc *d = view->GetDocument();
    if (!d->IsFileRead() || d->cError.IsError() || !d->GetpdSurface() || d->GetnX() < 2 || d->GetnY() < 2)
        return false;
    s.h.nX = d->GetnX();
    s.h.nY = d->GetnY();
    s.h.nT = d->GetnTCurrent();
    s.h.time = d->GetdTCurrent();
    s.h.delta = d->GetdDelta();
    s.h.xMin = d->GetdXmin();
    s.h.yMin = d->GetdYmin();
    s.h.longUnit = QString(d->GetcsLongUnit());
    s.h.longUnitValue = d->GetdLongUnit() > 0 ? d->GetdLongUnit() : 1;
    s.h.timeUnit = QString(d->GetcsTimeUnit());
    s.h.timeUnitValue = d->GetdTimeUnit() > 0 ? d->GetdTimeUnit() : 1;
    s.v.assign(d->GetpdSurface(), d->GetpdSurface() + size_t(s.h.nX) * size_t(s.h.nY));
    s.path = QString::fromLocal8Bit(d->GetPathName());
    return true;
}
Chart noField() { return nothing(tr("Поле не прочитано.", "The field is not read.")); }
bool ends(const QString &path, const char *with) { return path.toLower().endsWith(QString(with)); }
bool isPhase(const Shown &s) { return ends(s.path, ".faz"); }
double turnOf(const Shown &s)
{
    if (!isPhase(s))
        return 0;
    double most = 0;
    for (const double v : s.v) if (std::fabs(v) > most) most = std::fabs(v);
    return phaseTurn(0, most);
}
QString xName(const FieldHeader &h) { return QString("X, ") + h.longUnit; }
QString yName(const FieldHeader &h) { return QString("Y, ") + h.longUnit; }
QString place(const FieldHeader &h, size_t node)
{
    return number((h.xMin + double(node % size_t(h.nX)) * h.delta) / h.longUnitValue) + QString("; ") + number((h.yMin + double(node / size_t(h.nX)) * h.delta) / h.longUnitValue);
}
/// Узел сетки, ближайший к точке задания (в единицах длины файла).
GridNode node(const FieldHeader &h, double x, double y)
{
    GridNode n;
    n.j = qMax(0, qMin(h.nX - 1, int(std::lround((x * h.longUnitValue - h.xMin) / h.delta))));
    n.i = qMax(0, qMin(h.nY - 1, int(std::lround((y * h.longUnitValue - h.yMin) / h.delta))));
    return n;
}

/// Карта значений узлов сетки с нормальным отношением сторон; большие сетки прореживаются по наибольшему значению.
Chart fieldMap(const FieldHeader &h, const Values &v, const QString &name, bool db, double depth)
{
    Chart c;
    c.equal = true;
    c.xName = xName(h);
    c.yName = yName(h);
    const int step = qMax(1, (qMax(h.nX, h.nY) + 1499) / 1500), nx = (h.nX + step - 1) / step, ny = (h.nY + step - 1) / step;
    c.map = { nx, ny, (h.xMin + 0.5 * (step - 1) * h.delta) / h.longUnitValue, step * h.delta / h.longUnitValue, (h.yMin + 0.5 * (step - 1) * h.delta) / h.longUnitValue, step * h.delta / h.longUnitValue, {}, 0, 1, name };
    c.map.v.assign(size_t(nx) * size_t(ny), std::numeric_limits<float>::quiet_NaN());
    double top = 0, low = 0;
    for (int i = 0; i < h.nY; ++i)
        for (int j = 0; j < h.nX; ++j) {
            const double q = v[size_t(i) * size_t(h.nX) + size_t(j)];
            float &to = c.map.v[size_t(i / step) * size_t(nx) + size_t(j / step)];
            if (!std::isfinite(q)) continue;
            top = qMax(top, q);
            low = qMin(low, q);
            if (std::isnan(to) || std::fabs(q) > std::fabs(to)) to = float(q);
        }
    if (db && top > 0) {
        for (float &q : c.map.v) q = float(20 * std::log10(std::fabs(q) / top + 1e-15));
        c.map.lo = -depth;
        c.map.hi = 0;
        c.map.name = tr("дБ", "dB");
    } else {
        c.map.lo = low;
        c.map.hi = top > low ? top : low + 1;
    }
    return c;
}

/// Всё, что накоплено по показанным кадрам: карта максимумов, энергия и запись поля в точке.
struct History
{
    FieldHeader first, last;
    int count = 0;
    Values most, energy, t, value;
    size_t at = size_t(-1);
    QString frames;                 ///< серия <имя>.frames рядом с файлом поля; пусто — нет
    size_t frameBytes = 0;

    /// Кадр сетки: повторный и чужой не берётся, у нового расчёта счёт начинается заново.
    void take(const FieldHeader &h, const Values &v)
    {
        if (count && (h.nX != last.nX || h.nY != last.nY || h.delta != last.delta || h.nT < last.nT))
            count = 0;
        if (count && h.nT == last.nT)
            return;
        if (!count) {
            most.assign(v.size(), 0);
            energy.assign(v.size(), 0);
            t.clear();
            value.clear();
            first = h;
        }
        const double dt = count ? h.time - last.time : 0;
        for (size_t i = 0; i < v.size(); ++i)
            if (std::isfinite(v[i])) {
                most[i] = qMax(most[i], std::fabs(v[i]));
                energy[i] += dt * v[i] * v[i];
            }
        t.push_back(h.time);
        value.push_back(at < v.size() ? v[at] : kNone);
        last = h;
        ++count;
    }
    /// Догоняет файл серии, если он есть, и добавляет показанный кадр.
    void follow(const Shown &s)
    {
        const QString series = ends(s.path, ".frames") ? s.path : s.path + QString(".frames");
        if (QFileInfo(series).isFile() && size_t(QFileInfo(series).size()) != frameBytes) {
            FieldSeries f;
            if (f.open(series, nullptr)) {
                frames = QFileInfo(series).fileName();
                frameBytes = size_t(QFileInfo(series).size());
                for (int k = 0; k < f.count(); ++k) {
                    if (count && f.entry(k).header.nT <= last.nT && k) continue;
                    FieldFrame one;
                    Values exact;
                    if (f.readFrame(k, &one, nullptr, &exact)) take(one.header, exact);
                }
            }
        }
        take(s.h, s.v);
    }
};

QString counted(const History &h)
{
    const double u = h.last.timeUnitValue > 0 ? h.last.timeUnitValue : 1;
    QString s = tr("Кадров %1, t = %2 … %3 %4.", "Frames %1, t = %2 ... %3 %4.").arg(QString::number(h.count), number(h.first.time / u), number(h.last.time / u), h.last.timeUnit);
    if (h.frames.isEmpty())
        s += tr(" Берутся кадры, показанные при открытом окне: откройте его в начале расчёта и включите синхронный вывод поля в ядре.",
                " The frames shown while this window is open are taken: open it at the start of the calculation and enable synchronized field output in the kernel.");
    else
        s += QString(" ") + h.frames;
    return s;
}

Chart profile(CFldViewView *view, Options &o)
{
    Shown s;
    if (!shown(view, s)) return noField();
    const FieldHeader &h = s.h;
    const double u = h.longUnitValue, x1 = h.xMin / u, x2 = (h.xMin + (h.nX - 1) * h.delta) / u, y1 = h.yMin / u, y2 = (h.yMin + (h.nY - 1) * h.delta) / u;
    GridNode a, b;
    if (o[0].index() == 0) { a = node(h, x1, std::isfinite(o[2].value) ? o[2].value : 0); b = node(h, x2, o[2].value); }
    else if (o[0].index() == 1) { a = node(h, o[1].value, y1); b = node(h, o[1].value, y2); }
    else { a = node(h, o[1].value, o[2].value); b = node(h, o[3].value, o[4].value); }
    const std::vector<LinePoint> line1 = fieldAlongLine([&](size_t k) { return s.v[k]; }, h.nX, h.delta, a, b, turnOf(s));
    Values x, y;
    Chart c;
    c.header = { tr("Расстояние, ", "Distance, ") + h.longUnit, xName(h), yName(h), tr("Поле", "Field") };
    for (const LinePoint &p : line1) {
        x.push_back(o[0].index() == 0 ? (h.xMin + p.x) / u : o[0].index() == 1 ? (h.yMin + p.y) / u : p.s / u);
        y.push_back(p.value);
        c.rows << QStringList{ number(p.s / u), number((h.xMin + p.x) / u), number((h.yMin + p.y) / u), number(p.value) };
    }
    c.xName = o[0].index() == 0 ? xName(h) : o[0].index() == 1 ? yName(h) : tr("Расстояние от первой точки, ", "Distance from the first point, ") + h.longUnit;
    c.yName = isPhase(s) ? tr("Фаза", "Phase") : tr("Поле", "Field");
    c.series.push_back(line("", color(0), x, y));
    if (turnOf(s) > 0) breakJumps(c.series.back(), 0.5 * turnOf(s));
    c.note = tr("t = %1 %2, такт %3. Координаты — задания; область X %4 … %5, Y %6 … %7.", "t = %1 %2, time step %3. The coordinates are those of the task; the area is X %4 ... %5, Y %6 ... %7.")
                 .arg(number(h.time / h.timeUnitValue), h.timeUnit, QString::number(h.nT)).arg(number(x1), number(x2), number(y1), number(y2));
    return c;
}

Chart signal(CFldViewView *view, History &history, Options &o)
{
    Shown s;
    if (!shown(view, s)) return noField();
    const GridNode n = node(s.h, o[0].value, o[1].value);
    const size_t at = size_t(n.i) * size_t(s.h.nX) + size_t(n.j);
    if (at != history.at) { history = History(); history.at = at; }
    history.follow(s);
    Chart c;
    c.xName = tr("Время, ", "Time, ") + s.h.timeUnit;
    c.yName = tr("Поле", "Field");
    c.series.push_back(line("", color(0), scaled(history.t, 1 / s.h.timeUnitValue), history.value));
    c.series.back().dots = history.count < 2;
    c.header = { xName(s.h) + QString("; ") + yName(s.h), tr("Сейчас", "Now"), tr("Наибольшее |поле|", "Largest |field|") };
    c.rows << QStringList{ place(s.h, at), number(s.v[at]), number(largest(history.value)) };
    c.note = counted(history);
    return c;
}

Chart maxima(CFldViewView *view, History &history, Options &o)
{
    Shown s;
    if (!shown(view, s)) return noField();
    if (isPhase(s)) return nothing(tr("Карта максимумов строится по полю или амплитуде, а не по фазе.", "The map of maxima is built from the field or amplitude, not from the phase."));
    history.follow(s);
    Chart c = fieldMap(history.last, history.most, tr("|поле|", "|field|"), o[0].index() == 1, o[1].value > 0 ? o[1].value : 40);
    const size_t k = size_t(std::max_element(history.most.begin(), history.most.end()) - history.most.begin());
    c.header = { tr("Где", "Where"), xName(s.h) + QString("; ") + yName(s.h), tr("Наибольшее |поле|", "Largest |field|") };
    c.rows << QStringList{ tr("вся область", "the whole area"), place(s.h, k), number(history.most[k]) };
    // У раскрывов поле всегда сильнее: пик в точке сложения назван отдельно, по датчикам задания.
    for (const CTmcTopSensor &q : view->Topology().GetSensors())
        if (q.nKind == CTmcTopSensor::POINT) {
            const GridNode n = node(s.h, q.x[0] / s.h.longUnitValue, q.y[0] / s.h.longUnitValue);
            const size_t at = size_t(n.i) * size_t(s.h.nX) + size_t(n.j);
            c.rows << QStringList{ tr("датчик ", "sensor ") + QString(q.csName), place(s.h, at), number(history.most[at]) };
        }
    c.note = counted(history);
    return c;
}

Chart difference(CFldViewView *view, Options &o)
{
    Shown s;
    if (!shown(view, s)) return noField();
    const QFileInfo own(s.path);
    QStringList names = own.dir().entryList({ QString("*.") + own.suffix() }, QDir::Files, QDir::Name);
    names.removeAll(own.fileName());
    if (names.isEmpty())
        return nothing(tr("В папке нет другого файла .%1.", "There is no other .%1 file in the folder.").arg(own.suffix()));
    const QString other = names[pick(o[0], names)];
    FieldSeries f;
    FieldFrame frame;
    Values exact;
    QString error;
    if (!f.open(own.dir().filePath(other), &error) || !f.readFrame(f.count() - 1, &frame, &error, &exact))
        return nothing(other + QString(": ") + error);
    const QString bad = gridMismatch(s.h, frame.header);
    if (!bad.isEmpty())
        return nothing(tr("Сетки расчётов разные: ", "The grids of the calculations differ: ") + bad);
    Values d = fieldDifference(s.v, exact, turnOf(s));
    double a2 = 0, d2 = 0;
    for (size_t k = 0; k < d.size(); ++k)
        if (std::isfinite(d[k]) && std::isfinite(s.v[k])) { a2 += s.v[k] * s.v[k]; d2 += d[k] * d[k]; }
    for (double &q : d) q = std::fabs(q);
    Chart c = fieldMap(s.h, d, tr("|разность|", "|difference|"), false, 40);
    const size_t k = size_t(std::max_element(d.begin(), d.end()) - d.begin());
    c.header = { tr("Наибольшая разность", "Largest difference"), xName(s.h) + QString("; ") + yName(s.h), tr("Среднеквадратичная, % поля", "Root mean square, % of the field") };
    c.rows << QStringList{ number(d[k]), place(s.h, k), a2 > 0 ? number(100 * std::sqrt(d2 / a2), 4) : QString("-") };
    c.note = tr("%1 минус %2, такты %3 и %4.", "%1 minus %2, time steps %3 and %4.").arg(own.fileName(), other, QString::number(s.h.nT), QString::number(frame.header.nT));
    if (s.h.nT != frame.header.nT)
        c.note += tr(" ВНИМАНИЕ: такты разные.", " WARNING: the time steps differ.");
    return c;
}

/// Величины плазмы из топологии ядра X — те же формулы, что в Qt6-версии (`TopologyFile::derived`).
Chart plasma(CFldViewView *view, History &history, Options &o)
{
    Shown s;
    if (!shown(view, s)) return noField();
    CTmcBlockTpl &top = view->Topology();
    const size_t n = s.v.size();
    const double *eps = top.GetpdSurfaceByType(0), *density = top.GetpdSurfaceByType(1), *loss = top.GetpdSurfaceByType(2), *field = top.GetpdSurfaceByType(3);
    if (!eps || top.GetnX() != s.h.nX)
        return nothing(tr("Топология не прочитана: включите показ топологии (меню Topology).", "The topology is not read: enable the topology display (menu Topology)."));
    constexpr double e = 1.602176634e-19, m = 9.1093837015e-31, eps0 = 8.8541878128e-12, light = 299792458.0, leastB = 1e-6;
    const double toWp2 = e * e / (eps0 * m), toWc = e / m;
    const auto wc2 = [&](size_t i) { return field && field[i] > leastB ? field[i] * field[i] * toWc * toWc : 0.0; };
    double most = 0, w2 = 0;
    if (top.HasPlasma())
        for (size_t i = 0; i < n; ++i)
            if (density[i] > most && eps[i] < 1) {
                most = density[i];
                const double p = most * toWp2;
                w2 = p * p / ((p + wc2(i)) * (1 - eps[i]));
            }
    const int what = o[0].index();
    Values v(n, 0);
    QString name, note;
    if (what == 0) {
        name = QString("f_p / f");
        for (size_t i = 0; i < n; ++i)
            v[i] = top.HasPlasma() ? (w2 > 0 ? std::sqrt(density[i] * toWp2 / w2) : 0) : std::sqrt(qMax(0.0, 1 - eps[i]));
        note = tr("Там, где f_p/f больше 1, волна в плазме без магнитного поля не идёт.", "Where f_p/f exceeds 1 the wave does not propagate in plasma without a magnetic field.");
        if (w2 > 0) note += tr(" Частота задания %1 ГГц.", " The frequency of the task is %1 GHz.").arg(number(std::sqrt(w2) / 6.283185307179586 * 1e-9));
    } else if (what == 1) {
        name = tr("ε волны", "wave ε");
        for (size_t i = 0; i < n; ++i) {
            const double x = w2 > 0 ? density[i] * toWp2 / w2 : 0, y2 = w2 > 0 ? wc2(i) / w2 : 0, below = 1 - x - y2;
            v[i] = x > 0 && y2 > 0 ? ((1 - x) * (1 - x) - y2) / (std::fabs(below) > 1e-12 ? below : 1e-12) : eps[i];
            v[i] = qMax(-10.0, qMin(10.0, v[i]));
        }
        note = tr("Значения показаны в пределах ±10. С магнитным полем — ε необыкновенной волны.", "The values are shown within ±10. With a magnetic field it is ε of the extraordinary wave.");
    } else {
        if (!top.HasPlasma())
            return nothing(tr("Потери записывает в топологию только ядро X.", "Only kernel X writes the losses to the topology."));
        const double k = eps0 * light * 1.4142135623730951 / (2 * s.h.delta), g2 = 1.4142135623730951 * 376.730313 * s.h.delta;
        const bool amplitude = ends(s.path, ".amp");
        if (what == 3 && isPhase(s))
            return nothing(tr("Мощность считается по полю или амплитуде, а не по фазе.", "The power is found from the field or amplitude, not from the phase."));
        if (what == 3 && !amplitude) history.follow(s);
        double sum = 0;
        for (size_t i = 0; i < n; ++i) {
            const double sigma = loss[i] * k;
            v[i] = what == 2 ? sigma : sigma * g2 * (amplitude ? 0.5 * s.v[i] * s.v[i] : history.energy[i]);
            sum += v[i];
        }
        name = what == 2 ? tr("σ, См/м", "σ, S/m") : amplitude ? tr("Вт/м²", "W/m²") : tr("Дж/м²", "J/m²");
        sum *= s.h.delta * s.h.delta;
        if (what == 3)
            note = amplitude ? tr("Поглощено %1 Вт/м — %2 % мощности входа, если он один и его амплитуда 1.", "Absorbed %1 W/m: %2 % of the input power for a single input of amplitude 1.").arg(number(sum, 4), number(200 * sum, 3))
                             : tr("Поглощено %1 Дж/м. ", "Absorbed %1 J/m. ").arg(number(sum, 4)) + counted(history);
    }
    if (*std::max_element(v.begin(), v.end()) <= 0 && *std::min_element(v.begin(), v.end()) >= 0)
        return nothing(tr("В задании этого нет: карта пуста.", "The task has none of it: the map is empty."));
    Chart c = fieldMap(s.h, v, name, false, 40);
    const size_t k = size_t(std::max_element(v.begin(), v.end()) - v.begin());
    c.header = { tr("Наибольшее", "Largest"), xName(s.h) + QString("; ") + yName(s.h) };
    c.rows << QStringList{ number(v[k]), place(s.h, k) };
    c.note = note;
    return c;
}

} // namespace

std::vector<Kind> FldCharts(CFldViewView *v)
{
    const auto history = std::make_shared<History>();
    // Начальная линия и точка — середина области.
    double cx = 0, cy = 0, x2 = 0;
    Shown s;
    if (v && shown(v, s)) {
        const double u = s.h.longUnitValue;
        cx = (s.h.xMin + (s.h.nX - 1) / 2 * s.h.delta) / u;
        cy = (s.h.yMin + (s.h.nY - 1) / 2 * s.h.delta) / u;
        x2 = (s.h.xMin + (s.h.nX - 1) * s.h.delta) / u;
    }
    return {
        { 0, tr("Профиль поля вдоль линии", "Field along a line"),
          { choice(tr("Линия:", "Line:"), { tr("вдоль X", "along X"), tr("вдоль Y", "along Y"), tr("через две точки", "through two points") }), value("X1:", cx), value("Y1:", cy), value("X2:", x2), value("Y2:", cy) },
          [v](Options &o) { return profile(v, o); } },
        { 1, tr("Сигнал в точке", "Signal at a point"), { value("X:", cx), value("Y:", cy) }, [v, history](Options &o) { return signal(v, *history, o); } },
        { 2, tr("Карта максимумов поля", "Map of field maxima"),
          { choice(tr("Шкала:", "Scale:"), { tr("значения", "values"), tr("дБ", "dB") }, 0, "MaxScale"), value(tr("Глубина, дБ:", "Depth, dB:"), 40, "PolarRange") }, [v, history](Options &o) { return maxima(v, *history, o); } },
        { 3, tr("Разность с другим расчётом", "Difference from another calculation"), { choice(tr("Вычесть файл:", "Subtract file:"), { "-" }) }, [v](Options &o) { return difference(v, o); } },
        { 4, tr("Плазма и потери", "Plasma and losses"),
          { choice(tr("Показать:", "Show:"), { "f_p / f", tr("ε волны", "wave ε"), tr("проводимость", "conductivity"), tr("поглощённая мощность или энергия", "absorbed power or energy") }) }, [v, history](Options &o) { return plasma(v, *history, o); } },
    };
}

void FldChartMenu(CMultiDocTemplate *t)
{
    HMENU menu = ::CreatePopupMenu();
    for (const Kind &k : FldCharts(nullptr))
        ::AppendMenuW(menu, MF_STRING, 0x9000 + k.id, (k.title + QString("...")).w());
    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING, 0x9040, tr("Сохранить изображение поля...", "Save the field picture...").w());
    // Перед «Window» и «Help», как у остальных программ.
    ::InsertMenuW(t->m_hMenuShared, UINT(::GetMenuItemCount(t->m_hMenuShared) - 2), MF_BYPOSITION | MF_POPUP, UINT_PTR(menu), tr("&Графики", "C&harts").w());
}

void CFldViewView::OnTmcPicture()
{
    std::vector<unsigned char> pixels;
    pvShot = &pixels;
    DrawScene();
    pvShot = NULL;
    CRect rect;
    GetClientRect(&rect);
    if (!pixels.empty() && !savePixels(AfxGetMainWnd()->GetSafeHwnd(), pixels, rect.Width(), rect.Height()))
        ::MessageBoxW(AfxGetMainWnd()->GetSafeHwnd(), tr("Изображение не записано.", "The picture was not written.").w(), L"FieldView", MB_OK | MB_ICONWARNING);
}

void CFldViewView::OnTmcChart(UINT nID)
{
    for (const Kind &k : FldCharts(this))
        if (k.id == int(nID - 0x9000))
            show(AfxGetMainWnd(), m_hWnd, k, QString::fromLocal8Bit(GetDocument()->GetTitle()), [this]() -> size_t {
                CFldViewDoc *d = GetDocument();
                return d->IsFileRead() && !d->cError.IsError() && d->GetpdSurface() ? size_t(d->GetnTCurrent()) * 2654435761u + size_t(d->GetdTCurrent() * 1e15) + 1 : 0;
            });
}

void CFldViewView::OnUpdateTmcChart(CCmdUI *pCmdUI)
{
    pCmdUI->Enable(GetDocument()->GetpdSurface() != nullptr);
}
