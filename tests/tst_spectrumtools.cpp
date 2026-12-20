// Спектр сигнала: синусоида, импульс и сумма Фурье с ответом, известным из формулы.
/// @file tst_spectrumtools.cpp
/// @brief Проверки преобразования Фурье, нормировки, выреза участка, полосы и отношения спектров.
///
/// Часть проверок (`tests`).
#include "spectrumtools.h"

#include <QtTest>

#include <cmath>
#include <functional>

using namespace tmcspec;

namespace {

/// Комплексное число.
using Complex = std::complex<double>;

constexpr double kPi = 3.14159265358979323846;   ///< Число пи.

/// @brief Строит участок сигнала.
/// @param[in] n   число отсчётов
/// @param[in] dt  шаг, с
/// @param[in] fn  сигнал от времени
/// @return Участок.
Part sampled(int n, double dt, const std::function<double(double)> &fn)
{
    Part p;
    p.dt = dt;
    for (int i = 0; i < n; ++i)
        p.u.push_back(fn(i * dt));
    return p;
}

/// @brief Модули спектра.
/// @param[in] s  спектр
/// @return Модули.
Values modulus(const std::vector<Complex> &s)
{
    Values out;
    for (const Complex &v : s)
        out.push_back(std::abs(v));
    return out;
}

} // namespace

