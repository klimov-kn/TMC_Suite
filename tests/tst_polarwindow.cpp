// Полярная диаграмма: масштаб, положение кривых, таблица лепестков, маркеры, печать.
/// @file tst_polarwindow.cpp
/// @brief Проверки виджета и окна полярной диаграммы на решётках с известными лепестками.
///
/// Часть проверок (`tests`).
#include <QApplication>
#include <QClipboard>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPrinter>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <complex>

#include "polarwindow.h"
#include "theme.h"

using Complex = std::complex<double>;

namespace {

/// Число пи.
constexpr double kPi = 3.14159265358979323846;
/// Градус, радианы.
const double kRad = kPi / 180;

/// @brief Решётка одинаковых излучателей вдоль оси Y с шагом в половину длины волны.
/// @param[in] id     номер кривой
/// @param[in] n      число излучателей
/// @param[in] steer  направление луча, градусы
/// @param[in] from   начало диапазона углов, градусы
/// @param[in] to     конец диапазона
/// @param[in] count  точек сетки, включая оба конца
/// @param[in] half   true — излучатели светят только в правую полуплоскость
/// @return Диаграмма |F|/N.
PolarPattern array(int id, int n, double steer, double from, double to, int count, bool half = true)
{
    PolarPattern f;
    f.id = id;
    f.name = QStringLiteral("N%1").arg(n);
    f.color = id ? QColor(255, 180, 84) : QColor(52, 227, 196);
    for (int i = 0; i < count; ++i) {
        const double a = from + (to - from) * i / (count - 1);
        Complex sum = 0;
        for (int k = 0; k < n; ++k)
            sum += std::polar(1.0 / n, kPi * k * (std::sin(a * kRad) - std::sin(steer * kRad)));
        f.angle.push_back(a);
        f.value.push_back(half && std::cos(a * kRad) < 0 ? 0 : std::abs(sum));
    }
    return f;
}

/// @brief Строит окно с заданными диаграммами.
/// @param[in] data  диаграммы
/// @return Окно; удаляет вызывающий.
PolarWindow *windowWith(const QList<PolarPattern> &data)
{
    return new PolarWindow([data]() { return data; }, []() { return size_t(1); }, {}, {}, nullptr);
}

/// @brief Ячейка таблицы лепестков.
/// @param[in] w    окно
/// @param[in] row  строка
/// @param[in] col  столбец
/// @return Текст; пусто — ячейки нет.
QString lobe(const PolarWindow &w, int row, int col)
{
    const QTableWidgetItem *i = w.findChild<QTableWidget *>(QStringLiteral("lobes"))->item(row, col);
    return i ? i->text() : QString();
}

/// @brief Ячейка таблицы маркеров.
/// @param[in] w    окно
/// @param[in] row  строка
/// @param[in] col  столбец
/// @return Текст; пусто — ячейки нет.
QString marker(const PolarWindow &w, int row, int col)
{
    const QTableWidgetItem *i = w.findChild<QTableWidget *>(QStringLiteral("markers"))->item(row, col);
    return i ? i->text() : QString();
}

} // namespace

/// @brief Проверки полярной диаграммы.
class TestPolarWindow : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Радиус и значение переводятся друг в друга в обоих масштабах; ниже шкалы — центр.
    void scale();
    /// @brief Кривая нарисована под своим углом на своём расстоянии, полный круг замкнут.
    void drawsWhereItShould();
    /// @brief Известная решётка: направление, ширина луча, боковой лепесток; смена уровня ширины.
    void lobes();
    /// @brief Луч на стыке 0°/360°, круговая диаграмма, часть круга, редкая сетка.
    void notes();
    /// @brief Поворот: 0° вверху, главный лепесток вверху, 0° справа; отметки уровня и ширина — на рисунке.
    void orientationAndLevel();
    /// @brief Маркер «угол – уровень» ставится щелчком и переживает смену масштаба и данных.
    void markers();
    /// @brief Строка под диаграммой: угол и уровень под указателем.
    void cursor();
    /// @brief Настройки применяются и передаются для сохранения.
    void settings();
    /// @brief Новые данные появляются сами; маркеры и масштаб остаются.
    void followsData();
    /// @brief Копирование данных и печать.
    void copyAndPrint();
    /// @brief Пустые, нулевые и нечисловые диаграммы не роняют окно.
    void degenerateData();
};

