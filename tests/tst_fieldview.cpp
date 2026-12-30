/// @file tst_fieldview.cpp
/// @brief Проверки FieldView: циклическая шкала фазы, единицы угла, обновление во время расчёта.
///
/// Цвет проверяется по готовой картинке окна, поэтому вместе с программой проверяется и шейдер.
/// @see https://www.tamic.ru/docs/code/fieldview.html#palettes
#include "differencedocument.h"
#include "maximumdocument.h"
#include "fieldcurves.h"
#include "fieldpane.h"
#include "palette.h"
#include "kernellink.h"
#include "mainwindow.h"
#include "colorscaledialog.h"
#include "startup.h"
#include "i18n/tmci18n.h"

#include <QAction>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QMdiSubWindow>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QMenu>
#include <QRegularExpression>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSettings>
#include <QToolBar>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

#include <atomic>
#include <cmath>
#include <memory>
#include <functional>
#include <thread>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <tmc_fileflag.h>
#endif

using namespace fieldview;

namespace {

constexpr int kNx = 41;   ///< Узлов по X в пробном поле.
constexpr int kNy = 21;   ///< Узлов по Y в пробном поле.

/// @brief Записывает файл поля так, как его пишет ядро.
/// @param[in] path   путь к файлу
/// @param[in] nT     номер такта в заголовке
/// @param[in] value  значение узла (j, i)
/// @param[in] time   время такта, с
/// @param[in] nx     узлов по X
/// @return `true` — файл записан.
bool writeField(const QString &path, int nT, const std::function<double(int, int)> &value, double time = 1e-9, int nx = kNx)
{
    QByteArray b = "#TMC_GraphicsOutputFieldFile FormVer2.0 2000 \r\n#TMCGROFLD_nT " + QByteArray::number(nT)
        + "\r\n#TMCGROFLD_Time " + QByteArray::number(time) + "\r\n#TMCGROFLD_Delta 0.001\r\n#TMCGROFLD_Xmin 0\r\n#TMCGROFLD_Ymin 0\r\n"
          "#TMCGROFLD_Accuracy 8\r\n#TMCGROFLD_LongUnit mm 0.001\r\n#TMCGROFLD_TimeUnit ns 1e-09\r\n#TMCGROFLD_nX "
        + QByteArray::number(nx) + "\r\n#TMCGROFLD_nY " + QByteArray::number(kNy);
    for (int i = 0; i < kNy; ++i) {
        b += "\r\n";
        for (int j = 0; j < nx; ++j) {
            const double v = value(j, i);
            b.append(reinterpret_cast<const char *>(&v), sizeof v);
        }
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(b) != b.size())
        return false;
    f.close();
#ifdef Q_OS_WIN
    // Снятый ARCHIVE — знак «записан новый кадр», ядро ставит его так же.
    return SetFileAttributesW(reinterpret_cast<const wchar_t *>(path.utf16()), FILE_ATTRIBUTE_NORMAL);
#else
    return tmc_fileflag::set(QFile::encodeName(path).constData(), false);
#endif
}

/// @brief Записывает файл топологии ядра H (`plasma` — X) со списком датчиков или без него.
bool writeTopology(const QString &path, const QByteArray &sensors, bool plasma = false)
{
    QByteArray b = "#TMC_TopologyOutputFile FormVer2.0 2000\r\n#BlockListBegin\r\n#BlockListEnd\r\n"
                   "#TMCGROFLD_nT 1\r\n#TMCGROFLD_Time 1e-9\r\n#TMCGROFLD_Delta 0.001\r\n#TMCGROFLD_Xmin 0\r\n#TMCGROFLD_Ymin 0\r\n#TMCGROFLD_nX "
        + QByteArray::number(kNx) + "\r\n#TMCGROFLD_nY " + QByteArray::number(kNy);
    for (int g = 0; g < (plasma ? 4 : 1); ++g)
        for (int i = 0; i < kNy; ++i) {
            b += "\r\n";
            for (int j = 0; j < kNx; ++j) {
                const double v = g + 1;
                b.append(reinterpret_cast<const char *>(&v), sizeof v);
            }
        }
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(b + sensors) > 0;
}

/// @brief Наибольшее расхождение каналов двух цветов.
/// @param[in] a,b  цвета
/// @return 0 … 255.
int distance(const QColor &a, const QColor &b)
{
    return std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())});
}

} // namespace

