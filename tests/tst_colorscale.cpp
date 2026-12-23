// Цветовые шкалы: общий список, окно «Свойства шкалы», редактор своей шкалы, шкала на картах графиков.

#include "colorscaledialog.h"
#include "mapwidget.h"
#include "theme.h"

#include <QCheckBox>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QtTest>

using namespace colorscale;

namespace {

int distance(const QColor &a, const QColor &b)
{
    return std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())});
}

/// Карта 21 x 11: значения от `lo` до `hi` слева направо.
tmcsens::Grid ramp(double lo, double hi)
{
    tmcsens::Grid g;
    g.nx = 21;
    g.ny = 11;
    g.dx = g.dy = 1;
    for (int j = 0; j < g.ny; ++j)
        for (int i = 0; i < g.nx; ++i)
            g.v.push_back(float(lo + (hi - lo) * i / (g.nx - 1)));
    return g;
}

/// Цвет самой полосы на рисунке карты: доля высоты снизу.
QColor barColor(MapWidget &map, double t)
{
    const QImage img = map.grab().toImage();    // первый снимок назначает шрифт, от него зависит место полосы
    const QRectF r = map.scaleRect().adjusted(0, 4, 0, -4);
    return img.pixelColor(int(r.left() + 13), int(r.bottom() - 1 - t * (r.height() - 2)));
}

} // namespace

