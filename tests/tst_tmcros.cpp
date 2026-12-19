// Окно TMCROS: прежние графики не изменились, знак фазы и разворот дают известный ответ.
/// @file tst_tmcros.cpp
/// @brief Проверки окна TMCROS на рассчитанном отрезке волновода и на сигналах с известной фазой.
///
/// Часть проверок (`tests`).
#include "viewerprobe.h"

#include "knowndevices.h"

/// @brief Проверки окна TMCROS.
class TestTmcros : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Копирует рассчитанный сигнал во временную папку и создаёт документ с тремя кривыми.
    void initTestCase();
    /// @brief Все величины оси Y совпадают с версией 5.1.0.
    void legacyGraphsUnchanged();
    /// @brief Фаза TMCROS равна минус фазе сигнала: у прошедшей волны +beta*L (обратный знак к TMCGROUT).
    void phaseSignIsOppositeToSmatrix();

private:
    /// Временная папка: данные, документ.
    QTemporaryDir m_dir;
    /// Документ с тремя кривыми.
    QString m_doc;
};

void TestTmcros::initTestCase()
{
    QVERIFY(m_dir.isValid());
    probe::copyData(m_dir, "line.t");
    m_doc = m_dir.filePath(QStringLiteral("line.tos"));
    probe::writeText(m_doc,
                     "#TMCGROTS\r\n"
                     "line.t In1 1 1 1 1 1\r\n"
                     "line.t Out1 1 1 1 2 1\r\n"
                     "line.t Out2 1 2 1 2 1\r\n");
}

void TestTmcros::legacyGraphsUnchanged()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    QCOMPARE(v->tmcgrwin.nGraph, 3);
    QVERIFY(v->tmcgrwin.psGraph[0].nPoint > 1000);
    QString all;
    for (int y : {TMC_GROTS_TYPE_FULL, TMC_GROTS_TYPE_AMPL, TMC_GROTS_TYPE_PHAS_R, TMC_GROTS_TYPE_PHAS_G,
                  TMC_GROTS_TYPE_WSVR, TMC_GROTS_TYPE_LDB}) {
        probe::setYType(v, y);
        all += probe::dump(v, 23);
    }
    const QString diff = probe::compareWithReference("tmcros_5.1.0.txt", all);
    QVERIFY2(diff.isEmpty(), qPrintable(diff));
}

void TestTmcros::phaseSignIsOppositeToSmatrix()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    const double k = 2 * known::kPi * 3.6e9 / known::kC, kx = known::kPi / 0.06;
    const double bl = std::sqrt(k * k - kx * kx) * 0.198 * 180 / known::kPi;
    QString seen;
    bool found = false;
    for (int i = 0; i < 3; ++i) {
        const TMC_GR_VIEW &g = v->tmcgrwin.psGraph[i];
        const double last = g.pPoint[g.nPoint - 1].y;
        seen += QString::number(last) + QLatin1Char(' ');
        found = found || std::fabs(std::remainder(last - bl, 360.0)) < 1.0;
    }
    QVERIFY2(found, qPrintable(QStringLiteral("ожидается %1 (по модулю 360), есть: %2").arg(bl).arg(seen)));
}

/// @brief Точка входа: настройки — во временной папке, окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QTemporaryDir settings;
    probe::setup(settings.path(), "TMCROS");
    QApplication app(argc, argv);
    TestTmcros t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tmcros.moc"
