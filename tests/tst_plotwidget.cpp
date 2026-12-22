/// @file tst_plotwidget.cpp
/// @brief Проверки графика дополнительных окон по его картинке: подпись кривых, пределы, частые точки.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#plot
#include "chartexport.h"
#include "chartsettings.h"
#include "mapwidget.h"
#include "plotwidget.h"
#include "smithwidget.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QTableWidget>
#include <QSvgRenderer>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

/// @brief Проверки виджета графика.
class TestPlotWidget : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    /// @brief Маркер ставится Ctrl + щелчком, идёт по своей кривой, остаётся на месте после обновления данных.
    void markersFollowCurve();
    /// @brief Наибольшее и наименьшее — на видимом участке; разности и 1/dt — в строках отсчётов.
    void markerExtremesAndLines();
    /// @brief Пределы закрепляются, у каждой величины свои; Y — по видимому участку X.
    void limitsPerQuantity();
    /// @brief Единицы пересчитывают деления, таблицу и маркеры, но не данные; выбор запоминается.
    void unitsAreRemembered();
    void logarithmicAxis();
    /// @brief Цвет и видимость кривой; имя с меняющимся числом — та же кривая.
    void curveColours();
    /// @brief Окно настройки: каждое поле действует на график.
    void settingsWindow();
    void mapMarkersAndZoom();
    /// @brief Подпись кривых помещается в окно целиком.
    void legendFits();
    /// @brief Шум округления не растягивается на весь график, настоящая малая величина видна.
    void noiseIsNotMagnified();
    /// @brief Тысячи отдельных точек не сливаются в заливку.
    void denseDotsStayDots();
    /// @brief Заданный участок оси Y виден всегда, а кривая больше него — целиком.
    void keptRangeStaysVisible();
    /// @brief Каждая кривая на своей дорожке: маркер берёт кривую той дорожки, где щёлкнули.
    void separateLanes();
    /// @brief Правая ось: свой масштаб, деления, отсчёты маркеров и данные; левая не меняется.
    void rightAxis();
    /// @brief SVG и PDF: линии и текст вместо точек, белый фон, кривая не выходит за рамку.
    void vectorFiles();
};

void TestPlotWidget::rightAxis()
{
    PlotWidget w;
    w.resize(700, 420);
    PlotSeries db, phase;
    db.name = "|S21|";
    phase.name = "arg S21";
    phase.right = phase.dash = true;
    phase.jump = 180;
    for (int i = 0; i <= 100; ++i) {
        db.x.push_back(1 + 0.1 * i);
        db.y.push_back(-0.2 * i);
        phase.x.push_back(1 + 0.1 * i);
        phase.y.push_back(std::remainder(-17.0 * i, 360));
    }
    w.setAxisNames("f, GHz", "|S|, dB");
    w.setSeries({db});
    const QRectF alone = w.range();
    w.setRightAxis("Phase, deg", -180, 180);
    w.setSeries({db, phase});
    QCOMPARE(w.range(), alone);     // градусы не растянули шкалу децибел
    QVERIFY(w.visibleRight().first < -180 && w.visibleRight().first > -200 && w.visibleRight().second > 180 && w.visibleRight().second < 200);
    QVERIFY(w.addExtreme(0, true) && w.addExtreme(1, true));
    const QList<ChartReading> r = w.readings();
    QVERIFY(!r[0].right && r[1].right);
    QCOMPARE(r[1].y, *std::max_element(phase.y.begin(), phase.y.end()));
    const QStringList lines = w.markerLines();
    QVERIFY(!lines[0].contains("deg") && lines[1].contains(" deg") && !lines[1].contains(QStringLiteral("ΔY")));
    QVERIFY(w.cursorText(2, w.range().top()).contains("Phase, deg: -"));
    // Щелчок по штриховой кривой: её точка, а не точка децибел.
    w.clearMarkers();
    w.setCurveHidden(0, true);
    QTest::mouseClick(&w, Qt::LeftButton, Qt::ControlModifier, QPoint(350, 200));
    QCOMPARE(w.readings().size(), 1);
    QVERIFY(w.readings()[0].right);
    w.setCurveHidden(0, false);
    // Без закреплённых границ — по данным; без имени — кривая возвращается к левой оси.
    w.setRightAxis("Phase, deg");
    QVERIFY(w.visibleRight().second < 200);
    w.setRightAxis(QString());
    QVERIFY(w.range().height() > 300);
    QVERIFY(w.dataAsText().contains("arg S21"));
}

