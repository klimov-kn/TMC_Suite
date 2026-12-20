// Лепестки диаграммы направленности: решётки с известными лучом и боковыми лепестками.
/// @file tst_lobetools.cpp
/// @brief Проверки направления и ширины луча, уровня боковых лепестков, стыка круга, неполного диапазона.
///
/// Часть проверок (`tests`).
#include "lobetools.h"

#include <QtTest>

#include <cmath>
#include <functional>
#include <limits>

namespace {

constexpr double kRad = 3.14159265358979323846 / 180;   ///< Градус, радианы.

/// Диаграмма: угол в градусах -> |F|.
using Pattern = std::function<double(double)>;

/// @brief Равномерная линейная решётка с шагом в половину волны, луч под углом `beam`.
/// @param[in] n     число излучателей
/// @param[in] beam  направление луча, градусы
/// @return Диаграмма; назад (дальше 90° от `beam`) не излучает — зеркального луча нет.
Pattern uniformArray(int n, double beam)
{
    return [n, beam](double deg) {
        const double t = (deg - beam) * kRad;
        if (std::cos(t) <= 0)
            return 0.0;
        const double half = 3.14159265358979323846 / 2 * std::sin(t);
        return std::fabs(half) < 1e-12 ? 1.0 : std::fabs(std::sin(n * half) / (n * std::sin(half)));
    };
}

/// @brief Находит лепестки диаграммы на равномерной сетке, как у графика TMC_DN.
/// @param[in] f     диаграмма
/// @param[in] from  начало диапазона, градусы
/// @param[in] to    конец диапазона, градусы
/// @param[in] n     число точек, концы включены
/// @return Отсчёты.
tmclobe::Report report(const Pattern &f, double from, double to, int n = 400)
{
    std::vector<double> a, v;
    for (int i = 0; i < n; ++i) {
        a.push_back(from + (to - from) * i / (n - 1));
        v.push_back(f(a.back()));
    }
    return tmclobe::analyse(a, v);
}

/// @brief Находит половину ширины луча равномерной решётки по уровню -3 дБ делением отрезка.
/// @param[in] n  число излучателей
/// @return Угол, градусы.
double halfWidth(int n)
{
    const Pattern f = uniformArray(n, 0);
    double lo = 0, hi = std::asin(2.0 / n) / kRad;   // первый нуль
    for (int k = 0; k < 80; ++k) {
        const double m = (lo + hi) / 2;
        (f(m) > std::pow(10.0, -3 / 20.0) ? lo : hi) = m;
    }
    return lo;
}

/// @brief Находит первый боковой лепесток равномерной решётки перебором.
/// @param[in]  n      число излучателей
/// @param[out] angle  его угол, градусы
/// @return Уровень, дБ.
double sideLevel(int n, double &angle)
{
    const Pattern f = uniformArray(n, 0);
    double best = 0;
    for (double a = std::asin(2.0 / n) / kRad; a < std::asin(4.0 / n) / kRad; a += 1e-4)
        if (f(a) > best) {
            best = f(a);
            angle = a;
        }
    return 20 * std::log10(best);
}

} // namespace

/// @brief Проверки лепестков.
class TestLobeTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Равномерная решётка: направление, ширина и боковой лепесток равны точным.
    void uniform();
    /// @brief Луч на стыке 0°/360° и -180°/180°: один лепесток, та же ширина.
    void seam();
    /// @brief Нет боковых лепестков.
    void noSideLobes();
    /// @brief Круговая диаграмма: направления нет, шум округления не принят за лепестки.
    void omnidirectional();
    /// @brief Два одинаковых луча: оба главные, боковой — следующий за ними.
    void twoBeams();
    /// @brief Неполный диапазон: обрезанный луч помечен, край не принят за боковой лепесток.
    void partialRange();
    /// @brief Диапазон больше круга: лепестки не удвоены.
    void moreThanCircle();
    /// @brief Плоская вершина с волной: волна внутри луча боковым лепестком не считается.
    void flatTop();
    /// @brief Диаграмма нигде не опускается до -3 дБ: ширины нет.
    void neverFalls();
    /// @brief Пусто, нули, нечисла, одна точка, обратный порядок.
    void degenerate();
    /// @brief Редкая сетка, 3–5 точек в луче: ширина вдвое точнее, чем при соединении точек прямыми.
    void coarseGrid();
    /// @brief Рябь в сотые доли децибела лепестков не создаёт.
    void ripple();
};

