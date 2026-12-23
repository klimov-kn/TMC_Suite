/// @file tst_medium.cpp
/// @brief FieldView: карты среды, линия отсечки и карта поглощаемой мощности — против формул и против S-матрицы настоящего ядра X.
#include "fieldpane.h"
#include "i18n/tmci18n.h"
#include "mainwindow.h"
#include "maximumdocument.h"
#include "taskinfo.h"

#include <QAction>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <cstring>
#include <memory>
#include <set>

using namespace fieldview;

namespace {

constexpr double kE = 1.602176634e-19, kM = 9.1093837015e-31, kEps0 = 8.8541878128e-12, kW = 2 * 3.14159265358979323846 * 6e9;
/// Концентрация, при которой f_p = 6 ГГц.
const double kCritical = kW * kW * kEps0 * kM / (kE * kE);

/// Тракт 40 x 160 мм со слоями, 6 ГГц.
QByteArray task(const QByteArray &name, const QByteArrayList &layers, const QByteArray &time)
{
    QByteArrayList blocks{"RECT_STAT METAL; 0; 160; 1; 2;", "RECT_STAT METAL; 0; 160; 42; 43;"};
    blocks += layers;
    blocks << "INPUT_X ; 2; 42; 0; " + time + "; 1-exp(-t*t); 0;" << "INPUT_X ; 2; 42; 900; 999; 0; 0;";
    QByteArray t = "#TMC_RT_H\r\n#STEP\r\n#PARM\r\n ANGLE_UNIT radian;\r\n FREQ_UNIT GHz;\r\n LONG_UNIT mm;\r\n TIME_UNIT ns;\r\n DELTA 1;\r\n TIME 0.; "
                   + time + ";\r\n X_MIN 0.0;\r\n X_MAX 160;\r\n Y_MIN 0.0;\r\n Y_MAX 44;\r\n FREQ 6;\r\n#END_PARM\r\n#TOPOLOGY\r\n";
    for (int i = 0; i < blocks.size(); ++i)
        t += " BLOCK " + QByteArray::number(i + 1) + ";\r\n  " + blocks[i] + "\r\n END_B\r\n";
    t += "#END_TOPOLOGY\r\n#LINK_LIST\r\n";
    for (int i = 0; i < blocks.size(); ++i)
        t += " T " + QByteArray::number(i + 1) + (i + 1 == blocks.size() ? "; 160; 0;\r\n" : "; 0; 0;\r\n");
    t += "#END_LINK\r\n#OUTPUT\r\n FILE " + name + ";\r\n TOPOLOGY;\r\n";
    if (time != "0.1")
        t += " SMATRIX " + name + "; 6; 9; 9.6666667;\r\n FIELD_DISTRIBUTION_M " + name + "; 6; 9; 9.6666667;\r\n";
    return t + "#END_OUTPUT\r\n#END_STEP\r\n#EOF\r\n";
}

/// Места линии отсечки вдоль X в середине тракта, мм.
std::set<int> lines(const TopologyFile &t)
{
    std::set<int> x;
    for (const TopSegment &s : t.cutoff())
        if (std::min(s.y1, s.y2) < 0.022 && std::max(s.y1, s.y2) >= 0.022)
            x.insert(int(std::lround((t.xMin() + (s.x1 + s.x2) / 2) * 1e4)));   // десятые доли мм
    return x;
}

} // namespace

