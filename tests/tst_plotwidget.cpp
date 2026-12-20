/// @file tst_plotwidget.cpp
/// @brief Проверки графика дополнительных окон по его картинке: подпись кривых, пределы, частые точки.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#plot
#include "plotwidget.h"

#include <QtTest>

/// @brief Проверки виджета графика.
class TestPlotWidget : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Подпись кривых помещается в окно целиком.
    void legendFits();
    /// @brief Шум округления не растягивается на весь график, настоящая малая величина видна.
    void noiseIsNotMagnified();
    /// @brief Тысячи отдельных точек не сливаются в заливку.
    void denseDotsStayDots();
    /// @brief Заданный участок оси Y виден всегда, а кривая больше него — целиком.
    void keptRangeStaysVisible();
};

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

QTEST_MAIN(TestPlotWidget)
#include "tst_plotwidget.moc"
