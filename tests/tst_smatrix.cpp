// Чтение S-матрицы и знак фазы: основа всех графиков фазы и диаграммы Смита.
/// @file tst_smatrix.cpp
/// @brief Проверка: каждый элемент S читается из своего столбца, фаза линии равна -beta*L.
///
/// Часть проверок (`tests`).
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "knowndevices.h"

#include "Typedef.h"
#include "COMPLEX1.H"

/// @brief Проверки чтения S-файлов (без окон).
class TestSmatrix : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Несимметричная матрица: S11, S21, S12, S22 не перепутаны.
    void elementsFromOwnColumns();
    /// @brief Путь длиннее 259 байтов (русская буква — два байта): файл дописывается и читается.
    void longPath();
    /// @brief Фаза S21 отрезка волновода, рассчитанного ядром, равна -beta*L.
    void kernelLinePhaseSign();
};

void TestSmatrix::longPath()
{
    QTemporaryDir dir;
    const QDir d(dir.filePath(QString(100, QChar(0x0416)) + '/' + QString(30, QChar(0x5929))));
    QVERIFY(d.mkpath("."));
    const QString path = d.filePath(QStringLiteral("known.s"));
    QVERIFY(path.toLocal8Bit().size() > 300);
    QVERIFY(known::writeS2x2(path, 1e9, 1e8, 3, known::line2x2::s));
    int in1 = 2, mod1 = 1, in2 = 1, mod2 = 1, n = 0;
    _complex *s = nullptr;
    double *f = nullptr;
    QByteArray name = path.toLocal8Bit();
    read_S_matrix_element(&in1, &mod1, &in2, &mod2, name.data(), &s, &f, &n);
    QCOMPARE(n, 3);
    delete[] s;
    delete[] f;
}

void TestSmatrix::elementsFromOwnColumns()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("known.s"));
    QVERIFY(known::writeS2x2(path, 1e9, 1e8, 11, known::line2x2::s));
    for (int row = 1; row <= 2; ++row) {
        for (int col = 1; col <= 2; ++col) {
            int in1 = row, mod1 = 1, in2 = col, mod2 = 1, n = 0;
            _complex *s = nullptr;
            double *f = nullptr;
            QByteArray name = path.toLocal8Bit();
            read_S_matrix_element(&in1, &mod1, &in2, &mod2, name.data(), &s, &f, &n);
            QCOMPARE(n, 11);
            for (int k = 0; k < n; ++k) {
                const std::complex<double> w = known::line2x2::s(row, col, f[k]);
                QVERIFY2(std::abs(std::complex<double>(s[k].x, s[k].y) - w) < 1e-9,
                         qPrintable(QStringLiteral("S%1%2, точка %3").arg(row).arg(col).arg(k)));
            }
            delete[] s;
            delete[] f;
        }
    }
}

void TestSmatrix::kernelLinePhaseSign()
{
    QByteArray name(TMC_TEST_DATA "/line.s");
    int in1 = 2, mod1 = 1, in2 = 1, mod2 = 1, n = 0;
    _complex *s = nullptr;
    double *f = nullptr;
    read_S_matrix_element(&in1, &mod1, &in2, &mod2, name.data(), &s, &f, &n);
    QCOMPARE(n, 1);
    QCOMPARE(f[0], 3.6e9);
    const double k = 2 * known::kPi * 3.6e9 / known::kC, kx = known::kPi / 0.06;
    const double expected = -std::sqrt(k * k - kx * kx) * 0.198 * 180 / known::kPi;
    const double got = double(cphase(s[0])) * 180 / known::kPi;
    QVERIFY2(std::fabs(std::remainder(got - expected, 360.0)) < 0.1,
             qPrintable(QStringLiteral("%1 вместо %2").arg(got).arg(expected)));
    delete[] s;
    delete[] f;
}

QTEST_GUILESS_MAIN(TestSmatrix)
#include "tst_smatrix.moc"