void TestLobeTools::uniform()
{
    for (const int n : {4, 10, 20, 40}) {
        double angle = 0;
        const double side = sideLevel(n, angle), half = halfWidth(n);
        for (const double beam : {0.0, 33.3, -71.0}) {
            const tmclobe::Report r = report(uniformArray(n, beam), -180, 180);
            QCOMPARE(r.main.size(), size_t(1));
            QVERIFY(r.circle && !r.uniform && r.hasSide);
            const double grid = 360.0 / 399, tolerance = 0.03 * 2 * half + 1e-3;
            QVERIFY2(std::fabs(r.main[0].angle - beam) < 0.1 * grid, qPrintable(QStringLiteral("n=%1: %2, ждали %3").arg(n).arg(r.main[0].angle).arg(beam)));
            QVERIFY2(std::fabs(r.main[0].high - r.main[0].low - 2 * half) < tolerance,
                     qPrintable(QStringLiteral("n=%1: ширина %2, ждали %3").arg(n).arg(r.main[0].high - r.main[0].low).arg(2 * half)));
            QCOMPARE(r.main[0].level, 0.0);
            QVERIFY2(std::fabs(r.side.level - side) < 0.25, qPrintable(QStringLiteral("n=%1: боковой %2, ждали %3").arg(n).arg(r.side.level).arg(side)));
            QVERIFY(std::fabs(std::fabs(r.side.angle - beam) - angle) < 0.4 * grid);
        }
    }
    // Известное значение: у десяти излучателей первый боковой лепесток -12,97 дБ.
    QVERIFY(std::fabs(report(uniformArray(10, 0), -180, 180, 4000).side.level + 12.97) < 0.01);
}

void TestLobeTools::seam()
{
    const double width = 2 * halfWidth(10);
    for (const double beam : {0.0, 0.3, 359.8}) {
        const tmclobe::Report r = report(uniformArray(10, beam), 0, 360);
        QCOMPARE(r.main.size(), size_t(1));
        const double off = std::remainder(r.main[0].angle - beam, 360.0);
        QVERIFY2(std::fabs(off) < 0.05, qPrintable(QString::number(r.main[0].angle)));
        QVERIFY(r.main[0].angle >= 0 && r.main[0].angle <= 360);
        QVERIFY(r.main[0].low < r.main[0].angle && r.main[0].angle < r.main[0].high);
        QVERIFY(std::fabs(r.main[0].high - r.main[0].low - width) < 0.1);
        QVERIFY(!r.main[0].openLow && !r.main[0].openHigh && !r.main[0].edge);
        QVERIFY(std::fabs(r.side.level + 12.97) < 0.2);
    }
    for (const double beam : {180.0, -179.7, 179.6}) {
        const tmclobe::Report r = report(uniformArray(10, beam), -180, 180);
        QCOMPARE(r.main.size(), size_t(1));
        QVERIFY(std::fabs(std::remainder(r.main[0].angle - beam, 360.0)) < 0.05);
        QVERIFY(std::fabs(r.main[0].high - r.main[0].low - width) < 0.1);
    }
    // Сетка без повторённой последней точки — тоже полный круг.
    std::vector<double> a, v;
    for (int i = 0; i < 360; ++i) {
        a.push_back(i);
        v.push_back(uniformArray(10, 0)(i > 180 ? i - 360 : i));
    }
    const tmclobe::Report r = tmclobe::analyse(a, v);
    QVERIFY(r.circle);
    QCOMPARE(r.main.size(), size_t(1));
    QVERIFY(std::fabs(r.main[0].high - r.main[0].low - width) < 0.1);
}

void TestLobeTools::noSideLobes()
{
    const tmclobe::Report r = report([](double d) { return 0.5 * (1 + std::cos((d - 60) * kRad)); }, -180, 180);
    QCOMPARE(r.main.size(), size_t(1));
    QVERIFY(std::fabs(r.main[0].angle - 60) < 0.01);
    QVERIFY(!r.hasSide);
    const double half = std::acos(2 * std::pow(10.0, -3 / 20.0) - 1) / kRad;
    QVERIFY(std::fabs(r.main[0].high - 60 - half) < 0.01);
    QVERIFY(std::fabs(60 - r.main[0].low - half) < 0.01);
}

void TestLobeTools::omnidirectional()
{
    const tmclobe::Report r = report([](double d) { return 0.999 + 1e-5 * std::sin(1000 * d); }, 0, 360);
    QVERIFY(r.uniform && r.main.empty() && !r.hasSide);
}

void TestLobeTools::twoBeams()
{
    const Pattern one = uniformArray(10, 40);
    const tmclobe::Report r = report([&](double d) { return std::max(one(d), one(180 - d)); }, -180, 180);
    QCOMPARE(r.main.size(), size_t(2));
    QVERIFY(std::fabs(r.main[0].angle + r.main[1].angle - 180) < 0.1);
    for (const tmclobe::Lobe &l : r.main)
        QVERIFY(std::fabs(l.high - l.low - 2 * halfWidth(10)) < 0.15);
    QVERIFY(std::fabs(r.side.level + 12.97) < 0.2);
}

