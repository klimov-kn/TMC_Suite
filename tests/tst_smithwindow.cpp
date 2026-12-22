// Диаграмма Смита: мышь, маркеры, обновление данных, таблица, печать.
/// @file tst_smithwindow.cpp
/// @brief Проверки виджета и окна диаграммы Смита на нагрузках с известным ответом.
///
/// Часть проверок (`tests`).
#include "smithwindow.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QPainter>
#include <QPrinter>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>

#include <cmath>

#include "theme.h"

using tmcsmith::Complex;

namespace {

constexpr double kPi = 3.14159265358979323846;   ///< Число пи.

/// @brief Кривая: нагрузка r = 0.5 через отрезок линии, 1 ... 2 ГГц, треть оборота.
/// @param[in] id  номер кривой
/// @param[in] n   число точек
/// @return Кривая; |G| = 1/3, КСВ = 2.
RoundCurve arc(int id, int n = 21)
{
    RoundCurve c;
    c.id = id;
    c.name = QStringLiteral("S%1%1").arg(id + 1);
    c.color = QColor(0x34, 0xe3, 0xc4);
    for (int k = 0; k < n; ++k) {
        c.param.push_back(1 + 0.05 * k);
        c.point.push_back(tmcsmith::reflection(0.5) * std::polar(1.0, -2 * kPi / 3 * k / 20));
    }
    return c;
}

/// @brief Щёлкает левой кнопкой в точку диаграммы.
/// @param[in,out] w  диаграмма
/// @param[in]     g  коэффициент отражения
void click(SmithWidget &w, Complex g)
{
    QTest::mouseClick(&w, Qt::LeftButton, Qt::NoModifier, w.toScreen(g).toPoint());
}

/// @brief Поворачивает колесо над точкой.
/// @param[in,out] w      диаграмма
/// @param[in]     at     точка виджета
/// @param[in]     steps  щелчков колеса
void wheel(SmithWidget &w, QPointF at, int steps)
{
    QWheelEvent e(at, at, QPoint(), QPoint(0, 120 * steps), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&w, &e);
}

} // namespace

/// @brief Проверки диаграммы Смита.
class TestSmithWindow : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Диаграмма вписана в окно любой формы, легенда её не закрывает, перевод координат обратим.
    void fitsAnySize();
    /// @brief Кривая нарисована там, где её точки; сетка Y — повёрнутая сетка Z.
    void drawsWhereItShould();
    /// @brief Щелчок ставит маркер в ближайшую точку, мимо кривой — нет; перетаскивание, стрелки, правый щелчок.
    void markersByMouse();
    /// @brief Двойной щелчок по кривой возвращает масштаб и маркера не оставляет.
    void doubleClick();
    /// @brief Колесо держит точку под указателем; обновление данных масштаб не сбрасывает.
    void zoom();
    /// @brief Маркер остаётся на своей частоте и кривой, когда точки и кривые добавляются и пропадают.
    void markersSurviveUpdate();
    /// @brief Пустые, нечисловые и огромные данные не роняют программу и не вешают рисование.
    void degenerateData();
    /// @brief Таблица: r, x, КСВ, потери; омы — только с заданным Z0.
    void table();
    /// @brief Маркеры не меняют размер диаграммы: точка под нажатой кнопкой мыши не уезжает.
    void markersKeepGeometry();
    /// @brief В узком окне надписи кнопок видны целиком при любых координатах под указателем.
    void buttonsAreReadable();
    /// @brief Расчёт X-ядром: знак меняется, КСВ — нет.
    void xKernel();
    /// @brief Замечания: нулевые точки, |S| > 1, не отражение, нет кривых.
    void notes();
    /// @brief Новые данные появляются сами; маркер и масштаб остаются.
    void followsData();
    /// @brief Настройки применяются и передаются для сохранения.
    void settings();
    /// @brief Копирование таблицы и рисунка.
    void copy();
    /// @brief Печать: диаграмма целиком на белом фоне, файл PDF создан.
    void print();
};

