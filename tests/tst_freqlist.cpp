/// @file tst_freqlist.cpp
/// @brief Многочастотный расчёт с длинным списком частот (AN-11): строка `#FREQ` любой длины, S-матрица на 100 и
///        больше частот по частям `имя_1.s`, `имя_2.s`, настоящими ядрами H и X.
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

#include "knowndevices.h"
#include "Typedef.h"
#include "COMPLEX1.H"

class TstFreqList : public QObject
{
    Q_OBJECT

private slots:
    void longList_data()
    {
        QTest::addColumn<QString>("kernel");
        QTest::addColumn<int>("count");
        QTest::addColumn<int>("files");
        // 60 частот по 17 знаков — 1086 символов: до исправления список терялся целиком.
        QTest::newRow("H, 60") << "planarrt_h" << 60 << 1;
        QTest::newRow("X, 60") << "planarrt_x" << 60 << 1;
        QTest::newRow("H, 130") << "planarrt_h" << 130 << 2;
        QTest::newRow("X, 130") << "planarrt_x" << 130 << 2;
    }

    /// Пустой тракт с волной ТЕМ: на каждой заданной частоте |S21| = 1, S11 = 0.
    void longList()
    {
        QFETCH(QString, kernel);
        QFETCH(int, count);
        QFETCH(int, files);
        const QString exe = QStandardPaths::findExecutable(kernel, {QStringLiteral(TMC_KERNEL_DIR)});
        if (exe.isEmpty())
            QSKIP("ядра нет: сначала build/build_win.sh");

        QTemporaryDir dir;
        constexpr double kEnd = 44.0;
        QVector<double> freq;
        QByteArray names;
        for (int i = 0; i < count; ++i) {
            freq << 5.0 + 0.1 * i + 0.0123456789012;
            names += ' ' + QByteArray::number(freq.last(), 'f', 14);
        }
        QVERIFY(names.size() > 1024);
        QByteArray sig = "#FREQ" + names + "\r\n";
        for (int i = 0; i <= int(kEnd / 0.004); ++i) {
            const double t = i * 0.004;
            double a = 0.0;
            for (int k = 0; k < count; ++k)
                a += std::sin(2.0 * known::kPi * (freq[k] * t + 0.5 * k * k / count));
            if (t < 2.0)
                a *= 0.5 * (1.0 - std::cos(known::kPi * t / 2.0));
            sig += QStringLiteral(" %1 %2\r\n").arg(t, 0, 'f', 6).arg(a / count, 0, 'e', 10).toLatin1();
        }
        write(dir.filePath("list.sig"), sig);

        // Стенка — два шага, нижняя на шаг ниже входа: так магнитная стенка ложится точно на край канала.
        const QByteArray wall = "MAGNETIC";
        QByteArray t = "#TMC_RT_H\r\n#STEP\r\n#PARM\r\n ANGLE_UNIT radian;\r\n FREQ_UNIT GHz;\r\n LONG_UNIT mm;\r\n TIME_UNIT ns;\r\n"
                       " DELTA 0.5;\r\n TIME 0.; 44;\r\n X_MIN 0.0;\r\n X_MAX 20;\r\n Y_MIN 0.0;\r\n Y_MAX 16;\r\n FREQ 10;\r\n"
                       "#END_PARM\r\n#TOPOLOGY\r\n";
        const QList<QByteArray> blocks{"RECT_STAT " + wall + "; 0; 20; 1.5; 2.5;", "RECT_STAT " + wall + "; 0; 20; 13; 14;",
                                       "INPUT_X " + wall + "; 3; 13; 0; 44; [list]; 0;",
                                       "INPUT_X " + wall + "; 3; 13; 900; 999; 0; 0;"};
        for (int i = 0; i < blocks.size(); ++i)
            t += " BLOCK " + QByteArray::number(i + 1) + ";\r\n  " + blocks[i] + "\r\n END_B\r\n";
        t += "#END_TOPOLOGY\r\n#LINK_LIST\r\n T 1; 0.0; 0.0;\r\n T 2; 0.0; 0.0;\r\n T 3; 0.0; 0.0;\r\n T 4; 20; 0.0;\r\n#END_LINK\r\n"
             "#OUTPUT\r\n FILE list;\r\n SMATRIX list; 10; 11; 44;\r\n#END_OUTPUT\r\n#END_STEP\r\n#EOF\r\n";
        write(dir.filePath("list.tpl"), t);

        QProcess p;
        p.setWorkingDirectory(dir.path());
        p.start(exe, {dir.filePath("list.tpl"), "/Arb"});
        QVERIFY(p.waitForFinished(90000));
        QCOMPARE(p.exitCode(), 0);

        QStringList want;
        for (int i = 0; i < files; ++i)
            want << (files == 1 ? QStringLiteral("list.s") : QStringLiteral("list_%1.s").arg(i + 1));
        QCOMPARE(QDir(dir.path()).entryList({"*.s"}, QDir::Files, QDir::Name), want);

        QVector<double> got;
        for (const QString &f : want) {
            for (int row = 1; row <= 2; ++row) {
                int in1 = row, mod1 = 1, in2 = 1, mod2 = 1, n = 0;
                _complex *s = nullptr;
                double *hz = nullptr;
                QByteArray name = dir.filePath(f).toLocal8Bit();
                read_S_matrix_element(&in1, &mod1, &in2, &mod2, name.data(), &s, &hz, &n);
                for (int k = 0; k < n; ++k) {
                    QVERIFY2(std::fabs(std::hypot(s[k].x, s[k].y) - (row == 2 ? 1.0 : 0.0)) < 0.005,
                             qPrintable(QStringLiteral("S%1 на %2 ГГц").arg(row).arg(hz[k] / 1e9)));
                    if (row == 2)
                        got << hz[k] / 1e9;
                }
                delete[] s;
                delete[] hz;
            }
        }
        QCOMPARE(got.size(), freq.size());
        for (int i = 0; i < count; ++i)
            QVERIFY2(std::fabs(got[i] - freq[i]) < 1e-5, qPrintable(QStringLiteral("частота %1").arg(i + 1)));
    }

private:
    static void write(const QString &path, const QByteArray &text)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text);
    }
};

QTEST_GUILESS_MAIN(TstFreqList)
#include "tst_freqlist.moc"