void TestLobeTools::partialRange()
{
    const Pattern f = uniformArray(10, 0);
    // Луч целиком внутри.
    tmclobe::Report r = report(f, -30, 30);
    QVERIFY(!r.circle);
    QVERIFY(std::fabs(r.main[0].high - r.main[0].low - 2 * halfWidth(10)) < 0.01);
    QVERIFY(r.hasSide && std::fabs(r.side.level + 12.97) < 0.02);
    // Диапазон начинается внутри луча: нижней границы не видно.
    r = report(f, -2, 30);
    QVERIFY(r.main[0].openLow && !r.main[0].openHigh && !r.main[0].edge);
    QCOMPARE(r.main[0].low, -2.0);
    // Максимум за краем.
    r = report(f, 2, 30);
    QVERIFY(r.main[0].edge && r.main[0].openLow);
    QCOMPARE(r.main[0].angle, 2.0);
    // Край второго лепестка — не лепесток: максимум не достигнут.
    r = report(f, -6, 13);
    QVERIFY(!r.hasSide);
}

void TestLobeTools::moreThanCircle()
{
    // Значения программы по умолчанию — 1 ... 10 рад, почти полтора оборота.
    const tmclobe::Report r = report(uniformArray(10, 90), 1 / kRad, 10 / kRad);
    QVERIFY(r.circle);
    QCOMPARE(r.main.size(), size_t(1));
    QVERIFY(std::fabs(r.main[0].angle - 90) < 0.1);
    QVERIFY(std::fabs(r.side.level + 12.97) < 0.3);
}

void TestLobeTools::flatTop()
{
    const tmclobe::Report r = report([](double d) {
        const double t = std::fabs(d);
        return t < 30 ? 1 - 0.1 * (1 - std::cos(t * 24 * kRad)) / 2 : 0.9 * std::exp(-(t - 30) / 3) + (t > 60 ? 0.05 * std::fabs(std::sin(t * 6 * kRad)) : 0);
    }, -180, 180);
    QCOMPARE(r.main.size(), size_t(1));
    QVERIFY(r.main[0].low < -30 && r.main[0].high > 30);
    QVERIFY(r.hasSide && r.side.level < -20);
}

void TestLobeTools::neverFalls()
{
    const tmclobe::Report r = report([](double d) { return 1 + 0.1 * std::cos(d * kRad); }, -180, 180);
    QCOMPARE(r.main.size(), size_t(1));
    QVERIFY(std::fabs(r.main[0].angle) < 0.01);
    QVERIFY(std::isnan(r.main[0].high) && std::isnan(r.main[0].low) && !r.hasSide);
}

void TestLobeTools::coarseGrid()
{
    // Шаг 3° и 2° при луче 10,19°: по прямым ошибка 2,7 и 1,2 %.
    for (const auto &[n, error] : {std::pair(121, 0.011), std::pair(181, 0.005)}) {
        const tmclobe::Report r = report(uniformArray(10, 0), -180, 180, n);
        QVERIFY2(std::fabs((r.main[0].high - r.main[0].low) / (2 * halfWidth(10)) - 1) < error,
                 qPrintable(QStringLiteral("%1: %2").arg(n).arg(r.main[0].high - r.main[0].low)));
    }
}

void TestLobeTools::ripple()
{
    const tmclobe::Report r = report([](double d) {
        const double smooth = -0.002 * d * d;   // дБ
        return std::pow(10.0, (std::max(smooth, -40.0) + 0.03 * std::cos(d * 60 * kRad)) / 20);
    }, -180, 180, 3601);
    QCOMPARE(r.main.size(), size_t(1));
    QVERIFY2(!r.hasSide, qPrintable(QStringLiteral("%1 дБ, %2").arg(r.side.level).arg(r.side.angle)));
}

void TestLobeTools::degenerate()
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    QVERIFY(tmclobe::analyse({}, {}).main.empty());
    QVERIFY(tmclobe::analyse({1}, {1}).main.empty());
    QVERIFY(tmclobe::analyse({1, 2, 3, 4}, {0, 0, 0, 0}).main.empty());
    QVERIFY(tmclobe::analyse({1, 2, 3, 4}, {nan, nan, nan, nan}).main.empty());
    QCOMPARE(tmclobe::analyse({1, 2, 3, 4, 5}, {0, 1, nan, 0.5, 0}).main[0].angle > 0, true);
    QCOMPARE(tmclobe::analyse({1, 1, 1, 1}, {1, 2, 3, 4}).main.size(), size_t(0));
    // Обратный порядок углов даёт то же.
    std::vector<double> a, v;
    for (int i = 0; i < 400; ++i) {
        a.push_back(180 - 360.0 * i / 399);
        v.push_back(uniformArray(10, 20)(a.back()));
    }
    const tmclobe::Report r = tmclobe::analyse(a, v);
    QCOMPARE(r.main.size(), size_t(1));
    QVERIFY(std::fabs(r.main[0].angle - 20) < 0.1);
}

QTEST_APPLESS_MAIN(TestLobeTools)

#include "tst_lobetools.moc"