void TestPolarWindow::scale()
{
    PolarWidget w;
    w.setScale(true, 40);
    QCOMPARE(w.radiusOf(1), 1.0);
    QVERIFY(std::fabs(w.radiusOf(0.1) - 0.5) < 1e-12);
    QCOMPARE(w.radiusOf(1e-9), 0.0);
    QCOMPARE(w.radiusOf(0), 0.0);
    QVERIFY(std::fabs(w.valueOf(0.5) - 0.1) < 1e-12);
    w.setScale(false, 40);
    QCOMPARE(w.radiusOf(0.25), 0.25);
    QCOMPARE(w.valueOf(0.25), 0.25);
}

void TestPolarWindow::drawsWhereItShould()
{
    // Постоянный уровень 0,5 в первой четверти, 0,25 — в остальных.
    PolarPattern f{0, QStringLiteral("q"), QColor(255, 0, 0), {}, {}};
    for (int a = 0; a < 360; ++a) {
        f.angle.push_back(a);
        f.value.push_back(a <= 90 ? 0.5 : 0.25);
    }
    PolarWidget w;
    w.resize(600, 600);
    w.setPatterns({f});
    for (const bool db : {false, true}) {
        w.setScale(db, 40);
        const QImage image = w.grab().toImage();
        const double scale = image.width() / 600.0;
        const auto redAt = [&](double angle, double value) {
            const QPointF q = w.toScreen(std::polar(w.radiusOf(value), angle * kRad)) * scale;
            for (int dx = -1; dx <= 1; ++dx)
                for (int dy = -1; dy <= 1; ++dy) {
                    const QColor c = image.pixelColor(q.toPoint() + QPoint(dx, dy));
                    if (c.red() > 180 && c.green() < 90)
                        return true;
                }
            return false;
        };
        for (const double a : {10.0, 45.0, 80.0}) {
            QVERIFY(redAt(a, 0.5));
            QVERIFY(!redAt(a, 0.25));
        }
        for (const double a : {100.0, 200.0, 280.0, 350.0})
            QVERIFY(redAt(a, 0.25));
    }
    // Сетка 0 … 359° замкнута, неполная — нет.
    QCOMPARE(w.curves()[0].point.size(), size_t(361));
    f.angle.resize(180);
    f.value.resize(180);
    w.setPatterns({f});
    QCOMPARE(w.curves()[0].point.size(), size_t(180));
}

void TestPolarWindow::lobes()
{
    // 10 излучателей через полволны: ширина 10,19° по уровню -3 дБ, боковой лепесток -12,97 дБ.
    QScopedPointer<PolarWindow> w(windowWith({array(0, 10, 0, -180, 180, 1801), array(1, 10, 30, -180, 180, 1801)}));
    QVERIFY(std::fabs(lobe(*w, 0, 1).toDouble()) < 0.01);
    QVERIFY2(std::fabs(lobe(*w, 0, 2).toDouble() - 10.19) < 0.06, qPrintable(lobe(*w, 0, 2)));
    QVERIFY2(std::fabs(lobe(*w, 0, 4).toDouble() + 12.97) < 0.02, qPrintable(lobe(*w, 0, 4)));
    QVERIFY(std::fabs(std::fabs(lobe(*w, 0, 5).toDouble()) - 16.7) < 0.2);
    QVERIFY2(std::fabs(lobe(*w, 1, 1).toDouble() - 30) < 0.05, qPrintable(lobe(*w, 1, 1)));
    QVERIFY(lobe(*w, 1, 2).toDouble() > lobe(*w, 0, 2).toDouble());   // отклонённый луч шире
    // Знаков столько, сколько даёт шаг сетки 0,2°: сотые доли градуса.
    QCOMPARE(lobe(*w, 1, 1), QStringLiteral("30.00"));
    QVERIFY(w->note().contains(QStringLiteral("максимум")) || w->note().contains(QStringLiteral("maximum")));
    const double narrow = lobe(*w, 0, 2).toDouble();
    w->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-10);
    QVERIFY(lobe(*w, 0, 2).toDouble() > 1.5 * narrow);
}

