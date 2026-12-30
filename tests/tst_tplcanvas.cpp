/// @file tst_tplcanvas.cpp
/// @brief Датчики на чертеже TPL Designer: ставим, двигаем и правим настоящими щелчками.
#include <QtTest>

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <cmath>

#include "colorscaledialog.h"
#include "dtheme.h"
#include "geometryview.h"
#include "lang.h"
#include "placement.h"
#include "portdialog.h"
#include "propertypanel.h"
#include "settings.h"
#include "signalpreview.h"
#include "theme.h"

using namespace tpl;

class TstTplCanvas : public QObject
{
    Q_OBJECT

    Project m_p;
    GeometryView *m_view = nullptr;
    PropertyPanel *m_panel = nullptr;

    QPoint px(double x, double y) const { return m_view->mapFromScene(QPointF(x, y)); }
    void click(double x, double y) { QTest::mouseClick(m_view->viewport(), Qt::LeftButton, {}, px(x, y)); }
    void move(const QPoint &to, Qt::MouseButtons b)
    {
        QMouseEvent e(QEvent::MouseMove, QPointF(to), m_view->viewport()->mapToGlobal(QPointF(to)), Qt::NoButton, b, {});
        QCoreApplication::sendEvent(m_view->viewport(), &e);
    }
    void drag(double x1, double y1, double x2, double y2)
    {
        QTest::mousePress(m_view->viewport(), Qt::LeftButton, {}, px(x1, y1));
        for (int i = 1; i <= 5; ++i)
            move(px(x1 + (x2 - x1) * i / 5, y1 + (y2 - y1) * i / 5), Qt::LeftButton);
        QTest::mouseRelease(m_view->viewport(), Qt::LeftButton, {}, px(x2, y2));
    }

private slots:
    void initTestCase()
    {
        static QTemporaryDir ini;   // настройки проверок не смешиваются с настройками программы
        qputenv("APPDATA", ini.path().toLocal8Bit());
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("TMC_Test"));
        QCoreApplication::setApplicationName(QStringLiteral("tst_tplcanvas"));
        setEnglish(false);
    }

    void init()
    {
        m_p = Project();
        m_p.delta = 1.0;
        m_p.timeMax = 10.0;
        m_p.box.xMin = m_p.box.yMin = 0;
        m_p.box.xMax = 200;
        m_p.box.yMax = 150;
        Shape wall;
        wall.id = 1;
        wall.name = QStringLiteral("стенка");
        wall.xMin = 60;
        wall.xMax = 140;
        wall.yMin = 20;
        wall.yMax = 24;
        m_p.shapes << wall;
        m_view = new GeometryView;
        m_panel = new PropertyPanel;
        m_view->setProject(&m_p);
        m_panel->setProject(&m_p);
        connect(m_view, &GeometryView::selectionChanged, m_panel, [this] { m_panel->showSelection(m_view->selection()); });
        m_view->resize(900, 700);
        m_view->show();
        m_panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_view));
        m_view->zoomToFit();
        QCoreApplication::processEvents();
    }

    /// @brief Узкая панель свойств: поля и кнопки помещаются в наименьшую ширину; в широкой вид прежний.
    void narrowPanel_data()
    {
        QTest::addColumn<bool>("english");
        QTest::newRow("ru") << false;
        QTest::newRow("en") << true;
    }
    void narrowPanel()
    {
        QFETCH(bool, english);
        setEnglish(english);
        m_p.kernel = Kernel::X;
        Shape plasma = m_p.shapes.first();
        plasma.id = 2;
        plasma.material = Material::Dielectric;
        plasma.plasma.hasN = plasma.plasma.hasB = plasma.plasma.hasY = plasma.plasma.hasNu = true;
        m_p.shapes << plasma;
        Shape thin = m_p.shapes.first();        // стенка в одну ячейку: замечание и кнопка исправления
        thin.id = 5;
        thin.yMax = thin.yMin + 1;
        m_p.shapes << thin;
        Port port;
        port.id = 3;
        port.active = true;
        m_p.ports << port;
        Sensor sensor;
        sensor.id = kSensorIdBase + 1;
        m_p.sensors << sensor;
        const QString plain = qApp->styleSheet();
        theme::uiFontFamily();
        qApp->setStyleSheet(dtheme::styleSheet());           // отступы и шрифт — как в программе
        const auto back = qScopeGuard([&] { qApp->setStyleSheet(plain); });
        PropertyPanel panel;
        panel.setProject(&m_p);
        panel.show();
        constexpr int place = 312;      // 340 без отступа и полосы прокрутки
        int wide = 0;
        for (const Selection &s : {Selection{}, Selection{Selection::ShapeBody, 1, -1}, Selection{Selection::ShapeEdge, 1, 0},
                                   Selection{Selection::ShapeBody, 2, -1}, Selection{Selection::ShapeBody, 5, -1}, Selection{Selection::PortBody, 3, -1},
                                   Selection{Selection::SensorBody, sensor.id, -1}}) {
            panel.showSelection(s);
            panel.fitWidth(2000);
            const auto *buttons = panel.findChild<QPushButton *>("mergeShapes")->parentWidget();
            wide = buttons->sizeHint().height();
            panel.fitWidth(place);
            QCoreApplication::processEvents();
            QVERIFY2(panel.minimumSizeHint().width() <= place,
                     qPrintable(QString("вид %1: %2").arg(int(s.kind)).arg(panel.minimumSizeHint().width())));
            QVERIFY(buttons->sizeHint().height() > wide * 3 / 2);
            panel.fitWidth(2000);
            QCOMPARE(buttons->sizeHint().height(), wide);
        }
        setEnglish(false);
    }

    void cleanup()
    {
        setEnglish(false);
        delete m_view;
        delete m_panel;
    }

    /// @brief Шкала профиля eps: двойной щелчок по полосе — «Свойства», цвета рисунка меняются сразу, отмена возвращает.
    void scaleProperties()
    {
        QCOMPARE(settings::values().scale.id, QString("viridis"));
        Shape s = m_p.shapes.first();
        s.id = 2;
        s.xMin = 20;
        s.xMax = 180;
        s.yMin = 40;
        s.yMax = 140;
        s.epsProfile.enabled = true;
        s.epsProfile.formula = QStringLiteral("2+x/100");
        m_p.shapes << s;
        m_view->setProject(&m_p);
        m_view->zoomToFit();
        const QImage before = m_view->viewport()->grab().toImage();
        QVERIFY(m_view->scaleRect().isValid());
        QTest::mouseDClick(m_view->viewport(), Qt::LeftButton, Qt::NoModifier, m_view->scaleRect().center());
        auto *d = m_view->findChild<ColorScaleDialog *>();
        QVERIFY(d && d->isVisible());
        auto *list = d->findChild<QListWidget *>("scales");
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->data(Qt::UserRole).toString() == "cst")
                list->setCurrentRow(i);
        QCOMPARE(settings::values().scale.id, QString("cst"));
        const QImage after = m_view->viewport()->grab().toImage();
        int changed = 0;
        for (int y = 0; y < after.height(); y += 4)
            for (int x = 0; x < after.width() - m_view->scaleRect().width() - 40; x += 4)
                changed += after.pixel(x, y) != before.pixel(x, y);
        QVERIFY2(changed > 1000, qPrintable(QString::number(changed)));     // перекрасился профиль, а не только полоса
        d->reject();
        QCOMPARE(settings::values().scale.id, QString("viridis"));
        QCOMPARE(m_view->viewport()->grab().toImage(), before);

        // Второй профиль с большими eps: цвета обоих — по общим подписям полосы.
        const auto at = [this](double x, double y) {
            const QImage img = m_view->viewport()->grab().toImage();
            return img.pixelColor(m_view->mapFromScene(QPointF(x, y)));
        };
        const QColor high = at(103, 57);        // середина первого профиля — середина размаха
        s.id = 3;
        s.yMin = 26;
        s.yMax = 36;
        s.epsProfile.formula = QStringLiteral("20");
        m_p.shapes << s;
        m_view->setProject(&m_p);
        QVERIFY(at(103, 31).red() > 180 && at(103, 31).green() > 160);      // 20 — верх шкалы, жёлтый
        QVERIFY(at(103, 57).lightness() < high.lightness());                // 2 — теперь почти низ

        // Вариант серии на том же месте: виден один — верхний, а выбранный в списке закрывает верхний.
        s.id = 4;
        s.epsProfile.formula = QStringLiteral("4");
        m_p.shapes << s;
        m_view->setProject(&m_p);
        const QColor top = at(103, 31);         // 4 при размахе 2…4 — верх шкалы
        QVERIFY2(top.red() > 180 && top.green() > 160, qPrintable(top.name()));
        m_view->setSelection({Selection::ShapeBody, 3, -1});
        QVERIFY(at(103, 57).lightness() < high.lightness());        // размах снова до 20
        m_view->setSelection({});
        QCOMPARE(at(103, 31), top);
    }

    void pointSensor()
    {
        m_view->setTool(Tool::Sensor);
        click(100, 80);
        QCOMPARE(m_p.sensors.size(), 1);
        QCOMPARE(m_p.sensors[0].name, QStringLiteral("s1"));
        QVERIFY(QLineF(m_p.sensors[0].a, QPointF(100, 80)).length() < 1.5);
        QCOMPARE(m_view->selection().kind, Selection::SensorBody);

        click(100, 22); // стенка
        click(100, 26); // в двух шагах от неё
        click(1, 80);   // край
        click(-8, 80);  // вне области
        QCOMPARE(m_p.sensors.size(), 1);

        click(100, 28); // в четырёх шагах — можно, к стенке привязка не тянет
        QCOMPARE(m_p.sensors.size(), 2);
        QCOMPARE(m_p.sensors[1].a, QPointF(100, 28));
        m_view->deleteSelected();
        m_view->setTool(Tool::Sensor);

        click(150, 100);
        QCOMPARE(m_p.sensors.size(), 2);
        QCOMPARE(m_p.sensors[1].name, QStringLiteral("s2"));

        // Перетаскивание: за край датчик не уходит, на стенке становится красным (ошибка).
        m_view->setTool(Tool::Select);
        const QPointF from = m_p.sensors[1].a;
        drag(from.x(), from.y(), from.x() + 20, from.y() + 10);
        QVERIFY(QLineF(m_p.sensors[1].a, from + QPointF(20, 10)).length() < 1.5);
        const QPointF now = m_p.sensors[1].a;
        drag(now.x(), now.y(), 205, now.y());
        QCOMPARE(m_p.sensors[1].a.x(), 197.0);
        QVERIFY(sensorIssues(m_p, m_p.sensors[1]).isEmpty());
        const QPointF first = m_p.sensors[0].a;
        drag(first.x(), first.y(), 100, 25);
        QVERIFY(!sensorIssues(m_p, m_p.sensors[0]).isEmpty() && sensorIssues(m_p, m_p.sensors[0]).first().error);

        m_view->duplicateSelected();
        QCOMPARE(m_p.sensors.size(), 3);
        QCOMPARE(m_p.sensors[2].name, QStringLiteral("s3"));
        m_view->deleteSelected();
        QCOMPARE(m_p.sensors.size(), 2);
        QCOMPARE(m_p.shapes.size(), 1);
    }

    void arcSensor()
    {
        m_view->setTool(Tool::SensorArc);
        drag(100, 80, 140, 80);          // центр и радиус
        QCOMPARE(m_p.sensors.size(), 0); // раскрыв ещё не задан
        move(px(100, 120), {});
        click(100, 120);
        QCOMPARE(m_p.sensors.size(), 1);
        const Sensor &s = m_p.sensors[0];
        QVERIFY(s.kind == Sensor::Kind::Arc);
        QVERIFY(std::fabs(s.r - 40) < 1.5 && std::fabs(s.fiMin) <= 1 && std::fabs(s.fiMax - 90) <= 1);

        // Ручка середины меняет радиус, ручка конца — угол.
        m_view->setTool(Tool::Select);
        const double mid = (s.fiMin + s.fiMax) / 2 * M_PI / 180;
        drag(s.a.x() + s.r * std::cos(mid), s.a.y() + s.r * std::sin(mid), s.a.x() + 30 * std::cos(mid), s.a.y() + 30 * std::sin(mid));
        QVERIFY2(std::fabs(m_p.sensors[0].r - 30) < 1.5, qPrintable(QString::number(m_p.sensors[0].r)));
        const double end = m_p.sensors[0].fiMax * M_PI / 180, r = m_p.sensors[0].r;
        drag(s.a.x() + r * std::cos(end), s.a.y() + r * std::sin(end), s.a.x() - r, s.a.y());
        QVERIFY2(std::fabs(m_p.sensors[0].fiMax - 180) < 3, qPrintable(QString::number(m_p.sensors[0].fiMax)));

        // Дуга, выходящая за край, не ставится.
        m_view->setTool(Tool::SensorArc);
        drag(170, 80, 198.5, 80);
        move(px(170, 110), {});
        click(170, 110);
        QCOMPARE(m_p.sensors.size(), 1);
    }

    void lineSensor()
    {
        m_view->setTool(Tool::SensorLine);
        drag(100, 24, 100, 120);
        QCOMPARE(m_p.sensors.size(), 1);
        const Sensor &s = m_p.sensors[0];
        QVERIFY(s.kind == Sensor::Kind::Line);
        QVERIFY(std::fabs(s.b.y() - s.a.y() - 96) < 2.5);
        m_view->setTool(Tool::Select);
        drag(s.b.x(), s.b.y(), 130, 130);
        QVERIFY(QLineF(m_p.sensors[0].b, QPointF(130, 130)).length() < 1.5);
    }

    void panel()
    {
        m_view->setTool(Tool::Sensor);
        click(100, 80);
        auto *x = m_panel->findChild<QDoubleSpinBox *>(QStringLiteral("sensorX"));
        auto *y = m_panel->findChild<QDoubleSpinBox *>(QStringLiteral("sensorY"));
        auto *r = m_panel->findChild<QDoubleSpinBox *>(QStringLiteral("sensorR"));
        auto *h = m_panel->findChild<QCheckBox *>(QStringLiteral("sensorH"));
        auto *hint = m_panel->findChild<QLabel *>(QStringLiteral("sensorHint"));
        QVERIFY(x && y && r && h && hint);
        QVERIFY(x->isVisible() && h->isVisible() && !r->isVisible());
        QVERIFY(hint->text().contains(QStringLiteral("_s1.sns")));
        x->setValue(120.5);
        h->click();
        QCOMPARE(m_p.sensors[0].a.x(), 120.5);
        QVERIFY(m_p.sensors[0].showE && !m_p.sensors[0].showH && m_p.sensors[0].showS);
        y->setValue(25);
        QVERIFY(hint->text().contains(QStringLiteral("вплотную к стенке")));
        y->setValue(300);
        QVERIFY(hint->text().contains(QStringLiteral("вне счётной области")));
        y->setValue(90);
        QVERIFY(!hint->text().contains(QChar(0x26A0)));
    }

    // На чертеже: выбран активный вход — виден его сигнал, щелчок открывает свойства.
    void signalInPanel()
    {
        Port port;
        port.id = 7;
        port.active = true;
        port.from = 60;
        port.to = 90;
        m_p.ports << port;
        m_view->setProject(&m_p);
        m_panel->setProject(&m_p);
        m_view->setTool(Tool::Select);
        auto *view = m_panel->findChild<SignalPreview *>(QStringLiteral("portSignal"));
        QVERIFY(view && !view->isVisible());
        QSignalSpy asked(m_panel, &PropertyPanel::fullPropertiesRequested);
        m_view->setSelection({Selection::PortBody, 7, -1});
        QVERIFY(view->isVisible());
        QTest::mouseClick(view, Qt::LeftButton);
        QCOMPARE(asked.size(), 1);
        m_p.ports[0].active = false;
        m_panel->setProject(&m_p);
        m_panel->showSelection(m_view->selection());
        QVERIFY(!view->isVisible());
    }

    // Предпросмотр сигнала порта: формула ядра, видимый участок и сдвиг центра.
    void signalPreview()
    {
        m_p.freqs = {10.0};
        Port port;
        port.active = true;
        port.from = 0;
        port.to = 20;
        port.signal.source = SignalSource::Formula;
        port.signal.shape = SignalShape::Gaussian;
        port.signal.amplitude = 2.0;
        port.signal.phase = 0.7;
        port.signal.center = 0.5;
        port.signal.duration = 0.2;
        PortDialog dialog(port, m_p);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        auto *view = dialog.findChild<SignalPreview *>(QStringLiteral("signalPreview"));
        auto *center = dialog.findChild<QDoubleSpinBox *>(QStringLiteral("signalCenter"));
        auto *hint = dialog.findChild<QLabel *>(QStringLiteral("signalHint"));
        QVERIFY(view && center && hint);
        QVERIFY(!view->visibleRegion().isEmpty());
        QCOMPARE(view->visibleRegion().boundingRect(), view->rect()); // весь на виду, без прокрутки
        QVERIFY(!center->visibleRegion().isEmpty());                  // и поле рядом с ним

        const auto check = [&](double c) {
            const QVector<double> &a = view->samples();
            double worst = 0;
            for (int i = 0; i < a.size(); ++i) {
                const double t = m_p.timeMax * i / (a.size() - 1), x = (t - c) / 0.2;
                worst = std::max(worst, std::fabs(a[i] - 2.0 * std::exp(-x * x) * std::sin(2 * M_PI * 10.0 * t - 0.7)));
            }
            return worst;
        };
        QVERIFY2(check(0.5) < 1e-6, qPrintable(QString::number(check(0.5))));
        const double before = view->shownTime();
        QVERIFY(before > 0.9 && before < 2.0);
        const QImage was = view->grab().toImage();
        center->setValue(1.6);
        QVERIFY(check(1.6) < 1e-6);
        QVERIFY(view->shownTime() > before);
        QVERIFY(view->grab().toImage() != was);
        QVERIFY(!hint->text().contains(QChar(0x26A0)));
        center->setValue(0.1); // фронт обрублен
        QVERIFY(hint->text().contains(QChar(0x26A0)));
    }

    // Кнопка «Поглотитель по краям»: четыре слоя одной правкой, второй раз — ничего.
    void closeEdges()
    {
        const int was = int(m_p.shapes.size());
        const int n = m_view->closeEdges();
        QVERIFY(n >= 4);
        QCOMPARE(int(m_p.shapes.size()), was + n);
        QCOMPARE(m_view->closeEdges(), 0);
        const QString shots = qEnvironmentVariable("TMC_SHOTS");
        if (!shots.isEmpty())
            m_view->grab().save(shots + QStringLiteral("/ideal_edges.png"));
    }

    // Короткий импульс в волноводе: на графике вторая кривая — волна внутри, в подсказке — доля энергии ниже отсечки.
    void pulseInWaveguide()
    {
        m_p.freqs = {10.0};
        Port port;
        port.active = true;
        port.from = 0;
        port.to = 20;       // отсечка H10 — 7,495 ГГц
        port.signal.shape = SignalShape::Smooth;
        port.signal.center = 0.5;
        port.signal.duration = 0.4;
        PortDialog dialog(port, m_p);
        dialog.resize(1000, 640);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        auto *view = dialog.findChild<SignalPreview *>(QStringLiteral("signalPreview"));
        auto *hint = dialog.findChild<QLabel *>(QStringLiteral("signalHint"));
        auto *length = dialog.findChild<QDoubleSpinBox *>(QStringLiteral("signalDuration"));
        QVERIFY(view && hint && length);
        QVERIFY(view->guide().valid());
        QCOMPARE(view->guide().samples.size(), view->samples().size());
        QVERIFY2(view->guide().below > 0.03 && view->guide().below < 0.5, qPrintable(QString::number(view->guide().below)));
        QVERIFY2(hint->text().contains(QStringLiteral("7.495")), qPrintable(hint->text()));
        const QString shots = qEnvironmentVariable("TMC_SHOTS");
        if (!shots.isEmpty())
            dialog.grab().save(shots + QStringLiteral("/pulse_in_waveguide.png"));
        length->setValue(m_p.timeMax * 2);      // почти одна частота: искажать нечего
        port.signal.shape = SignalShape::Continuous;
        view->setPort(port, m_p);
        QVERIFY(!view->guide().valid());
        port.signal.shape = SignalShape::Smooth;
        port.mode = PortMode::Plane;            // у плоской волны отсечки нет
        view->setPort(port, m_p);
        QVERIFY(!view->guide().valid());
    }

    // Поля импульса: число в поле — то, что видно на графике; непоправленное tau не округляется.
    void pulseFields()
    {
        m_p.freqs = {10.0};
        Port port;
        port.active = true;
        port.from = 0;
        port.to = 20;
        port.signal.shape = SignalShape::Gaussian;
        port.signal.center = 1.23456789;
        port.signal.duration = 0.3000012345;
        port.signal.wave.kind = Waveform::GaussVideo;
        port.signal.wave.width = 0.1000012345;
        {
            PortDialog dialog(port, m_p);
            auto *length = dialog.findChild<QDoubleSpinBox *>(QStringLiteral("signalDuration"));
            QVERIFY(length);
            QVERIFY(std::fabs(length->value() - 0.4995) < 1e-3);    // ширина на половине высоты
            QCOMPARE(dialog.port().signal.duration, port.signal.duration);
            QCOMPARE(dialog.port().signal.center, port.signal.center);
            QCOMPARE(dialog.port().signal.wave.width, port.signal.wave.width);
            length->setValue(0.6);
            QVERIFY(std::fabs(dialog.port().signal.duration * kHalfHeight - 0.6) < 1e-9);
        }
        port.signal.shape = SignalShape::Smooth;
        port.signal.center = 0.7;
        port.signal.duration = 1;
        PortDialog dialog(port, m_p);
        auto *start = dialog.findChild<QDoubleSpinBox *>(QStringLiteral("signalCenter"));
        auto *length = dialog.findChild<QDoubleSpinBox *>(QStringLiteral("signalDuration"));
        QVERIFY(std::fabs(start->value() - 0.2) < 1e-9 && std::fabs(length->value() - 1) < 1e-9);
        start->setValue(0);
        length->setValue(0.8);
        const QString shots = qEnvironmentVariable("TMC_SHOTS");
        for (const bool file : {false, true}) {
            port.signal.source = file ? SignalSource::File : SignalSource::Formula;
            port.signal.wave.kind = Waveform::Smooth;
            port.signal.wave.duration = 1;
            for (const SignalShape shape : {SignalShape::Smooth, SignalShape::Gaussian}) {
                port.signal.shape = shape;
                if (file && shape == SignalShape::Gaussian)
                    port.signal.wave.kind = Waveform::GaussVideo;
                PortDialog view(port, m_p);
                view.show();
                QVERIFY(QTest::qWaitForWindowExposed(&view));
                const QPixmap shot = view.grab();
                QVERIFY(!shot.isNull());
                if (!shots.isEmpty())
                    shot.save(shots + QStringLiteral("/port_%1_%2.png").arg(file).arg(int(shape)));
            }
        }
        const Signal s = dialog.port().signal;
        QCOMPARE(int(s.shape), int(SignalShape::Smooth));
        QVERIFY(std::fabs(s.center - 0.4) < 1e-9 && std::fabs(s.duration - 0.8) < 1e-9);
    }
};

QTEST_MAIN(TstTplCanvas)
#include "tst_tplcanvas.moc"