/// @brief Проверки FieldView.
class TestFieldView : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;      ///< Папка пробных файлов.
    MainWindow *m_w = nullptr;   ///< Окно программы.

    /// @brief Открывает файл и ставит плоский вид сверху без каркаса и надписей.
    /// @param[in] name  имя файла в папке пробных файлов
    /// @return Окно документа.
    FieldPane *open(const QString &name)
    {
        FieldPane *p = m_w->openFile(m_dir.filePath(name));
        ViewSettings s = ViewSettings::defaults();
        s.field.dim3d = s.field.line = false;
        s.camera.angleX = s.camera.angleY = s.camera.angleZ = 0.0;
        p->applySettings(s);
        return p;
    }
    /// @brief Цвета середины картинки вдоль строки.
    /// @param[in] p  окно документа
    /// @return Цвета точек средней трети ширины.
    static QVector<QColor> middleRow(FieldPane *p)
    {
        const QImage img = p->grabImage();
        QVector<QColor> out;
        for (int x = img.width() / 3; x < img.width() * 2 / 3; ++x)
            out << img.pixelColor(x, img.height() / 2);
        return out;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
        m_w = new MainWindow;
        m_w->resize(1000, 700);
        m_w->show();
        // Слева +179°, справа -179°: настоящая разность 2°.
        QVERIFY(writeField(m_dir.filePath("edge.FAZ"), 1, [](int j, int) { return j <= kNx / 2 ? 179.0 : -179.0; }));
        QVERIFY(writeField(m_dir.filePath("rad.FAZ"), 1, [](int j, int) { return (j - 20) * M_PI / 20; }));
        QVERIFY(writeField(m_dir.filePath("turns.FAZ"), 1, [](int j, int) { return j < 20 ? 30.0 : 750.0; }));
        QVERIFY(writeField(m_dir.filePath("wave.ex"), 1, [](int j, int) { return std::sin(j * 0.3); }));
    }
    void cleanupTestCase() { delete m_w; }

    void paletteIsClosed()
    {
        QCOMPARE(cyclicColor(0.0), cyclicColor(1.0));
        const QImage img = cyclicImage(256);
        QCOMPARE(img.pixelColor(0, 0), img.pixelColor(255, 0));
        // Шкала без скачков и без двух одинаковых четвертей.
        for (int x = 1; x < 256; ++x)
            QVERIFY(distance(img.pixelColor(x, 0), img.pixelColor(x - 1, 0)) < 12);
        for (int a = 0; a < 4; ++a)
            for (int b = a + 1; b < 4; ++b)
                QVERIFY(distance(cyclicColor(a / 4.0), cyclicColor(b / 4.0)) > 60);
    }

    void offByDefault()
    {
        FieldPane *p = open("edge.FAZ");
        QVERIFY(!p->settings().field.phaseCyclic);
        QCOMPARE(p->phasePeriod(), 0.0);
        QCOMPARE(p->fieldZMax(), 179.0);
    }

    void noFalseBoundary_data()
    {
        QTest::addColumn<bool>("smooth");
        QTest::newRow("smooth") << true;
        QTest::newRow("levels") << false;
    }
    void noFalseBoundary()
    {
        QFETCH(bool, smooth);
        FieldPane *p = open("edge.FAZ");
        p->settings().field.smooth = smooth;
        p->reread();
        const QVector<QColor> plain = middleRow(p);
        QVERIFY2(plain.size() > 50, "картинка окна не получена");
        int jump = 0;
        for (const QColor &c : plain)
            jump = std::max(jump, distance(c, plain.first()));
        QVERIFY2(jump > 60, "обычная шкала обязана показать границу, иначе проверка ничего не проверяет");

        p->toggle(p->settings().field.phaseCyclic);
        QCOMPARE(p->phasePeriod(), 360.0);
        const QVector<QColor> cyc = middleRow(p);
        jump = 0;
        for (const QColor &c : cyc)
            jump = std::max(jump, distance(c, cyc.first()));
        QVERIFY2(jump < 40, qPrintable(QString("скачок цвета %1").arg(jump)));
    }

    void unitsAndLimits()
    {
        FieldPane *p = open("rad.FAZ");
        p->toggle(p->settings().field.phaseCyclic);
        QCOMPARE(p->phasePeriod(), 2 * M_PI);
        QCOMPARE(p->fieldZMin(), -M_PI);
        ViewSettings s = p->settings();
        s.field.phaseUnits = 1;
        p->applySettings(s);
        QCOMPARE(p->fieldZMax(), 180.0);
    }

    void extraTurnsAreRemoved()
    {
        FieldPane *p = open("turns.FAZ");
        p->toggle(p->settings().field.phaseCyclic);
        const QVector<QColor> row = middleRow(p);
        QVERIFY(row.size() > 50);
        QVERIFY(distance(row.first(), row.last()) < 6);   // 30° и 750° = 30° + 2 оборота
    }

    void onlyForPhaseFiles()
    {
        FieldPane *p = open("wave.ex");
        QVERIFY(!p->isPhaseFile());
        const double top = p->fieldZMax();
        p->toggle(p->settings().field.phaseCyclic);
        QCOMPARE(p->phasePeriod(), 0.0);
        QCOMPARE(p->fieldZMax(), top);
    }

    void menuAndSettings()
    {
        FieldPane *p = open("edge.FAZ");
        QAction *a = m_w->action("ID_FIELD_PHASE");
        QVERIFY(a && a->isEnabled());
        a->trigger();
        QVERIFY(p->settings().field.phaseCyclic);
        QVERIFY(ViewSettings::load().field.phaseCyclic);
        m_w->action("ID_FIELD_PHASE_RAD")->trigger();
        QCOMPARE(ViewSettings::load().field.phaseUnits, 2);
        open("wave.ex");
        QTRY_VERIFY(!a->isEnabled());
    }

    void followsCalculation()
    {
        QVERIFY(writeField(m_dir.filePath("live.FAZ"), 1, [](int, int) { return 10.0; }));
        FieldPane *p = open("live.FAZ");
        p->toggle(p->settings().field.phaseCyclic);
        const QVector<QColor> before = middleRow(p);
        QTest::qWait(60);
        QVERIFY(writeField(m_dir.filePath("live.FAZ"), 2, [](int, int) { return 120.0; }));
        QTRY_VERIFY_WITH_TIMEOUT(distance(middleRow(p).first(), before.first()) > 40, 5000);
        QCOMPARE(p->phasePeriod(), 360.0);
    }

    /// @brief Сведения поверх сцены — на языке интерфейса и меняются вместе с ним.
    void overlayFollowsLanguage()
    {
        FieldPane *p = open("edge.FAZ");
        const QRegularExpression russian("[А-Яа-яЁё]");
        p->rebuildAll();
        QVERIFY(!p->infoLines().isEmpty());
        QVERIFY2(!p->infoLines().join(' ').contains(russian), qPrintable(p->infoLines().join(" | ")));
        QMenu *language = nullptr;
        for (QMenu *m : m_w->findChildren<QMenu *>())
            if (m->title().startsWith("Language"))
                language = m;
        QVERIFY(language);
        language->actions().at(1)->trigger();   // русский
        QTRY_COMPARE(p->infoLines().last(), QString::fromUtf8("топология: нет файла топологии edge.tt"));
        language->actions().at(2)->trigger();   // английский
        QTRY_COMPARE(p->infoLines().last(), QString("topology: no topology file edge.tt"));
    }

    /// @brief Сине-зелёно-красная шкала: ноль знакопеременного поля зелёный, неотрицательное поле — от нуля.
    void rainbowScale()
    {
        const QColor expected[] = {QColor(0, 0, 255), QColor(0, 255, 255), QColor(0, 255, 0), QColor(255, 255, 0), QColor(255, 0, 0)};
        for (int k = 0; k < 5; ++k)
            QCOMPARE(scaleColor(ScaleKind::Rainbow, k / 4.0, Colors20()).rgb(), expected[k].rgb());
        QVERIFY(distance(scaleColor(ScaleKind::Rainbow, 0.125, Colors20()), QColor(0, 128, 255)) <= 1);
        QVERIFY(writeField(m_dir.filePath("lopsided.ex"), 1, [](int j, int) { return j < kNx / 2 ? 0.0 : j == kNx - 1 ? -1.0 : 4.0; }));
        FieldPane *p = open("lopsided.ex");
        m_w->action("ID_FIELD_SCALE_RAINBOW")->trigger();
        QCOMPARE(ViewSettings::load().field.scale, ScaleKind::Rainbow);
        QCOMPARE(p->fieldZMin(), -4.0);
        QCOMPARE(p->fieldZMax(), 4.0);
        const QVector<QColor> row = middleRow(p);
        QVERIFY(row.size() > 50);
        QVERIFY2(distance(row.first(), QColor(0, 255, 0)) < 40, qPrintable(row.first().name()));
        QVERIFY2(distance(row.last(), QColor(255, 0, 0)) < 40, qPrintable(row.last().name()));
        p->toggle(p->settings().field.modulus);   // модуль: синий — ноль
        QVERIFY2(distance(middleRow(p).first(), QColor(0, 0, 255)) < 40, qPrintable(middleRow(p).first().name()));
        QVERIFY(writeField(m_dir.filePath("positive.AMP"), 1, [](int j, int) { return double(j); }));
        p = open("positive.AMP");
        m_w->action("ID_FIELD_SCALE_RAINBOW")->trigger();
        QCOMPARE(p->fieldZMin(), 0.0);
        QCOMPARE(p->fieldZMax(), 40.0);
    }

    /// @brief Шкала общего списка: двойной щелчок по полосе, выбор меняет поле сразу, пределы, запоминание, отмена.
    void scaleProperties()
    {
        FieldPane *p = open("wave.ex");
        const QRectF bar = p->scaleRect(true);
        QVERIFY(bar.isValid());
        const QVector<QColor> before = middleRow(p);
        QTest::mouseDClick(p->view(), Qt::LeftButton, Qt::NoModifier, bar.center().toPoint());
        auto *d = m_w->findChild<ColorScaleDialog *>();
        QVERIFY(d && d->isVisible());
        auto *list = d->findChild<QListWidget *>("scales");
        const auto choose = [list](const QString &id) {
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toString() == id)
                    list->setCurrentRow(i);
        };
        choose("hfss");
        QCOMPARE(p->settings().field.scale, ScaleKind::Named);
        QCOMPARE(p->settings().field.levels, 16);
        QVERIFY(!p->settings().field.smooth);
        QSet<QRgb> colors;
        for (int i = 0; i <= 1000; ++i)
            colors << p->fieldColor(i / 1000.0).rgb();
        QCOMPARE(colors.size(), 16);
        // Картинка — из цветов самой шкалы.
        int own = 0;
        const QVector<QColor> row = middleRow(p);
        for (const QColor &c : row)
            for (const QRgb k : colors)
                if (distance(c, QColor(k)) <= 3) {
                    ++own;
                    break;
                }
        QVERIFY2(own > row.size() * 8 / 10, qPrintable(QStringLiteral("%1 / %2").arg(own).arg(row.size())));
        choose("bwr");
        QCOMPARE(p->fieldZMin(), -p->fieldZMax());      // ноль — середина шкалы
        d->findChild<QCheckBox *>("automatic")->click();
        auto *hi = d->findChild<QLineEdit *>("hi");
        hi->setText("0.5");
        Q_EMIT hi->editingFinished();
        QCOMPARE(p->fieldZMax(), 0.5);
        const ViewSettings saved = ViewSettings::load();
        QCOMPARE(saved.field.named, QString("bwr"));
        QCOMPARE(saved.field.zMax, 0.5);
        d->reject();
        QCOMPARE(p->settings().field.scale, ScaleKind::Auto);
        QVERIFY(p->settings().field.zAuto && p->settings().field.smooth);
        QCOMPARE(middleRow(p), before);
        QTRY_VERIFY(!m_w->findChild<ColorScaleDialog *>());
    }

    /// @brief Файл фазы: шкала фазы включает циклический показ, обычная — выключает.
    void phaseScale()
    {
        FieldPane *p = open("edge.FAZ");
        Q_EMIT p->scaleRequested(true, false, QPoint());
        auto *d = m_w->findChild<ColorScaleDialog *>();
        QVERIFY(d);
        auto *list = d->findChild<QListWidget *>("scales");
        const auto choose = [list](const QString &id) {
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toString() == id)
                    list->setCurrentRow(i);
        };
        choose("phase-gbwr");
        QVERIFY(p->phaseShown());
        for (const QColor &c : middleRow(p))    // +179 и -179 градусов — почти один цвет
            QVERIFY2(c.green() > 200 && c.red() < 40 && c.blue() < 40, qPrintable(c.name()));
        QCOMPARE(ViewSettings::load().field.phase.id, QString("phase-gbwr"));
        choose("cst");
        QVERIFY(!p->phaseShown());
        d->reject();
        QTRY_VERIFY(!m_w->findChild<ColorScaleDialog *>());
    }

    /// @brief Полный экран: видно только поле; выход возвращает панели, и закрытие в этом режиме их не теряет.
    void fullScreen()
    {
        FieldPane *p = open("wave.ex");
        auto *sub = qobject_cast<QMdiSubWindow *>(p->parentWidget());
        sub->showNormal();
        QToolBar *bar = m_w->findChild<QToolBar *>("mainToolBar");
        const QSize before = m_w->size();
        m_w->action("ID_VIEW_FULLSCREEN")->trigger();
        QTRY_VERIFY(m_w->isFullScreen());
        QTRY_COMPARE(p->height(), m_w->height());
        QCOMPARE(p->width(), m_w->width());
        QVERIFY(!bar->isVisible());
        QVERIFY(!m_w->statusBar()->isVisible());
        QVERIFY(m_w->findChild<QLabel *>("fullScreenHint")->isVisible());
        QTest::keyClick(m_w, Qt::Key_Escape);
        QTRY_VERIFY(!m_w->isFullScreen());
        QTRY_COMPARE(m_w->size(), before);
        QVERIFY(bar->isVisible());
        QVERIFY(m_w->statusBar()->isVisible());
        QVERIFY(m_w->menuBar()->height() > 5);
        QVERIFY(!sub->isMaximized());
        QVERIFY(!m_w->action("ID_VIEW_FULLSCREEN")->isChecked());

        {
            MainWindow w;
            w.show();
            w.openFile(m_dir.filePath("wave.ex"));
            w.action("ID_VIEW_FULLSCREEN")->trigger();
            QTRY_VERIFY(w.isFullScreen());
            w.close();
        }
        MainWindow next;
        next.show();
        QVERIFY(!next.isFullScreen());
        QVERIFY(next.findChild<QToolBar *>("mainToolBar")->isVisible());
    }

    /// @brief Рядом с неразвёрнутым окном поле открывается в окне обычного размера, а не в пустой рамке.
    void opensBesideNormalWindow()
    {
        qobject_cast<QMdiSubWindow *>(open("wave.ex")->parentWidget())->showNormal();
        QVERIFY(writeField(m_dir.filePath("beside.ex"), 1, [](int j, int) { return double(j); }));
        FieldPane *p = open("beside.ex");
        QVERIFY2(p->width() >= 400 && p->height() >= 300, qPrintable(QString("%1x%2").arg(p->width()).arg(p->height())));
    }

    /// @brief Профиль: значения узлов, координаты, ход за тактами расчёта, линия на поле.
    void profileAlongLine()
    {
        const auto value = [](int j, int i) { return 0.1 * j + 1e-9 * j + i; };
        QVERIFY(writeField(m_dir.filePath("line.ex"), 1, value));
        FieldPane *p = open("line.ex");
        const QImage clean = p->grabImage();
        QVERIFY(!clean.isNull());
        m_w->action("ID_FIELD_PROFILE")->trigger();
        auto *w = p->findChild<LineProfileWindow *>();
        QVERIFY(w && w->isVisible());
        m_w->action("ID_FIELD_PROFILE")->trigger();
        QCOMPARE(p->findChildren<LineProfileWindow *>().size(), 1);
        QVERIFY2(p->grabImage() != clean, "линия не нарисована");
        PlotSeries s = w->plot()->series().last();
        QCOMPARE(int(s.x.size()), kNx);
        for (int j = 0; j < kNx; ++j) {
            QCOMPARE(s.x[size_t(j)], double(j));   // мм
            QCOMPARE(s.y[size_t(j)], value(j, 10));
        }
        w->findChild<QPushButton *>("alongY")->click();
        s = w->plot()->series().last();
        QCOMPARE(int(s.y.size()), kNy);
        QCOMPARE(s.y.back(), value(20, 20));
        w->findChild<QDoubleSpinBox *>("x1")->setValue(17);
        QCOMPARE(p->lineStart().j, 17);
        QCOMPARE(w->plot()->series().last().x.back(), std::hypot(3.0, 20.0));

        // Оставленная кривая и новый такт от ядра; масштаб помнит прежний размах.
        w->findChild<QPushButton *>("alongX")->click();
        w->findChild<QPushButton *>("keep")->click();
        QTest::qWait(60);
        QVERIFY(writeField(m_dir.filePath("line.ex"), 2, [](int, int) { return 2.0; }, 2e-9));
        QTRY_COMPARE(p->frameCount(), 2);
        QTRY_COMPARE(w->plot()->series().last().y.front(), 2.0);
        QCOMPARE(w->plot()->series().size(), 2);
        QCOMPARE(w->plot()->series().first().y.front(), value(0, 10));
        w->findChild<QPushButton *>("clear")->click();
        QCOMPARE(w->plot()->series().size(), 1);
        const QRectF shown = w->plot()->range();
        QVERIFY(std::min(shown.top(), shown.bottom()) <= 2.0);
        QVERIFY(std::max(shown.top(), shown.bottom()) >= value(40, 10));

        // На рельефе линия идёт по полю показанного такта.
        const ViewSettings flat = p->settings();
        ViewSettings relief = flat;
        relief.field.dim3d = true;
        relief.camera.angleX = -55;
        p->applySettings(relief);
        p->setFrame(0);
        const QImage stepped = p->grabImage();
        p->rebuildAll();
        QCOMPARE(stepped, p->grabImage());
        p->applySettings(flat);
        p->setFrame(1);

        // Ctrl с левой кнопкой проводит линию, сцена при этом не поворачивается.
        const QPoint c = p->view()->rect().center();
        const double angle = p->settings().camera.angleZ;
        QTest::mousePress(p->view(), Qt::LeftButton, Qt::ControlModifier, c - QPoint(60, 0));
        QTest::mouseMove(p->view(), c + QPoint(60, 0));
        QTest::mouseRelease(p->view(), Qt::LeftButton, Qt::ControlModifier, c + QPoint(60, 0));
        QCOMPARE(p->settings().camera.angleZ, angle);
        QCOMPARE(p->lineStart().i, p->lineEnd().i);
        QVERIFY(p->lineStart().j > 0 && p->lineStart().j < 20 && p->lineEnd().j > 20 && p->lineEnd().j < 40);
        w->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        p->setFrame(0);
        const auto middle = [](const QImage &img) { return img.copy(0, img.height() / 2 - 40, img.width(), 80); };
        QCOMPARE(middle(p->grabImage()), middle(clean));   // сверху — сведения, в них теперь и число тактов
    }

    /// @brief Другой расчёт в том же файле сменил сетку: окна графиков открыты и показывают её.
    void curvesSurviveNewGrid()
    {
        QVERIFY(writeField(m_dir.filePath("regrid.ex"), 1, [](int j, int) { return double(j); }));
        FieldPane *p = open("regrid.ex");
        m_w->action("ID_FIELD_PROFILE")->trigger();
        m_w->action("ID_FIELD_SIGNAL")->trigger();
        auto *line = p->findChild<LineProfileWindow *>();
        auto *signal = p->findChild<PointSignalWindow *>();
        p->setProbeNode({40, 3});
        QTest::qWait(60);
        QVERIFY(writeField(m_dir.filePath("regrid.ex"), 1, [](int j, int) { return 7.0 + j; }, 1e-9, 21));
        QTRY_COMPARE(p->document()->nX(), 21);
        QTRY_COMPARE(line->plot()->series().last().y.back(), 27.0);
        QCOMPARE(line->findChild<QDoubleSpinBox *>("x2")->maximum(), 20.0);
        QCOMPARE(p->probeNode(), (GridNode{19, 3}));   // метка точки не ставится на край
        QCOMPARE(signal->plot()->series().first().y.back(), 26.0);
    }

    /// @brief Показ точки сохранён с прошлого запуска: точка — в середине поля, а не в его углу.
    void rememberedProbeIsInTheMiddle()
    {
        QVERIFY(writeField(m_dir.filePath("probe.ex"), 1, [](int j, int) { return double(j); }));
        FieldPane *p = open("probe.ex");
        ViewSettings s = p->settings();
        s.probe = true;
        s.probeX = s.probeY = 0;
        p->applySettings(s);
        QCOMPARE(p->probeNode(), (GridNode{20, 10}));
    }

    /// @brief Сигнал в точке: такты расчёта по мере прихода, отметка такта, новый расчёт в том же файле, серия с диска.
    void signalAtPoint()
    {
        const auto tact = [this](int n, double shift = 0) {
            QTest::qWait(60);
            return writeField(m_dir.filePath("signal.ex"), n, [n, shift](int j, int i) { return n * 100 + j + 0.5 * i + shift; }, n * 1e-9);
        };
        QVERIFY(tact(1));
        FieldPane *p = open("signal.ex");
        m_w->action("ID_FIELD_SIGNAL")->trigger();
        auto *w = p->findChild<PointSignalWindow *>();
        QVERIFY(w && w->isVisible());
        QVERIFY(p->settings().probe);
        QVERIFY(w->note().contains("only one frame"));
        for (int n = 2; n <= 4; ++n) {
            QVERIFY(tact(n));
            QTRY_COMPARE(p->frameCount(), n);
        }
        p->setProbeNode({7, 4});
        QList<PlotSeries> s = w->plot()->series();
        QCOMPARE(s.size(), 2);
        QCOMPARE(int(s[0].x.size()), 4);
        for (int n = 1; n <= 4; ++n) {
            QCOMPARE(s[0].x[size_t(n - 1)], double(n));   // нс
            QCOMPARE(s[0].y[size_t(n - 1)], n * 100 + 9.0);
        }
        p->setFrame(1);
        s = w->plot()->series();
        QVERIFY(s[1].dots);
        QCOMPARE(s[1].x[0], 2.0);
        QCOMPARE(s[1].y[0], 209.0);

        w->findChild<QPushButton *>("keep")->click();
        w->findChild<QDoubleSpinBox *>("x")->setValue(30);
        QCOMPARE(p->probeNode().j, 30);
        s = w->plot()->series();
        QCOMPARE(s.size(), 3);
        QCOMPARE(s[0].y[0], 109.0);
        QCOMPARE(s[1].y[0], 132.0);
        QVERIFY(s[0].color != s[1].color);

        // Серия на диске: читается по одному числу, результат тот же.
        QString error;
        const QString series = m_dir.filePath("signal.ex.frames");
        QVERIFY(p->document()->saveSeries(series, &error));
        FieldDocument onDisk;
        QVERIFY(onDisk.open(series));
        const size_t node = 4 * kNx + 7;
        QCOMPARE(onDisk.nodeHistory(node), p->document()->nodeHistory(node));
        QCOMPARE(onDisk.nodeHistory(size_t(kNx) * kNy - 1).back(), 400 + 40 + 10.0);

        // Расчёт запущен снова: на графике только он.
        QVERIFY(tact(1, 0.25));
        QTRY_COMPARE(p->frameCount(), 5);
        s = w->plot()->series();
        QCOMPARE(int(s[1].x.size()), 1);
        QCOMPARE(s[1].y[0], 132.25);
        QCOMPARE(s.size(), 2);      // показан такт прежнего расчёта: отмечать нечего
        p->setFrame(4);
        s = w->plot()->series();
        QCOMPARE(s.size(), 3);
        QCOMPARE(s[2].x[0], 1.0);   // отметка — на такте нового расчёта
        QVERIFY(w->note().contains("previous one in memory: 4"));
    }

    /// @brief Контраст и пределы, выставленные для волны, не переходят на амплитуду и фазу.
    void amplitudeAndPhaseKeepTheirOwnRange()
    {
        const auto wave = [](int j, int) { return 4 * std::sin(j * 0.9); };
        QVERIFY(writeField(m_dir.filePath("own.ex"), 1, wave));
        QVERIFY(writeField(m_dir.filePath("own.AMP"), 1, [&](int j, int i) { return std::fabs(wave(j, i)); }));
        QVERIFY(writeField(m_dir.filePath("own.FAZ"), 1, [](int j, int) { return std::fmod(j * 25.0, 360) - 180; }));
        const auto set = [this](const char *name, double gain, bool automatic) {
            FieldPane *p = m_w->openFile(m_dir.filePath(QLatin1String(name)));
            ViewSettings s = p->settings();
            s.field.gain = gain;
            s.field.zAuto = automatic;
            if (!automatic)
                s.field.zMin = -(s.field.zMax = 0.25);
            p->applySettings(s);
            return p;
        };
        const auto fresh = [this](const char *name) {
            const ViewSettings s = ViewSettings::load(ViewSettings::kindOf(QLatin1String(name)));
            return m_w->openFile(m_dir.filePath(QLatin1String(name)), &s);
        };
        set("own.ex", 10, true);
        FieldPane *amp = fresh("own.AMP"), *faz = fresh("own.FAZ");
        QVERIFY(std::fabs(amp->fieldZMax() - 4) < 0.05);        // шкала доходит до пика
        QCOMPARE(amp->settings().field.gain, 1.0);
        QCOMPARE(faz->fieldZMax(), 180.0);
        set("own.ex", 10, false);
        QVERIFY(ViewSettings::load(FieldKind::Amplitude).field.zAuto && ViewSettings::load(FieldKind::Phase).field.zAuto);
        // Обратно: изменённое у амплитуды запоминается для амплитуды, волна остаётся со своим.
        set("own.AMP", 3, true);
        QCOMPARE(ViewSettings::load(FieldKind::Amplitude).field.gain, 3.0);
        QCOMPARE(ViewSettings::load().field.gain, 10.0);
        QVERIFY(!ViewSettings::load().field.zAuto);
        QCOMPARE(ViewSettings::load().field.zMax, 0.25);
        // Фазе контраст не нужен: шкала — весь оборот.
        QCOMPARE(set("own.FAZ", 10, true)->fieldZMax(), 180.0);
        set("own.ex", 1, true);
        set("own.AMP", 1, true);
    }

    /// @brief Контраст и узкие ручные пределы красят сильнее, но волну по высоте не срезают.
    void contrastKeepsThePeaks()
    {
        QVERIFY(writeField(m_dir.filePath("wave.ex"), 3, [](int j, int) { return 4 * std::sin(j * 0.9); }));
        FieldPane *p = open("wave.ex");
        const auto heights = [p]() {
            QVector<double> h;
            for (float v : p->document()->frame(p->frame())->values)
                h << v * p->fieldLayer().hk + p->fieldLayer().hoff;
            return h;
        };
        const auto check = [&](const char *what) {
            QVector<double> h = heights();
            std::sort(h.begin(), h.end());
            QVERIFY2(h.first() >= -1.0001 && h.last() <= 1.0001, what);
            // Верхушка не плоская: следующее значение ниже пика.
            const auto below = std::find_if(h.crbegin(), h.crend(), [&](double v) { return v < h.last() - 1e-4; });
            QVERIFY2(below != h.crend() && *below > 0, what);
        };
        ViewSettings s = p->settings();
        s.field.gain = 1;
        p->applySettings(s);
        const float k = p->fieldLayer().k;
        QCOMPARE(p->fieldLayer().hk, k);            // без контраста высота и цвет идут по одной шкале
        s.field.gain = 10;
        p->applySettings(s);
        QVERIFY(std::fabs(p->fieldLayer().k / k - 10) < 1e-3);
        check("contrast 10");
        QCOMPARE(p->fieldLayer().hk, k);            // высота от контраста не зависит
        QVERIFY(std::fabs(p->reliefTop() / p->fieldZMax() - 10) < 1e-3);
        // Ручные пределы уже поля: цвет по ним, волна целиком.
        s.field.gain = 1;
        s.field.zAuto = false;
        s.field.zMin = -0.5;
        s.field.zMax = 0.5;
        p->applySettings(s);
        QCOMPARE(p->fieldZMax(), 0.5);
        check("manual limits");
    }

    /// @brief Разность: значения, шкала, сведения, топология и ход за расчётом.
    void differenceOfCalculations()
    {
        const auto a = [](int j, int i) { return std::sin(j * 0.3) + i; };
        QVERIFY(writeField(m_dir.filePath("first.ex"), 5, a));
        QVERIFY(writeField(m_dir.filePath("second.ex"), 5, [&a](int j, int i) { return a(j, i) - 1e-9 * (j - 10); }));
        FieldPane *pa = open("first.ex");
        ViewSettings strong = pa->settings();
        strong.field.gain = 5;
        pa->applySettings(strong);
        FieldPane *d = m_w->openDifference(pa, m_dir.filePath("second.ex"));
        QVERIFY(d != pa && d->document()->isDifference());
        QCOMPARE(d->frameCount(), 1);
        // float потерял бы разность целиком: значения порядка 20, разность — 1e-8.
        QVERIFY(std::fabs(d->document()->frame(0)->values[40] - 3e-8f) < 1e-14f);
        QCOMPARE(d->settings().field.gain, 1.0);
        QVERIFY(std::fabs(d->fieldZMax() - 3e-8) < 1e-13);
        QVERIFY2(d->infoLines().join('|').contains("max |A − B| = 3e-08"), qPrintable(d->infoLines().join('|')));
        QVERIFY(d->infoLines().join('|').contains("of max |A|"));
        QCOMPARE(d->title(), QString::fromUtf8("first.ex − second.ex"));
        QCOMPARE(d->valueName(), QString::fromUtf8("ΔE"));
        QCOMPARE(QFileInfo(d->document()->topologyPath()).fileName(), QString("first.tt"));
        QCOMPARE(m_w->openDifference(pa, m_dir.filePath("second.ex")), d);
        QVERIFY(!m_w->action("ID_FILE_DIFFERENCE")->isEnabled());

        // У файла второго расчёта один читатель: окно файла берёт документ разности.
        FieldPane *pb = m_w->openFile(m_dir.filePath("second.ex"));
        QVERIFY(pb != d);
        QCOMPARE(pb->document(), std::dynamic_pointer_cast<DifferenceDocument>(d->document())->second());

        // Новый такт: у одного файла пары ещё нет, у обоих — есть.
        QTest::qWait(60);
        QVERIFY(writeField(m_dir.filePath("first.ex"), 6, a, 2e-9));
        QTRY_COMPARE(pa->frameCount(), 2);
        QCOMPARE(d->frameCount(), 1);
        QSignalSpy arrived(d->document().get(), &FieldDocument::frameArrived);
        QVERIFY(writeField(m_dir.filePath("second.ex"), 6, [&a](int j, int i) { return a(j, i) + 2; }, 2e-9));
        QTRY_COMPARE(d->frameCount(), 2);
        QCOMPARE(arrived.size(), 1);
        QTRY_COMPARE(d->frame(), 1);
        QCOMPARE(d->document()->frame(1)->values[17], -2.0f);
        const std::vector<double> history = d->document()->nodeHistory(40);
        QCOMPARE(int(history.size()), 2);
        QCOMPARE(history[1], -2.0);
        QTRY_COMPARE(d->fieldZMin(), -2.0);

        // Серия с диска минус файл: точность файла, а не float.
        QString error;
        QVERIFY(pa->document()->saveSeries(m_dir.filePath("first.ex.frames"), &error));
        FieldPane *ps = open("first.ex.frames");
        FieldPane *ds = m_w->openDifference(ps, m_dir.filePath("first.ex"));
        QCOMPARE(ds->frameCount(), 2);
        QVERIFY(ds->document()->frame(1)->stats.maxAbs < 1e-5);

        // Окна графиков работают и для разности.
        m_w->openDifference(pa, m_dir.filePath("second.ex"));
        m_w->action("ID_FIELD_PROFILE")->trigger();
        QCOMPARE(d->findChild<LineProfileWindow *>()->plot()->series().last().y.front(), -2.0);
        m_w->action("ID_FIELD_SIGNAL")->trigger();
        QCOMPARE(int(d->findChild<PointSignalWindow *>()->plot()->series().first().y.size()), 2);
    }

    /// @brief Вычитать нечего — окно объясняет почему; окна графиков, открытые раньше, не мешают.
    void differenceIsExplained()
    {
        QVERIFY(writeField(m_dir.filePath("base.ex"), 3, [](int, int) { return 1.0; }));
        QVERIFY(writeField(m_dir.filePath("narrow.ex"), 3, [](int, int) { return 1.0; }, 1e-9, 31));
        QVERIFY(writeField(m_dir.filePath("late.ex"), 9, [](int, int) { return 1.0; }, 5e-9));
        FieldPane *p = open("base.ex");
        const auto reason = [&](const char *name) { return m_w->openDifference(p, m_dir.filePath(name))->document()->emptyReason(); };
        QVERIFY(reason("narrow.ex").contains("41×21 and 31×21"));
        QVERIFY(reason("late.ex").contains("No common frames"));
        QVERIFY(writeField(m_dir.filePath("kind.FAZ"), 3, [](int, int) { return 1.0; }));
        QVERIFY(reason("kind.FAZ").contains("same kind"));
        QVERIFY(writeField(m_dir.filePath("step.ex"), 3, [](int, int) { return 1.0; }, 2e-9));
        QVERIFY(reason("step.ex").contains("No common frames"));   // номер тот же, время другое
        QVERIFY(reason("absent.ex").contains("No data in file absent.ex"));
        QVERIFY(!m_w->action("ID_FIELD_PROFILE")->isEnabled());

        QVERIFY(writeField(m_dir.filePath("other.ex"), 3, [](int, int) { return 1.5; }));
        FieldPane *d = m_w->openDifference(p, m_dir.filePath("other.ex"));
        QCOMPARE(d->frameCount(), 1);
        m_w->action("ID_FIELD_PROFILE")->trigger();
        m_w->action("ID_FIELD_SIGNAL")->trigger();
        QTest::qWait(60);
        QVERIFY(writeField(m_dir.filePath("other.ex"), 3, [](int, int) { return 1.5; }, 1e-9, 31));
        QTRY_COMPARE(d->frameCount(), 0);
        QVERIFY(d->findChild<LineProfileWindow *>()->note().contains("could not be read"));
        QVERIFY(d->findChild<PointSignalWindow *>()->note().contains("no frames"));
    }

    /// @brief Шкала разности сразу учитывает все такты, в том числе ещё не показанные.
    void differenceRangeCoversAllFrames()
    {
        for (const char *name : {"strong", "zero"}) {
            const QString file = m_dir.filePath(QString(name) + ".ex");
            FieldDocument doc;
            for (int n = 1; n <= 3; ++n) {
                const double v = name[0] == 'z' ? 0.0 : n == 1 ? 5.0 : 1.0;
                QVERIFY(writeField(file, n, [v](int, int) { return v; }, n * 1e-9));
                if (n == 1)
                    QVERIFY(doc.open(file));
                else
                    doc.poll();
            }
            QCOMPARE(doc.frameCount(), 3);
            QString error;
            QVERIFY(doc.saveSeries(file + ".frames", &error));
        }
        FieldPane *d = m_w->openDifference(open("strong.ex.frames"), m_dir.filePath("zero.ex.frames"));
        QCOMPARE(d->frame(), 2);
        QTRY_COMPARE(d->fieldZMax(), 5.0);
    }

