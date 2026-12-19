// Операции с фазой на задачах с известным ответом.
/// @file tst_phasetools.cpp
/// @brief Проверки модуля `phasetools`: приведение, разворот, задержка, отклонение от прямой, разность, фаза сигнала.
///
/// Часть проверок (`tests`).
#include <QtTest>

#include <cmath>
#include <limits>

#include "phasetools.h"

using tmcphase::Values;

namespace {
/// Нечисло: «фаза не определена».
const double kNan = std::numeric_limits<double>::quiet_NaN();
/// Число пи.
const double kPi = 3.14159265358979323846;

/// @brief Сравнивает два набора значений; нечисла равны друг другу.
/// @param[in] a    первый набор
/// @param[in] b    второй набор
/// @param[in] eps  допуск
/// @return true — совпали.
bool same(const Values &a, const Values &b, double eps = 1e-9)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::isnan(a[i]) != std::isnan(b[i]))
            return false;
        if (!std::isnan(a[i]) && std::fabs(a[i] - b[i]) > eps)
            return false;
    }
    return true;
}
} // namespace

/// @brief Проверки операций с фазой.
class TestPhaseTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Приведение к +-180 и к 0 … 360, в том числе на границах и для нечисла.
    void wrapping();
    /// @brief Разворот: возрастающая, убывающая, постоянная фаза, переход через границу, одна точка, пустой набор.
    void unwrapping();
    /// @brief Точка без фазы (нулевая амплитуда) не ломает разворот следующих точек.
    void unwrapSkipsUndefined();
    /// @brief Редкий шаг по частоте распознаётся.
    void coarseStep();
    /// @brief Задержка отрезка линии равна L/c на равномерной и неравномерной сетке частот.
    void groupDelayOfLine();
    /// @brief Линейная фаза даёт нулевое отклонение; добавка `sin` находится.
    void deviationFromLine();
    /// @brief Разность двух кривых на разных сетках; вне общей области значений нет.
    void difference();
    /// @brief Фаза сигнала A*sin(omega*t + psi) равна psi; до первого перехода через ноль её нет.
    void signalPhase();
};

void TestPhaseTools::wrapping()
{
    QCOMPARE(tmcphase::wrapSigned(190, 360), -170.0);
    QCOMPARE(tmcphase::wrapSigned(-190, 360), 170.0);
    QCOMPARE(tmcphase::wrapSigned(180, 360), 180.0);
    QCOMPARE(tmcphase::wrapSigned(-180, 360), 180.0);
    QCOMPARE(tmcphase::wrapSigned(720, 360), 0.0);
    QCOMPARE(tmcphase::wrapPositive(-1, 360), 359.0);
    QCOMPARE(tmcphase::wrapPositive(360, 360), 0.0);
    QVERIFY(tmcphase::wrapPositive(-1e-20, 360) < 360.0);
    QVERIFY(std::isnan(tmcphase::wrapSigned(kNan, 360)));
    QVERIFY(std::isnan(tmcphase::wrapSigned(std::numeric_limits<double>::infinity(), 360)));
}

void TestPhaseTools::unwrapping()
{
    for (const double slope : {-70.0, 70.0, 0.0, 179.0, -179.0}) {
        Values truth, wrapped;
        for (int i = 0; i < 50; ++i) {
            truth.push_back(20.0 + slope * i);
            wrapped.push_back(tmcphase::wrapSigned(truth.back(), 360));
        }
        tmcphase::unwrap(wrapped, 360);
        QVERIFY2(same(wrapped, truth, 1e-7), qPrintable(QString::number(slope)));
    }
    Values one{42.0}, none;
    tmcphase::unwrap(one, 360);
    tmcphase::unwrap(none, 360);
    QCOMPARE(one[0], 42.0);
    QVERIFY(none.empty());
}

void TestPhaseTools::unwrapSkipsUndefined()
{
    Values p{170, kNan, -170, -100};
    tmcphase::unwrap(p, 360);
    QVERIFY(same(p, {170, kNan, 190, 260}));
}

void TestPhaseTools::coarseStep()
{
    QVERIFY(!tmcphase::stepTooCoarse({0, -60, -120, -180}, 360));
    QVERIFY(tmcphase::stepTooCoarse({0, -60, -230, -290}, 360));
    QVERIFY(!tmcphase::stepTooCoarse({5}, 360));
}