/// @brief Проверки `tmcspec`.
class TestSpectrumTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief На произвольной сетке частот получается то же, что прямой суммой Фурье.
    void equalsDirectSum()
    {
        const int n = 37;
        const double dt = 1e-10, f0 = 1.3e8, df = 0.7e8;
        Part p;
        p.dt = dt;
        for (int i = 0; i < n; ++i)
            p.u.push_back(std::sin(i * i * 0.37) + 0.2 * i / n);
        for (const int count : {1, 12, 90}) {
            const std::vector<Complex> s = transform(p, TAPER_NONE, f0, df, count);
            QCOMPARE(int(s.size()), count);
            for (int k = 0; k < count; ++k) {
                Complex sum = 0;
                for (int i = 0; i < n; ++i)
                    sum += p.u[size_t(i)] * std::polar(1.0, -2 * kPi * (f0 + k * df) * i * dt);
                QVERIFY2(std::abs(s[size_t(k)] - sum * (2.0 / n)) < 1e-12, qPrintable(QString::number(k)));
            }
        }
        QVERIFY(transform(Part(), TAPER_NONE, 0, df, 5).empty());
    }

    /// @brief Синусоида с амплитудой A даёт A при любом окне; частота и полоса линии известны.
    void sineKeepsAmplitude()
    {
        // 50 периодов: полоса линии по половине мощности 0,8859/T без окна, 1,4407/T с окном Ханна.
        const double f = 3e9, dt = 1e-11, T = 50 / f;
        const int n = int(std::lround(T / dt));
        const Part p = sampled(n, T / n, [f](double t) { return 0.7 * std::sin(2 * kPi * f * t + 0.4); });
        const double df = 0.05 / T;
        for (const auto &[taper, width] : {std::pair(TAPER_NONE, 0.8859), std::pair(TAPER_HANN, 1.4407), std::pair(TAPER_BLACKMAN, 1.6437)}) {
            const Peak peak = highest(modulus(transform(p, taper, 2.5e9, df, 340)), 2.5e9, df, -10 * std::log10(2.0));
            QVERIFY2(std::fabs(peak.value - 0.7) < 4e-3, qPrintable(QString::number(peak.value)));
            QVERIFY2(std::fabs(peak.freq - f) < 0.01 / T, qPrintable(QString::number(peak.freq)));
            QVERIFY2(std::fabs((peak.high - peak.low) * T - width) < 0.01, qPrintable(QString::number((peak.high - peak.low) * T)));
        }
    }

    /// @brief Гауссов импульс с несущей: полоса -3 дБ совпадает с формулой, верхняя граница — чуть выше спектра.
    void gaussianPulse()
    {
        const double f = 5e9, tau = 1e-9, dt = 1e-11;
        const Part p = sampled(1000, dt, [=](double t) {
            const double x = (t - 5e-9) / tau;
            return std::exp(-x * x) * std::cos(2 * kPi * f * t);
        });
        // |U| ~ exp(-(pi*tau*(f - f0))^2); на -3 дБ показатель равен 0.15*ln(10).
        const double half = std::sqrt(0.15 * std::log(10.0)) / (kPi * tau);
        const Peak peak = highest(modulus(transform(p, TAPER_NONE, 4e9, 5e6, 400)), 4e9, 5e6, -3);
        QVERIFY(std::fabs(peak.freq - f) < 1e6);
        QVERIFY2(std::fabs(peak.low - (f - half)) < 1e6, qPrintable(QString::number(peak.low)));
        QVERIFY2(std::fabs(peak.high - (f + half)) < 1e6, qPrintable(QString::number(peak.high)));
        const double limit = usefulLimit(p, 0.01);   // exp(-x^2) = 0.01 при x = 2.146; окно Ханна чуть расширяет
        QVERIFY2(limit > f + 2.1 / (kPi * tau) && limit < f + 3 / (kPi * tau), qPrintable(QString::number(limit)));
        QCOMPARE(usefulLimit(sampled(10, dt, [](double) { return 0.0; }), 0.01), 0.0);
        QCOMPARE(usefulLimit(Part(), 0.01), 0.0);
    }

    /// @brief У короткой синусоиды боковые лепестки обрезания не поднимают верхнюю границу спектра.
    void limitIgnoresTruncation()
    {
        const double f = 3e9;
        const Part p = sampled(2048, 5e-12, [f](double t) { return std::sin(2 * kPi * f * t); });
        const double limit = usefulLimit(p, 0.01);
        QVERIFY2(limit > f && limit < 1.3 * f, qPrintable(QString::number(limit)));
    }

    /// @brief Участок вырезается по времени; округление времени в файле не принимается за переменный шаг.
    void cutKeepsSamples()
    {
        Values t, u;
        for (int i = 0; i < 2000; ++i) {
            t.push_back(QString::number(i * 7.075963e-12, 'g', 7).toDouble());
            u.push_back(i);
        }
        const Part all = cut(t, u, 0, 1);
        QVERIFY(!all.resampled);
        QCOMPARE(all.u.size(), size_t(2000));
        QCOMPARE(all.u[1234], 1234.0);
        const Part some = cut(t, u, t[10], t[19]);
        QCOMPARE(some.u.size(), size_t(10));
        QCOMPARE(some.u.front(), 10.0);
        QCOMPARE(some.start, t[10]);
        QVERIFY(std::fabs(some.duration() / (10 * 7.075963e-12) - 1) < 1e-4);
        QVERIFY(cut(t, u, t[10], t[10]).u.empty());
        QVERIFY(cut({0, 1, 1, 2}, {1, 2, 3, 4}, 0, 9).u.empty());
        QVERIFY(cut({}, {}, 0, 1).u.empty());
        QCOMPARE(cut({0, 1, 2}, {1, std::nan(""), 3}, 0, 9).u[1], 0.0);
    }

    /// @brief При переменном шаге значения берутся интерполяцией: прямая остаётся прямой.
    void unevenStepIsResampled()
    {
        const Part p = cut({0, 1, 3, 4, 8}, {0, 2, 6, 8, 16}, 0, 8);
        QVERIFY(p.resampled);
        QCOMPARE(p.dt, 2.0);
        for (size_t i = 0; i < p.u.size(); ++i)
            QVERIFY(std::fabs(p.u[i] - 4.0 * double(i)) < 1e-12);
    }

    /// @brief Отношение спектров сигнала и его ослабленной задержанной копии постоянно; вне спектра не определено.
    void ratioOfDelayedCopy()
    {
        const double f = 5e9, tau = 1e-9, dt = 1e-11;
        const auto pulse = [=](double t0, double a) {
            return sampled(1500, dt, [=](double t) {
                const double x = (t - t0) / tau;
                return a * std::exp(-x * x) * std::cos(2 * kPi * f * (t - t0));
            });
        };
        const Values in = modulus(transform(pulse(5e-9, 1), TAPER_NONE, 0, 1e7, 1200));
        const Values out = modulus(transform(pulse(9e-9, 0.25), TAPER_NONE, 0, 1e7, 1200));
        const Values r = ratio(out, in, 0.01);
        QVERIFY(std::isnan(r[0]) && std::isnan(r[1199]));
        int defined = 0;
        for (const double v : r) {
            if (std::isnan(v))
                continue;
            ++defined;
            QVERIFY2(std::fabs(v - 0.25) < 1e-6, qPrintable(QString::number(v)));
        }
        // exp(-x^2) >= 0.01: |f - f0| <= 2.146/(pi*tau).
        QVERIFY2(std::abs(defined - int(2 * 2.146 / (kPi * tau) / 1e7)) <= 1, qPrintable(QString::number(defined)));
        QVERIFY(std::isnan(ratio({1}, {0}, 0.01)[0]));
    }

    /// @brief Полоса, уходящая за край сетки частот, не определена; у пустого спектра нет максимума.
    void bandBeyondEdge()
    {
        const Peak p = highest({1.0, 0.9, 0.8, 0.1}, 0, 1, -3);
        QCOMPARE(p.freq, 0.0);
        QVERIFY(std::isnan(p.low));
        QVERIFY(p.high > 2 && p.high < 3);
        QVERIFY(std::isnan(highest({0, 0, 0}, 0, 1, -3).freq));
        QVERIFY(std::isnan(highest({}, 0, 1, -3).freq));
    }
};

QTEST_APPLESS_MAIN(TestSpectrumTools)
#include "tst_spectrumtools.moc"