class TestMedium : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    std::vector<std::unique_ptr<QProcess>> m_runs;
    std::unique_ptr<MainWindow> m_w;

    void start(const QByteArray &name, const QByteArrayList &layers, const QByteArray &time = "0.1", const QByteArray &whole = {})
    {
        const QString kernel = QStandardPaths::findExecutable(QStringLiteral("planarrt_x"), {QStringLiteral(TMC_KERNEL_DIR)});
        QFile f(m_dir.filePath(name + ".tpl"));
        if (kernel.isEmpty() || !f.open(QIODevice::WriteOnly))
            return;
        f.write(whole.isEmpty() ? task(name, layers, time) : whole);
        f.close();
        m_runs.push_back(std::make_unique<QProcess>());
        m_runs.back()->setWorkingDirectory(m_dir.path());
        m_runs.back()->start(kernel, {f.fileName(), QStringLiteral("/Arb")});
    }
    TopologyFile topology(const char *name)
    {
        TopologyFile t;
        QString error;
        if (!t.read(m_dir.filePath(QLatin1String(name) + QStringLiteral(".tt")), &error))
            qWarning("%s", qPrintable(error));
        return t;
    }
    void shot(FieldPane *p, const char *name)
    {
        if (const QByteArray dir = qgetenv("TMC_SHOTS"); !dir.isEmpty())
            p->grabImage().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("test"));
        QCoreApplication::setApplicationName(QStringLiteral("medium"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
        tmci18n::setSetting(tmci18n::Lang::En);
        const QByteArray gauss = "*exp(-((x-80)*(x-80))/400); 40; 120; 0; 44;";
        start("plain", {"RECT_STAT_N 9e17" + gauss}, "9.8");
        start("magnet", {"RECT_STAT_N 9e17" + gauss, "RECT_STAT_B 0.08; 38; 122; 0; 44;"});
        start("sharp", {"RECT_STAT_N 9e17; 60; 100; 0; 44;"});
        start("loss", {"RECT_STAT_N 4e17; 70; 82; 1; 43;", "RECT_STAT_S 0.02; 74; 90; 1; 43;"}, "9.8");
        // Серия по N, как её пишет TPL Designer: шаг на вариант, файлы gate_N2e17, gate_N6e17…
        QByteArray gate = "#TMC_RT_H\r\n";
        for (const QByteArray n : {"9e17", "2e17", "6e17"}) {
            QByteArray one = task("gate_N" + n, {"RECT_STAT_N " + n + "*exp(-((x-80)*(x-80))/400); 40; 120; 0; 44;"}, "9.8");
            gate += one.mid(11).chopped(6);
        }
        start("gate", {}, "9.8", gate + "#EOF\r\n");
        if (m_runs.empty())
            QSKIP("the kernel is not built");
        for (auto &r : m_runs) {
            QVERIFY(r->waitForFinished(120000));
            QVERIFY2(r->exitCode() == 0, r->readAll().constData());
        }
        m_w = std::make_unique<MainWindow>();
        m_w->resize(1100, 700);
        m_w->show();
    }
    void cleanupTestCase() { m_w.reset(); }

    void frequencyAndRatio()
    {
        for (const char *name : {"plain", "magnet", "sharp"}) {
            const TopologyFile t = topology(name);
            QVERIFY2(std::fabs(t.frequency() / 6e9 - 1) < 1e-6, qPrintable(QString::number(t.frequency())));
            const size_t k = size_t(22 * t.nX() + int(std::lround((0.08 - t.xMin()) / t.delta())));
            QVERIFY(std::fabs(t.grid(kGridRatio)[k] / std::sqrt(9e17 / kCritical) - 1) < 1e-6);
            QCOMPARE(t.hasGrid(kGridWave), qstrcmp(name, "magnet") == 0);
            QVERIFY(!t.hasGrid(kGridSigma));
        }
    }

    /// Плавный профиль: линии там, где f_p = f; с магнитным полем — там, где X = 1 -+ Y, а резонанс не принят за отсечку.
    void cutoffPlace()
    {
        const auto place = [](double x) { return 20 * std::sqrt(std::log(9e17 / kCritical / x)); };
        const auto check = [&](const char *name, const std::vector<double> &half) {
            const std::set<int> got = lines(topology(name));
            QStringList text;
            for (int x : got)
                text << QString::number(x / 10.0);
            QVERIFY2(got.size() == 2 * half.size(), qPrintable(text.join(' ')));
            for (double h : half)
                for (double x : {80 - h, 80 + h})
                    QVERIFY2(std::any_of(got.begin(), got.end(), [&](int g) { return std::fabs(g / 10.0 - x) < 0.15; }),
                             qPrintable(QString::number(x) + ": " + text.join(' ')));
        };
        check("plain", {place(1)});
        const double y = kE * 0.08 / kM / kW;
        check("magnet", {place(1 - y), place(1 + y)});
        const std::set<int> sharp = lines(topology("sharp"));
        QCOMPARE(sharp.size(), size_t(2));
        QVERIFY(std::abs(*sharp.begin() - 600) <= 10 && std::abs(*sharp.rbegin() - 1000) <= 10);
    }

    /// Поглощённая мощность по карте — та же, что 1 - |S11|^2 - |S21|^2.
    void lossEqualsBalance()
    {
        FieldPane *p = m_w->openFile(m_dir.filePath(QStringLiteral("loss.AMP")));
        QVERIFY(p && p->document()->hasData());
        const double sigma = p->document()->topology().grid(kGridSigma)[size_t(22 * p->document()->nX() + 85)];
        QVERIFY2(std::fabs(sigma / 0.02 - 1) < 1e-6, qPrintable(QString::number(sigma)));
        QVERIFY(m_w->action("ID_FIELD_LOSS")->isEnabled());
        m_w->action("ID_FIELD_LOSS")->trigger();
        FieldPane *m = m_w->activePane();
        const auto d = std::dynamic_pointer_cast<LossDocument>(m->document());
        QVERIFY(m != p && d);
        QTRY_COMPARE(d->counted(), 1);
        QFile f(m_dir.filePath(QStringLiteral("loss.s")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray s = f.readAll();
        double v[8];    // последняя запись: S11, пусто, S21, пусто
        std::memcpy(v, s.constData() + s.size() - 66, sizeof v);
        const double lost = 1 - v[0] * v[0] - v[1] * v[1] - v[4] * v[4] - v[5] * v[5];
        qInfo("lost by S %g, by the map %g; %s", lost, 2 * d->total(), qPrintable(d->frameNote(0)));
        QVERIFY(lost > 0.05 && std::fabs(2 * d->total() - lost) < 0.002);
        QCOMPARE(m->valueName(), QStringLiteral("p, W/m²"));
        // Обе карты одного поля — разные окна.
        FieldPane *most = m_w->openMaximum(p);
        QVERIFY(most != m && m_w->openMaximum(p, true) == m && m_w->openMaximum(p) == most);
        QVERIFY(!m_w->action("ID_FIELD_LOSS")->isEnabled());
        shot(m, "fv_loss");
    }

    /// Серия тактов: энергия — интеграл sigma u^2 по времени.
    void energyOverFrames()
    {
        if (const QByteArray dir = qgetenv("TMC_SHOTS"); !dir.isEmpty())
            QFile::copy(m_dir.filePath(QStringLiteral("gate.tpl")), QString::fromLocal8Bit(dir) + QStringLiteral("/gate.tpl"));
        QVERIFY(QFile::copy(m_dir.filePath(QStringLiteral("loss.tt")), m_dir.filePath(QStringLiteral("pulse.tt"))));
        const TopologyFile t = topology("pulse");
        QByteArray all;
        for (int k = 0; k < 3; ++k) {
            all += "#TMC_GraphicsOutputFieldFile FormVer2.0 2000 \r\n#TMCGROFLD_nT " + QByteArray::number(k + 1) + "\r\n#TMCGROFLD_Time "
                   + QByteArray::number((k + 1) * 1e-9) + "\r\n#TMCGROFLD_Delta 0.001\r\n#TMCGROFLD_Xmin " + QByteArray::number(t.xMin())
                   + "\r\n#TMCGROFLD_Ymin " + QByteArray::number(t.yMin()) + "\r\n#TMCGROFLD_Accuracy 8\r\n#TMCGROFLD_LongUnit mm 0.001\r\n"
                     "#TMCGROFLD_TimeUnit ns 1e-09\r\n#TMCGROFLD_nX " + QByteArray::number(t.nX()) + "\r\n#TMCGROFLD_nY " + QByteArray::number(t.nY());
            const double u = k + 1;
            for (int i = 0; i < t.nY(); ++i) {
                all += "\r\n";
                for (int j = 0; j < t.nX(); ++j)
                    all.append(reinterpret_cast<const char *>(&u), sizeof u);
            }
        }
        QFile f(m_dir.filePath(QStringLiteral("pulse.ex.frames")));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(all) == all.size());
        f.close();
        FieldPane *m = m_w->openMaximum(m_w->openFile(f.fileName()), true);
        const auto d = std::dynamic_pointer_cast<LossDocument>(m->document());
        QTRY_COMPARE(d->counted(), 3);
        double sigma = 0;
        for (double v : t.grid(kGridSigma))
            sigma += v;
        const double expected = sigma * 1e-6 * std::sqrt(2.0) * 376.730313 * 1e-3 * (4 + 9) * 1e-9;
        QVERIFY2(std::fabs(d->total() / expected - 1) < 1e-6, qPrintable(d->frameNote(0)));
        QCOMPARE(m->valueName(), QStringLiteral("w, J/m²"));
    }

    /// Анимация серии: такты — варианты по возрастанию N, у каждого своя линия отсечки.
    void seriesAnimation()
    {
        FieldPane *p = m_w->openFile(m_dir.filePath(QStringLiteral("gate_N6e17.AMP")));
        QVERIFY(m_w->action("ID_FIELD_SERIES")->isEnabled());
        const TaskFile file = taskOf(p->document()->path());
        QVERIFY2(seriesFiles(p->document()->path()).size() == 3, qPrintable(QStringLiteral("%1: variant %2 of %3, %4").arg(file.path).arg(file.variant)
                 .arg(file.project.variants.size()).arg(file.project.output.signalFile)));
        FieldPane *m = m_w->openSeries(p);
        QVERIFY(m && m->document()->isVariants());
        QCOMPARE(m->frameCount(), 3);
        QCOMPARE(m->frame(), 0);
        QVERIFY(m->playing() && m->hold() == 12);
        m->setPlaying(false);
        // Бегущая волна: |E(t)| не больше амплитуды, через полпериода знак обратный, волна уходит от входа 1.
        QVERIFY(m->document()->isWave());
        const auto e = [&]() { return m->document()->frame(0)->values; };
        const std::vector<float> e0 = e();
        m->advanceWave(0.05);
        const std::vector<float> e1 = e();
        m->advanceWave(0.45);
        const std::vector<float> e2 = e();
        m->setWave(false);
        const std::vector<float> a = e();
        const int nX = m->document()->nX(), mid = m->document()->nY() / 2 * nX;
        double worst = 0, over = 0, right = 0, left = 0;
        for (size_t k = 0; k < a.size(); ++k) {
            worst = std::max(worst, double(std::fabs(e0[k] + e2[k])));
            over = std::max(over, double(std::fabs(e0[k]) - a[k]));
        }
        for (int x = nX - 40; x < nX - 5; ++x) {    // за плазмой волна только проходящая
            right += std::fabs(e1[size_t(mid + x)] - e0[size_t(mid + x - 3)]);
            left += std::fabs(e1[size_t(mid + x)] - e0[size_t(mid + x + 3)]);
        }
        QVERIFY2(worst < 1e-3 * m->fieldZMax() && over < 1e-3 * m->fieldZMax(), qPrintable(QStringLiteral("%1 %2").arg(worst).arg(over)));
        QVERIFY2(right < 0.7 * left, qPrintable(QStringLiteral("%1 %2").arg(right).arg(left)));
        p->settings().save();
        m->toggle(m->settings().field.line);
        QVERIFY(ViewSettings::load().field.dim3d == p->settings().field.dim3d);    // свой вид серии обычным окнам не передан
        const auto width = [&]() {
            const std::set<int> x = lines(m->document()->topology());
            return x.empty() ? 0 : *x.rbegin() - *x.begin();
        };
        QVERIFY2(m->infoLines().join('|').contains(QStringLiteral("N = 2e+17 m")), qPrintable(m->infoLines().join('|')));
        QCOMPARE(width(), 0);
        const double top = m->fieldZMax();
        m->setFrame(1);
        QVERIFY2(m->infoLines().join('|').contains(QStringLiteral("N = 6e+17 m")), qPrintable(m->infoLines().join('|')));
        const int narrow = width();
        m->setFrame(2);
        QVERIFY(narrow > 0 && width() > narrow);
        QCOMPARE(m->fieldZMax(), top);      // одна шкала на все варианты
        QVERIFY(!m_w->action("ID_FIELD_SIGNAL")->isEnabled() && !m_w->action("ID_FIELD_SERIES")->isEnabled());
        QString error;
        const QString gif = m_dir.filePath(QStringLiteral("gate.gif"));
        QVERIFY2(m_w->exportFrames(m, {0, 1, 2}, gif, true, 2, 700, &error, nullptr), qPrintable(error));
        QVERIFY(QFileInfo(gif).size() > 1000);
        const qint64 still = QFileInfo(gif).size();
        // Команды меню: повторный выбор «Бегущей волны» её не останавливает, а на паузе — запускает.
        QAction *wave = m_w->action("ID_SERIES_WAVE"), *amplitude = m_w->action("ID_SERIES_AMPLITUDE");
        QVERIFY(amplitude->isChecked() && !wave->isChecked() && !m->playing());
        for (int k = 0; k < 2; ++k) {
            wave->trigger();
            QVERIFY(m->document()->isWave() && m->playing() && wave->isChecked() && !amplitude->isChecked());
        }
        const std::vector<float> before = m->document()->frame(m->frame())->values;
        QTRY_VERIFY(m->document()->frame(m->frame())->values != before);
        QVERIFY(m->infoLines().join('|').contains(QStringLiteral("travelling wave")));
        amplitude->trigger();
        QVERIFY(!m->document()->isWave() && amplitude->isChecked() && !wave->isChecked());
        QVERIFY(m->infoLines().join('|').contains(QStringLiteral("wave does not move")));
        m->setPlaying(false);
        m->setWave(true);
        QVERIFY2(m_w->exportFrames(m, {0, 1, 2}, gif, true, 10, 700, &error, nullptr), qPrintable(error));
        QVERIFY(QFileInfo(gif).size() > 10 * still);
        if (const QByteArray dir = qgetenv("TMC_SHOTS"); !dir.isEmpty()) {
            QFile::remove(QString::fromLocal8Bit(dir) + QStringLiteral("/fv_series.gif"));
            QFile::copy(gif, QString::fromLocal8Bit(dir) + QStringLiteral("/fv_series.gif"));
        }
    }

    void layerAndLineAreShown()
    {
        FieldPane *p = m_w->openFile(m_dir.filePath(QStringLiteral("loss.AMP")));
        m_w->openMaximum(p);
        p = m_w->openFile(m_dir.filePath(QStringLiteral("loss.AMP")));
        QVERIFY(!m_w->action("ID_EPS_TYPE_WAVE")->isEnabled() && m_w->action("ID_EPS_TYPE_SIGMA")->isEnabled());
        for (const char *id : {"ID_EPS_TYPE_SIGMA", "ID_EPS_TYPE_RATIO"}) {
            m_w->action(id)->trigger();
            QVERIFY(p->settings().eps.surface);
        }
        QCOMPARE(p->mediumName(), QStringLiteral("f_p/f"));
        QVERIFY(std::fabs(p->epsZMax() - std::sqrt(4e17 / kCritical)) < 1e-6);
        QVERIFY2(p->infoLines().join('|').contains(QStringLiteral("f_p up to 5.6786 GHz")) , qPrintable(p->infoLines().join('|')));
        QVERIFY(!m_w->action("ID_VIEW_TOPOLOGY_CUTOFF")->isEnabled());   // f_p < f: отсечки нет
        p->settings().save();
        QCOMPARE(ViewSettings::load().eps.type, int(kGridRatio));
        shot(p, "fv_ratio");

        FieldPane *q = m_w->openFile(m_dir.filePath(QStringLiteral("plain.AMP")));
        ViewSettings s = ViewSettings::defaults();
        s.eps.surface = false;    // объёмный вид: блоки не закрывают линию
        const auto yellow = [&]() {
            const QImage img = q->grabImage();
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    n += std::abs(c.red() - 0xff) < 12 && std::abs(c.green() - 0xd8) < 12 && std::abs(c.blue() - 0x4d) < 12;
                }
            return n;
        };
        q->applySettings(s);
        QVERIFY(m_w->action("ID_VIEW_TOPOLOGY_CUTOFF")->isEnabled());
        QVERIFY(yellow() > 100);
        s.probe = true;
        q->applySettings(s);
        m_w->action("ID_EPS_TYPE_N")->trigger();
        shot(q, "fv_cutoff_n");
        q->applySettings(s);
        shot(q, "fv_cutoff");
        m_w->action("ID_VIEW_TOPOLOGY_CUTOFF")->trigger();
        QVERIFY(yellow() < 20 && !ViewSettings::load().topo.cutoff);
        m_w->action("ID_VIEW_TOPOLOGY_CUTOFF")->trigger();
    }
};

QTEST_MAIN(TestMedium)
#include "tst_medium.moc"