void TestSmithWindow::fitsAnySize()
{
    SmithWidget w;
    RoundCurve longName = arc(1);
    longName.name = QStringLiteral("very_long_file_name_of_the_device_under_test_S22");
    for (const QList<RoundCurve> &curves : {QList<RoundCurve>{}, QList<RoundCurve>{arc(0)}, QList<RoundCurve>{arc(0), longName, arc(2)}}) {
        w.setCurves(curves);
        for (const QSize s : {QSize(680, 560), QSize(700, 500), QSize(1500, 500), QSize(300, 800), QSize(260, 240), QSize(1900, 1000)}) {
            w.resize(s);
            const QRectF box(w.toScreen(Complex(-1, 1)), w.toScreen(Complex(1, -1)));
            QVERIFY2(QRectF(w.rect()).contains(box), qPrintable(QStringLiteral("%1x%2").arg(s.width()).arg(s.height())));
            QVERIFY2(box.width() > 0.5 * std::min(s.width(), s.height()), qPrintable(QStringLiteral("мелко: %1 в %2x%3").arg(box.width()).arg(s.width()).arg(s.height())));
            QCOMPARE(box.width(), box.height());
            // Диаграмма не заходит ни на строки легенды сверху, ни на столбец слева.
            double names = 0;
            for (const RoundCurve &c : curves)
                names = std::max(names, QFontMetricsF(w.font()).horizontalAdvance(c.name));
            QVERIFY(curves.isEmpty() || box.left() >= std::min(names + 38, 0.35 * s.width())
                    || box.top() >= std::min(curves.size() * QFontMetricsF(w.font()).height(), 0.35 * s.height()));
            const Complex g(0.3, -0.7);
            QVERIFY(std::abs(w.toPlane(w.toScreen(g)) - g) < 1e-12);
        }
    }
}

void TestSmithWindow::drawsWhereItShould()
{
    SmithWidget w;
    w.resize(600, 600);
    RoundCurve c = arc(0);
    c.color = QColor(255, 0, 0);
    w.setCurves({c});
    const QImage img = w.grab().toImage();
    const auto redNear = [&](Complex g) {
        const QPoint p = w.toScreen(g).toPoint();
        for (int dx = -2; dx <= 2; ++dx)
            for (int dy = -2; dy <= 2; ++dy) {
                const QColor q = img.pixelColor(p + QPoint(dx, dy));
                if (q.red() > 180 && q.green() < 90 && q.blue() < 90)
                    return true;
            }
        return false;
    };
    for (const Complex &g : c.point)
        QVERIFY(redNear(g));
    QVERIFY(!redNear(-c.point[10]));

    // Линия r = 1 проходит через центр и x = 0 ... ХХ; у сетки Y она повёрнута к КЗ.
    w.setCurves({});
    const auto lit = [](const QImage &i, QPoint p) { return i.pixelColor(p) != theme::surface(); };
    const QPoint z = w.toScreen(tmcsmith::reflection(Complex(1, 1))).toPoint(), y = w.toScreen(-tmcsmith::reflection(Complex(1, 1))).toPoint();
    QImage grid = w.grab().toImage();
    QVERIFY(lit(grid, z));
    w.setGrid(SMITH_GRID_Y);
    QVERIFY(lit(w.grab().toImage(), y));
    QVERIFY(w.grab().toImage() != grid);
    w.setGrid(SMITH_GRID_ZY);
    grid = w.grab().toImage();
    QVERIFY(lit(grid, z) && lit(grid, y));
}

