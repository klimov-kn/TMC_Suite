// Погонная ЭПР: известные сигналы и настоящий расчёт цилиндра против точного решения.
/// @file tst_echotools.cpp
/// @brief Проверки разбора `.t`, спектра импульса, синусоиды и ЭПР.
///
/// Часть проверок (`tests`). `data/echo/*.t` — расчёт PlanarRT_H металлического цилиндра радиусом 0,5 м
/// (вход 14 м, импульс 0,5–1,5 ГГц), оставлен каждый четвёртый отсчёт.
#include "echotools.h"

#include <QtTest>

#include <cmath>
#include <functional>

namespace {

constexpr double kPi = 3.14159265358979323846;   ///< Число пи.
constexpr double kLight = 299792458;             ///< Скорость света, м/с.

/// @brief Точное решение: погонная ЭПР назад металлического цилиндра, E вдоль оси.
/// @param[in] freq    частота, Гц
/// @param[in] radius  радиус, м
/// @return Ширина рассеяния, м.
double cylinder(double freq, double radius)
{
    const double k = 2 * kPi * freq / kLight, x = k * radius;
    std::complex<double> sum = 0;
    for (int m = 0; m < int(x) + 20; ++m) {
        const double j = std::cyl_bessel_j(m, x), y = std::cyl_neumann(m, x);
        sum += (m ? 2.0 : 1.0) * (m % 2 ? -1.0 : 1.0) * j / std::complex<double>(j, -y);
    }
    return 4 / k * std::norm(sum);
}

/// @brief Составляет текст файла `.t` с одним входом.
/// @param[in] wide   импульс
/// @param[in] freq   частота, Гц
/// @param[in] width  ширина входа, м
/// @param[in] total  длительность, с
/// @param[in] up     падающая волна от времени
/// @param[in] uo     отражённая волна от времени
/// @return Текст.
QByteArray file(bool wide, double freq, double width, double total, const std::function<double(double)> &up, const std::function<double(double)> &uo)
{
    QByteArray out = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000 \n#TMC_GROTS_Wideband " + QByteArray(wide ? "1" : "0")
                     + "\n#TMC_GROTS_Port 4 0.001 " + QByteArray::number(width, 'g', 9) + ' ' + QByteArray::number(freq, 'g', 12) + " 0\n";
    const double dt = 0.02 / freq;
    for (int i = 0; i * dt <= total; ++i)
        out += QString::asprintf("%d %.9e 4 %.9g %.9g\n", i, i * dt, up(i * dt), uo(i * dt)).toLatin1();
    return out;
}

/// @brief Разбирает текст.
/// @param[in] text  содержимое файла
/// @return Сигналы.
tmcecho::Signal parsed(const QByteArray &text)
{
    return tmcecho::parse(text.constData(), size_t(text.size()));
}

} // namespace

/// @brief Проверки погонной ЭПР.
class TestEchoTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Набор тонов: частоты из файла, отношение волн на каждой; частота порта 0 — многочастотный порт.
    void tones();
    /// @brief Из двух входов берётся излучающий; недописанная строка и чужой файл не читаются.
    void parsing();
    /// @brief Импульс с задержкой и ослаблением: отражение и ЭПР равны заданным.
    void pulse();
    /// @brief Синусоида с постоянной составляющей и переходным процессом в начале.
    void singleTone();
    /// @brief Настоящий расчёт цилиндра отличается от ряда Ми не больше чем на 0,3 дБ на каждой частоте.
    void cylinderAgainstExactSolution();
    /// @brief Среднее берётся в метрах, пропуски не учитываются.
    void meanAndDecibels();
};

void TestEchoTools::parsing()
{
    const QByteArray head = "#TMC_GROTS_Wideband 0\n#TMC_GROTS_Port 3 0.001 0.5 1000000000 0\n#TMC_GROTS_Port 7 0.001 0.25 2000000000 0\n";
    QByteArray rows;
    for (int i = 0; i < 20; ++i)
        rows += QByteArray::number(i) + " " + QByteArray::number(i * 1e-11) + " 3 0 0.5 7 1 -2\n";
    const tmcecho::Signal s = parsed(head + rows + "20 2e-10 3 0 0.5 7 1 -");
    QVERIFY(s.valid());
    QCOMPARE(s.t.size(), size_t(20));
    QCOMPARE(s.width, 0.25);
    QCOMPARE(s.freq, 2e9);
    QCOMPARE(s.up[5], 1.0);
    QCOMPARE(s.uo[5], -2.0);
    // Последнее число без перевода строки могло быть недописано: 0.5 вместо 0.512.
    QCOMPARE(parsed(head + rows + "20 2e-10 3 0 0.5 7 1 -2").t.size(), size_t(20));
    QVERIFY(!parsed(QByteArray()).valid());
    QVERIFY(!parsed("Frequence = 10 Ghz;\nN = 3;\n1 2 3 4 5\n").valid());
    QVERIFY(!parsed(QByteArray(head + rows).replace(" 7 1 ", " 7 0 ")).valid());   // никто не излучает
}

