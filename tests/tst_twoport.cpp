// Матрицы Z, Y, ABCD: ответы известных четырёхполюсников.
/// @file tst_twoport.cpp
/// @brief Проверки пересчёта S в Z, Y, ABCD, допущений о втором входе и пассивности.
///
/// Часть проверок (`tests`).
#include "twoport.h"

#include <QtTest>

#include <cmath>

using namespace tmcport;

namespace {

bool near(Complex a, Complex b, double eps = 1e-9)
{
    return std::abs(a - b) < eps;
}

/// S по матрице Z в долях сопротивления входа: (Z - I)(Z + I)^-1.
Matrix fromImpedance(Complex z11, Complex z12, Complex z21, Complex z22)
{
    const Complex d = (z11 + 1.0) * (z22 + 1.0) - z12 * z21;
    return {{((z11 - 1.0) * (z22 + 1.0) - z12 * z21) / d, 2.0 * z12 / d, 2.0 * z21 / d, ((z11 + 1.0) * (z22 - 1.0) - z12 * z21) / d}};
}

} // namespace

/// @brief Проверки четырёхполюсника.
class TestTwoPort : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Z -> S -> Z с омами; Y = Z^-1; невзаимность сохраняется.
    void impedanceRoundTrip();
    /// @brief Последовательное сопротивление: A = 1, B = Z, C = 0, D = 1; матрицы Z у него нет.
    void seriesImpedance();
    /// @brief Отрезок линии: A = D = cos, B = jZ0 sin, C = j sin/Z0; AD - BC = 1.
    void lineSection();
    /// @brief Знак для ядра X: линия, нагруженная стенкой H, — та же после смены знака.
    void magneticSign();
    /// @brief Допущения: симметричное и без потерь восстанавливают столбец, которого не было.
    void filledColumn();
    /// @brief Наибольшая мощность: 1 без потерь, меньше — с потерями, больше — у усилителя.
    void gain();
};

void TestTwoPort::impedanceRoundTrip()
{
    const Complex z[4] = {{0.7, 0.2}, {0.3, -0.4}, {0.1, 0.5}, {1.8, -0.6}};
    const Matrix s = fromImpedance(z[0], z[1], z[2], z[3]);
    const Matrix back = impedance(s, 50), y = admittance(s, 50);
    const Complex det = z[0] * z[3] - z[1] * z[2];
    const Complex inverse[4] = {z[3] / det, -z[1] / det, -z[2] / det, z[0] / det};
    for (int k = 0; k < 4; ++k) {
        QVERIFY(near(back.v[k], 50.0 * z[k]));
        QVERIFY(near(50.0 * y.v[k], inverse[k]));
    }
}

void TestTwoPort::seriesImpedance()
{
    const Complex z(0.4, 1.3);
    const Matrix s{{z / (z + 2.0), 2.0 / (z + 2.0), 2.0 / (z + 2.0), z / (z + 2.0)}};
    const Matrix a = chain(s, 75);
    QVERIFY(near(a.v[0], 1) && near(a.v[1], 75.0 * z) && near(a.v[2], 0) && near(a.v[3], 1));
    QVERIFY(std::isnan(impedance(s).v[0].real()));
    QVERIFY(near(admittance(s).v[0], 1.0 / z) && near(admittance(s).v[1], -1.0 / z));
    QVERIFY(std::isnan(chain({{1, 0, 0, 1}}).v[0].real()));     // S21 = 0
}

void TestTwoPort::lineSection()
{
    for (const double angle : {0.3, 1.2, 2.9}) {
        const Complex t = std::polar(1.0, -angle);
        const Matrix a = chain({{0, t, t, 0}}, 50);
        QVERIFY(near(a.v[0], std::cos(angle)) && near(a.v[3], std::cos(angle)));
        QVERIFY(near(a.v[1], Complex(0, 50 * std::sin(angle))) && near(a.v[2], Complex(0, std::sin(angle) / 50)));
        QVERIFY(near(a.v[0] * a.v[3] - a.v[1] * a.v[2], 1));
    }
}

void TestTwoPort::magneticSign()
{
    // Ядро X записывает отражение H: у последовательного сопротивления оно -S11.
    const Complex z(0.4, 1.3);
    const Matrix h{{-z / (z + 2.0), 2.0 / (z + 2.0), 2.0 / (z + 2.0), -z / (z + 2.0)}};
    QVERIFY(near(chain(fromMagnetic(h)).v[1], z));
}

void TestTwoPort::filledColumn()
{
    const Complex nan(NAN, NAN);
    // Несимметричное устройство без потерь: последовательная реактивность и шунт.
    const Matrix s = fromImpedance(Complex(0, 0.8), Complex(0, 0.5), Complex(0, 0.5), Complex(0, -0.3));
    QVERIFY(std::fabs(largestGain(s) - 1) < 1e-9);
    const Matrix f = filled({{s.v[0], nan, s.v[2], nan}}, FILL_LOSSLESS);
    QVERIFY(near(f.v[1], s.v[1]) && near(f.v[3], s.v[3]));
    const Matrix g = filled({{s.v[0], nan, s.v[2], nan}}, FILL_SYMMETRIC);
    QVERIFY(near(g.v[1], s.v[2]) && near(g.v[3], s.v[0]));
    QVERIFY(std::isnan(filled({{s.v[0], nan, s.v[2], nan}}, FILL_NONE).v[1].real()));
}

void TestTwoPort::gain()
{
    QVERIFY(std::fabs(largestGain({{0, 0.5, 0.5, 0}}) - 0.25) < 1e-12);
    QVERIFY(std::fabs(largestGain({{0, 0.1, 3, 0}}) - 9) < 1e-12);
}

QTEST_APPLESS_MAIN(TestTwoPort)
#include "tst_twoport.moc"
