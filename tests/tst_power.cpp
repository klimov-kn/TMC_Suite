/// @file tst_power.cpp
/// @brief Окна «Баланс мощности и КПД» и «Сравнение с точным решением» на прогонах ядер: рупор без потерь и с потерями,
///        слои поперёк волновода. Слои и излучённую мощность окна находят сами — по заданию и файлам рядом с `.s`.
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QProcess>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#include "TmcPowerBalance.h"
#include "familywindow.h"
#include "mapwidget.h"
#include "seriesdialog.h"
#include "balancewindow.h"
#include "i18n/tmci18n.h"
#include "referencewindow.h"

#include "../src/tpl_designer/src/core/cp1251.h"
#include "../src/tpl_designer/src/core/emitter.h"
#include "../src/tpl_designer/src/core/paramseries.h"
#include "../src/tpl_designer/src/core/tplreader.h"

namespace {

/// Задание рупора: 100 x 100 мм, поглотитель с трёх сторон, ДН и S на частоте 9 ГГц.
QByteArray horn(const QByteArray &extra, double absorber = 4)
{
    const QByteArray a = QByteArray::number(absorber), b = QByteArray::number(100 - absorber);
    QByteArrayList blocks{"RECT_STAT METAL; 0; 20; 34; 35;", "RECT_STAT METAL; 0; 20; 65; 66;",
                          "POLYGON_STAT METAL;\r\n   L 20; 35;\r\n   L 60; 20;\r\n   L 60; 19;\r\n   L 20; 34;",
                          "POLYGON_STAT METAL;\r\n   L 20; 65;\r\n   L 60; 80;\r\n   L 60; 81;\r\n   L 20; 66;",
                          "RECT_STAT ABSORBER; 0; 100; 0; " + a + ";", "RECT_STAT ABSORBER; 0; 100; " + b + "; 100;",
                          "RECT_STAT ABSORBER; " + b + "; 100; 0; 100;"};
    if (!extra.isEmpty())
        blocks << extra;
    blocks << "INPUT_X ; 35; 65; 0; 20; 1-exp(-(t/0.5)^2); 0;";
    QByteArray t = "#TMC_RT_H\r\n#STEP\r\n#PARM\r\n ANGLE_UNIT gradus;\r\n FREQ_UNIT GHz;\r\n LONG_UNIT mm;\r\n TIME_UNIT ns;\r\n DELTA 1;\r\n"
                   " TIME 0.; 12;\r\n X_MIN 0.0;\r\n X_MAX 100;\r\n Y_MIN 0.0;\r\n Y_MAX 100;\r\n FREQ 9;\r\n#END_PARM\r\n#TOPOLOGY\r\n";
    for (int i = 0; i < blocks.size(); ++i)
        t += " BLOCK " + QByteArray::number(i + 1) + ";\r\n  " + blocks[i] + "\r\n END_B\r\n";
    t += "#END_TOPOLOGY\r\n#LINK_LIST\r\n";
    for (int i = 0; i < blocks.size(); ++i)
        t += " T " + QByteArray::number(i + 1) + "; 0; 0;\r\n";
    return t + "#END_LINK\r\n#OUTPUT\r\n FILE horn;\r\n SMATRIX horn; 9; 8; 11;\r\n FIELD_DISTRIBUTION_M horn; 9; 8; 11;\r\n#END_OUTPUT\r\n#END_STEP\r\n#EOF\r\n";
}

/// Задание со слоями: тракт 40 x 160 мм, шаг задания на каждую частоту.
QByteArray slab(const QByteArrayList &layers)
{
    QByteArray t = "#TMC_RT_H\r\n";
    for (const QByteArray f : {"5", "6", "7"}) {
        QByteArrayList blocks{"RECT_STAT METAL; 0; 160; 1.5; 2;", "RECT_STAT METAL; 0; 160; 42; 42.5;"};
        blocks += layers;
        blocks << "INPUT_X ; 2; 42; 0; 24; 1-exp(-(t/2)^2); 0;" << "INPUT_X ; 2; 42; 900; 999; 0; 0;";
        t += "#STEP\r\n#PARM\r\n ANGLE_UNIT radian;\r\n FREQ_UNIT GHz;\r\n LONG_UNIT mm;\r\n TIME_UNIT ns;\r\n DELTA 0.5;\r\n TIME 0.; 24;\r\n"
             " X_MIN 0.0;\r\n X_MAX 160;\r\n Y_MIN 0.0;\r\n Y_MAX 44;\r\n FREQ " + f + ";\r\n#END_PARM\r\n#TOPOLOGY\r\n";
        for (int i = 0; i < blocks.size(); ++i)
            t += " BLOCK " + QByteArray::number(i + 1) + ";\r\n  " + blocks[i] + "\r\n END_B\r\n";
        t += "#END_TOPOLOGY\r\n#LINK_LIST\r\n";
        for (int i = 0; i < blocks.size(); ++i)
            t += " T " + QByteArray::number(i + 1) + (i + 1 == blocks.size() ? "; 160; 0;\r\n" : "; 0; 0;\r\n");
        t += "#END_LINK\r\n#OUTPUT\r\n FILE slab;\r\n SMATRIX slab; " + f + "; 16; 23;\r\n#END_OUTPUT\r\n#END_STEP\r\n";
    }
    return t + "#EOF\r\n";
}

double cell(const QTableWidget *t, int row, const char *en)
{
    for (int c = 0; c < t->columnCount(); ++c)
        if (t->horizontalHeaderItem(c)->text().startsWith(QLatin1String(en)))
            return t->item(row, c)->text().replace(QChar(0x2212), QLatin1Char('-')).toDouble();
    return NAN;
}

} // namespace

