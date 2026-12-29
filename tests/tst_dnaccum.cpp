/// @file tst_dnaccum.cpp
/// @brief Накопление поля для диаграммы направленности: много частот порциями и в потоках против одной частоты по всей сетке.

#include "StdAfx.h"
#include <FieldIntegrated.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

// Связь библиотек с окном ядра: здесь окна нет.
void PutTrace(CString) {}
void PutTrace(const char *) {}
void PutStatistics(CString) {}
void PutStatistics(const char *) {}
void PutSinchronizFlag(BOOL, BOOL, BOOL) {}

class TestDnAccum : public QObject
{
    Q_OBJECT
private slots:
    void sameAsOneTone_data();
    void sameAsOneTone();
    void stoppedInsideWindow();
};

namespace {
constexpr int kX = 61, kY = 47, kSteps = 211;       // подтактов не кратно порции

/// Прогон накопления: поле узла — сумма двух волн; `tones` — частоты в ГГц.
QStringList run(const QString &dir, const QList<double> &tones, int nodeStep, double tmax = 200e-12, bool finish = true)
{
    CFieldIntegrated f;
    CTmcRTH_IndanParam p;
    f.SetFile(CString((dir + "/dn").toLocal8Bit().constData()));
    f.SetNodeStep(nodeStep);
    f.SetFreq(tones.first() * 1e9);
    f.SetTmin(10e-12);
    f.SetTmax(tmax);
    f.SetIntegrateInMemory();
    f.InitAllFile(kX, kY, 0.001, 0.0, 0.0, p, 1e-12);
    if (tones.size() > 1) {
        QByteArray list;
        for (double t : tones)
            list += QByteArray::number(t, 'g', 10) + ' ';
        f.SetFreqList(CString(list.constData()), 1e9);
        f.InitArrayForIntegrate();
    }
    std::vector<_real> u(size_t(kX) * kY * nodeStep);
    for (int n = 0; n < kSteps; ++n) {
        for (int i = 0; i < kX * kY; ++i)
            u[size_t(i) * nodeStep] = std::sin(0.07 * n + 0.31 * (i % kX)) + 0.4 * std::cos(0.021 * n * (1 + i / kX));
        f.Integrate(n * 1e-12, n, u.data());
    }
    if (!finish)
        f.ExportToDirectionalPattern(p);
    if (f.IsError())
        qWarning("%s", (LPCSTR)f.GetError().GetErrorMessage());
    return QDir(dir).entryList({"*.DAT"}, QDir::Files, QDir::Name);
}

QByteArray read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
} // namespace

void TestDnAccum::sameAsOneTone_data()
{
    QTest::addColumn<int>("nodeStep");
    QTest::addColumn<QByteArray>("threads");
    QTest::newRow("H, 1 поток") << 2 << QByteArray("1");
    QTest::newRow("H, 5 потоков") << 2 << QByteArray("5");
    QTest::newRow("X, 16 потоков") << 6 << QByteArray("16");
}

/// Файл каждой из 20 частот совпадает байт в байт с файлом отдельного расчёта на этой частоте.
void TestDnAccum::sameAsOneTone()
{
    QFETCH(const int, nodeStep);
    QFETCH(const QByteArray, threads);
    qputenv("TMC_DN_THREADS", threads);
    QList<double> tones;
    for (int k = 0; k < 20; ++k)
        tones << 3.0 + 0.1 * k;
    QTemporaryDir many;
    const QStringList files = run(many.path(), tones, nodeStep);
    QCOMPARE(files.size(), tones.size());
    for (int k = 0; k < tones.size(); ++k) {
        QTemporaryDir one;
        QCOMPARE(run(one.path(), {tones[k]}, nodeStep).size(), 1);
        const QByteArray a = read(one.filePath("dn.DAT")), b = read(many.filePath(files[k]));
        QVERIFY(a.size() > 10000);
        QVERIFY2(a == b, qPrintable(files[k]));
    }
    qunsetenv("TMC_DN_THREADS");
}

/// Диаграмма остановленного расчёта учитывает и подтакты неполной порции.
void TestDnAccum::stoppedInsideWindow()
{
    QTemporaryDir many, one;
    const QStringList files = run(many.path(), {3.0, 3.5}, 2, 1e-9, false);
    QCOMPARE(files.size(), 2);
    qputenv("TMC_FORCE_BORDER", "1");
    run(one.path(), {3.5}, 2, 1e-9, false);
    qunsetenv("TMC_FORCE_BORDER");
    const QByteArray b = read(many.filePath(files[1]));
    QVERIFY(b.size() > 10000);
    QCOMPARE(b, read(one.filePath("dn.DAT")));
}

QTEST_GUILESS_MAIN(TestDnAccum)
#include "tst_dnaccum.moc"
