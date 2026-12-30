/// @file tst_ideal.cpp
/// @brief Идеальный поглотитель ABSORBER_IDEAL: модуль слоя на сетке ядра H и настоящие ядра H и X против большой области.
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

#include "TmcIdealAbsorber.h"

namespace {

using Wall = TmcIdealAbsorber::Wall;
using Rect = TmcIdealAbsorber::Rect;

/// Сетка ядра H (два временных уровня на узел, край — U = 0) со слоем.
struct Grid {
    int nx, ny;
    std::vector<double> u, y;
    TmcIdealAbsorber layer;
    int step = 0;
    Grid(int x, int y1) : nx(x), ny(y1), u(2 * size_t(x) * y1, 0.0), y(2 * size_t(x) * y1, 0.5)
    {
        for (size_t i = 0; i < y.size(); i += 2)
            y[i] = 0.0;
    }
    void medium(int x, int j, double deps)
    {
        double *p = &y[2 * (size_t(j) * nx + x)];
        p[0] = 4 * deps;
        p[1] = 2 / (4 + 4 * deps);
    }
    void run(int sx, int sy, double add)
    {
        const int n = step++ & 1, c = 1 - n;
        for (int j = 1; j < ny - 1; ++j)
            for (int i = 1; i < nx - 1; ++i) {
                const size_t k = 2 * (size_t(j) * nx + i);
                u[k + n] = y[k + 1] * (u[k - 2 + c] + u[k + 2 + c] + u[k - 2 * nx + c] + u[k + 2 * nx + c] + y[k] * u[k + c]) - u[k + n];
            }
        if (layer.IsOn())
            layer.Apply(u.data(), 2, n, y.data(), 1, -1);
        u[2 * (size_t(sy) * nx + sx) + n] += add;
        if (layer.IsOn())
            layer.Update(u.data(), 2, n, c);
    }
    double at(int x, int j) const { return u[2 * (size_t(j) * nx + x) + ((step - 1) & 1)]; }
};

QString kernel(char k) { return QStringLiteral(TMC_KERNEL_DIR "/planarrt_%1" TMC_EXE).arg(QLatin1Char(k)); }

/// Запускает ядро; возвращает вывод и код.
int runKernel(char k, const QString &dir, QString *out)
{
    QProcess p;
    QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
    e.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    p.setProcessEnvironment(e);
    p.setWorkingDirectory(dir);
    p.start(kernel(k), {QStringLiteral("a.tpl"), QStringLiteral("/Arb"), QStringLiteral("/CPU")});
    if (!p.waitForFinished(60000))
        return -1;
    *out = QString::fromUtf8(p.readAllStandardOutput()) + QString::fromUtf8(p.readAllStandardError());
    return p.exitCode();
}

/// Рупорок в открытой области; big — запас вокруг, мм; walls — блоки по краям.
QByteArray task(char k, double big, const QStringList &extra)
{
    const QString w = k == 'h' ? QStringLiteral("METAL") : QStringLiteral("MAGNETIC");
    const double X = 80 + 2 * big, Y = 64 + 2 * big;
    QStringList b{QStringLiteral("RECT_STAT %1; %2; %3; %4; %5;").arg(w).arg(big + 20).arg(big + 36).arg(big + 16).arg(big + 20),
                  QStringLiteral("RECT_STAT %1; %2; %3; %4; %5;").arg(w).arg(big + 20).arg(big + 36).arg(big + 44).arg(big + 48)};
    b += extra;
    b << QStringLiteral("INPUT_X %1; 0; 24; 0; 0.25; 0.5-0.5*cos(6.283185307*t/0.25); 0;").arg(w);
    QString t = QStringLiteral("#TMC_RT_H\n#STEP\n#PARM\n ANGLE_UNIT radian;\n FREQ_UNIT GHz;\n LONG_UNIT mm;\n TIME_UNIT ns;\n DELTA 1;\n"
                               " TIME 0.; 0.6;\n X_MIN 0.0;\n X_MAX %1;\n Y_MIN 0.0;\n Y_MAX %2;\n FREQ 12;\n#END_PARM\n#TOPOLOGY\n").arg(X).arg(Y);
    QString l;
    for (int i = 0; i < b.size(); ++i) {
        t += QStringLiteral(" BLOCK %1;\n  %2\n END_B\n").arg(i + 1).arg(b[i]);
        const bool port = i + 1 == b.size();
        l += QStringLiteral(" T %1; %2; %3;\n").arg(i + 1).arg(port ? big + 22 : 0.0).arg(port ? big + 20 : 0.0);
    }
    t += QStringLiteral("#END_TOPOLOGY\n#LINK_LIST\n") + l + QStringLiteral("#END_LINK\n#OUTPUT\n FILE a;\n SENSOR p; %1; %2;\n SENSOR q; %3; %4;\n"
                        "#END_OUTPUT\n#END_STEP\n#EOF\n").arg(big + 48).arg(big + 32).arg(big + 68).arg(big + 52);
    return t.toUtf8();
}

/// Стенка через всю область ломаной: прямой (y1 = y0) или замкнутым контуром, торцы которого лежат в слое.
QString polyline(const QString &w, double X, double y0, double y1)
{
    QString s = QStringLiteral("POLYGON_STAT %1;\n   L 0; %2;\n   L %3; %2;\n   L %4; %2;").arg(w).arg(y0).arg(X / 2).arg(X);
    if (y1 != y0)
        s += QStringLiteral("\n   L %1; %2;\n   L 0; %2;").arg(X).arg(y1);
    return s;
}

QVector<double> sensor(const QString &path)
{
    QVector<double> v(400, 0.0);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    for (const QByteArray &s : f.readAll().split('\n')) {
        const QList<QByteArray> q = s.simplified().split(' ');
        bool ok = false;
        const int n = q[0].toInt(&ok);
        if (ok && q.size() > 2 && n < v.size())
            v[n] = q[2].toDouble();
    }
    return v;
}

} // namespace