#ifdef Q_OS_WIN
    /// @brief Имя разности придумано: файл, который случайно так назван, остаётся нетронутым.
    void differenceLeavesNamesakeAlone()
    {
        QVERIFY(writeField(m_dir.filePath("n1.ex"), 1, [](int, int) { return 1.0; }));
        QVERIFY(writeField(m_dir.filePath("n2.ex"), 1, [](int, int) { return 2.0; }));
        const QString namesake = m_dir.filePath("n1_minus_n2.ex");
        QVERIFY(writeField(namesake, 1, [](int, int) { return 3.0; }));
        const auto *w = reinterpret_cast<const wchar_t *>(namesake.utf16());
        SetFileAttributesW(w, FILE_ATTRIBUTE_ARCHIVE);
        {
            auto a = std::make_shared<FieldDocument>(), b = std::make_shared<FieldDocument>();
            QVERIFY(a->open(m_dir.filePath("n1.ex")) && b->open(m_dir.filePath("n2.ex")));
            const DifferenceDocument d(a, b);
            QCOMPARE(QFileInfo(d.path()), QFileInfo(namesake));
        }
        QVERIFY(GetFileAttributesW(w) & FILE_ATTRIBUTE_ARCHIVE);
    }
#endif

    /// @brief Разность фаз — кратчайшая; единицы берутся у исходных файлов, а не по размаху разности.
    void differenceOfPhases()
    {
        QVERIFY(writeField(m_dir.filePath("other.FAZ"), 7, [](int j, int) { return j <= kNx / 2 ? -179.0 : 179.0; }, 9e-9));
        FieldPane *d = m_w->openDifference(open("edge.FAZ"), m_dir.filePath("other.FAZ"));
        QCOMPARE(d->frameCount(), 1);   // итоги расчётов сравниваются при любых номерах тактов
        QCOMPARE(d->document()->frame(0)->values.front(), -2.0f);
        QCOMPARE(d->document()->frame(0)->values[40], 2.0f);
        QVERIFY(d->isPhaseFile());
        QCOMPARE(d->phaseTurnInFile(), 360.0);
        QCOMPARE(d->valueName(), QString::fromUtf8("Δφ, °"));
        // В вычитаемом фаза мала: единицы видны только по уменьшаемому.
        QVERIFY(writeField(m_dir.filePath("large.FAZ"), 1, [](int, int) { return 100.0; }));
        QVERIFY(writeField(m_dir.filePath("small.FAZ"), 1, [](int, int) { return 3.0; }));
        d = m_w->openDifference(open("large.FAZ"), m_dir.filePath("small.FAZ"));
        QCOMPARE(d->document()->frame(0)->values.front(), 97.0f);
        ViewSettings s = d->settings();
        s.field.phaseUnits = 2;
        d->applySettings(s);
        QCOMPARE(d->document()->frame(0)->values.front(), float(std::remainder(97.0, 2 * M_PI)));
    }

    /// @brief Главное окно уничтожается вместе с открытыми полями: область документов больше не зовёт его обработчики.
    /// @brief Карта максимумов: наибольшее |поле| узла за все такты, во время счёта дополняется, новый счёт — новая карта.
    void maximumOverFrames()
    {
        const auto pulse = [](int step, double sign) {
            return [=](int j, int i) { return sign * std::exp(-0.05 * ((j - step) * (j - step) + (i - 10) * (i - 10))) * (1 + 0.1 * step); };
        };
        const QString file = m_dir.filePath("run.ex");
        QVERIFY(writeField(file, 1, pulse(5, 1), 1e-9));
        FieldPane *p = open("run.ex");
        m_w->action("ID_FIELD_MAXIMUM")->trigger();
        FieldPane *m = m_w->activePane();
        const auto d = std::dynamic_pointer_cast<MaximumDocument>(m->document());
        QVERIFY(m != p && d && d->isMaximum());
        QCOMPARE(m_w->openMaximum(p), m);
        QVERIFY(!m_w->action("ID_FIELD_MAXIMUM")->isEnabled());
        QTRY_COMPARE(d->counted(), 1);
        for (int k = 2; k <= 4; ++k) {
            QTest::qWait(60);
            QVERIFY(writeField(file, k, pulse(5 * k, k % 2 ? 1 : -1), k * 1e-9));
            QTRY_COMPARE(d->counted(), k);
        }
        const auto &v = d->frame(0)->values;
        for (int k = 1; k <= 4; ++k)     // отрицательный импульс считается по модулю
            QVERIFY(std::fabs(v[size_t(10 * kNx + 5 * k)] - (1 + 0.5 * k)) < 0.35);
        QCOMPARE(v[size_t(10 * kNx + 20)], 3.0f);
        QVERIFY2(m->infoLines().join('|').contains("4 frames") && m->infoLines().join('|').contains("(20; 10) mm"), qPrintable(m->infoLines().join('|')));
        QVERIFY(!d->frameNote(0).contains("counted"));        // такты подряд
        QCOMPARE(d->frameCount(), 1);
        QVERIFY(!m->grabImage().isNull());
        QTest::qWait(60);
        QVERIFY(writeField(file, 1, pulse(5, 1), 1e-9));      // расчёт повторили
        QTRY_COMPARE(d->counted(), 1);
        QCOMPARE(d->frame(0)->values[size_t(10 * kNx + 5)], 1.5f);
        QTest::qWait(60);
        QVERIFY(writeField(file, 4, pulse(20, 1), 4e-9));     // такты 2 и 3 прошли мимо
        QTRY_COMPARE(d->counted(), 2);
        QVERIFY2(d->frameNote(0).contains("2 of 4 time steps"), qPrintable(d->frameNote(0)));
    }

    /// @brief Датчики: чтение из топологии и из `.sns`, значок на месте датчика, выключатель.
    void sensorsOnTheField()
    {
        const QByteArray list = "\r\n#SensorListBegin\r\nPOINT near 0.02 0.01\r\nARC ring 0.005 0.005 0.01 0.005 0.015 0.005\r\n"
                                "LINE cut 0.03 0.002 0.03 0.018\r\n#SensorListEnd\r\n";
        TopologyFile t;
        QString error;
        QVERIFY(writeTopology(m_dir.filePath("s.tt"), list, true) && t.read(m_dir.filePath("s.tt"), &error));
        QVERIFY(t.hasPlasma() && t.sensors().size() == 3);
        QVERIFY(writeTopology(m_dir.filePath("s.tt"), {}) && t.read(m_dir.filePath("s.tt"), &error));
        QVERIFY(!t.hasPlasma() && t.sensors().empty());
        QVERIFY(writeTopology(m_dir.filePath("s.tt"), list) && t.read(m_dir.filePath("s.tt"), &error));
        QVERIFY(!t.hasPlasma() && t.grid(0).size() == size_t(kNx * kNy));
        QCOMPARE(t.sensors().size(), size_t(3));
        QCOMPARE(t.sensors()[1].x.size(), size_t(3));
        QCOMPARE(t.sensors()[2].kind, TopSensor::Line);

        QVERIFY(writeField(m_dir.filePath("s.ex"), 1, [](int, int) { return 0.0; }));
        FieldPane *p = open("s.ex");
        QCOMPARE(p->document()->sensors().size(), size_t(3));
        const auto pink = [&]() {
            const QImage img = p->grabImage();
            const QColor c = p->settings().topo.colors[6];
            QRect r;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (distance(img.pixelColor(x, y), c) < 12)
                        r |= QRect(x, y, 1, 1);
            return r;
        };
        QVERIFY(pink().isValid());
        ViewSettings s = p->settings();
        s.topo.line = s.topo.surface = false;      // датчики видны и без контуров
        p->applySettings(s);
        QVERIFY(pink().isValid());
        m_w->action("ID_VIEW_TOPOLOGY_SENSORS")->trigger();
        QVERIFY(!p->settings().topo.sensors && !pink().isValid());
        m_w->action("ID_VIEW_TOPOLOGY_SENSORS")->trigger();
        p->settings().save();
        QVERIFY(ViewSettings::load().topo.sensors);

        // Точка в середине поля — значок в середине картинки.
        QVERIFY(writeTopology(m_dir.filePath("s1.tt"), "\r\n#SensorListBegin\r\nPOINT a 0.02 0.01\r\n#SensorListEnd\r\n"));
        QVERIFY(writeField(m_dir.filePath("s1.ex"), 1, [](int, int) { return 0.0; }));
        p = open("s1.ex");
        const QRect r = pink();
        QVERIFY2(std::abs(r.left() + 11 - p->grabImage().width() / 2) <= 3 && std::abs(r.center().y() - p->grabImage().height() / 2) <= 3,
                 qPrintable(QString("%1 %2 %3 %4").arg(r.left()).arg(r.right()).arg(r.top()).arg(r.bottom())));

        // Без TOPOLOGY места берутся из файлов датчиков; чужой файл с похожим именем не подходит.
        const auto sns = [&](const char *file, const char *head) {
            QFile f(m_dir.filePath(file));
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(head) > 0);
        };
        QVERIFY(writeField(m_dir.filePath("n.ex"), 1, [](int, int) { return 0.0; }));
        sns("n_a.sns", "#TMC_SENSOR\n!NAME a\n!KIND POINT\n!P 0.01 0.01 0 0 1 0\n!DATA nT t[s] U\n1 2 3\n");
        sns("n_c.sns", "#TMC_SENSOR\n!NAME c\n!KIND LINE\n!LINE 0.01 0.002 0.01 0.018\n!P 0.01 0.002 0 0 1 0\n!DATA\n");
        sns("n_b_d.sns", "#TMC_SENSOR\n!NAME d\n!KIND POINT\n!P 0.01 0.01 0 0 1 0\n!DATA\n");
        p = open("n.ex");
        QCOMPARE(p->document()->sensors().size(), size_t(2));
        QCOMPARE(p->document()->sensors()[1].x.size(), size_t(2));
    }

    // Ядро начало следующий шаг: окно прошлого шага открывает его файл рядом, с теми же настройками показа.
    void followsKernelSteps()
    {
        for (int i = 1; i <= 4; ++i)
            QVERIFY(writeField(m_dir.filePath(QString("step%1.ex").arg(i)), 1, [i](int, int) { return double(i); }));
        const auto next = [&](int from, int to) {
            bool ok = false;
            std::atomic_bool done = false;
            const std::unique_ptr<QThread> kernel(QThread::create([&] {
                ok = kernellink::showNextField(m_dir.filePath(QString("step%1.ex").arg(from)), m_dir.filePath(QString("step%1.ex").arg(to)));
                done = true;
            }));
            kernel->start();
            while (!done)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            kernel->wait();
            return ok;
        };
        MainWindow w;
        w.show();
        QVERIFY(!next(1, 2)); // поле первого шага никто не показывает
        FieldPane *first = w.openFile(m_dir.filePath("step1.ex"));
        for (int i = 1; i < 4; ++i) {
            QVERIFY(next(i, i + 1));
            QTRY_COMPARE(w.activePane()->document()->path(), m_dir.filePath(QString("step%1.ex").arg(i + 1)));
        }
        QVERIFY(first->document()->path().endsWith("step1.ex")); // пройденные шаги остаются
        QVERIFY(next(1, 2));                                     // повтор не плодит окон
        QTRY_COMPARE(w.activePane()->document()->path(), m_dir.filePath("step2.ex"));
        QCOMPARE(w.findChildren<FieldPane *>().size(), 4);
    }

    void destroyedWithOpenFields()
    {
        for (int k = 0; k < 20; ++k) {
            MainWindow w;
            w.show();
            w.openFile(m_dir.filePath("edge.FAZ"));
            w.openFile(m_dir.filePath("wave.ex"));
            QCoreApplication::processEvents();
        }
    }
};

/// @brief Запускает проверки с настройкой графики, как в программе.
/// @param[in] argc,argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QTemporaryDir settings;   // настройки проверок не смешиваются с настройками программы
    qputenv("APPDATA", QDir::toNativeSeparators(settings.path()).toLocal8Bit());
    QApplication app(argc, argv);
    setupApplication(app);
    tmci18n::setSetting(tmci18n::Lang::En);
    QStringList none;
    chooseGraphicsApi(&none);
    TestFieldView t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_fieldview.moc"
