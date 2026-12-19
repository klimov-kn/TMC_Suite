// Окно TMC_DN: прежние графики не изменились, фазовая диаграмма даёт известный ответ.
/// @file tst_tmc_dn.cpp
/// @brief Проверки окна TMC_DN на решётке с известной диаграммой.
///
/// Часть проверок (`tests`).
#include "c2DArray.h"
#include "viewerprobe.h"

#include "knowndevices.h"

/// @brief Проверки окна TMC_DN.
class TestTmcDn : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Создаёт файл решётки: три излучателя, амплитуды и фазы разные.
    void initTestCase();
    /// @brief Все величины оси Y совпадают с версией 5.1.0.
    void legacyGraphsUnchanged();

private:
    /// @brief Открывает файл и ждёт конца расчёта диаграммы (он идёт в своём потоке).
    /// @param[in] w     главное окно
    /// @param[in] path  документ `.dop`
    /// @return Вид; nullptr — расчёт не закончился за 20 с.
    CTMCGROUTView *openAndWait(MainWindow &w, const QString &path);

    /// Временная папка.
    QTemporaryDir m_dir;
    /// Документ решётки.
    QString m_array;
};

void TestTmcDn::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_array = m_dir.filePath(QStringLiteral("array.DAT"));
    probe::writeText(m_array,
                     "Frequence = 10 Ghz;\nN = 3;\n1.\n"
                     "1   X = 0 mm; Y = -15 mm; Amplitude = 1; Faza = 0 degree; FiMin = 0 degree; FiMax = 360 degree; 1.\n"
                     "2   X = 0 mm; Y = 0 mm; Amplitude = 2; Faza = 30 degree; FiMin = 0 degree; FiMax = 360 degree; 1.\n"
                     "3   X = 0 mm; Y = 15 mm; Amplitude = 1; Faza = -170 degree; FiMin = 0 degree; FiMax = 360 degree; 1.\n");
    // Диапазон углов задан явно: без документа вьювер берёт свои значения по умолчанию (1 … 10 рад).
    m_array = m_dir.filePath(QStringLiteral("array.dop"));
    probe::writeText(m_array, "#TMCGROTS\r\n#nXType 1\r\n#Xmin -180\r\n#Xmax 180\r\n#nAFlagX 1\r\n#nAFlagY 1\r\n"
                              "array.DAT array 1 1 1 1 1\r\n");
}

CTMCGROUTView *TestTmcDn::openAndWait(MainWindow &w, const QString &path)
{
    w.show();
    w.openDocument(path);
    CTMCGROUTView *v = probe::activeView(w);
    const bool done = v && QTest::qWaitFor([v]() {
        CTMCGROUTDoc *d = v->GetDocument();
        return v->tmcgrwin.nGraph > 0 && d->pcDirectionalPattern && v->tmcgrwin.psGraph
               && v->tmcgrwin.psGraph[0].nPoint > 0 && d->pcDirectionalPattern[0].GetdMax() > 0;
    }, 20000);
    QTest::qWait(300);   // последняя перерисовка из потока расчёта
    return done ? v : nullptr;
}

void TestTmcDn::legacyGraphsUnchanged()
{
    MainWindow w;
    CTMCGROUTView *v = openAndWait(w, m_array);
    QVERIFY(v);
    QString all;
    for (int y = 0; y <= 5; ++y) {
        probe::setYType(v, y);
        all += probe::dump(v, 3);
    }
    const QString diff = probe::compareWithReference("tmc_dn_5.1.0.txt", all);
    QVERIFY2(diff.isEmpty(), qPrintable(diff));
}

/// @brief Точка входа: настройки — во временной папке, окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QTemporaryDir settings;
    probe::setup(settings.path(), "TMC_DN");
    QApplication app(argc, argv);
    TestTmcDn t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tmc_dn.moc"