void TestPolarWindow::notes()
{
    // Сетка 0 … 360°: луч в направлении 0° — один, ширина та же.
    QScopedPointer<PolarWindow> seam(windowWith({array(0, 10, 0, 0, 360, 1801)}));
    QVERIFY2(!lobe(*seam, 0, 1).contains(QLatin1Char(';')), qPrintable(lobe(*seam, 0, 1)));
    QVERIFY2(std::fabs(lobe(*seam, 0, 2).toDouble() - 10.19) < 0.06, qPrintable(lobe(*seam, 0, 2)));
    const QString plain = seam->note();

    // Излучатели светят в обе стороны: два равных луча.
    QScopedPointer<PolarWindow> two(windowWith({array(0, 10, 0, -180, 180, 1801, false)}));
    QCOMPARE(lobe(*two, 0, 1).count(QLatin1Char(';')), 1);
    QVERIFY(two->note().size() > plain.size());

    PolarPattern round = array(0, 1, 0, 0, 360, 361, false);
    QScopedPointer<PolarWindow> circle(windowWith({round}));
    QCOMPARE(lobe(*circle, 0, 1), QStringLiteral("—"));
    QVERIFY(circle->note().size() > plain.size());

    QScopedPointer<PolarWindow> part(windowWith({array(0, 10, 0, -3, 60, 631)}));
    QVERIFY2(lobe(*part, 0, 2).startsWith(QLatin1Char('>')), qPrintable(lobe(*part, 0, 2)));
    QVERIFY(lobe(*part, 0, 3).startsWith(QLatin1Char('<')));

    QScopedPointer<PolarWindow> coarse(windowWith({array(0, 60, 0, -180, 180, 361)}));
    QVERIFY(coarse->note().contains(QStringLiteral("Viewport")) || coarse->note().contains(QStringLiteral("Область просмотра")));
    QVERIFY(!plain.contains(QStringLiteral("Viewport")) && !plain.contains(QStringLiteral("Область просмотра")));
}

