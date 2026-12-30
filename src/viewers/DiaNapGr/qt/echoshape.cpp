// Геометрия цели для диаграммы ЭПР — описание в echoshape.h.
/// @file echoshape.cpp
/// @brief Поиск шага в заданиях, отделение объекта от сцены, направление поворота, рисование.
///
/// Часть модуля «Вьювер TMC_DN». Описание функций — в `echoshape.h`.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#echo
#include "echoshape.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "cp1251.h"
#include "tplreader.h"
#include "skin/tmcskin.h"

namespace {

constexpr double kRad = 3.14159265358979323846 / 180;   ///< Градус, радианы.
constexpr int kOtherTasks = 30;                         ///< Сколько заданий с чужими именами просматривать.
constexpr double kSamePoint = 0.01;                     ///< Точки ближе этого совпадают, мм.

using Points = QList<QPointF>;

/// @brief Задания папки с результатами и папки над ней; каждое читается один раз.
class Tasks
{
public:
    /// @brief Запоминает папку.
    /// @param[in] folder  папка с файлами `.t`
    explicit Tasks(const QString &folder) : m_folders{folder, QDir::cleanPath(folder + QStringLiteral("/.."))} {}

    /// @brief Находит шаг, который пишет файл `<stem>.t`.
    /// @param[in] stem  имя файла без расширения
    /// @return Задание из одного этого шага.
    std::optional<tpl::Project> step(const QString &stem)
    {
        for (const QString &folder : m_folders)
            if (std::optional<tpl::Project> found = step(folder, stem))
                return found;
        return std::nullopt;
    }

private:
    /// @brief Находит шаг в заданиях одной папки.
    /// @param[in] folder  папка с файлами `.tpl`
    /// @param[in] stem    имя файла результата без расширения
    /// @return Задание из одного этого шага.
    std::optional<tpl::Project> step(const QString &folder, const QString &stem)
    {
        const QStringList all = QDir(folder).entryList({QStringLiteral("*.tpl")}, QDir::Files, QDir::Name);
        QStringList order, others;
        for (const QString &name : all) {
            const QString base = QFileInfo(name).completeBaseName();
            if (stem.startsWith(base, Qt::CaseInsensitive))
                order << name;
            else if (others.size() < kOtherTasks)
                others << name;
        }
        // Чем длиннее общее начало имён, тем вероятнее, что задание своё.
        std::stable_sort(order.begin(), order.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });
        for (const QString &name : order + others) {
            const QHash<QString, QString> &steps = read(folder, name);
            const auto it = steps.constFind(stem.toLower());
            if (it == steps.constEnd())
                continue;
            tpl::ReadResult r = tpl::readTplText(*it, folder);
            if (r.ok())
                return std::move(r.project);
        }
        return std::nullopt;
    }

    /// @brief Раскрывает макросы задания и делит его на шаги.
    /// @param[in] folder  папка задания
    /// @param[in] name    имя файла `.tpl`
    /// @return Имя файла результата строчными буквами -> текст задания из одного шага.
    const QHash<QString, QString> &read(const QString &folder, const QString &name)
    {
        const QString path = QDir(folder).filePath(name);
        const auto old = m_steps.constFind(path);
        if (old != m_steps.constEnd())
            return *old;
        QHash<QString, QString> &out = m_steps[path];
        QString text;
        if (!tpl::readTplFileText(path, &text))
            return out;
        text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
        static const QRegularExpression file(QStringLiteral("^\\s*FILE\\s+([^;]+?)\\s*;"));
        QStringList step, parameters;   // параметры, не заданные в шаге, ядро берёт из предыдущих
        bool inside = false, inParm = false;
        QString stem;
        const QStringList lines = tpl::preprocess(text, folder).text.split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            const QString t = line.trimmed();
            if (t.startsWith(QLatin1String("#STEP"))) {
                inside = true;
                step.clear();
                stem.clear();
            } else if (inside && t.startsWith(QLatin1String("#END_STEP"))) {
                inside = false;
                if (!stem.isEmpty())
                    out.insert(stem.toLower(), QStringLiteral("#TMC_RT_H\n#STEP\n#PARM\n") + parameters.join(QLatin1Char('\n'))
                                                   + QStringLiteral("\n#END_PARM\n") + step.join(QLatin1Char('\n')) + QStringLiteral("\n#END_STEP\n#EOF\n"));
            } else if (inside && t.startsWith(QLatin1String("#PARM"))) {
                inParm = true;
            } else if (inside && t.startsWith(QLatin1String("#END_PARM"))) {
                inParm = false;
            } else if (inside && inParm) {
                if (!t.isEmpty() && !parameters.contains(line))
                    parameters << line;
            } else if (inside) {
                const QRegularExpressionMatch m = file.match(line);
                if (m.hasMatch())
                    stem = m.captured(1);
                step << line;
            }
        }
        return out;
    }

    /// Папки в порядке поиска.
    QStringList m_folders;
    /// Шаги прочитанных заданий по пути файла `.tpl`.
    QHash<QString, QHash<QString, QString>> m_steps;
};