void TestSmithWindow::markersByMouse()
{
    SmithWidget w;
    w.resize(600, 600);
    const RoundCurve c = arc(0);
    w.setCurves({c});
    w.show();
    click(w, Complex(0.5, 0.8));   // пустое место
    QCOMPARE(w.markers().size(), 0);
    click(w, c.point[5]);
    QCOMPARE(w.markers().size(), 1);
    QCOMPARE(w.markers()[0].param, c.param[5]);

    QTest::mousePress(&w, Qt::LeftButton, Qt::NoModifier, w.toScreen(c.point[5]).toPoint());
    QTest::mouseMove(&w, w.toScreen(c.point[15] * 1.2).toPoint());
    QTest::mouseRelease(&w, Qt::LeftButton, Qt::NoModifier, w.toScreen(c.point[15]).toPoint());
    QCOMPARE(w.markers().size(), 1);
    QCOMPARE(w.markers()[0].param, c.param[15]);

    QTest::keyClick(&w, Qt::Key_Right);
    QCOMPARE(w.markers()[0].param, c.param[16]);
    QTest::keyClick(&w, Qt::Key_Left);
    QTest::keyClick(&w, Qt::Key_Left);
    QCOMPARE(w.markers()[0].param, c.param[14]);
    for (int k = 0; k < 40; ++k)
        QTest::keyClick(&w, Qt::Key_Right);
    QCOMPARE(w.markers()[0].param, c.param.back());   // дальше края не уходит

    click(w, c.point[0]);
    QCOMPARE(w.markers().size(), 2);
    QTest::mouseClick(&w, Qt::RightButton, Qt::NoModifier, w.toScreen(c.point.back()).toPoint());
    QCOMPARE(w.markers().size(), 1);
    QCOMPARE(w.markers()[0].param, c.param[0]);
    QTest::keyClick(&w, Qt::Key_Delete);
    QCOMPARE(w.markers().size(), 0);
    QTest::keyClick(&w, Qt::Key_Delete);
}

void TestSmithWindow::doubleClick()
{
    SmithWidget w;
    w.resize(600, 600);
    const RoundCurve c = arc(0);
    w.setCurves({c});
    w.show();
    const QPointF before = w.toScreen(1);
    wheel(w, w.toScreen(c.point[3]), 3);
    QVERIFY(w.toScreen(1) != before);
    const QPoint p = w.toScreen(c.point[3]).toPoint();
    QTest::mouseClick(&w, Qt::LeftButton, Qt::NoModifier, p);
    QTest::mouseDClick(&w, Qt::LeftButton, Qt::NoModifier, p);
    QTest::mouseRelease(&w, Qt::LeftButton, Qt::NoModifier, p);
    QCOMPARE(w.toScreen(1), before);
    QCOMPARE(w.markers().size(), 0);
}

void TestSmithWindow::zoom()
{
    SmithWidget w;
    w.resize(600, 600);
    w.setCurves({arc(0)});
    const QPointF at(200, 350), whole = w.toScreen(1);
    const Complex under = w.toPlane(at);
    for (int k = 0; k < 30; ++k) {
        wheel(w, at, 1);
        QVERIFY(std::abs(w.toPlane(at) - under) < 1e-9);
    }
    const QPointF zoomed = w.toScreen(1), zero = w.toScreen(0);
    w.setCurves({arc(0, 15)});
    QCOMPARE(QLineF(w.toScreen(1), w.toScreen(0)).length(), QLineF(zoomed, zero).length());   // масштаб остался
    QVERIFY(QLineF(zoomed, zero).length() > 10 * w.width());
    for (int k = 0; k < 40; ++k)
        wheel(w, at, -1);
    w.setCurves({arc(0)});
    QCOMPARE(w.toScreen(1), whole);   // меньше целой диаграммы не бывает, центр вернулся
}

