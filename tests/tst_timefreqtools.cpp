// Спектрограмма и резонансы по «звону»: сигналы с известными частотами и добротностями.
/// @file tst_timefreqtools.cpp
/// @brief Проверки `tmcspec::spectrogram`, `resonances`, `ringStart`, `autoFrame` (ROADMAP 6.2).
///
/// Часть проверок (`tests`).
#include "timefreqtools.h"

#include <QtTest>

#include <cmath>
#include <functional>

using namespace tmcspec;

namespace {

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

/// @brief Затухающая синусоида с добротностью Q: амплитуда спадает как exp(−π·f·t/Q).
/// @param[in] a  начальная амплитуда
/// @param[in] f  частота, Гц
/// @param[in] q  добротность
/// @param[in] t  время, с
/// @param[in] ph фаза, рад
/// @return Значение.
double ring(double a, double f, double q, double t, double ph = 0)
{
    return a * std::exp(-kPi * f * t / q) * std::sin(2 * kPi * f * t + ph);
}

} // namespace

/// @brief Проверки `tmcspec` для «время — частота».
class TestTimeFreqTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Две затухающие синусоиды: частоты и добротности восстанавливаются.
    void twoRingingModes()
    {
        const Part p = sampled(20000, 1e-12, [](double t) { return ring(1.0, 3e9, 60, t) + ring(0.5, 4.5e9, 300, t, 0.3); });
        const std::vector<Resonance> r = resonances(p, 10e9, -40, 10);
        QVERIFY(r.size() >= 2);
        // Порядок — по уровню; сильнее та, у которой больше энергии в участке.
        bool a = false, b = false;
        for (const Resonance &x : r) {
            if (std::fabs(x.freq - 3e9) < 3e6) {
                a = true;
                QVERIFY2(std::fabs(x.q / 60 - 1) < 0.03, qPrintable(QString::number(x.q)));
                QVERIFY(x.fit > 0.99);
                QVERIFY(!x.steady);
                QVERIFY(std::fabs(x.decay - kPi * 3e9 / 60) < 0.03 * kPi * 3e9 / 60);
            }
            if (std::fabs(x.freq - 4.5e9) < 3e6) {
                b = true;
                QVERIFY2(std::fabs(x.q / 300 - 1) < 0.05, qPrintable(QString::number(x.q)));
            }
        }
        QVERIFY(a && b);
        // Боковые лепестки окна за резонансы не принимаются.
        QCOMPARE(int(r.size()), 2);
    }

    /// @brief Установившаяся синусоида — «не затухает», добротность бесконечна.
    void steadySine()
    {
        const Part p = sampled(8000, 2e-12, [](double t) { return 0.7 * std::sin(2 * kPi * 2.2e9 * t); });
        const std::vector<Resonance> r = resonances(p, 8e9, -40, 5);
        QCOMPARE(int(r.size()), 1);
        QVERIFY(std::fabs(r[0].freq - 2.2e9) < 2e6);
        QVERIFY(r[0].steady);
        QVERIFY(std::isinf(r[0].q));
        QVERIFY(std::fabs(r[0].level - 0.7) < 0.01);
    }

    /// @brief Близкие резонансы: весь участок их различает, а кадры для затухания — нет; оценка грубая.
    void closeModesAreRough()
    {
        const Part p = sampled(3000, 1e-12, [](double t) { return ring(1.0, 3e9, 2000, t) + ring(1.0, 5.5e9, 2000, t); });
        const std::vector<Resonance> r = resonances(p, 8e9, -40, 5);
        QCOMPARE(int(r.size()), 2);
        QVERIFY(r[0].rough && r[1].rough);
        QVERIFY(r[0].needed > p.duration());
    }

    /// @brief Пустой участок и нулевой сигнал — пусто.
    void emptyInput()
    {
        QVERIFY(resonances(Part(), 1e9, -40, 5).empty());
        QVERIFY(resonances(sampled(100, 1e-12, [](double) { return 0.0; }), 1e9, -40, 5).empty());
        QCOMPARE(spectrogram(Part(), TAPER_HANN, 1e-9, 0.5, 1e9, 16).frames, 0);
        QCOMPARE(autoFrame(Part()), 0.0);
    }

    /// @brief Спектрограмма синусоиды: строка её частоты с амплитудой, кадры по времени, края по шагу.
    void spectrogramOfTone()
    {
        const Part p = sampled(10000, 1e-12, [](double t) { return 2.0 * std::sin(2 * kPi * 4e9 * t); });
        const Spectrogram s = spectrogram(p, TAPER_HANN, 1e-9, 0.75, 8e9, 81);
        QCOMPARE(s.bins, 81);
        QCOMPARE(s.window, 1e-9);
        QCOMPARE(s.hop, 0.25e-9);
        QCOMPARE(s.frames, (10000 - 1000) / 250 + 1);
        QCOMPARE(s.t0, 0.5e-9);
        QCOMPARE(s.df, 1e8);
        for (int i = 0; i < s.frames; ++i) {
            QVERIFY(std::fabs(s.at(i, 40) - 2.0) < 0.01);
            QVERIFY(s.at(i, 20) < 0.01);
        }
    }

    /// @brief ЛЧМ видна наклонной линией: частота максимума растёт от кадра к кадру.
    void chirpSlopes()
    {
        const double rate = 4e9 / 20e-9;   // 2…6 ГГц за 20 нс
        const Part p = sampled(20000, 1e-12, [rate](double t) { return std::sin(2 * kPi * (2e9 * t + 0.5 * rate * t * t)); });
        const Spectrogram s = spectrogram(p, TAPER_HANN, 2e-9, 0.5, 8e9, 161);
        int last = -1;
        for (int i = 0; i < s.frames; i += 4) {
            int best = 0;
            for (int k = 1; k < s.bins; ++k)
                best = s.at(i, k) > s.at(i, best) ? k : best;
            const double tc = s.t0 + i * s.hop;
            QVERIFY2(std::fabs(best * s.df - (2e9 + rate * tc)) < 0.15e9, qPrintable(QString::number(best * s.df)));
            QVERIFY(best > last);
            last = best;
        }
    }

    /// @brief Выше половины частоты отсчётов — NaN; много кадров — шаг между ними растёт.
    void limits()
    {
        const Part p = sampled(4000, 1e-10, [](double t) { return std::sin(2 * kPi * 1e9 * t); });
        const Spectrogram s = spectrogram(p, TAPER_NONE, 1e-8, 0.95, 10e9, 11, 50);
        QVERIFY(std::isnan(s.at(0, 10)));
        QVERIFY(!std::isnan(s.at(0, 5)));
        QVERIFY(s.frames <= 51);
        QCOMPARE(autoFrame(p), 500 * 1e-10);
        QCOMPARE(autoFrame(sampled(100, 1e-10, [](double) { return 1.0; })), 32 * 1e-10);
    }

    /// @brief Начало «звона» — время наибольшего модуля.
    void ringStartAtMaximum()
    {
        const Values t{0, 1, 2, 3, 4};
        QCOMPARE(ringStart(t, {0.1, -0.2, -3, 2, 0}), 2.0);
        QCOMPARE(ringStart({}, {}), 0.0);
    }
};

QTEST_GUILESS_MAIN(TestTimeFreqTools)
#include "tst_timefreqtools.moc"