void TestPolarWindow::orientationAndLevel()
{
    QScopedPointer<PolarWindow> w(windowWith({array(0, 10, 30, -180, 180, 1801)}));
    w->resize(1000, 1000);
    w->show();
    QVERIFY(QTest::qWaitForWindowExposed(w.data()));
    PolarWidget *c = w->chart();
    const auto near = [](Complex a, Complex b) { return std::abs(a - b) < 2e-3; };
    QVERIFY(near(c->pointAt(0, 1), Complex(0, 1)));             // 0° — на 12 часов
    QVERIFY(near(c->pointAt(90, 1), Complex(-1, 0)));
    auto *up = w->findChild<QComboBox *>(QStringLiteral("up"));
    auto *clockwise = w->findChild<QCheckBox *>(QStringLiteral("clockwise"));
    up->setCurrentIndex(1);
    QVERIFY(near(c->pointAt(30, 1), Complex(0, 1)));            // лепесток вверх, задний — вниз
    QVERIFY(near(c->pointAt(-150, 1), Complex(0, -1)));
    clockwise->click();
    QVERIFY(near(c->pointAt(30, 1), Complex(0, 1)));
    QVERIFY(near(c->pointAt(120, 1), Complex(1, 0)));
    up->setCurrentIndex(0);
    QVERIFY(near(c->pointAt(90, 1), Complex(1, 0)));
    clockwise->click();
    up->setCurrentIndex(2);
    QVERIFY(near(c->pointAt(0, 1), Complex(1, 0)));
    up->setCurrentIndex(0);

    // Пересечения: у -3 дБ — две границы луча, ниже боковых лепестков — больше; каждое лежит на диаграмме.
    const auto crossings = [&]() { return c->lobes()[0].crossings; };
    QCOMPARE(crossings().size(), size_t(2));
    QCOMPARE(crossings()[0], c->lobes()[0].main[0].low);
    QCOMPARE(crossings()[1], c->lobes()[0].main[0].high);
    auto *level = w->findChild<QDoubleSpinBox *>(QStringLiteral("level"));
    level->setValue(-20);
    QVERIFY(crossings().size() > 4 && crossings().size() % 2 == 0);
    for (const double a : crossings()) {
        Complex sum = 0;
        for (int k = 0; k < 10; ++k)
            sum += std::polar(0.1, kPi * k * (std::sin(a * kRad) - 0.5));
        QVERIFY2(std::fabs(20 * std::log10(std::abs(sum)) + 20) < 0.15 || std::cos(a * kRad) < 0.02, qPrintable(QString::number(a)));
    }
    // Точка на рисунке — цветом кривой, в месте пересечения.
    level->setValue(-3);
    const QImage image = c->grab().toImage();
    const double scale = image.width() / double(c->width());
    for (const double a : crossings()) {
        const QColor q = image.pixelColor((c->toScreen(c->pointAt(a, std::pow(10.0, -3 / 20.0))) * scale).toPoint());
        QVERIFY2(q.green() > 200 && q.red() < 80, qPrintable(q.name()));
    }
    // «Отметки уровня» выключены: кружков и окружности уровня нет, числа в таблице остались.
    auto *marks = w->findChild<QCheckBox *>(QStringLiteral("levelMarks"));
    QVERIFY(marks && marks->isChecked());
    const QString width = lobe(*w, 0, 3);
    marks->click();
    const QImage clean = c->grab().toImage();
    QVERIFY(clean != image);
    QCOMPARE(lobe(*w, 0, 3), width);
    marks->click();
    QCOMPARE(c->grab().toImage(), image);
    if (const QString dir = qEnvironmentVariable("TMC_SHOTS"); !dir.isEmpty()) {
        w->grab().save(dir + QStringLiteral("/polar_one.png"));
        QScopedPointer<PolarWindow> many(windowWith({array(0, 10, 0, -180, 180, 1801), array(1, 5, 10, -180, 180, 1801), array(2, 3, -20, -180, 180, 1801, false)}));
        many->resize(1000, 1000);
        many->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-10);
        many->grab().save(dir + QStringLiteral("/polar_many.png"));
    }
}

void TestPolarWindow::markers()
{
    const PolarPattern f = array(0, 4, 0, -180, 180, 361);
    QScopedPointer<PolarWindow> w(windowWith({f}));
    w->resize(820, 900);
    w->show();
    QVERIFY(QTest::qWaitForWindowExposed(w.data()));
    const auto index = [&](double a) { return size_t(std::lround(a + 180)); };
    const double v = f.value[index(10)];
    QTest::mouseClick(w->chart(), Qt::LeftButton, Qt::NoModifier,
                      w->chart()->toScreen(w->chart()->pointAt(10, v)).toPoint());
    QCOMPARE(w->chart()->markers().size(), 1);
    QVERIFY(std::fabs(marker(*w, 0, 1).toDouble() - 10) <= 1);
    const double at = marker(*w, 0, 1).toDouble();
    QVERIFY(std::fabs(marker(*w, 0, 2).toDouble() - f.value[index(at)]) < 1e-4);
    QVERIFY(std::fabs(marker(*w, 0, 3).toDouble() - 20 * std::log10(f.value[index(at)])) < 1e-3);
    const QString level = marker(*w, 0, 3);
    w->findChild<QComboBox *>(QStringLiteral("scale"))->setCurrentIndex(0);
    QCOMPARE(w->chart()->markers().size(), 1);
    QCOMPARE(marker(*w, 0, 3), level);
    w->chart()->addMarker(0, 180);
    QCOMPARE(marker(*w, 1, 3), QStringLiteral("-∞"));
}

