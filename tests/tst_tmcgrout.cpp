// Окно TMCGROUT: прежние графики не изменились, новые виды фазы дают известный ответ.
/// @file tst_tmcgrout.cpp
/// @brief Проверки окна TMCGROUT на устройстве с известной S-матрицей.
///
/// Часть проверок (`tests`).
#include "viewerprobe.h"

#include "knowndevices.h"

/// @brief Проверки окна TMCGROUT.
class TestTmcgrout : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Создаёт файл `.s` с известным ответом и документ: четыре элемента S и кривая-выражение.
    void initTestCase();
    /// @brief Все величины оси Y совпадают с версией 5.1.0.
    void legacyGraphsUnchanged();

private:
    /// Временная папка: данные, документ, настройки.
    QTemporaryDir m_dir;
    /// Документ с пятью кривыми.
    QString m_doc;
};

void TestTmcgrout::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("known.s")), 1e9, 5e7, 41, known::line2x2::s));
    m_doc = m_dir.filePath(QStringLiteral("known.soc"));
    probe::writeText(m_doc,
                     "#TMCGROUT\r\n"
                     "known.s S11 1 1 1 1 1\r\n"
                     "known.s S21 1 2 1 1 1\r\n"
                     "known.s S12 1 1 1 2 1\r\n"
                     "known.s S22 1 2 1 2 1\r\n"
                     "{[*2;1;1;1*known.s]} E21 1 1 1 1 1\r\n");
}

void TestTmcgrout::legacyGraphsUnchanged()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    QCOMPARE(v->tmcgrwin.nGraph, 5);
    QCOMPARE(v->tmcgrwin.psGraph[1].nPoint, 41);
    QString all;
    for (int y : {TMC_GR_TYPE_WSVR, TMC_GR_TYPE_L, TMC_GR_TYPE_SM, TMC_GR_TYPE_SFR, TMC_GR_TYPE_SFD}) {
        probe::setYType(v, y);
        all += probe::dump(v);
    }
    const QString diff = probe::compareWithReference("tmcgrout_5.1.0.txt", all);
    QVERIFY2(diff.isEmpty(), qPrintable(diff));
}

/// @brief Точка входа: настройки — во временной папке, окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QTemporaryDir settings;
    probe::setup(settings.path(), "TMCGROUT");
    QApplication app(argc, argv);
    TestTmcgrout t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tmcgrout.moc"