void TestSmithWindow::markersSurviveUpdate()
{
    SmithWidget w;
    w.setCurves({arc(1, 8)});
    w.addMarker(1, 1.2);
    w.addMarker(7, 1.2);   // такой кривой нет
    QCOMPARE(w.markers().size(), 1);
    // Появилась кривая с меньшим номером, а эта выросла.
    w.setCurves({arc(0), arc(1)});
    const RoundCurve *c = nullptr;
    QCOMPARE(w.pointOf(w.markers()[0], &c), 4);
    QCOMPARE(c->id, 1);
    // Файл в этот миг не прочитался — маркер ждёт.
    w.setCurves({});
    QCOMPARE(w.pointOf(w.markers()[0]), -1);
    QVERIFY(!w.grab().isNull());
    w.setCurves({arc(1)});
    QCOMPARE(w.pointOf(w.markers()[0]), 4);
}

void TestSmithWindow::degenerateData()
{
    SmithWidget w;
    w.resize(500, 400);
    w.show();
    RoundCurve nan = arc(0), huge = arc(1), one = arc(2, 1), none = arc(3, 0), part = arc(4);
    for (Complex &g : nan.point)
        g = Complex(std::nan(""), 0);
    huge.point[3] = Complex(1e300, -1e300);
    huge.point[4] = Complex(INFINITY, 0);
    part.param.resize(5);   // массивы разной длины
    for (const QList<RoundCurve> &curves : {QList<RoundCurve>{}, QList<RoundCurve>{nan}, QList<RoundCurve>{nan, huge, one, none}}) {
        w.setCurves(curves);
        w.addMarker(0, 1);
        w.addMarker(1, 1.15);
        click(w, 0.2);
        QVERIFY(!w.grab().isNull());
    }
    w.setCurves({part});
    w.addMarker(4, 5);
    QCOMPARE(w.pointOf({4, 5.0}), 4);

    // Длинная кривая при наибольшем увеличении и самой густой сетке.
    RoundCurve dense = arc(0, 1);
    for (int k = 1; k < 20000; ++k) {
        dense.param.push_back(1 + k * 1e-4);
        dense.point.push_back(std::polar(0.9, -0.01 * k));
    }
    w.resize(1900, 1000);
    w.setCurves({dense});
    w.setGrid(SMITH_GRID_ZY);
    wheel(w, QPointF(900, 500), 40);
    QElapsedTimer t;
    t.start();
    w.grab();
    QVERIFY2(t.elapsed() < 1000, qPrintable(QStringLiteral("рисование %1 мс").arg(t.elapsed())));
}

/// @brief Создаёт окно с постоянными данными.
/// @param[in] data      данные
/// @param[in] settings  настройки
/// @return Окно; удаляет вызывающий.
static SmithWindow *windowWith(const SmithData &data, const SmithSettings &settings = {})
{
    return new SmithWindow([data]() { return data; }, []() { return size_t(1); }, settings, nullptr, nullptr);
}

void TestSmithWindow::table()
{
    RoundCurve c;
    c.name = QStringLiteral("S11");
    c.param = {1, 2, 3, 4};
    c.point = {tmcsmith::reflection(2), tmcsmith::reflection(Complex(1, -2)), -1, 1};
    QScopedPointer<SmithWindow> w(windowWith({{c}, {}}));
    QTableWidget *t = w->findChild<QTableWidget *>();
    QCOMPARE(t->rowCount(), 0);
    for (const double f : c.param)
        w->chart()->addMarker(0, f);
    QCOMPARE(t->rowCount(), 4);
    QCOMPARE(t->columnCount(), 8);
    const auto text = [&](int r, int col) { return t->item(r, col)->text(); };
    QCOMPARE(text(0, 0), QStringLiteral("S11"));
    QCOMPARE(text(0, 4).toDouble(), 2.0);
    QCOMPARE(text(0, 5).toDouble(), 0.0);
    QCOMPARE(text(0, 6).toDouble(), 2.0);
    QVERIFY(std::fabs(text(0, 7).toDouble() - 9.5424) < 1e-3);
    QCOMPARE(text(1, 4).toDouble(), 1.0);
    QCOMPARE(text(1, 5).toDouble(), -2.0);
    QCOMPARE(text(2, 4).toDouble(), 0.0);                 // КЗ
    QCOMPARE(text(2, 6), QStringLiteral("∞"));
    QCOMPARE(text(3, 4), QStringLiteral("∞"));            // ХХ
    w->findChild<QDoubleSpinBox *>(QStringLiteral("z0"))->setValue(50);
    QCOMPARE(t->columnCount(), 10);
    QCOMPARE(text(0, 8).toDouble(), 100.0);
    QCOMPARE(text(1, 9).toDouble(), -100.0);
    w->findChild<QDoubleSpinBox *>(QStringLiteral("z0"))->setValue(0);
    QCOMPARE(t->columnCount(), 8);
    w->findChild<QPushButton *>(QStringLiteral("clearMarkers"))->click();
    QCOMPARE(t->rowCount(), 0);
}