void TestPolarWindow::cursor()
{
    QScopedPointer<PolarWindow> w(windowWith({array(0, 4, 0, -180, 180, 361)}));
    w->resize(820, 900);
    w->show();
    QVERIFY(QTest::qWaitForWindowExposed(w.data()));
    w->findChild<QComboBox *>(QStringLiteral("up"))->setCurrentIndex(2);
    const QLabel *text = w->findChild<QLabel *>(QStringLiteral("cursor"));
    emit w->chart()->cursorMoved(0, -0.5);
    QVERIFY2(text->text().contains(QStringLiteral("-90.0°")), qPrintable(text->text()));
    QVERIFY2(text->text().contains(QStringLiteral("-20")), qPrintable(text->text()));
    emit w->chart()->cursorMoved(1, 1);
    QCOMPARE(text->text(), QStringLiteral("—"));
    // Сетка 0 … 360°: тот же угол — 270°.
    QScopedPointer<PolarWindow> full(windowWith({array(0, 4, 0, 0, 360, 361)}));
    emit full->chart()->cursorMoved(0.5, 0);    // 0° вверху: справа — 270°
    QVERIFY(full->findChild<QLabel *>(QStringLiteral("cursor"))->text().contains(QStringLiteral("270.0°")));
    full->findChild<QCheckBox *>(QStringLiteral("clockwise"))->click();
    emit full->chart()->cursorMoved(0.5, 0);
    QVERIFY(full->findChild<QLabel *>(QStringLiteral("cursor"))->text().contains(QStringLiteral("90.0°")));
}

void TestPolarWindow::settings()
{
    PolarSettings saved;
    int times = 0;
    const QList<PolarPattern> data{array(0, 4, 0, -180, 180, 361)};
    PolarWindow w([&]() { return data; }, []() { return size_t(1); }, {0, 60, -6},
                  [&](const PolarSettings &s) { saved = s; ++times; }, nullptr);
    w.setAttribute(Qt::WA_DeleteOnClose, false);
    QCOMPARE(w.chart()->radiusOf(0.3), 0.3);
    QVERIFY(!w.findChild<QDoubleSpinBox *>(QStringLiteral("range"))->isEnabled());
    w.findChild<QComboBox *>(QStringLiteral("scale"))->setCurrentIndex(1);
    QVERIFY(std::fabs(w.chart()->radiusOf(0.1) - (1 - 20 / 60.0)) < 1e-12);
    w.findChild<QDoubleSpinBox *>(QStringLiteral("range"))->setValue(30);
    QVERIFY(std::fabs(w.chart()->radiusOf(0.1) - (1 - 20 / 30.0)) < 1e-12);
    w.findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-10);
    QCOMPARE(times, 3);
    QCOMPARE(saved.scale, 1);
    QCOMPARE(saved.range, 30.0);
    QCOMPARE(saved.level, -10.0);
}

void TestPolarWindow::followsData()
{
    size_t stamp = 1;
    QList<PolarPattern> data{array(0, 4, 0, -180, 180, 361)};
    PolarWindow w([&]() { return data; }, [&]() { return stamp; }, {}, {}, nullptr);
    w.setAttribute(Qt::WA_DeleteOnClose, false);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    w.chart()->addMarker(0, 20);
    const QString width = lobe(w, 0, 2);
    data = {array(0, 8, 0, -180, 180, 361), array(1, 8, 20, -180, 180, 361)};
    stamp = 2;
    QTRY_COMPARE_WITH_TIMEOUT(w.chart()->curves().size(), 2, 4000);
    QCOMPARE(w.findChild<QTableWidget *>(QStringLiteral("lobes"))->rowCount(), 2);
    QVERIFY(lobe(w, 0, 2).toDouble() < width.toDouble());
    QCOMPARE(w.chart()->markers().size(), 1);
    QVERIFY(std::fabs(marker(w, 0, 2).toDouble() - data[0].value[200]) < 1e-4);
}