void TestPlotWidget::vectorFiles()
{
    QTemporaryDir dir;
    const QString keep = qEnvironmentVariable("TMC_SHOTS");     // посмотреть глазами
    const QDir out(keep.isEmpty() ? dir.path() : keep);
    PlotWidget plot;
    plot.resize(700, 420);
    PlotSeries s, t;
    s.name = QStringLiteral("|S21|, дБ");
    s.color = QColor(0x34, 0xe3, 0xc4);
    t.name = QStringLiteral("фаза");
    t.color = QColor(0xe3, 0xb3, 0x41);
    t.right = t.dash = true;
    for (int i = 0; i <= 200; ++i) {
        s.x.push_back(1 + 0.05 * i);
        s.y.push_back(-30 * std::pow(std::sin(0.07 * i), 2));
        t.x.push_back(1 + 0.05 * i);
        t.y.push_back(170 * std::sin(0.05 * i));
    }
    plot.setAxisNames(QStringLiteral("Частота, ГГц"), QStringLiteral("|S|, дБ"));
    plot.setRightAxis(QStringLiteral("Фаза, град"), -180, 180);
    plot.setSeries({s, t});
    plot.addExtreme(0, false);
    plot.setLimits(ChartWidget::Y, -20, -5);    // кривая больше участка: проверяется обрезка
    MapWidget map(nullptr);
    map.resize(600, 400);
    tmcsens::Grid g;
    g.nx = 40;
    g.ny = 20;
    g.x0 = -90;
    g.dx = 4.5;
    g.dy = 0.1;
    for (int j = 0; j < g.ny; ++j)
        for (int i = 0; i < g.nx; ++i)
            g.v.push_back(j == 10 ? NAN : float(-std::fabs(i - 20.0) - j));
    map.setAxisNames("Angle, deg", "f, GHz", "dB");
    map.setData(g, MapWidget::Scale::Levels, 40);
    SmithWidget smith;
    smith.resize(500, 420);
    RoundCurve c;
    c.name = "S11";
    c.color = QColor(0x34, 0xe3, 0xc4);
    for (int i = 0; i < 60; ++i) {
        c.param.push_back(i);
        c.point.push_back(std::polar(0.01 * i, 0.1 * i));
    }
    smith.setCurves({c});
    const QColor back = plot.grab().toImage().pixelColor(2, 2);
    const std::pair<const char *, ChartWidget *> charts[] = {{"plot", &plot}, {"map", &map}, {"smith", &smith}};
    for (const auto &[name, chart] : charts) {
        for (const char *type : {".svg", ".pdf"}) {
            const QString file = out.filePath(QLatin1String(name) + QLatin1String(type));
            QVERIFY(writeVector(file, chart->vectorPicture(), "test"));
            QFile f(file);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray text = f.readAll();
            QVERIFY2(text.size() > 2000 && text.size() < 3000000, qPrintable(QString::number(text.size())));
            QVERIFY(type[1] == 'p' ? text.startsWith("%PDF") : text.contains("<text"));
            if (type[1] == 'p')
                continue;
            QSvgRenderer svg(file);
            QVERIFY(svg.isValid());
            QImage img(chart->size(), QImage::Format_RGB32);
            img.fill(Qt::red);
            QPainter p(&img);
            svg.render(&p);
            p.end();
            QCOMPARE(img.pixelColor(2, 2), QColor(Qt::white));
            if (!keep.isEmpty())
                img.save(out.filePath(QLatin1String(name) + QStringLiteral("_svg.png")));
        }
    }
    QCOMPARE(plot.grab().toImage().pixelColor(2, 2), back);     // экран остался тёмным
    QVERIFY(!writeVector(out.filePath("none.svg"), VectorPicture(), "test"));
}