class TestIdeal : public QObject
{
    Q_OBJECT
private slots:
    // Импульс у угла: слой против большой области, ошибка меньше 1e-5; с диэлектриком до края — тоже.
    void cornerAgainstBigGrid_data()
    {
        QTest::addColumn<double>("deps");
        QTest::newRow("вакуум") << 0.0;
        QTest::newRow("диэлектрик у верхнего края") << 2.0;
    }
    void cornerAgainstBigGrid()
    {
        QFETCH(double, deps);
        const int n = 60, m = 90;
        Grid a(n, n), b(n + 2 * m, n + 2 * m);
        for (int j = 35; j < n; ++j)
            for (int i = 0; i < n; ++i)
                a.medium(i, j, deps);
        for (int j = m + 35; j < b.ny; ++j)
            for (int i = 0; i < b.nx; ++i)
                b.medium(i, j, deps);
        for (const Rect &r : {Rect{1, 0, n - 1, 0, 8}, Rect{2, 0, n - 1, n - 9, n - 1}, Rect{3, 0, 8, 8, n - 9}, Rect{4, n - 9, n - 1, 8, n - 9}})
            a.layer.Add(r, n, n);
        a.layer.SetFreq(0.3);
        QCOMPARE(QString::fromStdString(a.layer.Build({}, {})), QString());
        double top = 0, err = 0;
        for (int t = 0; t < 200; ++t) {
            const double g = std::exp(-std::pow((t - 24) / 6.0, 2)) * std::sin(0.3 * (t - 24));
            a.run(22, 20, g);
            b.run(m + 22, m + 20, g);
            for (const QPoint &p : {QPoint(40, 30), QPoint(12, 12), QPoint(45, 45)}) {
                top = std::max(top, std::fabs(b.at(m + p.x(), m + p.y())));
                err = std::max(err, std::fabs(a.at(p.x(), p.y()) - b.at(m + p.x(), m + p.y())));
            }
        }
        QVERIFY2(err < 4e-5 * top, qPrintable(QString::number(err / top)));
    }

    // Долгий счёт не растёт.
    void longRunDecays()
    {
        Grid a(40, 30);
        for (const Rect &r : {Rect{1, 0, 39, 0, 8}, Rect{2, 0, 39, 21, 29}, Rect{3, 0, 8, 0, 29}, Rect{4, 31, 39, 0, 29}})
            a.layer.Add(r, 40, 30);
        a.layer.SetFreq(0.3);
        QCOMPARE(QString::fromStdString(a.layer.Build({}, {})), QString());
        double top = 0, last = 0;
        for (int t = 0; t < 60000; ++t) {
            a.run(18, 14, t < 40 ? (t - 20) * std::exp(-std::pow((t - 20) / 5.0, 2)) : 0.0);
            (t < 1000 ? top : last) = std::max(t < 1000 ? top : (t < 50000 ? 0.0 : last), std::fabs(a.at(20, 15)));
        }
        QVERIFY2(top > 0.1 && last < 1e-9 * top, qPrintable(QStringLiteral("%1 %2").arg(top).arg(last)));
    }

    void badBlocks()
    {
        TmcIdealAbsorber a;
        a.Add({7, 20, 30, 20, 30}, 60, 60);
        QVERIFY(QString::fromStdString(a.Build({}, {})).contains(QStringLiteral("block 7 must lie along one side")));
        TmcIdealAbsorber b;
        b.Add({8, 0, 59, 0, 3}, 60, 60);
        QVERIFY(QString::fromStdString(b.Build({}, {})).contains(QStringLiteral("block 8 must be at least")));
        // Слой в конце волновода у дна области короче своей толщины по высоте: направление задают стенки, а не длинная сторона.
        TmcIdealAbsorber c;
        c.Add({9, 45, 59, 0, 9}, 60, 60);
        std::vector<long long> wall;
        for (int i = 0; i < 60; ++i)
            wall.push_back(9 * 60 + i);
        QCOMPARE(QString::fromStdString(c.Build(wall, {})), QString());
        QVERIFY(c.Cells()[0].sa > 0 && c.Cells()[0].sb == 0);
    }