/// @brief Вершины фигуры.
/// @param[in] s  фигура
/// @return Точки в координатах задания, мм; у круга — центр, у сектора — ещё концы дуги.
Points corners(const tpl::Shape &s)
{
    switch (s.kind) {
    case tpl::ShapeKind::Rectangle:
        return {{s.xMin, s.yMin}, {s.xMax, s.yMin}, {s.xMax, s.yMax}, {s.xMin, s.yMax}};
    case tpl::ShapeKind::Circle: {
        Points out = {s.center};
        if (s.fiMax - s.fiMin < 360 * kRad - 1e-6)
            for (const double a : {s.fiMin, s.fiMax})
                out << s.center + s.rMax * QPointF(std::cos(a), std::sin(a));
        return out;
    }
    default:
        return Points(s.points.begin(), s.points.end());
    }
}

/// @brief Отпечаток фигуры: одинаковые фигуры двух заданий дают одну строку.
/// @param[in] s  фигура
/// @return Вид, материал и координаты с точностью 0,001 мм.
QString fingerprint(const tpl::Shape &s)
{
    QString out = QStringLiteral("%1 %2 %3 %4 %5").arg(int(s.kind)).arg(int(s.material)).arg(s.eps).arg(s.rMin, 0, 'f', 3).arg(s.rMax, 0, 'f', 3);
    for (const QPointF &q : corners(s))
        out += QStringLiteral(" %1 %2").arg(q.x(), 0, 'f', 3).arg(q.y(), 0, 'f', 3);
    return out;
}

/// @brief Отделяет объект от сцены.
/// @param[in] task   задание с объектом
/// @param[in] empty  задание пустой сцены; может отсутствовать
/// @return Фигуры, которых нет в пустой сцене и которые не касаются края области (там стенки и поглотитель).
QList<tpl::Shape> objectOf(const tpl::Project &task, const std::optional<tpl::Project> &empty)
{
    QSet<QString> scene;
    if (empty)
        for (const tpl::Shape &s : empty->shapes)
            scene << fingerprint(s);
    const double margin = 1.5 * task.delta;
    QList<tpl::Shape> out;
    for (const tpl::Shape &s : task.shapes) {
        double xLo = 0, xHi = 0, yLo = 0, yHi = 0;
        s.bounds(&xLo, &xHi, &yLo, &yHi);
        const bool edge = xLo < task.box.xMin + margin || xHi > task.box.xMax - margin || yLo < task.box.yMin + margin || yHi > task.box.yMax - margin;
        if (!edge && !scene.contains(fingerprint(s)))
            out << s;
    }
    return out;
}

/// @brief Собирает различные вершины объекта.
/// @param[in] object  фигуры
/// @return Точки без повторов.
Points verticesOf(const QList<tpl::Shape> &object)
{
    Points out;
    for (const tpl::Shape &s : object)
        for (const QPointF &q : corners(s))
            if (std::none_of(out.begin(), out.end(), [&q](const QPointF &o) { return std::hypot(o.x() - q.x(), o.y() - q.y()) < kSamePoint; }))
                out << q;
    return out;
}