void TestPlotWidget::legendFits()
{
    PlotWidget w;
    w.resize(600, 400);
    w.setSeries({PlotSeries{"gjpqy", Qt::red, {0, 1}, {0, 1}, 0, false}});
    const QImage img = w.grab().toImage();
    const QColor back = img.pixelColor(0, 0);
    int lowest = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (img.pixelColor(x, y) != back)
                lowest = y;
    QVERIFY2(lowest < img.height() - 2, qPrintable(QString("нижняя строка рисунка %1 из %2").arg(lowest).arg(img.height())));
}

void TestPlotWidget::noiseIsNotMagnified()
{
    PlotWidget w;
    w.setSmallestSpanY(1e-6);
    w.setSeries({PlotSeries{"a", Qt::red, {0, 1, 2}, {0, 2.3e-13, 0}, 0, false}});
    QVERIFY(w.range().height() >= 1e-6);
    QVERIFY(w.range().top() < 0 && w.range().bottom() > 0);
    w.setSeries({PlotSeries{"a", Qt::red, {0, 1, 2}, {0, 1e-3, 0}, 0, false}});
    QVERIFY(w.range().height() < 2e-3);
}

void TestPlotWidget::separateLanes()
{
    PlotWidget w;
    w.resize(700, 500);
    QList<PlotSeries> list;
    for (int k = 0; k < 4; ++k) {
        PlotSeries s;
        s.name = QStringLiteral("port %1").arg(k + 1);
        s.color = QColor::fromHsv(k * 80, 255, 200);
        for (int i = 0; i <= 200; ++i) {
            s.x.push_back(i * 0.01);
            s.y.push_back((k + 1) * std::exp(-std::pow((i * 0.01 - 0.4 - 0.4 * k) / 0.1, 2)));
        }
        list << s;
    }
    w.setLanes(true);
    w.setSeries(list);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    // Цвет кривой есть только на её дорожке. Маркер добавляет строку отсчётов, и дорожки сжимаются.
    int first[4], last[4];
    const auto look = [&]() {
        const QImage image = w.grab().toImage();
        for (int k = 0; k < 4; ++k) {
            first[k] = image.height();
            last[k] = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    if (image.pixel(x, y) == list[k].color.rgb()) {
                        first[k] = std::min(first[k], y);
                        last[k] = std::max(last[k], y);
                    }
        }
    };
    look();
    for (int k = 0; k < 4; ++k)
        QVERIFY2(last[k] > 0 && (k == 0 || first[k] > last[k - 1]), qPrintable(QStringLiteral("%1: %2 %3").arg(k).arg(first[k]).arg(last[k])));
    for (int k = 0; k < 4; ++k) {
        look();
        QTest::mouseClick(&w, Qt::LeftButton, Qt::ControlModifier, QPoint(w.width() / 2, last[k] - 5));
    }
    QCOMPARE(w.readings().size(), 4);
    for (int k = 0; k < 4; ++k)
        QCOMPARE(w.readings()[k].curve, list[k].name);
    w.showX(0.5, 1);
    QCOMPARE(w.visible(ChartWidget::X), (std::pair<double, double>(0.5, 1)));
    // Бледная копия кривой стоит на месте «до сдвига», сама кривая не меняется.
    PlotWidget g;
    g.resize(700, 300);
    PlotSeries one{"a", Qt::red, {}, {}, 0, false};
    for (int i = 0; i <= 400; ++i) {
        one.x.push_back(i * 0.01);
        one.y.push_back(std::exp(-std::pow((i * 0.01 - 3) / 0.1, 2)));
    }
    const auto tall = [&g](const PlotSeries &s) {
        g.setSeries({s});
        g.showX(0, 4);
        const QImage image = g.grab().toImage();
        int n = 0;                  // красное в левой половине, выше линии нуля
        for (int x = 0; x < image.width() / 2; ++x)
            for (int y = image.height() / 4; y < image.height() / 2; ++y)
                n += image.pixelColor(x, y).red() > image.pixelColor(x, y).green() + 40;
        return n;
    };
    QCOMPARE(tall(one), 0);
    one.ghost = -2;
    QVERIFY(tall(one) > 0);
}