/// @brief Проверки цветовых шкал.
class TestColorScale : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        static QTemporaryDir dir;
        qputenv("APPDATA", dir.path().toLocal8Bit());
        theme::apply();
    }

    /// @brief Список: имена не повторяются, края на местах, у фазы концы одного цвета, у знака — разные.
    void list()
    {
        QStringList ids;
        for (const Scale &s : scales(Magnitude | Signed | Phase)) {
            QVERIFY2(!ids.contains(s.id) && !s.name.isEmpty(), qPrintable(s.id));
            ids << s.id;
            QVERIFY(s.stops.size() >= 2 && s.stops.first().at == 0 && s.stops.last().at == 1);
            for (int i = 1; i < s.stops.size(); ++i)
                QVERIFY2(s.stops[i].at > s.stops[i - 1].at, qPrintable(s.id));
            if (s.uses & Phase)
                QVERIFY2(distance(colorAt(s, 0), colorAt(s, 1)) <= 1, qPrintable(s.id));
            else
                QVERIFY2(distance(colorAt(s, 0), colorAt(s, 1)) > 30, qPrintable(s.id));
        }
        for (const char *id : {"hfss", "cst", "jet", "tamic-warm", "tamic-signed", "phase-gbwr", "tamic-phase"})
            QVERIFY2(ids.contains(id), id);
    }

    /// @brief Образец пользователя: величина — синий, голубой, зелёный, жёлтый, красный; фаза — зелёный, синий, белый, красный, зелёный.
    void samplePanel()
    {
        const Scale hfss = find("hfss", QString()), phase = find("phase-gbwr", QString());
        QVERIFY(colorAt(hfss, 0).blue() > 200 && colorAt(hfss, 0).green() < 60);
        QVERIFY(colorAt(hfss, 0.5).green() > 200 && colorAt(hfss, 0.5).red() < 90 && colorAt(hfss, 0.5).blue() < 90);
        QVERIFY(colorAt(hfss, 1).red() > 200 && colorAt(hfss, 1).green() < 60);
        const QColor want[] = {QColor(0, 255, 0), QColor(0, 0, 255), QColor(255, 255, 255), QColor(255, 0, 0), QColor(0, 255, 0)};
        for (int i = 0; i < 5; ++i)
            QVERIFY2(distance(colorAt(phase, i / 4.0), want[i]) < 60, qPrintable(colorAt(phase, i / 4.0).name()));
    }

    /// @brief Ступени и обратный порядок: ступеней ровно столько, сколько задано.
    void stepsAndReverse()
    {
        const Scale s = find("cst", QString());
        const QImage img = strip(s, {"cst", false, 5}, 500);
        QSet<QRgb> colors;
        for (int x = 0; x < img.width(); ++x)
            colors << img.pixel(x, 0);
        QCOMPARE(colors.size(), 5);
        QCOMPARE(colorAt(s, {"cst", true, 0}, 0), colorAt(s, 1));
        const Choice c{"cst", true, 7};
        QVERIFY(fromText(toText(c), Choice()) == c);
        QVERIFY(fromText(QString(), c) == c);
    }

    /// @brief Своя шкала сохраняется, меняется под тем же именем и удаляется; вместо удалённой — запасная.
    void own()
    {
        Scale s;
        s.name = "My, scale; 1";
        s.uses = Magnitude;
        s.stops = {{0, Qt::black}, {0.3, Qt::magenta}, {1, Qt::white}};
        const QString id = saveOwn(s);
        QVERIFY(QFile::exists(storagePath()));
        Scale back = find(id, "cst");
        QCOMPARE(back.name, s.name);
        QVERIFY(back.own && back.stops.size() == 3 && std::fabs(back.stops[1].at - 0.3) < 1e-6);
        QCOMPARE(back.stops[1].color.rgb(), QColor(Qt::magenta).rgb());
        back.stops[1].color = Qt::green;
        QCOMPARE(saveOwn(back), id);
        QCOMPARE(find(id, "cst").stops[1].color.rgb(), QColor(Qt::green).rgb());
        removeOwn(id);
        QCOMPARE(find(id, "cst").id, QString("cst"));
    }

    /// @brief Окно: выбор применяется сразу, пределы проверяются, «Отмена» возвращает прежнее.
    void dialog()
    {
        ColorScaleSetup setup;
        setup.title = "E";
        setup.standard = {"tamic-warm", false, 0};
        ColorScaleState start, last;
        start.choice = setup.standard;
        start.lo = -1;
        start.hi = 3;
        int calls = 0;
        ColorScaleDialog d(setup, start, [&](const ColorScaleState &s) { last = s; ++calls; }, nullptr);
        d.show();
        auto *list = d.findChild<QListWidget *>("scales");
        QCOMPARE(calls, 0);     // открытие ничего не меняет
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->data(Qt::UserRole).toString() == "hfss")
                list->setCurrentRow(i);
        QCOMPARE(last.choice.id, QString("hfss"));
        QCOMPARE(last.choice.levels, 16);
        d.findChild<QCheckBox *>("reversed")->click();
        QVERIFY(last.choice.reversed && last.automatic);
        d.findChild<QCheckBox *>("automatic")->click();
        auto *hi = d.findChild<QLineEdit *>("hi");
        hi->setText("2.5");
        Q_EMIT hi->editingFinished();
        QVERIFY(!last.automatic);
        QCOMPARE(last.lo, -1.0);
        QCOMPARE(last.hi, 2.5);
        hi->setText("-7");      // верх ниже низа не принимается
        Q_EMIT hi->editingFinished();
        QCOMPARE(last.hi, 2.5);
        d.reject();
        QVERIFY(last.choice == start.choice && last.automatic);
    }

    /// @brief Редактор: добавить цвет, сдвинуть, удалить; у шкалы фазы концы всегда одинаковы.
    void editor()
    {
        ColorScaleEditor e(find("cst", QString()), nullptr);
        ColorStopStrip *s = e.strip();
        s->add(0.4);
        QCOMPARE(s->scale().stops.size(), 6);
        const int i = s->selected();
        QVERIFY(std::fabs(s->scale().stops[i].at - 0.4) < 1e-9);
        s->setPlace(i, 0.9);    // дальше соседа не уходит
        QVERIFY(s->scale().stops[i].at < s->scale().stops[i + 1].at);
        s->remove(i);
        s->remove(0);           // края не удаляются
        QCOMPARE(s->scale().stops.size(), 5);
        ColorScaleEditor p(find("phase-gbwr", QString()), nullptr);
        p.strip()->setColor(0, Qt::darkCyan);
        QCOMPARE(p.strip()->scale().stops.last().color.rgb(), QColor(Qt::darkCyan).rgb());
    }

    /// @brief Карта: выбор меняет и полосу, и рисунок, у всех карт сразу; пределы — только у своей.
    void map()
    {
        QWidget window;
        MapWidget a(&window), b(&window), sign(&window);
        for (MapWidget *m : {&a, &b, &sign}) {
            m->resize(600, 420);
            m->setAxisNames("x", "y", "E");
        }
        a.setData(ramp(0, 10), MapWidget::Scale::Positive, 0);
        b.setData(ramp(0, 5), MapWidget::Scale::Positive, 0);
        sign.setData(ramp(-1, 4), MapWidget::Scale::Signed, 0);
        QCOMPARE(MapWidget::choice(Magnitude).id, QString("tamic-warm"));
        MapWidget::setChoice(Magnitude, {"cst", false, 0});
        for (MapWidget *m : {&a, &b}) {
            QVERIFY2(distance(barColor(*m, 0), QColor(0, 0, 255)) < 12, qPrintable(barColor(*m, 0).name()));
            QVERIFY(distance(barColor(*m, 0.5), QColor(0, 255, 0)) < 12);
            QVERIFY(distance(barColor(*m, 1), QColor(255, 0, 0)) < 12);
            const QRectF r = m->plotRect();
            const QImage img = m->grab().toImage();
            QVERIFY(distance(img.pixelColor(int(r.left() + 5), int(r.center().y())), QColor(0, 0, 255)) < 40);
            QVERIFY(distance(img.pixelColor(int(r.right() - 5), int(r.center().y())), QColor(255, 0, 0)) < 40);
        }
        QVERIFY(distance(barColor(sign, 1), QColor(255, 0, 0)) > 40);   // у знакопеременных — свой выбор
        QCOMPARE(sign.bottom(), -4.0);
        a.setColorLimits(2, 4);
        QCOMPARE(a.bottom(), 2.0);
        QCOMPARE(a.top(), 4.0);
        QCOMPARE(b.top(), 5.0);
        a.setData(ramp(0, 20), MapWidget::Scale::Positive, 0);
        QCOMPARE(a.top(), 4.0);     // новые данные закреплённых пределов не трогают
        a.setAxisNames("x", "y", "H");
        QCOMPARE(a.top(), 20.0);    // а другая величина — сбрасывает
    }

    /// @brief Двойной щелчок по шкале открывает «Свойства», правая кнопка — список; на графике меню прежнее.
    void clicks()
    {
        QWidget window;
        MapWidget m(&window);
        m.resize(600, 420);
        m.setAxisNames("x", "y", "Phase");
        m.setData(ramp(-180, 180), MapWidget::Scale::Cyclic, 180);
        window.show();
        QCOMPARE(m.use(), Phase);
        QVERIFY(distance(barColor(m, 0), barColor(m, 1)) < 12);
        QTest::mouseDClick(&m, Qt::LeftButton, Qt::NoModifier, m.plotRect().center().toPoint());
        QVERIFY(!m.findChild<ColorScaleDialog *>());
        QTest::mouseDClick(&m, Qt::LeftButton, Qt::NoModifier, m.scaleRect().center().toPoint());
        auto *d = m.findChild<ColorScaleDialog *>();
        QVERIFY(d && d->isVisible());
        QVERIFY(!d->findChild<QLineEdit *>("lo") || !d->findChild<QLineEdit *>("lo")->isVisible());     // у фазы пределы постоянны
        d->reject();
        std::unique_ptr<QMenu> menu(m.createMenu(m.scaleRect().center()));
        auto *pick = menu->findChild<QAction *>("scale:phase-gbwr");
        QVERIFY(pick);
        pick->trigger();
        QCOMPARE(MapWidget::choice(Phase).id, QString("phase-gbwr"));
        QVERIFY(distance(barColor(m, 0.5), QColor(255, 255, 255)) < 20);
        menu.reset(m.createMenu(m.plotRect().center()));
        QVERIFY(menu->findChild<QAction *>("scaleProperties") && !menu->findChild<QAction *>("scale:phase-gbwr"));
    }
};

QTEST_MAIN(TestColorScale)
#include "tst_colorscale.moc"
