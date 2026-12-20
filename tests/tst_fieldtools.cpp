/// @file tst_fieldtools.cpp
/// @brief Проверки вычислений FieldView: отсчёты вдоль линии, разность кадров, оборот фазы, сравнение сеток.
/// @see https://www.tamic.ru/docs/code/fieldview.html#analysis
#include "fieldtools.h"

#include <QtTest>

#include <cmath>

using namespace fieldview;

/// @brief Проверки вычислений над узлами поля.
class TestFieldTools : public QObject
{
    Q_OBJECT
    static constexpr int kNx = 11;   ///< Узлов по X в пробной сетке.

    /// @brief Линейное поле: между узлами оно известно точно.
    /// @param[in] k  номер узла
    /// @return 3 * j - 2 * i + 1.
    static double plane(size_t k) { return 3.0 * double(k % kNx) - 2.0 * double(k / kNx) + 1; }

private slots:
    /// @brief Линейное поле на линии любого направления совпадает с формулой.
    void linearFieldIsExact()
    {
        const GridNode ends[] = {{0, 0}, {10, 0}, {0, 8}, {10, 8}, {10, 3}, {2, 8}, {7, 1}};
        for (const GridNode a : ends)
            for (const GridNode b : ends) {
                const auto line = fieldAlongLine(plane, kNx, 0.5, a, b, 0);
                QCOMPARE(int(line.size()), std::max(std::abs(b.j - a.j), std::abs(b.i - a.i)) + 1);
                QCOMPARE(line.front().value, plane(size_t(a.i * kNx + a.j)));
                QCOMPARE(line.back().value, plane(size_t(b.i * kNx + b.j)));
                QCOMPARE(line.back().x, b.j * 0.5);
                QCOMPARE(line.back().y, b.i * 0.5);
                for (const LinePoint &p : line) {
                    QVERIFY(std::fabs(p.value - (3 * p.x / 0.5 - 2 * p.y / 0.5 + 1)) < 1e-12);
                    QVERIFY(std::fabs(p.s - std::hypot(p.x - a.j * 0.5, p.y - a.i * 0.5)) < 1e-12);
                }
            }
    }

    /// @brief Вдоль оси и под 45 градусов берутся сами узлы: соседний узел без числа не мешает.
    void nodesAreTakenAsTheyAre()
    {
        const auto field = [](size_t k) { return k % kNx == 5 && k / kNx == 4 ? std::nan("") : 0.1 * double(k); };
        for (const GridNode b : {GridNode{10, 3}, GridNode{0, 3}})
            for (const LinePoint &p : fieldAlongLine(field, kNx, 1, {5, 3}, b, 0))
                QCOMPARE(p.value, field(size_t(3 * kNx + std::lround(p.x))));
        int gaps = 0;
        for (const LinePoint &p : fieldAlongLine(field, kNx, 1, {1, 0}, {9, 8}, 0)) {
            if (std::isnan(p.value))
                ++gaps;
            else
                QCOMPARE(p.value, field(size_t(std::lround(p.y) * kNx + std::lround(p.x))));
        }
        QCOMPARE(gaps, 1);
    }

    /// @brief Между +170 и -170 градусами — 180, а не ноль.
    void phaseTakesTheShortWay()
    {
        const auto field = [](size_t k) { return k / kNx == 0 ? 170.0 : -170.0; };
        const auto line = fieldAlongLine(field, kNx, 1, {0, 0}, {2, 1}, 360);
        QCOMPARE(line[1].value, 180.0);
        QCOMPARE(fieldAlongLine(field, kNx, 1, {0, 0}, {2, 1}, 0)[1].value, 0.0);
    }

    void phaseTurnByRange()
    {
        QCOMPARE(phaseTurn(0, 3.1), 2 * M_PI);
        QCOMPARE(phaseTurn(0, 179), 360.0);
        QCOMPARE(phaseTurn(1, 3.1), 360.0);
        QCOMPARE(phaseTurn(2, 179), 2 * M_PI);
    }

    void differenceOfValuesAndPhases()
    {
        const std::vector<double> a{5, 170, -179, std::nan("")}, b{2, -170, 179, 1};
        const std::vector<double> plain = fieldDifference(a, b, 0), phase = fieldDifference(a, b, 360);
        QCOMPARE(plain[0], 3.0);
        QCOMPARE(plain[1], 340.0);
        QCOMPARE(phase[1], -20.0);
        QCOMPARE(phase[2], 2.0);
        QVERIFY(std::isnan(phase[3]));
    }

    void gridsAreCompared()
    {
        FieldHeader a;
        a.nX = 41;
        a.nY = 21;
        a.delta = 0.001;
        a.xMin = -0.02;
        FieldHeader b = a;
        QVERIFY(gridMismatch(a, b).isEmpty());
        b.delta = 0.00100000001;   // округление записи
        QVERIFY(gridMismatch(a, b).isEmpty());
        b = a;
        b.nX = 40;
        QVERIFY(gridMismatch(a, b).contains(QString::fromUtf8("41×21")));
        b = a;
        b.delta = 0.002;
        QVERIFY(gridMismatch(a, b).contains("0.002"));
        b = a;
        b.yMin = 0.001;
        QVERIFY(gridMismatch(a, b).contains("0.001)"));
    }

    void lastRunIsFound()
    {
        QCOMPARE(lastRunStart({}), size_t(0));
        QCOMPARE(lastRunStart({1, 2, 3}), size_t(0));
        QCOMPARE(lastRunStart({1, 2, 3, 1, 2}), size_t(3));
        QCOMPARE(lastRunStart({5, 1}), size_t(1));
    }
};

QTEST_GUILESS_MAIN(TestFieldTools)
#include "tst_fieldtools.moc"
