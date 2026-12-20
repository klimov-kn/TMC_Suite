/// @file tst_fieldview.cpp
/// @brief Проверки FieldView: циклическая шкала фазы, единицы угла, обновление во время расчёта.
///
/// Цвет проверяется по готовой картинке окна, поэтому вместе с программой проверяется и шейдер.
/// @see https://www.tamic.ru/docs/code/fieldview.html#palettes
#include "fieldpane.h"
#include "palette.h"
#include "mainwindow.h"
#include "startup.h"
#include "i18n/tmci18n.h"

#include <QAction>
#include <QMenu>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <functional>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

using namespace fieldview;

namespace {

constexpr int kNx = 41;   ///< Узлов по X в пробном поле.
constexpr int kNy = 21;   ///< Узлов по Y в пробном поле.

/// @brief Записывает файл поля так, как его пишет ядро.
/// @param[in] path   путь к файлу
/// @param[in] nT     номер такта в заголовке
/// @param[in] value  значение узла (j, i)
/// @return `true` — файл записан.
bool writeField(const QString &path, int nT, const std::function<double(int, int)> &value)
{
    QByteArray b = "#TMC_GraphicsOutputFieldFile FormVer2.0 2000 \r\n#TMCGROFLD_nT " + QByteArray::number(nT)
        + "\r\n#TMCGROFLD_Time 1e-9\r\n#TMCGROFLD_Delta 0.001\r\n#TMCGROFLD_Xmin 0\r\n#TMCGROFLD_Ymin 0\r\n"
          "#TMCGROFLD_Accuracy 8\r\n#TMCGROFLD_LongUnit mm 0.001\r\n#TMCGROFLD_TimeUnit ns 1e-09\r\n#TMCGROFLD_nX "
        + QByteArray::number(kNx) + "\r\n#TMCGROFLD_nY " + QByteArray::number(kNy);
    for (int i = 0; i < kNy; ++i) {
        b += "\r\n";
        for (int j = 0; j < kNx; ++j) {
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
    return true;
#endif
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

    /// @brief Главное окно уничтожается вместе с открытыми полями: область документов больше не зовёт его обработчики.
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
    QStringList none;
    chooseGraphicsApi(&none);
    TestFieldView t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_fieldview.moc"
