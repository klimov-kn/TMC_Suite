/// @file tst_muxport.cpp
/// @brief Порт для набора частот (мультиплексор) в настоящих ядрах: когда включается, согласование, предупреждение о времени.
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

class TestMuxPort : public QObject
{
    Q_OBJECT

    /// Канал 23 мм длиной 60 мм с входами на концах, 3 тона от f0, ГГц (отсечка 6,52). Возвращает вывод ядра.
    static QString runGuide(const QString &dir, char k, double from, double to, double f0 = 9)
    {
        const double c0 = 299.792458, f[3] = {f0, f0 + 1, f0 + 2};
        const double dt = 1.0 / (c0 * std::sqrt(2.0)) / 2;
        QByteArray sig = QStringLiteral("#FREQ %1 %2 %3\n").arg(f[0]).arg(f[1]).arg(f[2]).toLatin1();
        for (int i = 0; i * dt < to + 0.01; ++i) {
            const double t = i * dt, w = t < 3 ? std::pow(std::sin(M_PI * t / 6), 2) : 1.0;
            sig += QByteArray::number(t, 'f', 7) + ' '
                   + QByteArray::number(w * (std::sin(2 * M_PI * f[0] * t) + std::sin(2 * M_PI * f[1] * t + 1) + std::sin(2 * M_PI * f[2] * t + 3)), 'e', 10) + '\n';
        }
        QFile s(dir + QStringLiteral("/a.sig")), t(dir + QStringLiteral("/a.tpl"));
        if (!s.open(QIODevice::WriteOnly) || !t.open(QIODevice::WriteOnly))
            return {};
        s.write(sig);
        const QString w = k == 'h' ? QStringLiteral("METAL") : QStringLiteral("MAGNETIC");
        const QString lo = k == 'h' ? QStringLiteral("0; 3") : QStringLiteral("0; 2");
        t.write(QStringLiteral("#TMC_RT_H\n#STEP\n#PARM\n ANGLE_UNIT gradus;\n FREQ_UNIT GHz;\n LONG_UNIT mm;\n TIME_UNIT ns;\n DELTA 1;\n TIME 0.; %1;\n"
                               " X_MIN 0;\n X_MAX 60;\n Y_MIN 0;\n Y_MAX 29;\n FREQ 10;\n#END_PARM\n#TOPOLOGY\n BLOCK 1;\n  RECT_STAT %2; 0; 60; %3;\n END_B\n"
                               " BLOCK 2;\n  RECT_STAT %2; 0; 60; 26; 29;\n END_B\n BLOCK 7;\n  INPUT_X %2; 3; 26; 0; %1; [a]; 0;\n END_B\n"
                               " BLOCK 12;\n  INPUT_X %2; 3; 26; 9000; 9999; 0; 0;\n END_B\n#END_TOPOLOGY\n#LINK_LIST\n T 1; 0; 0;\n T 2; 0; 0;\n T 7; 0; 0;\n"
                               " T 12; 60; 0;\n#END_LINK\n#OUTPUT\n FILE a;\n SMATRIX a; 10; %4; %1;\n#END_OUTPUT\n#END_STEP\n#EOF\n")
                    .arg(to).arg(w, lo).arg(from).toUtf8());
        t.close();
        s.close();
        QProcess p;
        QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
        e.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        p.setProcessEnvironment(e);
        p.setWorkingDirectory(dir);
        p.start(QStringLiteral(TMC_KERNEL_DIR "/planarrt_%1" TMC_EXE).arg(QLatin1Char(k)), {QStringLiteral("a.tpl"), QStringLiteral("/Arb"), QStringLiteral("/CPU")});
        if (!p.waitForFinished(60000) || p.exitCode() != 0)
            return QStringLiteral("код %1: ").arg(p.exitCode()) + QString::fromUtf8(p.readAllStandardOutput() + p.readAllStandardError());
        return QString::fromUtf8(p.readAllStandardOutput() + p.readAllStandardError());
    }

private slots:
    // Дисперсный волновод: мультиплексор включился, пустой канал не отражает ни на одном тоне.
    void guideIsMatched()
    {
        QTemporaryDir dir;
        const QString out = runGuide(dir.path(), 'h', 60, 64);
        QVERIFY2(out.contains(QStringLiteral("multi-frequency port (multiplexer), 3 frequencies")), qPrintable(out));
        QVERIFY2(!out.contains(QStringLiteral("WARNING")), qPrintable(out));
        QFile f(dir.filePath(QStringLiteral("a.mux")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        double a = 0, b = 0;    // последнее окно, блок 7: падающая и отражённая волна
        for (const QByteArray &s : f.readAll().split('\n')) {
            const QList<QByteArray> q = s.simplified().split(' ');
            if (q.size() < 8 || q[0].startsWith('#') || q[1] != "7")
                continue;
            a = std::hypot(q[3].toDouble(), q[4].toDouble());
            b = std::hypot(q[5].toDouble(), q[6].toDouble());
        }
        QVERIFY2(a > 0.5 && b < 1e-3 * a, qPrintable(QStringLiteral("%1 %2").arg(a).arg(b)));
    }

    // Волна ТЕМ без дисперсии: прежний порт согласован сам.
    void flatPortStaysOrdinary()
    {
        QTemporaryDir dir;
        const QString out = runGuide(dir.path(), 'x', 60, 64);
        QVERIFY2(out.contains(QStringLiteral("it is not needed, the ordinary port is matched")), qPrintable(out));
    }

    // Мало времени — прежний порт; порт включён принудительно и не успел установиться — предупреждение.
    void timeIsChecked()
    {
        QTemporaryDir dir;
        QString out = runGuide(dir.path(), 'h', 10, 14);
        QVERIFY2(out.contains(QStringLiteral("not used")) && out.contains(QStringLiteral("to settle")), qPrintable(out));
        qputenv("TMC_MUX", "1");  // включить, хотя времени мало
        out = runGuide(dir.path(), 'h', 9, 12.5, 6.6);
        qunsetenv("TMC_MUX");
        QVERIFY2(out.contains(QStringLiteral("multi-frequency port has not settled")), qPrintable(out));
    }
};

QTEST_GUILESS_MAIN(TestMuxPort)
#include "tst_muxport.moc"