void TestEchoTools::pulse()
{
    const double f0 = 1e9, delay = 13.3e-9, gain = 0.02;
    const auto up = [f0](double t) { return std::exp(-std::pow((t - 5e-9) / 1e-9, 2)) * std::sin(2 * kPi * f0 * t); };
    const tmcecho::Signal empty = parsed(file(true, f0, 2, 60e-9, up, [&](double t) { return 0.1 * up(t - 3e-9); }));
    const tmcecho::Signal body = parsed(file(true, f0, 2, 60e-9, up, [&](double t) { return 0.1 * up(t - 3e-9) + gain * up(t - delay); }));
    const tmcecho::Values f = tmcecho::frequencies(empty);
    QVERIFY(f.size() >= 40 && f.size() <= 130);
    QVERIFY(f.front() < 0.8e9 && f.front() > 0.2e9 && f.back() > 1.2e9 && f.back() < 1.8e9);
    const tmcecho::Spectrum a = tmcecho::reflection(body, f), b = tmcecho::reflection(empty, f);
    for (size_t i = 0; i < f.size(); ++i) {
        const std::complex<double> expected = std::polar(gain, -2 * kPi * f[i] * delay);
        QVERIFY2(std::abs(a[i] - b[i] - expected) < 1e-5, qPrintable(QString::number(f[i])));
        const double sigma = tmcecho::echoWidth(f[i], 2, a[i], b[i]);
        QVERIFY(std::fabs(sigma / (2 * kPi * f[i] / kLight * 4 * gain * gain) - 1) < 1e-3);
    }
}

void TestEchoTools::tones()
{
    const std::vector<double> f = {1e9, 1.2e9, 1.5e9};
    const auto wave = [&](double t, bool back) {
        double v = 0;
        for (size_t k = 0; k < f.size(); ++k)
            v += (1 - std::exp(-t / 1e-9)) * (back ? 0.1 * double(k + 1) : 1) * std::cos(2 * kPi * f[k] * t + (back ? double(k) : 0));
        return v;
    };
    QByteArray text = file(true, 1.5e9, 0.3, 60e-9, [&](double t) { return wave(t, false); }, [&](double t) { return wave(t, true); });
    text.replace(" 1500000000 0\n", " 0 1\n#TMC_GROTS_SigFreq 1e9 1.5e9 1.2e9\n");
    const tmcecho::Signal s = parsed(text);
    QVERIFY(s.valid() && s.tonal());
    QCOMPARE(tmcecho::frequencies(s), f);
    const tmcecho::Spectrum g = tmcecho::reflection(s, f);
    for (size_t k = 0; k < f.size(); ++k)
        QVERIFY2(std::abs(g[k] - std::polar(0.1 * double(k + 1), double(k))) < 1e-6, qPrintable(QString::number(std::abs(g[k]))));
}

void TestEchoTools::singleTone()
{
    const double f0 = 3.7e9;
    const auto start = [](double t) { return 1 - std::exp(-t / 0.5e-9); };
    const tmcecho::Signal s = parsed(file(false, f0, 0.3, 20e-9, [&](double t) { return start(t) * std::sin(2 * kPi * f0 * t); },
                                          [&](double t) { return 0.05 + 0.2 * start(t) * std::sin(2 * kPi * f0 * t - 1.1); }));
    QCOMPARE(tmcecho::frequencies(s), tmcecho::Values{f0});
    const std::complex<double> g = tmcecho::reflection(s, {f0})[0];
    QVERIFY(std::abs(g - std::polar(0.2, -1.1)) < 1e-4);
    // Запись короче четырёх периодов: установившегося участка нет.
    const tmcecho::Signal brief = parsed(file(false, f0, 0.3, 3 / f0, [&](double t) { return std::sin(2 * kPi * f0 * t); }, [](double) { return 0.0; }));
    QVERIFY(std::isnan(tmcecho::reflection(brief, {f0})[0].real()));
}

void TestEchoTools::cylinderAgainstExactSolution()
{
    const auto read = [](const char *name) {
        QFile f(QStringLiteral(TMC_TEST_DATA "/echo/") + QLatin1String(name));
        return f.open(QIODevice::ReadOnly) ? parsed(f.readAll()) : tmcecho::Signal();
    };
    const tmcecho::Signal empty = read("empty.t"), body = read("cyl.t");
    QVERIFY(empty.valid() && body.valid());
    QCOMPARE(empty.width, 14.0);
    QCOMPARE(empty.low, 0.5e9);
    QCOMPARE(empty.high, 1.5e9);
    const tmcecho::Values f = tmcecho::frequencies(empty);
    const tmcecho::Spectrum a = tmcecho::reflection(body, f), b = tmcecho::reflection(empty, f);
    int checked = 0;
    for (size_t i = 0; i < f.size(); ++i) {
        if (f[i] < 0.4e9 || f[i] > 1.2e9)
            continue;
        const double error = tmcecho::decibels(tmcecho::echoWidth(f[i], empty.width, a[i], b[i]) / cylinder(f[i], 0.5));
        QVERIFY2(std::fabs(error) < 0.3, qPrintable(QStringLiteral("%1 ГГц: %2 дБ").arg(f[i] / 1e9).arg(error)));
        ++checked;
    }
    QVERIFY(checked > 30);
}

void TestEchoTools::meanAndDecibels()
{
    QCOMPARE(tmcecho::mean({1, 2, 3, 4}, {10, 20, std::nan(""), 1000}, 1, 3), 15.0);
    QVERIFY(std::isnan(tmcecho::mean({1, 2}, {1, 2}, 5, 6)));
    QCOMPARE(tmcecho::decibels(10), 10.0);
}

QTEST_GUILESS_MAIN(TestEchoTools)
#include "tst_echotools.moc"