void TestPhaseTools::groupDelayOfLine()
{
    const double tau = 0.5 / 299792458.0;
    for (const bool uneven : {false, true}) {
        Values f, p;
        for (int i = 0; i < 30; ++i) {
            f.push_back(1e9 + 2e7 * i + (uneven ? 3e5 * i * i : 0.0));
            p.push_back(-360.0 * f.back() * tau);
        }
        for (const double d : tmcphase::groupDelay(f, p, 360))
            QVERIFY2(std::fabs(d - tau) < 1e-6 * tau, qPrintable(QString::number(d)));
    }
    // Квадратичная фаза: во внутренних точках неравномерной сетки производная точная.
    Values f{1e9, 1.1e9, 1.4e9, 1.5e9}, p;
    for (const double x : f)
        p.push_back(-360.0 * 1e-19 * x * x);
    const Values d = tmcphase::groupDelay(f, p, 360);
    QVERIFY(std::fabs(d[1] - 2e-19 * 1.1e9) < 1e-15);
    QVERIFY(std::fabs(d[2] - 2e-19 * 1.4e9) < 1e-15);
    // Одна точка и повтор частоты — задержки нет, деления на ноль тоже.
    QVERIFY(std::isnan(tmcphase::groupDelay({1e9}, {10}, 360)[0]));
    for (const double x : tmcphase::groupDelay({1e9, 1e9}, {10, 20}, 360))
        QVERIFY(std::isnan(x));
}

void TestPhaseTools::deviationFromLine()
{
    Values f, line, wavy;
    for (int i = 0; i < 101; ++i) {
        f.push_back(1e9 + 1e7 * i);
        line.push_back(100.0 - 3e-7 * f.back());
        wavy.push_back(line.back() + 5.0 * std::sin(2 * kPi * i / 100.0 * 10));
    }
    for (const double d : tmcphase::deviationFromLine(f, line))
        QVERIFY(std::fabs(d) < 1e-6);
    double top = 0;
    for (const double d : tmcphase::deviationFromLine(f, wavy))
        top = std::max(top, std::fabs(d));
    QVERIFY2(top > 4.5 && top < 5.6, qPrintable(QString::number(top)));
}

void TestPhaseTools::difference()
{
    const Values x1{0, 1, 2, 3, 4}, p1{0, 90, 180, 270, 360};
    const Values x2{1, 3}, p2{60, 240};
    QVERIFY(same(tmcphase::difference(x1, p1, x2, p2, 360), {kNan, 30, 30, 30, kNan}));
    // Вторая кривая приведена к +-180: разность та же.
    QVERIFY(same(tmcphase::difference(x1, {0, 90, 180, -90, 0}, {1, 2, 3}, {60, 150, -120}, 360), {kNan, 30, 30, 30, kNan}));
    QVERIFY(same(tmcphase::difference(x1, p1, {}, {}, 360), {kNan, kNan, kNan, kNan, kNan}));
}

void TestPhaseTools::signalPhase()
{
    const double f = 3e9;
    for (const double psi : {0.0, 30.0, 179.0, -120.0}) {
        Values t, u;
        for (int i = 0; i < 2000; ++i) {
            t.push_back(i * 5e-12);
            u.push_back(2.5 * std::sin(2 * kPi * f * t.back() + psi * kPi / 180));
        }
        const Values p = tmcphase::signalPhase(t, u, f);
        QCOMPARE(p.size(), t.size());
        QVERIFY(std::isnan(p[0]));
        QVERIFY2(std::fabs(tmcphase::wrapSigned(p.back() - psi, 360)) < 0.2, qPrintable(QString::number(p.back())));
    }
    for (const double p : tmcphase::signalPhase({0, 1, 2}, {0, 0, 0}, 1.0))
        QVERIFY(std::isnan(p));
    for (const double p : tmcphase::signalPhase({0, 1, 2}, {1, -1, 1}, 0.0))
        QVERIFY(std::isnan(p));
}

QTEST_GUILESS_MAIN(TestPhaseTools)
#include "tst_phasetools.moc"