void TestPlotWidget::keptRangeStaysVisible()
{
    PlotWidget w;
    w.setKeptY(-5, 7);
    w.setSeries({PlotSeries{"a", Qt::red, {0, 1, 2}, {0, 1, 0}, 0, false}});
    QVERIFY(w.range().top() <= -5 && w.range().top() > -7);
    QVERIFY(w.range().bottom() >= 7 && w.range().bottom() < 9);
    w.setSeries({PlotSeries{"a", Qt::red, {0, 1, 2}, {0, 20, 0}, 0, false}});
    QVERIFY(w.range().bottom() >= 20);
    w.setKeptY(1, -1);
    w.setSeries({PlotSeries{"a", Qt::red, {0, 1, 2}, {0, 1, 0}, 0, false}});
    QVERIFY(w.range().top() > -1 && w.range().bottom() < 2);
}

void TestPlotWidget::denseDotsStayDots()
{
    PlotSeries s{"a", QColor(255, 0, 0), {}, {}, 0, true};
    for (int i = 0; i < 4000; ++i) {
        s.x.push_back(i);
        s.y.push_back(i % 2 ? 0 : -90);
    }
    PlotWidget w;
    w.resize(600, 400);
    w.setSeries({s});
    const QImage img = w.grab().toImage();
    int painted = 0;
    for (int y = 0; y < img.height(); ++y)
        painted += img.pixelColor(img.width() / 2, y).red() > 200;
    QVERIFY2(painted > 0 && painted < 20, qPrintable(QString("закрашено точек в столбце: %1").arg(painted)));
}

namespace {

/// Окно с графиком: цвета кривых помнятся по имени окна.
struct Shown
{
    QWidget window;
    PlotWidget *plot;
    Shown() : plot(new PlotWidget(&window))
    {
        window.setObjectName("testWindow");
        window.resize(700, 460);
        plot->resize(700, 460);
        plot->setAxisNames("Time, ns", "E, V/m");
        PlotSeries a{"a", Qt::red, {}, {}, 0, false}, b{"b", Qt::blue, {}, {}, 0, false};
        for (int i = 0; i <= 100; ++i) {
            a.x.push_back(i * 0.1);
            a.y.push_back(std::sin(i * 0.1));
            b.x.push_back(i * 0.1);
            b.y.push_back(5);
        }
        plot->setSeries({a, b});
        window.show();
    }
    /// Точка экрана по значениям: по двум маркерам, поставленным в крайние точки.
    QPoint at(double x, double y) const
    {
        const QRectF r = plot->range();
        const int line = plot->fontMetrics().height();
        const double left = 12 + plot->fontMetrics().horizontalAdvance(QStringLiteral("-0.000000"));
        const double bottom = plot->height() - 3 * line - 8 - (plot->markerLines().size()) * line;
        return QPoint(int(std::lround(left + (x - r.left()) / r.width() * (plot->width() - left - 16))),
                      int(std::lround(bottom - (y - r.top()) / r.height() * (bottom - 2 * line))));
    }
};

} // namespace

void TestPlotWidget::initTestCase()
{
    static QTemporaryDir dir;
    qputenv("APPDATA", dir.path().toLocal8Bit());
    theme::apply();     // шрифты программы: без них у подписей нет размера
}