/// @brief Среднее точек.
/// @param[in] points  точки, хотя бы одна
/// @return Центр.
QPointF centreOf(const Points &points)
{
    QPointF sum;
    for (const QPointF &q : points)
        sum += q;
    return sum / double(points.size());
}

/// @brief Поворачивает вектор.
/// @param[in] v        вектор
/// @param[in] degrees  угол против часовой стрелки
/// @return Повёрнутый вектор.
QPointF rotated(const QPointF &v, double degrees)
{
    const double c = std::cos(degrees * kRad), s = std::sin(degrees * kRad);
    return {v.x() * c - v.y() * s, v.x() * s + v.y() * c};
}

/// @brief Наибольшее расхождение двух наборов точек после поворота первого около его центра.
/// @param[in] a        точки
/// @param[in] b        точки другого поворота, столько же
/// @param[in] degrees  поворот первого набора
/// @return Расстояние, мм.
double misfit(const Points &a, const Points &b, double degrees)
{
    const QPointF ca = centreOf(a), cb = centreOf(b);
    double worst = 0;
    for (const QPointF &q : a) {
        const QPointF w = rotated(q - ca, degrees) + cb;
        double nearest = 1e300;
        for (const QPointF &o : b)
            nearest = std::min(nearest, std::hypot(o.x() - w.x(), o.y() - w.y()));
        worst = std::max(worst, nearest);
    }
    return worst;
}

/// @brief Контур фигуры.
/// @param[in] s  фигура
/// @return Путь в координатах задания, мм.
QPainterPath outline(const tpl::Shape &s)
{
    QPainterPath path;
    if (s.kind == tpl::ShapeKind::Circle) {
        // Углы Qt отсчитываются по часовой стрелке, если ось Y направлена вверх: знак меняется.
        const auto box = [&s](double r) { return QRectF(s.center.x() - r, s.center.y() - r, 2 * r, 2 * r); };
        const double from = -s.fiMin / kRad, span = -(s.fiMax - s.fiMin) / kRad;
        if (std::fabs(span) > 360 - 1e-4) {
            path.addEllipse(box(s.rMax));
            if (s.rMin > 0)
                path.addEllipse(box(s.rMin));
            return path;
        }
        path.arcMoveTo(box(s.rMax), from);
        path.arcTo(box(s.rMax), from, span);
        if (s.rMin > 0)
            path.arcTo(box(s.rMin), from + span, -span);
        else
            path.lineTo(s.center);
        path.closeSubpath();
        return path;
    }
    const Points points = corners(s);
    path.addPolygon(QPolygonF(points));
    if (s.kind != tpl::ShapeKind::Polyline)
        path.closeSubpath();
    return path;
}

/// @brief Цвет материала — как в редакторе TPL Designer.
/// @param[in] s  фигура
/// @return Цвет.
QColor colorOf(const tpl::Shape &s)
{
    if (!s.isContour())
        return tmcskin::color(0x7fb8ff);
    switch (s.material) {
    case tpl::Material::Metal:    return tmcskin::color(0xd7e2f0);
    case tpl::Material::Absorber:
    case tpl::Material::AbsorberIdeal: return tmcskin::color(0xff9d5c);
    case tpl::Material::Magnetic: return tmcskin::color(0xc98bff);
    default:                      return tmcskin::color(0x7fb8ff);
    }
}

} // namespace

void EchoShape::paint(QPainter &p, const QPointF &centre, double size, bool paper) const
{
    QTransform place;
    place.translate(centre.x(), centre.y());
    place.scale(size / radius, -size / radius);   // ось Y задания — вверх
    p.save();
    for (const Part &part : parts) {
        const QColor line = paper ? tmcskin::origin(part.color).darker(220) : tmcskin::current(part.color);
        QColor fill = paper ? tmcskin::origin(part.color).darker(115) : tmcskin::current(part.color);
        fill.setAlpha(paper ? 130 : 70);
        p.setPen(QPen(line, part.filled ? 1.2 : 2));
        p.setBrush(part.filled ? QBrush(fill) : QBrush(Qt::NoBrush));
        p.drawPath(place.map(part.path));
    }
    p.restore();
}

