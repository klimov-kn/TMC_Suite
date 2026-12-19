// Расчёты круговой диаграммы: ответы из теории длинных линий.
/// @file tst_smithtools.cpp
/// @brief Проверки пересчёта коэффициента отражения и линий сетки.
///
/// Часть проверок (`tests`).
#include "smithtools.h"

#include <QtTest>

#include <cmath>

using namespace tmcsmith;

/// @brief Проверки расчётов круговой диаграммы.
class TestSmithTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief КЗ, ХХ и согласование — в точках -1, +1 и 0.
    void specialLoads();
    /// @brief z -> G -> z возвращает то же сопротивление, y = 1/z.
    void roundTrip();
    /// @brief КСВ и возвратные потери известных нагрузок, пределы, |G| > 1.
    void vswrAndLoss();
    /// @brief Отрезок линии поворачивает нагрузку по часовой стрелке; четверть волны даёт 1/z.
    void lineTurnsClockwise();
    /// @brief Каждая точка линии сетки имеет свои r или x и лежит в единичном круге.
    void gridLines();
    /// @brief Ближайшая точка: нечисла пропускаются, пустая кривая даёт -1.
    void nearest();
};

void TestSmithTools::specialLoads()
{
    QCOMPARE(reflection(Complex(0, 0)), Complex(-1, 0));
    QCOMPARE(reflection(Complex(INFINITY, 0)), Complex(1, 0));
    QCOMPARE(reflection(Complex(1, 0)), Complex(0, 0));
    QCOMPARE(impedance(Complex(-1, 0)), Complex(0, 0));
    QVERIFY(std::isinf(impedance(Complex(1, 0)).real()));
    QCOMPARE(impedance(Complex(1, 0)).imag(), 0.0);
    QVERIFY(std::isinf(admittance(Complex(-1, 0)).real()));
    QVERIFY(reflection(Complex(0, 1)).imag() > 0);   // индуктивность — сверху
}

void TestSmithTools::roundTrip()
{
    for (const Complex z : {Complex(0.2, 0.5), Complex(1, -3), Complex(5, 0), Complex(0, 2), Complex(40, 100)}) {
        QVERIFY(std::abs(impedance(reflection(z)) - z) < 1e-10 * std::abs(z) * 100);
        QVERIFY(std::abs(admittance(reflection(z)) * z - 1.0) < 1e-9);
    }
}

void TestSmithTools::vswrAndLoss()
{
    QCOMPARE(vswr(0), 1.0);
    QVERIFY(std::fabs(vswr(std::abs(reflection(Complex(2, 0)))) - 2) < 1e-12);
    QVERIFY(std::fabs(vswr(std::abs(reflection(Complex(0.25, 0)))) - 4) < 1e-12);
    QVERIFY(std::isinf(vswr(1)));
    QVERIFY(std::isnan(vswr(1.2)));
    QVERIFY(std::fabs(returnLoss(0.1) - 20) < 1e-12);
    QVERIFY(std::isinf(returnLoss(0)));
    QVERIFY(returnLoss(1.5) < 0);
    for (const double s : {1.0, 1.5, 3.0, 100.0})
        QVERIFY(std::fabs(vswr(magnitudeOfVswr(s)) - s) < 1e-9 * s);
    QCOMPARE(magnitudeOfVswr(0.5), 0.0);
}

void TestSmithTools::lineTurnsClockwise()
{
    const Complex load(0.4, 0.3);
    double last = std::arg(reflection(load));
    for (int k = 1; k <= 20; ++k) {
        // Сопротивление отрезка линии — по формуле из учебника, без коэффициента отражения.
        const double th = k * 0.05;
        const Complex j(0, 1), z = (load + j * std::tan(th)) / (1.0 + j * load * std::tan(th));
        const double now = std::arg(reflection(z));
        double step = now - last;
        if (step > 3.14159265358979)
            step -= 2 * 3.14159265358979;
        QVERIFY2(std::fabs(step + 0.1) < 1e-9, qPrintable(QString::number(step)));   // -2*th на шаг
        last = now;
    }
    const Complex quarter = impedance(reflection(load) * std::polar(1.0, -3.14159265358979323846));
    QVERIFY(std::abs(quarter - 1.0 / load) < 1e-9);
}

void TestSmithTools::gridLines()
{
    for (const double r : {0.0, 0.2, 1.0, 5.0}) {
        const auto line = resistanceLine(r);
        QVERIFY(std::abs(line.front() - 1.0) < 1e-12 && std::abs(line.back() - 1.0) < 1e-12);
        for (size_t i = 1; i + 1 < line.size(); ++i)
            QVERIFY(std::fabs(impedance(line[i]).real() - r) < 1e-6);
    }
    for (const double x : {0.2, 1.0, 5.0, -0.2, -1.0, -5.0, 0.0}) {
        const auto line = reactanceLine(x);
        QVERIFY(std::abs(line.front() - reflection(Complex(0, x))) < 1e-12);
        QVERIFY(std::abs(line.back() - 1.0) < 1e-12);
        for (size_t i = 0; i + 1 < line.size(); ++i) {
            QVERIFY2(std::abs(line[i]) < 1 + 1e-12, qPrintable(QString("x=%1: линия вышла из круга").arg(x)));
            QVERIFY(std::fabs(impedance(line[i]).imag() - x) < 1e-6);
        }
    }
}

void TestSmithTools::nearest()
{
    const Complex nan(std::nan(""), 0);
    QCOMPARE(nearestPoint({nan, Complex(0.5, 0), Complex(0, 0.5)}, Complex(0.1, 0.6)), 2);
    QCOMPARE(nearestPoint({nan, nan}, Complex(0, 0)), -1);
    QCOMPARE(nearestPoint({}, Complex(0, 0)), -1);
}

QTEST_APPLESS_MAIN(TestSmithTools)
#include "tst_smithtools.moc"
