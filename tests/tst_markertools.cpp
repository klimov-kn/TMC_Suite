// Маркеры обычного графика: кривые, у которых ближайшая точка и экстремум известны заранее.
/// @file tst_markertools.cpp
/// @brief Проверки выбора кривой указателем, ближайшей точки, экстремумов и перехода к соседней точке.
///
/// Часть проверок (`tests`).
#include "markertools.h"

#include <QtTest>

#include <cmath>
#include <limits>

using namespace tmcmark;

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();   ///< Нечисло.

/// @brief Кривая со своими данными.
struct Data
{
    std::vector<double> param;   ///< Аргумент, единицы СИ.
    std::vector<double> xy;      ///< Пары координат.

    /// @brief Добавляет точку; аргумент в 1000 раз меньше абсциссы.
    /// @param[in] x  абсцисса
    /// @param[in] y  ордината
    void add(double x, double y)
    {
        param.push_back(x * 1e-3);
        xy.insert(xy.end(), {x, y});
    }
    /// @brief Отдаёт кривую.
    /// @param[in] id  номер
    /// @return Кривая, данные которой принадлежат этому объекту.
    Curve curve(int id) const { return Curve{id, int(param.size()), param.data(), xy.data()}; }
};

} // namespace

/// @brief Проверки `tmcmark`.
class TestMarkerTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Ближайшая точка берётся по аргументу и по абсциссе, точки без значения пропускаются.
    void nearestSkipsUndefined()
    {
        Data d;
        d.add(1, 10);
        d.add(2, kNaN);
        d.add(3, 30);
        const Curve c = d.curve(0);
        QCOMPARE(nearestParam(c, 2.1e-3), 2);
        QCOMPARE(nearestParam(c, 1.9e-3), 0);
        QCOMPARE(nearestX(c, 2.1), 2);
        QCOMPARE(nearestX(c, -5), 0);
        Data none;
        none.add(1, kNaN);
        QCOMPARE(nearestX(none.curve(0), 1), -1);
    }

    /// @brief Экстремум ищется только на видимом участке; из равных берётся первый.
    void extremesInRange()
    {
        Data d;
        for (const double y : {9.0, 1.0, 5.0, kNaN, 5.0, -2.0, 7.0})
            d.add(double(d.param.size()), y);
        const Curve c = d.curve(0);
        QCOMPARE(extreme(c, 0, 6, true), 0);
        QCOMPARE(extreme(c, 1, 5, true), 2);
        QCOMPARE(extreme(c, 0, 6, false), 5);
        QCOMPARE(extreme(c, 0, 4, false), 1);
        QCOMPARE(extreme(c, 2.5, 3.5, true), -1);
    }

    /// @brief Указатель у середины длинного отрезка выбирает эту кривую и ближний конец отрезка.
    void pickMeasuresToLine()
    {
        Data flat, steep;
        flat.add(0, 0);
        flat.add(10, 0);
        steep.add(0, 0);
        steep.add(10, 10);
        const std::vector<Curve> curves{flat.curve(4), steep.curve(7)};
        const Frame f{0, 10, 0, 10, 100, 50, 300, 250};
        int point = -1;
        QCOMPARE(pick(curves, f, 180, 168, 10, &point), 1);   // прямая проходит через (180, 170)
        QCOMPARE(point, 0);
        QCOMPARE(pick(curves, f, 220, 130, 10, &point), 1);
        QCOMPARE(point, 1);
        QCOMPARE(pick(curves, f, 260, 246, 10, &point), 0);
        QCOMPARE(point, 1);
        QCOMPARE(pick(curves, f, 180, 100, 10, &point), -1);
        // Точки за пределами видимого участка оси X не ловятся.
        const Frame zoomed{0, 5, 0, 10, 100, 50, 300, 250};
        QCOMPARE(pick(curves, zoomed, 200, 250, 10, &point), -1);
        QCOMPARE(pick(curves, zoomed, 101, 250, 10, &point), 0);
    }

    /// @brief Значение за пределами оси Y ловится на краю области — там, где нарисована линия.
    void pickFollowsClampedLine()
    {
        Data d;
        d.add(0, 100);
        d.add(10, 100);
        const Frame f{0, 10, 0, 10, 0, 0, 100, 100};
        int point = -1;
        QCOMPARE(pick({d.curve(0)}, f, 90, 2, 5, &point), 0);
        QCOMPARE(point, 1);
        QCOMPARE(f.py(-5), 100.0);
        QCOMPARE(f.toX(f.px(3)), 3.0);
        QVERIFY(f.contains(100, 0) && !f.contains(101, 0) && !f.contains(50, -1));
    }

    /// @brief Стрелки проходят через разрыв и останавливаются на краю.
    void neighbourStopsAtEdge()
    {
        Data d;
        for (const double y : {1.0, kNaN, 3.0, kNaN})
            d.add(double(d.param.size()), y);
        const Curve c = d.curve(0);
        QCOMPARE(neighbour(c, 0, 1), 2);
        QCOMPARE(neighbour(c, 2, -1), 0);
        QCOMPARE(neighbour(c, 2, 1), 2);
        QCOMPARE(neighbour(c, 0, -1), 0);
    }

    /// @brief Кривая находится по номеру документа; скрытая (без точек) не находится.
    void findById()
    {
        Data d;
        d.add(1, 1);
        const std::vector<Curve> curves{d.curve(2), Curve{3, 0, nullptr, nullptr}};
        QVERIFY(find(curves, 2) == &curves[0]);
        QVERIFY(!find(curves, 3));
        QVERIFY(!find(curves, 0));
    }
};

QTEST_APPLESS_MAIN(TestMarkerTools)
#include "tst_markertools.moc"