EchoShape readEchoShape(const EchoTarget &target)
{
    EchoShape out;
    const int count = int(std::min<size_t>(target.angle.size(), size_t(target.files.size())));
    if (!count)
        return out;
    const auto angleOf = [&target](int i) { return std::isnan(target.angle[size_t(i)]) ? 0.0 : target.angle[size_t(i)]; };
    int first = 0;   // ближайший к нулю угол
    for (int i = 1; i < count; ++i)
        if (std::fabs(angleOf(i)) < std::fabs(angleOf(first)))
            first = i;

    Tasks own(target.folder), other(target.emptyFolder);
    const std::optional<tpl::Project> task = own.step(target.files[first]);
    if (!task)
        return out;
    const std::optional<tpl::Project> empty = other.step(target.emptyFile);
    const QList<tpl::Shape> object = objectOf(*task, empty);
    const Points here = verticesOf(object);
    if (here.isEmpty())
        return out;

    // Второй поворот — подальше от первого: по нему видно, куда вращается цель и где её ось.
    QPointF pivot = centreOf(here);
    QList<int> rest;
    const auto away = [&](int i) { return std::fabs(std::fabs(std::remainder(angleOf(i) - angleOf(first), 360)) - 60); };
    for (int i = 0; i < count; ++i)
        if (i != first)
            rest << i;
    std::stable_sort(rest.begin(), rest.end(), [&](int a, int b) { return away(a) < away(b); });
    for (int k = 0; k < std::min<qsizetype>(6, rest.size()) && !out.turnKnown; ++k) {
        const std::optional<tpl::Project> next = own.step(target.files[rest[k]]);
        const Points there = next ? verticesOf(objectOf(*next, empty)) : Points();
        if (there.size() != here.size())
            continue;
        const double step = angleOf(rest[k]) - angleOf(first), left = misfit(here, there, step), right = misfit(here, there, -step);
        if (std::min(left, right) > 0.5 || std::fabs(left - right) < 5 * kSamePoint + 2 * std::min(left, right))
            continue;   // цель менялась не только поворотом или совпадает сама с собой при обоих
        out.turn = left < right ? 1 : -1;
        out.turnKnown = true;
        // Ось P: центр второго положения = P + R (центр первого - P).
        const double turn = out.turn * step, c = std::cos(turn * kRad), s = std::sin(turn * kRad), det = 2 - 2 * c;
        const QPointF d = centreOf(there) - rotated(centreOf(here), turn);
        pivot = QPointF(((1 - c) * d.x() - s * d.y()) / det, (s * d.x() + (1 - c) * d.y()) / det);
    }

    for (const tpl::Port &port : task->ports) {
        if (!port.active)
            continue;
        const bool alongX = port.side == tpl::PortSide::Left || port.side == tpl::PortSide::Right;
        const bool high = port.side == tpl::PortSide::Right || port.side == tpl::PortSide::Top;
        const bool above = port.plane ? *port.plane > (alongX ? pivot.x() : pivot.y()) : high;
        out.facing = alongX ? (above ? 0 : 180) : (above ? 90 : 270);
        break;
    }

    QTransform toZero;   // последнее действие записано первым
    toZero.rotate(-out.turn * angleOf(first));
    toZero.translate(-pivot.x(), -pivot.y());
    for (const tpl::Shape &s : object) {
        EchoShape::Part part{toZero.map(outline(s)), s.kind != tpl::ShapeKind::Polyline, colorOf(s)};
        const QPainterPath flat = part.path;
        for (const QPolygonF &polygon : flat.toSubpathPolygons())
            for (const QPointF &q : polygon)
                out.radius = std::max(out.radius, std::hypot(q.x(), q.y()));
        out.parts << part;
    }
    return out;
}