void TestPolarWindow::copyAndPrint()
{
    const PolarPattern f = array(0, 4, 0, -180, 180, 361);
    QScopedPointer<PolarWindow> w(windowWith({f}));
    w->findChild<QPushButton *>(QStringLiteral("copyData"))->click();
    const QStringList lines = QGuiApplication::clipboard()->text().trimmed().split(QLatin1Char('\n'));
    QCOMPARE(lines.size(), 362);
    const QStringList cells = lines[1 + 190].split(QLatin1Char('\t'));
    QCOMPARE(cells.size(), 4);
    QCOMPARE(cells[1].toDouble(), 10.0);
    QVERIFY(std::fabs(cells[2].toDouble() - f.value[190]) < 1e-9);

    // Сетка 0 … 359°: кривая замкнута повтором первой точки, значение у повтора то же.
    QScopedPointer<PolarWindow> open(windowWith({array(0, 4, 0, 0, 359, 360)}));
    const QStringList closed = open->dataAsText().trimmed().split(QLatin1Char('\n'));
    QCOMPARE(closed.size(), 362);
    QCOMPARE(closed.last().section(QLatin1Char('\t'), 1, 1), QStringLiteral("360"));
    QCOMPARE(closed.last().section(QLatin1Char('\t'), 2), closed[1].section(QLatin1Char('\t'), 2));

    QTemporaryDir dir;
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(dir.filePath(QStringLiteral("polar.pdf")));
    w->chart()->addMarker(0, 0);
    QVERIFY(w->printTo(printer));
    const auto pages = [](const QString &path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()).count(QRegularExpression(QStringLiteral("/Type /Page\\b(?!s)"))) : -1;
    };
    QCOMPARE(pages(dir.filePath(QStringLiteral("polar.pdf"))), 1);

    // 60 частот: таблица лепестков не обрывается на краю листа, а продолжается на следующем.
    QList<PolarPattern> many;
    for (int k = 0; k < 60; ++k)
        many << array(k, 4, k / 2.0, -180, 180, 361);
    QScopedPointer<PolarWindow> big(windowWith(many));
    printer.setOutputFileName(dir.filePath(QStringLiteral("many.pdf")));
    QVERIFY(big->printTo(printer));
    QCOMPARE(pages(dir.filePath(QStringLiteral("many.pdf"))), 2);
}

void TestPolarWindow::degenerateData()
{
    const double nan = std::nan("");
    const QList<PolarPattern> all{{0, QStringLiteral("a"), Qt::red, {}, {}},
                                  {1, QStringLiteral("b"), Qt::red, {0}, {1}},
                                  {2, QStringLiteral("c"), Qt::red, {0, 120, 240}, {0, 0, 0}},
                                  {3, QStringLiteral("d"), Qt::red, {0, 120, 240}, {nan, nan, nan}},
                                  {4, QStringLiteral("e"), Qt::red, {0, 0, 0}, {1, 1, 1}}};
    for (const PolarPattern &f : all) {
        QScopedPointer<PolarWindow> w(windowWith({f}));
        w->chart()->addMarker(f.id, 0);
        QVERIFY(!w->grab().isNull());
        w->findChild<QComboBox *>(QStringLiteral("scale"))->setCurrentIndex(0);
        QVERIFY(!w->grab().isNull());
        w->dataAsText();
    }
    QScopedPointer<PolarWindow> empty(windowWith({}));
    QVERIFY(!empty->note().isEmpty());
    QVERIFY(!empty->grab().isNull());
}

/// @brief Точка входа: окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    theme::apply();   // шрифты программы: без них текст рисуется квадратиками
    TestPolarWindow t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_polarwindow.moc"