void TestSmithWindow::markersKeepGeometry()
{
    QScopedPointer<SmithWindow> w(windowWith({{arc(0)}, {}}));
    w->resize(880, 800);
    w->show();
    QVERIFY(QTest::qWaitForWindowExposed(w.data()));
    const QRect before = w->chart()->geometry();
    for (int k = 0; k < 6; ++k) {
        const QPoint p = w->chart()->toScreen(w->chart()->curves()[0].point[size_t(3 * k)]).toPoint();
        QTest::mousePress(w->chart(), Qt::LeftButton, Qt::NoModifier, p);
        QCoreApplication::processEvents();
        QTest::mouseMove(w->chart(), p + QPoint(1, 0));   // рука дрогнула
        QTest::mouseRelease(w->chart(), Qt::LeftButton, Qt::NoModifier, p + QPoint(1, 0));
        QCoreApplication::processEvents();
        QCOMPARE(w->chart()->geometry(), before);
        QCOMPARE(w->chart()->markers().size(), k + 1);
        QCOMPARE(w->chart()->markers()[k].param, w->chart()->curves()[0].param[size_t(3 * k)]);
    }
    w->findChild<QPushButton *>(QStringLiteral("clearMarkers"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(w->chart()->geometry(), before);
}

void TestSmithWindow::buttonsAreReadable()
{
    QScopedPointer<SmithWindow> w(windowWith({{arc(0)}, {}}));
    w->findChild<QDoubleSpinBox *>(QStringLiteral("z0"))->setValue(376.73);
    w->show();
    w->resize(w->minimumSizeHint());
    QTest::mouseMove(w->chart(), w->chart()->toScreen(Complex(0.1234, -0.5678)).toPoint());
    QCoreApplication::processEvents();
    QVERIFY(w->findChild<QLabel *>(QStringLiteral("cursor"))->text().contains(QStringLiteral("Z = ")));
    for (const QPushButton *b : w->findChildren<QPushButton *>())
        QVERIFY2(b->width() >= b->sizeHint().width(), qPrintable(QStringLiteral("%1: %2 < %3, min %4, window %5").arg(b->text()).arg(b->width()).arg(b->sizeHint().width()).arg(b->minimumSizeHint().width()).arg(w->width())));
    QVERIFY(w->chart()->height() >= w->chart()->minimumSizeHint().height());
}

void TestSmithWindow::xKernel()
{
    RoundCurve c;
    c.name = QStringLiteral("S11");
    c.param = {1, 2};
    c.point = {1, 0.5};
    QScopedPointer<SmithWindow> w(windowWith({{c}, {}}));
    QCheckBox *box = w->findChild<QCheckBox *>(QStringLiteral("xKernel"));
    QVERIFY(!box->isChecked());
    w->chart()->addMarker(0, 1);
    w->chart()->addMarker(0, 2);
    QTableWidget *t = w->findChild<QTableWidget *>();
    const QString vswr = t->item(1, 6)->text(), note = w->note();
    box->setChecked(true);
    QCOMPARE(t->item(0, 4)->text().toDouble(), 0.0);   // металлическая стенка стала КЗ
    QVERIFY(std::fabs(t->item(1, 4)->text().toDouble() - 1 / 3.0) < 1e-4);
    QCOMPARE(t->item(1, 6)->text(), vswr);
    QVERIFY(w->note() != note);
    box->setChecked(false);
    QCOMPARE(w->note(), note);
}

void TestSmithWindow::notes()
{
    RoundCurve c = arc(0);
    c.point[4] = 0;   // частота с ошибкой расчёта
    QScopedPointer<SmithWindow> w(windowWith({{c}, {QStringLiteral("S21"), QStringLiteral("E21")}}));
    QVERIFY(w->note().contains(QStringLiteral("S21, E21")));
    QVERIFY(w->note().contains(QStringLiteral(": 1.")));
    QVERIFY(std::isnan(w->chart()->curves()[0].point[4].real()));
    w->chart()->addMarker(0, c.param[4]);
    QVERIFY(w->chart()->markers()[0].param != c.param[4]);

    // Вход не возбуждался: элемент S записан в файле как FLT_MAX.
    const Complex absent(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
    RoundCurve off = arc(3);
    off.name = QStringLiteral("S44");
    std::fill(off.point.begin(), off.point.end(), absent);
    c = arc(0);
    c.point[1] = absent;
    QScopedPointer<SmithWindow> half(windowWith({{c, off}, {}}));
    QCOMPARE(half->chart()->curves().size(), 1);
    QVERIFY(half->note().contains(QStringLiteral("S44")));
    QVERIFY(half->note().contains(QStringLiteral(": 1.")));
    QVERIFY(!half->note().contains(QStringLiteral("больше 1")) && !half->note().contains(QStringLiteral("exceeds 1")));

    c = arc(0);
    c.name = QStringLiteral("Active");
    QScopedPointer<SmithWindow> passive(windowWith({{c}, {}}));
    QVERIFY(!passive->note().contains(c.name));
    c.point[2] = Complex(1.3, 0);
    QScopedPointer<SmithWindow> active(windowWith({{c}, {}}));
    QVERIFY(active->note().contains(c.name));
    active->chart()->addMarker(0, c.param[2]);
    QCOMPARE(active->findChild<QTableWidget *>()->item(0, 6)->text(), QStringLiteral("—"));

    QScopedPointer<SmithWindow> empty(windowWith({}));
    QVERIFY(!empty->note().isEmpty());
    QVERIFY(!empty->grab().isNull());
    QCOMPARE(empty->dataAsText().count(QLatin1Char('\n')), 1);
}

void TestSmithWindow::followsData()
{
    int points = 3;
    SmithWindow w([&]() { return SmithData{{arc(0, points)}, {}}; }, [&]() { return size_t(points); }, {}, nullptr, nullptr);
    w.setAttribute(Qt::WA_DeleteOnClose, false);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    w.chart()->addMarker(0, 1.1);
    wheel(*w.chart(), QPointF(300, 200), 3);
    const double size = QLineF(w.chart()->toScreen(1), w.chart()->toScreen(-1)).length();
    points = 12;
    QTRY_COMPARE_WITH_TIMEOUT(w.chart()->curves()[0].point.size(), size_t(12), 3000);
    QCOMPARE(w.chart()->markers()[0].param, 1.1);
    QCOMPARE(QLineF(w.chart()->toScreen(1), w.chart()->toScreen(-1)).length(), size);
    points = 0;   // данные недоступны: показанное остаётся
    QTest::qWait(1300);
    QCOMPARE(w.chart()->curves()[0].point.size(), size_t(12));
}

void TestSmithWindow::settings()
{
    SmithSettings saved;
    SmithSettings start;
    start.grid = 99;   // испорченная настройка
    start.vswr = 3;
    SmithWindow w([]() { return SmithData{{arc(0)}, {}}; }, []() { return size_t(1); }, start,
                  [&](const SmithSettings &s) { saved = s; }, nullptr);
    w.setAttribute(Qt::WA_DeleteOnClose, false);
    QCOMPARE(w.findChild<QComboBox *>(QStringLiteral("grid"))->currentIndex(), int(SMITH_GRID_ZY));
    const QImage before = w.chart()->grab().toImage();
    w.findChild<QDoubleSpinBox *>(QStringLiteral("vswr"))->setValue(1.5);
    QVERIFY(w.chart()->grab().toImage() != before);
    w.findChild<QComboBox *>(QStringLiteral("grid"))->setCurrentIndex(SMITH_GRID_Y);
    w.findChild<QDoubleSpinBox *>(QStringLiteral("z0"))->setValue(75);
    QCOMPARE(saved.vswr, 1.5);
    QCOMPARE(saved.grid, int(SMITH_GRID_Y));
    QCOMPARE(saved.z0, 75.0);
}

void TestSmithWindow::copy()
{
    QScopedPointer<SmithWindow> w(windowWith({{arc(0), arc(1, 4)}, {}}));
    const QStringList rows = w->dataAsText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(rows.size(), 1 + 21 + 4);
    for (const QString &r : rows)
        QCOMPARE(r.count(QLatin1Char('\t')), 7);
    QVERIFY(std::fabs(rows[1].split(QLatin1Char('\t'))[6].toDouble() - 2) < 1e-9);
    w->findChild<QPushButton *>(QStringLiteral("copyData"))->click();
    QCOMPARE(QGuiApplication::clipboard()->text(), w->dataAsText());
    w->findChild<QPushButton *>(QStringLiteral("copyImage"))->click();
    QVERIFY(!QGuiApplication::clipboard()->pixmap().isNull());
}

void TestSmithWindow::print()
{
    QScopedPointer<SmithWindow> w(windowWith({{arc(0), arc(1)}, {}}));
    w->chart()->addMarker(0, 1.2);
    w->chart()->addMarker(1, 1.7);
    const QRectF area(40, 60, 600, 700);
    const auto paper = [&]() {
        QImage sheet(700, 900, QImage::Format_RGB32);
        sheet.fill(Qt::white);
        QPainter p(&sheet);
        w->chart()->paintOnPaper(p, area);
        return sheet;
    };
    const QImage page = paper();
    wheel(*w->chart(), QPointF(100, 100), 10);
    QCOMPARE(paper(), page);   // на лист увеличение не переносится
    QRect ink;
    for (int y = 0; y < page.height(); ++y)
        for (int x = 0; x < page.width(); ++x)
            if (page.pixelColor(x, y) != QColor(Qt::white))
                ink |= QRect(x, y, 1, 1);
    QVERIFY2(area.toRect().contains(ink), qPrintable(QStringLiteral("%1 %2 %3 %4").arg(ink.x()).arg(ink.y()).arg(ink.width()).arg(ink.height())));
    QVERIFY(ink.width() > 500);

    QTemporaryDir dir;
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(dir.filePath(QStringLiteral("smith.pdf")));
    QVERIFY(w->printTo(printer));
    QFile pdf(printer.outputFileName());
    QVERIFY(pdf.open(QIODevice::ReadOnly));
    QVERIFY(pdf.read(5) == "%PDF-");
    QVERIFY(pdf.size() > 5000);
    if (qEnvironmentVariableIsSet("TMC_TEST_SHOTS")) {
        QFile::copy(printer.outputFileName(), qEnvironmentVariable("TMC_TEST_SHOTS") + QStringLiteral("/smith.pdf"));
        page.save(qEnvironmentVariable("TMC_TEST_SHOTS") + QStringLiteral("/smith_paper.png"));
    }
}

/// @brief Точка входа: окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    theme::apply();
    TestSmithWindow t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_smithwindow.moc"