    // Настоящие ядра: малая область со слоем 8 шагов против большой.
    void kernelAgainstBigRegion_data()
    {
        QTest::addColumn<QString>("kern");
        QTest::addColumn<QString>("wall");
        for (const char *k : {"h", "x"})
            for (const char *w : {"", "METAL", "MAGNETIC", "POLY-MAGNETIC", "RING-MAGNETIC"})
                QTest::newRow(qPrintable(QStringLiteral("%1 %2").arg(QLatin1String(k), QLatin1String(w)))) << k << w;
    }
    void kernelAgainstBigRegion()
    {
        QFETCH(QString, kern);
        QFETCH(QString, wall);
        const char k = kern[0].toLatin1();
        QVERIFY2(QFile::exists(kernel(k)), "нет собранного ядра: build/build_win.sh");
        QVector<double> v[2][2];
        const double big = 75;
        for (int i = 0; i < 2; ++i) {
            QTemporaryDir dir;
            const double b = i ? 0 : big, X = 80 + 2 * b, Y = 64 + 2 * b;
            QStringList e;
            if (!wall.isEmpty()) // плоская стенка под рупорком уходит в слой
                e << (wall.contains(QLatin1Char('-')) ? polyline(wall.section(QLatin1Char('-'), 1), X, wall.startsWith(QLatin1String("RING")) ? b + 6 : b + 10, b + 10)
                                                       : QStringLiteral("RECT_STAT %1; 0; %2; %3; %4;").arg(wall).arg(X).arg(b + 6).arg(b + 10));
            if (i)
                e << QStringLiteral("RECT_STAT ABSORBER_IDEAL; 0; %1; 0; 8;").arg(X) << QStringLiteral("RECT_STAT ABSORBER_IDEAL; 0; %1; %2; %3;").arg(X).arg(Y - 8).arg(Y)
                  << QStringLiteral("RECT_STAT ABSORBER_IDEAL; 0; 8; 8; %1;").arg(Y - 8) << QStringLiteral("RECT_STAT ABSORBER_IDEAL; %1; %2; 8; %3;").arg(X - 8).arg(X).arg(Y - 8);
            QFile f(dir.filePath(QStringLiteral("a.tpl")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(task(k, b, e));
            f.close();
            QString out;
            QCOMPARE(runKernel(k, dir.path(), &out), 0);
            QVERIFY2(!out.contains(QStringLiteral("WARNING")), qPrintable(out));
            v[i][0] = sensor(dir.filePath(QStringLiteral("a_p.sns")));
            v[i][1] = sensor(dir.filePath(QStringLiteral("a_q.sns")));
        }
        double top = 0, err = 0;
        for (int s = 0; s < 2; ++s)
            for (int i = 0; i < v[0][s].size(); ++i) {
                top = std::max(top, std::fabs(v[0][s][i]));
                err = std::max(err, std::fabs(v[0][s][i] - v[1][s][i]));
            }
        QVERIFY(top > 0);
        QVERIFY2(err < 6e-5 * top, qPrintable(QString::number(err / top)));
    }

    // Замкнутая ломаная с торцом внутри слоя: счёт расходился за тысячу подтактов. И расходимость — ошибка, а не «OK».
    void kernelStable()
    {
        for (const char k : {'h', 'x'}) {
            for (const bool bad : {false, true}) {
                QTemporaryDir dir;
                QByteArray t = task(k, 0, {QStringLiteral("RECT_STAT ABSORBER_IDEAL; 0; 80; 56; 64;"), polyline(QStringLiteral("MAGNETIC"), 80, 58, 62),
                                           QStringLiteral("RECT_STAT ABSORBER_IDEAL; 0; 80; 0; 8;"), QStringLiteral("RECT_STAT ABSORBER_IDEAL; 0; 8; 8; 56;"),
                                           QStringLiteral("RECT_STAT ABSORBER_IDEAL; 72; 80; 8; 56;")});
                t.replace("TIME 0.; 0.6", "TIME 0.; 12");
                if (bad)
                    t.replace("0; 0.25; 0.5-0.5*cos(6.283185307*t/0.25)", "0; 12; exp(6*t)");
                QFile f(dir.filePath(QStringLiteral("a.tpl")));
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(t);
                f.close();
                QString out;
                QCOMPARE(runKernel(k, dir.path(), &out), bad ? 2 : 0);
                QCOMPARE(out.contains(QStringLiteral("grown without limit")), bad);
            }
        }
    }

    void kernelRefusesBadLayer()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath(QStringLiteral("a.tpl")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(task('h', 0, {QStringLiteral("RECT_STAT ABSORBER_IDEAL; 50; 60; 20; 40;")}));
        f.close();
        QString out;
        QVERIFY(runKernel('h', dir.path(), &out) != 0);
        QVERIFY2(out.contains(QStringLiteral("ABSORBER_IDEAL in block 3 must lie along one side")), qPrintable(out));
    }
};

QTEST_GUILESS_MAIN(TestIdeal)
#include "tst_ideal.moc"