class TestPower : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        tmci18n::setSetting(tmci18n::Lang::En);
        start("h", "horn", false, horn(""));
        start("x", "horn", true, horn("RECT_STAT_S 0.05; 30; 40; 25; 75;"));
        start("touch", "horn", false, horn("", 9));
        start("eps", "slab", false, slab({"RECT_STAT 2; 70; 82; 1; 43;", "RECT_STAT 0.5; 90; 100; 1; 43;"}));
        start("profile", "slab", true, slab({"RECT_STAT_N 4e17*exp(-((x-76)*(x-76))/16); 70; 82; 1; 43;", "RECT_STAT_S 0.02; 82; 90; 1; 43;"}));
    }

    /// Серия по N из окна TPL Designer, один прогон ядра X, семейство кривых в окне вьювера; каждая кривая — против точной.
    void seriesOverDensity()
    {
        QTemporaryDir work;
        QFile f(work.filePath(QStringLiteral("slab.tpl")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(slab({"RECT_STAT_N 400000000000000000.0; 70; 82; 1; 43;"}));
        f.close();
        const tpl::ReadResult read = tpl::readTplFile(f.fileName());
        QVERIFY(read.ok());
        tpl::Project p = read.project;
        p.kernel = tpl::Kernel::X;
        QVERIFY(SeriesDialog::possible(p));
        SeriesDialog d(p);
        QCOMPARE(d.findChild<QComboBox *>(QStringLiteral("seriesParam"))->currentData().toInt(), int(tpl::SeriesParam::N));
        d.findChild<QLineEdit *>(QStringLiteral("seriesFrom"))->setText(QStringLiteral("1e17"));
        d.findChild<QLineEdit *>(QStringLiteral("seriesTo"))->setText(QStringLiteral("4e17"));
        d.findChild<QSpinBox *>(QStringLiteral("seriesCount"))->setValue(4);
        shot(&d, "series_dialog");
        QVERIFY2(d.result().variants.size() == 4, qPrintable(d.findChild<QLabel *>(QStringLiteral("seriesNote"))->text()));
        QCOMPARE(d.result().variants[1].tag, QStringLiteral("N2e17"));

        const tpl::Diagnostics check = tpl::validate(d.result());
        QVERIFY2(check.errors.isEmpty(), qPrintable(check.errors.join('\n')));
        const QVector<tpl::TaskChunk> chunks = tpl::emitChunks(d.result());
        QCOMPARE(chunks.size(), 1);
        const auto write = [&work](const QString &name, const QString &text) {
            QFile out(work.filePath(name));
            QVERIFY(out.open(QIODevice::WriteOnly));
            out.write(tpl::taskBytes(text));
        };
        write(QStringLiteral("slab.tpl"), chunks[0].tpl);
        if (!chunks[0].stepH.isEmpty())
            write(chunks[0].stepHName, chunks[0].stepH);
        const QString kernel = QStandardPaths::findExecutable(QStringLiteral("planarrt_x"), {QStringLiteral(TMC_KERNEL_DIR)});
        if (kernel.isEmpty())
            QSKIP("the kernel is not built");
        QProcess k;
        k.setWorkingDirectory(work.path());
        k.start(kernel, {f.fileName(), QStringLiteral("/Arb")});
        QVERIFY(k.waitForFinished(120000));
        QVERIFY2(k.exitCode() == 0, k.readAll().constData());

        std::vector<FamilyFile> files;
        for (const QString &n : QDir(work.path()).entryList({QStringLiteral("*.s")})) {
            const NetworkFile one = networkFile(work.filePath(n));
            files.push_back({one, taskInfo(one.path)});
        }
        QCOMPARE(files.size(), size_t(4));
        const TaskFile task = taskOf(files[1].file.path);
        QCOMPARE(task.project.output.sMatrixFile, QStringLiteral("slab"));
        QCOMPARE(task.project.variants.size(), 4);
        QCOMPARE(task.project.variants[task.variant].tag, QStringLiteral("N2e17"));
        for (int i = 0; i < 4; ++i) {
            QCOMPARE(files[size_t(i)].task.n, (i + 1) * 1e17);
            tmcslab::Slab s;
            s.width = 40;
            s.layers = {{12, 1, 0, (i + 1) * 1e17}};
            for (size_t j = 0; j < 3; ++j) {
                const double truth = std::abs(tmcslab::slabResponse(s, files[size_t(i)].file.freq[j]).s21), got = std::abs(files[size_t(i)].file.s[j][2]);
                QVERIFY2(std::fabs(truth - got) < 0.004, qPrintable(QStringLiteral("%1 %2: %3 / %4").arg(i).arg(j).arg(got).arg(truth)));
            }
        }
        FamilyWindow w([files]() { return files; }, []() { return size_t(0); }, {}, nullptr, nullptr);
        w.show();
        QCOMPARE(w.findChild<QComboBox *>(QStringLiteral("param"))->currentData().toInt(), 0);
        QCOMPARE(w.findChild<QTableWidget *>(QStringLiteral("family"))->rowCount(), 4);
        shot(&w, "family_curves");
        w.findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(FAMILY_VIEW_PARAMETER);
        shot(&w, "family_parameter");
        w.findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(FAMILY_VIEW_MAP);
        shot(&w, "family_map");
        const tmcsens::Grid &g = w.findChild<MapWidget *>()->data();
        QVERIFY(g.nx > 0 && std::fabs(g.y0 - 1e17) < 1e10);
        // Угол карты — сама рассчитанная точка.
        QVERIFY(std::fabs(g.at(g.nx - 1, g.ny - 1) - 20 * std::log10(std::abs(files[3].file.s[2][2]))) < 0.01);
    }

    void balanceWithoutLoss()
    {
        BalanceWindow *w = balance("h");
        const QTableWidget *t = w->findChild<QTableWidget *>(QStringLiteral("balance"));
        const double back = cell(t, 0, "Reflected"), out = cell(t, 0, "Radiated"), rest = cell(t, 0, "Absorbed"), eta = cell(t, 0, "Radiation eff");
        qInfo("no loss: reflected %.3f, radiated %.3f, rest %.3f, efficiency %.3f; %s", back, out, rest, eta, qPrintable(w->note()));
        QVERIFY(out > 90 && std::fabs(rest) < 1 && std::fabs(eta - 100) < 1);
        QVERIFY(w->note().contains(QStringLiteral("no absorbing media")) && !w->note().contains(QStringLiteral("WARNING")));
        shot(w, "balance");
        delete w;
    }

    void balanceWithLoss()
    {
        BalanceWindow *w = balance("x");
        const QTableWidget *t = w->findChild<QTableWidget *>(QStringLiteral("balance"));
        const double back = cell(t, 0, "Reflected"), out = cell(t, 0, "Radiated"), rest = cell(t, 0, "Absorbed"), eta = cell(t, 0, "Radiation eff");
        qInfo("loss: reflected %.3f, radiated %.3f, absorbed %.3f, efficiency %.3f", back, out, rest, eta);
        QVERIFY(rest > 10 && rest < 90 && std::fabs(eta - 100 * out / (100 - back)) < 0.1);
        delete w;
    }

    /// Поглотитель на контуре ДН: мощность неверна, и окно об этом говорит.
    void contourInAbsorber()
    {
        BalanceWindow *w = balance("touch");
        QVERIFY2(w->note().contains(QStringLiteral("not reliable")), qPrintable(w->note()));
        delete w;
    }

    void layersFromTask_data()
    {
        QTest::addColumn<QByteArray>("run");
        QTest::addColumn<double>("tolerance");
        QTest::newRow("two dielectrics") << QByteArray("eps") << 0.004;
        QTest::newRow("plasma profile and loss") << QByteArray("profile") << 0.006;
    }

    void layersFromTask()
    {
        QFETCH(QByteArray, run);
        QFETCH(double, tolerance);
        const std::vector<NetworkFile> f = files(run);
        QVERIFY(!f.empty());
        auto *w = new ReferenceWindow([f]() { return f; }, []() { return size_t(0); }, REFERENCE_VIEW_MAGNITUDE, nullptr, nullptr);
        w->show();
        QCOMPARE(w->findChild<QDoubleSpinBox *>(QStringLiteral("width"))->value(), 40.0);
        QCOMPARE(w->findChild<QDoubleSpinBox *>(QStringLiteral("before"))->value(), 70.0);
        const QTableWidget *layers = w->findChild<QTableWidget *>(QStringLiteral("layers")), *t = w->findChild<QTableWidget *>(QStringLiteral("deviation"));
        QVERIFY(run == "eps" ? layers->rowCount() == 3 : layers->rowCount() > 40);
        QVERIFY2(w->note().contains(QStringLiteral("come from the task slab.tpl")), qPrintable(w->note()));
        for (int r = 0; r < 2; ++r) {
            qInfo("%s: |S| %.5f, with phase %.5f", run.constData(), cell(t, r, "Largest |S|"), cell(t, r, "Largest difference with"));
            QVERIFY(cell(t, r, "Largest |S|") < tolerance && cell(t, r, "Largest difference with") < 1.5 * tolerance);
            QCOMPARE(cell(t, r, "Frequencies"), 3.0);
        }
        shot(w, "reference_" + run);
        // Правка слоя меняет решение; «Взять из задания» возвращает прежнее.
        const double was = cell(t, 0, "Largest |S|");
        w->findChild<QTableWidget *>(QStringLiteral("layers"))->item(0, 1)->setText(QStringLiteral("5.5"));
        QVERIFY(cell(t, 0, "Largest |S|") > 0.05);
        QVERIFY(w->note().contains(QStringLiteral("by hand")));
        w->findChild<QPushButton *>(QStringLiteral("fromTask"))->click();
        QCOMPARE(cell(t, 0, "Largest |S|"), was);
        delete w;
    }

    /// Для рупора точного решения нет — окно называет причину.
    void noExactSolution()
    {
        const std::vector<NetworkFile> f = files("h");
        ReferenceWindow w([f]() { return f; }, []() { return size_t(0); }, REFERENCE_VIEW_DB, nullptr, nullptr);
        QVERIFY2(!w.note().isEmpty(), qPrintable(w.note()));
        qInfo("%s", qPrintable(w.note()));
    }

private:
    QTemporaryDir m_dir;
    std::map<QByteArray, std::unique_ptr<QProcess>> m_runs;

private slots:
    /// Частоты шагами из TPL Designer: у каждой свои «_f9.DAT» и «_f9.t», излучение считается на каждой.
    void radiationOverSteps()
    {
        QTemporaryDir work;
        QFile f(work.filePath(QStringLiteral("horn.tpl")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(horn("RECT_STAT_S 0.05; 30; 40; 25; 75;"));
        f.close();
        const tpl::ReadResult read = tpl::readTplFile(f.fileName());
        QVERIFY(read.ok());
        tpl::Project p = read.project;
        p.kernel = tpl::Kernel::X;
        p.freqs = {8.5, 9};
        const QVector<tpl::TaskChunk> chunks = tpl::emitChunks(p);
        QCOMPARE(chunks.size(), 1);
        const auto write = [&work](const QString &name, const QString &text) {
            QFile out(work.filePath(name));
            QVERIFY(out.open(QIODevice::WriteOnly));
            out.write(tpl::taskBytes(text));
        };
        write(QStringLiteral("horn.tpl"), chunks[0].tpl);
        if (!chunks[0].stepH.isEmpty())
            write(chunks[0].stepHName, chunks[0].stepH);
        const QString kernel = QStandardPaths::findExecutable(QStringLiteral("planarrt_x"), {QStringLiteral(TMC_KERNEL_DIR)});
        if (kernel.isEmpty())
            QSKIP("the kernel is not built");
        QProcess k;
        k.setWorkingDirectory(work.path());
        k.start(kernel, {f.fileName(), QStringLiteral("/Arb")});
        QVERIFY(k.waitForFinished(120000));
        QVERIFY2(k.exitCode() == 0, k.readAll().constData());
        const QStringList made = QDir(work.path()).entryList({QStringLiteral("*.DAT")});
        QVERIFY2(made.size() == 2, qPrintable(made.join(' ')));
        const QString s = work.filePath(QStringLiteral("horn.s"));
        const Radiated r = radiatedPower(s, taskOf(s));
        QVERIFY2(r.problem.isEmpty() && r.part.size() == 2, qPrintable(QStringLiteral("%1 %2").arg(r.problem).arg(r.part.size())));
        const NetworkFile n = networkFile(s);
        for (size_t i = 0; i < 2; ++i) {
            QVERIFY(std::fabs(r.freq[i] - (i ? 9 : 8.5)) < 1e-6);
            const double accepted = 1 - std::norm(n.s[i][0]);
            QVERIFY2(r.part[i] > 0.05 && r.part[i] < 0.98 * accepted, qPrintable(QStringLiteral("%1 %2").arg(r.part[i]).arg(accepted)));    // часть поглощена
        }
    }

private:
    void start(const QByteArray &name, const QString &base, bool x, const QByteArray &task)
    {
        const QString kernel = QStandardPaths::findExecutable(x ? "planarrt_x" : "planarrt_h", {QStringLiteral(TMC_KERNEL_DIR)});
        if (kernel.isEmpty())
            return;
        QDir(m_dir.path()).mkdir(name);
        QFile f(m_dir.filePath(name + QLatin1Char('/') + base + QStringLiteral(".tpl")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(task);
        f.close();
        auto &p = m_runs[name] = std::make_unique<QProcess>();
        p->setWorkingDirectory(m_dir.filePath(name));
        p->start(kernel, {f.fileName(), "/Arb"});
    }

    std::vector<NetworkFile> files(const QByteArray &run)
    {
        std::vector<NetworkFile> out;
        if (!m_runs.count(run))
            return out;
        QProcess &p = *m_runs[run];
        if (p.state() != QProcess::NotRunning)
            p.waitForFinished(100000);
        if (p.exitCode()) {
            qWarning("%s", p.readAll().constData());
            return out;
        }
        for (const QString &n : QDir(m_dir.filePath(run)).entryList({QStringLiteral("*.s")})) {
            out.push_back(networkFile(m_dir.filePath(run + QLatin1Char('/') + n)));
        }
        return out;
    }

    static NetworkFile networkFile(const QString &path)
    {
        NetworkFile f;
        f.name = QFileInfo(path).fileName();
        f.path = path;
        const TmcMatrixFile m = TmcReadMatrixFile(path.toLocal8Bit().constData());
        for (const auto &port : m.ports)
            f.ports << QString::number(port.first);
        for (const double v : m.freq)
            f.freq.push_back(v * 1e-9);
        f.s = m.s;
        return f;
    }

    BalanceWindow *balance(const QByteArray &run)
    {
        const std::vector<NetworkFile> f = files(run);
        auto *w = new BalanceWindow([f]() { return f; }, []() { return size_t(0); }, nullptr);
        w->show();
        return w;
    }

    static void shot(QWidget *w, const QByteArray &name)
    {
        if (const QByteArray shots = qgetenv("TMC_SHOTS"); !shots.isEmpty()) {
            tmci18n::setSetting(tmci18n::Lang::Ru);
            QCoreApplication::processEvents();
            w->grab().save(QString::fromLocal8Bit(shots + "/" + name + ".png"));
            tmci18n::setSetting(tmci18n::Lang::En);
        }
    }
};

QTEST_MAIN(TestPower)
#include "tst_power.moc"