void TestPlotWidget::markersFollowCurve()
{
    Shown s;
    QTest::mouseClick(s.plot, Qt::LeftButton, Qt::NoModifier, s.at(3, 0.2));
    QCOMPARE(s.plot->markerCount(), 0);     // без Ctrl маркер не ставится
    QTest::mouseClick(s.plot, Qt::LeftButton, Qt::ControlModifier, s.at(1.6, 1.0));
    QCOMPARE(s.plot->markerCount(), 1);
    ChartReading r = s.plot->readings()[0];
    QVERIFY(r.valid && r.curve == "a");
    QVERIFY2(std::fabs(r.x - 1.6) < 0.11 && std::fabs(r.y - std::sin(r.x)) < 1e-12, qPrintable(QString::number(r.x)));
    // Перетаскивание ведёт по той же кривой, хотя указатель ближе к другой.
    QTest::mousePress(s.plot, Qt::LeftButton, Qt::NoModifier, s.at(r.x, r.y));
    QTest::mouseMove(s.plot, s.at(4, 4.9));
    QMouseEvent move(QEvent::MouseMove, QPointF(s.at(4, 4.9)), s.plot->mapToGlobal(QPointF(s.at(4, 4.9))), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(s.plot, &move);
    QTest::mouseRelease(s.plot, Qt::LeftButton, Qt::NoModifier, s.at(4, 4.9));
    r = s.plot->readings()[0];
    QCOMPARE(r.curve, QString("a"));
    QVERIFY(r.x > 1.7);
    const double before = r.x;
    QTest::keyClick(s.plot, Qt::Key_Right);
    QVERIFY(std::fabs(s.plot->readings()[0].x - before - 0.1) < 1e-9);
    // Новые данные с другим шагом: маркер у того же X. Кривой нет — отсчёта нет, маркер ждёт.
    PlotSeries fine{"a", Qt::red, {}, {}, 0, false};
    for (int i = 0; i <= 1000; ++i) {
        fine.x.push_back(i * 0.01);
        fine.y.push_back(2 * std::sin(i * 0.01));
    }
    s.plot->setSeries({fine});
    QVERIFY(std::fabs(s.plot->readings()[0].x - before - 0.1) < 0.006);
    s.plot->setSeries({});
    QVERIFY(!s.plot->readings()[0].valid && s.plot->markerCount() == 1);
    s.plot->setSeries({fine});
    s.plot->setAxisNames("Frequency, GHz", "E, V/m");
    QVERIFY(!s.plot->readings()[0].valid);      // другая величина по X
    s.plot->setAxisNames("Time, ns", "H, A/m");
    QVERIFY(s.plot->readings()[0].valid);
    // Правый щелчок по маркеру убирает его.
    r = s.plot->readings()[0];
    QTest::mouseClick(s.plot, Qt::RightButton, Qt::NoModifier, s.at(r.x, r.y));
    QCOMPARE(s.plot->markerCount(), 0);
}

void TestPlotWidget::markerExtremesAndLines()
{
    Shown s;
    s.plot->setLimits(ChartWidget::X, 3, 7);
    QVERIFY(s.plot->addExtreme(0, true) && s.plot->addExtreme(0, false));
    const QList<ChartReading> r = s.plot->readings();
    QVERIFY(std::fabs(r[0].x - 7) < 1e-9);      // на участке 3…7 синус наибольший в конце
    QVERIFY(std::fabs(r[1].x - 4.7) < 1e-9);
    const QStringList lines = s.plot->markerLines();
    QCOMPARE(lines.size(), 2);
    QVERIFY2(lines[1].contains("ΔX = -2.3 ns") && lines[1].contains("1/Δt = 0.43478"), qPrintable(lines[1]));
    QVERIFY(!s.plot->grab().isNull());
    s.plot->clearMarkers();
    QVERIFY(s.plot->markerLines().isEmpty());
}

void TestPlotWidget::limitsPerQuantity()
{
    Shown s;
    s.plot->setLimits(ChartWidget::Y, 0, 1);
    QCOMPARE(s.plot->range().top(), 0.0);
    QCOMPARE(s.plot->range().bottom(), 1.0);
    s.plot->setSeries(s.plot->series());        // обновление данных пределы не сбрасывает
    QCOMPARE(s.plot->range().bottom(), 1.0);
    s.plot->setAxisNames("Time, ns", "H, A/m");
    s.plot->resetRange();
    QVERIFY(s.plot->range().bottom() > 5);
    s.plot->setAxisNames("Time, ns", "E, V/m");
    s.plot->resetRange();
    QCOMPARE(s.plot->range().bottom(), 1.0);
    s.plot->clearLimits(ChartWidget::Y);
    s.plot->setCurveHidden(1, true);
    s.plot->setLimits(ChartWidget::X, 0, 0.5);
    QVERIFY(s.plot->range().bottom() < 0.6);    // синус до 0,5
    s.plot->setLimits(ChartWidget::X, 5, 5);    // пустой участок не принимается
    QCOMPARE(s.plot->range().right(), 0.5);
}

void TestPlotWidget::unitsAreRemembered()
{
    QCOMPARE(axisUnits("Частота, ГГц").size(), 5);
    QCOMPARE(axisUnits("Направление, град от оси X").size(), 2);
    QCOMPARE(axisWithUnit("Направление, град от оси X", "рад"), QString("Направление, рад от оси X"));
    QCOMPARE(axisUnits("Amplitude, dB from the peak").size(), 1);
    QCOMPARE(axisUnits("Amplitude relative to its peak")[1].name, QString("%"));
    Shown s;
    s.plot->addExtreme(0, true);
    const double x = s.plot->readings()[0].x;
    int ps = -1;
    for (int i = 0; i < s.plot->units(ChartWidget::X).size(); ++i)
        if (s.plot->units(ChartWidget::X)[i].name == "ps")
            ps = i;
    s.plot->setUnit(ChartWidget::X, ps);
    QCOMPARE(s.plot->axisName(ChartWidget::X), QString("Time, ps"));
    QVERIFY(std::fabs(s.plot->readings()[0].x - 1000 * x) < 1e-6);
    QVERIFY(s.plot->dataAsText().startsWith("Time, ps"));
    QCOMPARE(s.plot->series()[0].x[10], 1.0);
    QVERIFY(s.plot->cursorText(1, 2).startsWith("X = 1000 ps"));
    Shown other;
    QCOMPARE(other.plot->axisName(ChartWidget::X), QString("Time, ps"));
    other.plot->setUnit(ChartWidget::X, 0);
}

void TestPlotWidget::logarithmicAxis()
{
    Shown s;
    PlotSeries p{"p", Qt::red, {}, {}, 0, false};
    for (int i = 0; i <= 40; ++i) {
        p.x.push_back(std::pow(10, i * 0.1));
        p.y.push_back(i == 5 ? 0 : 1 / p.x.back());
    }
    s.plot->setAxisNames("Frequency, GHz", "Level");
    s.plot->setSeries({p});
    s.plot->setLog(ChartWidget::X, true);
    s.plot->setLog(ChartWidget::Y, true);
    QVERIFY(std::fabs(s.plot->range().left() - 1) < 1e-9 && std::fabs(s.plot->range().right() - 1e4) < 1e-6);
    QVERIFY(s.plot->range().top() > 0 && s.plot->range().top() < 1e-4);
    QVERIFY(!s.plot->grab().isNull());
    s.plot->setLimits(ChartWidget::Y, 0, 1);    // от нуля логарифм не построить: пределы остаются автоматическими
    QVERIFY(s.plot->range().top() > 0);
    s.plot->clearLimits(ChartWidget::Y);
    s.plot->setLog(ChartWidget::X, false);
    s.plot->setLog(ChartWidget::Y, false);
    QVERIFY(s.plot->range().top() <= 0);
}

void TestPlotWidget::curveColours()
{
    Shown s;
    s.plot->setCurveColor(0, QColor(1, 200, 3));
    QCOMPARE(s.plot->shownColor(0), QColor(1, 200, 3));
    QCOMPARE(s.plot->shownColor(1), QColor(Qt::blue));
    Shown other;
    QCOMPARE(other.plot->shownColor(0), QColor(1, 200, 3));     // запомнен для окон этого вида
    other.window.setObjectName("another");
    QCOMPARE(other.plot->shownColor(0), QColor(Qt::red));
    s.plot->setCurveColor(0, QColor());
    QCOMPARE(s.plot->shownColor(0), QColor(Qt::red));
    s.plot->setSeries({PlotSeries{"z1 (0.98)", Qt::red, {0, 1}, {0, 1}, 0, false}, PlotSeries{"S(1,1)", Qt::red, {0, 1}, {0, 1}, 0, false},
                       PlotSeries{"S(2,1)", Qt::red, {0, 1}, {0, 1}, 0, false}});
    s.plot->setCurveColor(0, Qt::green);
    s.plot->setCurveColor(1, Qt::yellow);
    s.plot->setSeries({PlotSeries{"z1 (0.95)", Qt::red, {0, 1}, {0, 1}, 0, false}, PlotSeries{"S(2,1)", Qt::red, {0, 1}, {0, 1}, 0, false}});
    QCOMPARE(s.plot->shownColor(0), QColor(Qt::green));
    QCOMPARE(s.plot->shownColor(1), QColor(Qt::red));
}

void TestPlotWidget::settingsWindow()
{
    Shown s;
    s.plot->openSettings();
    ChartSettings *w = s.window.findChild<ChartSettings *>();
    QVERIFY(w);
    s.plot->openSettings();
    QCOMPARE(s.window.findChildren<ChartSettings *>().size(), 1);   // второе не открывается
    const auto type = [&](const char *name, const char *text) {
        QLineEdit *e = w->findChild<QLineEdit *>(name);
        e->selectAll();
        QTest::keyClicks(e, text);
        QTest::keyClick(e, Qt::Key_Return);
    };
    type("yTo", "1");
    type("yFrom", "0");
    QCOMPARE(s.plot->range().top(), 0.0);
    QCOMPARE(s.plot->range().bottom(), 1.0);
    QVERIFY(!w->findChild<QCheckBox *>("yAuto")->isChecked());
    w->findChild<QCheckBox *>("yAuto")->click();
    QVERIFY(s.plot->range().bottom() > 5);
    // Пределы вводятся в показанных единицах.
    QComboBox *unit = w->findChild<QComboBox *>("xUnit");
    unit->setCurrentIndex(unit->findText("ps"));
    emit unit->activated(unit->currentIndex());
    type("xTo", "2000");
    QVERIFY(std::fabs(s.plot->range().right() - 2) < 1e-9);
    s.plot->setUnit(ChartWidget::X, 0);
    s.plot->clearLimits(ChartWidget::X);
    QListWidget *curves = w->findChild<QListWidget *>("curves");
    QCOMPARE(curves->count(), 2);
    curves->item(1)->setCheckState(Qt::Unchecked);
    QVERIFY(s.plot->curveHidden(1) && s.plot->range().bottom() < 2);
    w->findChild<QPushButton *>("atMaximum")->click();
    w->findChild<QPushButton *>("atMinimum")->click();
    QTableWidget *table = w->findChild<QTableWidget *>("markers");
    QCOMPARE(table->rowCount(), 2);
    QVERIFY(std::fabs(table->item(0, 3)->text().toDouble() - 1) < 0.01);
    w->findChild<QPushButton *>("removeAll")->click();
    QCOMPARE(s.plot->markerCount(), 0);
    // Цвет фона — у всех графиков.
    ChartLook look = chartLook();
    look.back = QColor(250, 250, 250);
    setChartLook(look);
    QCOMPARE(s.plot->grab().toImage().pixelColor(2, s.plot->height() - 2), QColor(250, 250, 250));
    w->findChild<QPushButton *>("colorDefault")->click();
    QCOMPARE(chartLook().back, ChartLook().back);
}

void TestPlotWidget::mapMarkersAndZoom()
{
    QWidget window;
    MapWidget map(&window);
    map.resize(600, 420);
    tmcsens::Grid g;
    g.nx = 21;
    g.ny = 11;
    g.x0 = -90;
    g.dx = 9;
    g.y0 = 0;
    g.dy = 0.5;
    for (int j = 0; j < g.ny; ++j)
        for (int i = 0; i < g.nx; ++i)
            g.v.push_back(float(i == 12 && j == 7 ? 5 : i == 3 && j == 2 ? -4 : 0.01 * i));
    map.setAxisNames("Angle, deg", "Time, ns", "E, V/m");
    map.setData(g, MapWidget::Scale::Signed, 40);
    QVERIFY(map.addExtreme(0, true) && map.addExtreme(0, false));
    QList<ChartReading> r = map.readings();
    QCOMPARE(r[0].value, 5.0);
    QCOMPARE(r[0].x, 18.0);
    QCOMPARE(r[1].y, 1.0);
    QVERIFY(!map.grab().isNull());
    map.setLimits(ChartWidget::X, -20, 20);
    QCOMPARE(map.visible(ChartWidget::X), std::pair(-20.0, 20.0));
    map.clearMarkers();
    QTest::mouseClick(&map, Qt::LeftButton, Qt::ControlModifier, QPoint(300, 200));
    r = map.readings();
    QVERIFY(r.size() == 1 && r[0].valid && std::fabs(r[0].x) <= 20);
    QSignalSpy picked(&map, &MapWidget::picked);
    QTest::mouseClick(&map, Qt::LeftButton, Qt::NoModifier, QPoint(350, 120));
    QCOMPARE(picked.count(), 1);        // выбор направления щелчком остался
    map.setSurface(true);
    QVERIFY(!map.grab().isNull());
}

QTEST_MAIN(TestPlotWidget)
#include "tst_plotwidget.moc"
