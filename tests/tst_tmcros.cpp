// Окно TMCROS: прежние графики не изменились, знак фазы и разворот дают известный ответ.
/// @file tst_tmcros.cpp
/// @brief Проверки окна TMCROS на рассчитанном отрезке волновода и на сигналах с известной фазой.
///
/// Часть проверок (`tests`).
#include "langprobe.h"
#include "pulsewindow.h"
#include "i18n/tmci18n.h"
#include "viewerprobe.h"
#include "emitter.h"
#include "sigfile.h"
#include "taskfiles.h"

#include <QListWidget>
#include <QProcess>
#include <QStandardPaths>
#include <QMouseEvent>
#include <QTableWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QSpinBox>
#include <QPushButton>

#include "curvewindow.h"
#include "knowndevices.h"
#include "phasetools.h"
#include "spectrogramwindow.h"
#include "arcwindow.h"
#include "missingnote.h"
#include "sensorwindow.h"
#include "spectrumwindow.h"
#include "tdrwindow.h"
#include "i18n/tmci18n.h"

/// @brief Проверки окна TMCROS.
class TestTmcros : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Копирует рассчитанный сигнал во временную папку и создаёт документ с тремя кривыми.
    void initTestCase();
    /// @brief Все величины оси Y совпадают с версией 5.1.0.
    void legacyGraphsUnchanged();
    /// @brief График вместе с подписями кривых подгоняется под окно и под лист.
    void fitsWindow();
    /// @brief Окно «Параметры окна»: графики, картинка и данные активного документа.
    void viewportPanel();
    void language();
    /// Окно датчиков: величины, показатели, дочитывание во время счёта, настройки.
    void sensorWindow();
    /// Импульс входа в окне — ровно тот, что задан в TPL Designer: амплитуда, длительность, задержка. Считает ядро.
    void inputAsDefined_data();
    void inputAsDefined();
    void pulseWindow();
    /// @brief Рефлектограмма: места и уровни двух отражений, окно на первом, прошедшая волна, дочитывание файла.
    void reflections();
    /// Окно дуги: поверхность, показатели, щелчок по картине.
    void arcWindow();
    /// @brief Фаза TMCROS равна минус фазе сигнала: у прошедшей волны +beta*L (обратный знак к TMCGROUT).
    void phaseSignIsOppositeToSmatrix();
    /// @brief Флажок разворота: у сигнала со сдвигом частоты фаза уходит по прямой, скачков нет, конец прежний.
    void unwrapFollowsDrift();
    /// @brief Флажок не меняет остальные величины оси Y и начало кривой до первого перехода через ноль.
    void unwrapTouchesOnlyPhase();
    /// @brief Окно разности: сигнал, запаздывающий на 50°, даёт +50°; разные частоты — отказ с замечанием.
    void phaseDifferenceWindow();
    /// @brief Ядро дописывает `.t`: сигнал, развёрнутая фаза и окно разности достраиваются сами.
    void followsCalculation();
    /// @brief Маркеры на графике: мышь, клавиши, таблица, прежнее поведение без маркеров.
    void markers();
    /// @brief Dt между гребнями синусоиды равно периоду, 1/Dt — частоте, в любых единицах оси X.
    void markersGivePeriod();
    /// @brief Спектр сигнала известной частоты; участок по маркерам; настройки запоминаются.
    void spectrumOfKnownSignal();
    /// @brief Отношение спектров в рассчитанной согласованной линии: выход ко входу 1, отражение 0.
    void spectrumRatioIsTransmission();
    /// @brief Окно спектра достраивается по мере записи `.t`.
    void spectrumFollowsCalculation();
    /// @brief Затухающее колебание после импульса: спектрограмма и резонанс с известными f и Q (ROADMAP 6.2).
    void ringingResonance();
    /// @brief Список «График»; надпись, когда файлов с данными нет.
    void graphKindsAndMissingData();

private:
    /// @brief Записывает файл `.t`: вход 1 — сигнал Up, вход 2 — сигнал Uo.
    /// @param[in] name  имя файла во временной папке
    /// @param[in] freq  частота в заголовке, Гц
    /// @param[in] real  частота самих сигналов, Гц
    /// @param[in] psi1  фаза сигнала первого порта, градусы
    /// @param[in] psi2  фаза сигнала второго порта, градусы
    void writeSignals(const char *name, double freq, double real, double psi1, double psi2);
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

namespace {
QByteArray sensorText(const char *name, bool arc, int from, int to);
}

/// Язык: при английском интерфейсе во всех окнах нет русского текста — и если язык сменили при открытых окнах.
void TestTmcros::language()
{
    QStringList bad;
    for (const bool switched : {false, true}) {
        tmci18n::setSetting(switched ? tmci18n::Lang::Ru : tmci18n::Lang::En);
        const QString how = switched ? QStringLiteral("смена языка") : QStringLiteral("сразу");
        MainWindow w;
        w.show();
        w.openDocument(m_doc);
        probe::writeText(m_dir.filePath(QStringLiteral("line_z1.sns")), sensorText("z1", false, 0, 600));
        for (const char *name : {"actionSpectrum", "actionSpectrogram", "actionResonances", "actionReflections", "actionPhaseDifference", "actionSensors", "actionSensorPulse", "actionSensorArc",
                                 "actionMarkerTable"})
            probe::action(w, name)->trigger();
        for (ChartWidget *c : w.findChildren<ChartWidget *>())
            c->openSettings();
        QTest::qWait(150);
        if (switched)
            tmci18n::setSetting(tmci18n::Lang::En);
        QTest::qWait(150);
        bad += langprobe::russianTexts(how);
        for (CurveWindow *c : w.findChildren<CurveWindow *>())
            if (c->plot()->dataAsText().contains(QRegularExpression(QStringLiteral("[\\x{0400}-\\x{04FF}]"))))
                bad << how + QStringLiteral(" | график ") + c->objectName() + QStringLiteral(" | ") + c->plot()->dataAsText().section(QLatin1Char('\n'), 0, 0);
        QVERIFY(probe::withViewport(w, [&](QDialog *) { bad += langprobe::russianTexts(how + QStringLiteral(", Viewport")); }));
    }
    QFile::remove(m_dir.filePath(QStringLiteral("line_z1.sns")));
    langprobe::report(bad);
    tmci18n::setSetting(tmci18n::Lang::System);
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("%1: ").arg(bad.size()) + bad.mid(0, 5).join(QStringLiteral("; "))));
}

void TestTmcros::viewportPanel()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    probe::setYType(probe::activeView(w), TMC_GROTS_TYPE_FULL);
    const QString wrong = probe::checkViewport(w, {{"actionSpectrum", "spectrumWindow"}, {"actionSpectrogram", "spectrogramWindow"},
                                                  {"actionResonances", "resonanceWindow"}, {"actionReflections", "tdrWindow"}, {"actionPhaseDifference", "phaseDifference"},
                                                  {"actionSensors", "sensorWindow"}, {"actionSensorPulse", "pulseWindow"}, {"actionSensorArc", "arcWindow"}},
                                               "IDC_GREDIT_SFILENAME2", m_dir.filePath(QStringLiteral("line.png")));
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

namespace {

/// Радиоимпульс 6 ГГц с максимумом в t0, нс.
double burst(double t, double t0)
{
    return std::exp(-std::pow((t - t0) / 0.25, 2)) * std::sin(2 * known::kPi * 6 * (t - t0));
}

/// Файл датчика: заголовок и строки [from, to); у точки — волна вдоль +X, у дуги — три угла.
QByteArray sensorText(const char *name, bool arc, int from, int to)
{
    const double delta = 1e-3, dt = delta / 299792458 / std::sqrt(2.0);
    QByteArray t;
    if (from == 0) {
        t = "TMC sensor data file, format 1\n!NAME " + QByteArray(name) + "\n!KIND " + (arc ? "ARC" : "POINT")
            + "\n!KERNEL H\n!SHOW S,E\n!FREQ 6e9\n!DELTA 0.001\n!DT " + QByteArray::number(dt, 'g', 17)
            + "\n!SCALE 1\n!LONGUNIT mm 0.001\n!TIMEUNIT ns 1e-9\n";
        if (arc)
            t += "!ARC 0 0 0.3\n!P 0.21 -0.21 -45 1 0 0\n!P 0.3 0 0 1 0 0\n!P 0.21 0.21 45 1 0 0\n!DATA nT t[s] U of every point\n";
        else
            t += "!P 0.3 0.05 0 1 0 0\n!DATA nT t[s] U SX SY\n";
    }
    for (int n = from; n < to; ++n) {
        const double time = n * dt * 1e9, u = burst(time, 2);
        t += QByteArray::number(n) + " " + QByteArray::number(n * dt, 'g', 12) + " ";
        if (arc)
            t += QByteArray::number(0.5 * u) + " " + QByteArray::number(u) + " " + QByteArray::number(0.25 * u) + "\n";
        else   // сумма разностей соседей для бегущей волны: -2*sqrt(2)*U с точностью до дисперсии
            t += QByteArray::number(u, 'g', 9) + " " + QByteArray::number(-2 * std::sqrt(2.0) * u, 'g', 9) + " 0\n";
    }
    return t;
}

} // namespace

/// Импульс 6 ГГц: показатели по частоте, все графики, выбор датчика, переход из окна датчиков.
void TestTmcros::pulseWindow()
{
    for (const char *f : {"line_z1.sns", "line_far.sns", "line_z9.sns"})     // от прежних проверок
        QFile::remove(m_dir.filePath(QLatin1String(f)));
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    probe::action(w, "actionSensorPulse")->trigger();
    PulseWindow *p = w.findChild<PulseWindow *>();
    QVERIFY(p);
    QVERIFY(!p->note().isEmpty() && p->plot()->series().isEmpty());     // датчиков нет
    probe::writeText(m_dir.filePath(QStringLiteral("line_far.sns")), sensorText("far", false, 0, 0));   // волна не пришла
    QComboBox *sensor = p->findChild<QComboBox *>(QStringLiteral("sensor"));
    QTRY_COMPARE_WITH_TIMEOUT(sensor->count(), 1, 4000);
    QVERIFY(!p->note().isEmpty() && p->plot()->series().isEmpty());
    delete p;
    QFile::remove(m_dir.filePath(QStringLiteral("line_far.sns")));
    probe::action(w, "actionSensorPulse")->trigger();
    p = w.findChild<PulseWindow *>();
    sensor = p->findChild<QComboBox *>(QStringLiteral("sensor"));
    const QStringList files{QStringLiteral("line_z1.sns"), QStringLiteral("line_z2.sns")};
    for (const QString &f : files)
        probe::writeText(m_dir.filePath(f), sensorText(f == files[0] ? "z1" : "z2", false, 0, 1500));
    QTRY_COMPARE_WITH_TIMEOUT(sensor->count(), 3, 4000);    // окно нашло их само; третий пункт — все
    QCOMPARE(sensor->currentIndex(), 0);
    QTableWidget *table = p->findChild<QTableWidget *>(QStringLiteral("table"));
    const auto value = [&](int row) { return table->item(row, table->columnCount() - 1)->text(); };
    QVERIFY2(std::fabs(value(0).toDouble() - 6) < 0.02 && std::fabs(value(1).toDouble() - 6) < 0.05, qPrintable(tableAsText(table)));
    QVERIFY2(std::fabs(value(4).toDouble() - 1.499) < 0.03, qPrintable(tableAsText(table)));    // ширина −3 дБ гауссова импульса
    QComboBox *kind = p->findChild<QComboBox *>(QStringLiteral("spectrumKind"));
    QCheckBox *input = p->findChild<QCheckBox *>(QStringLiteral("input"));
    for (const bool with : {true, false})
        for (int i = 0; i < kind->count(); ++i) {
            input->setChecked(with);
            kind->setCurrentIndex(i);
            QVERIFY2(!p->plot()->series().isEmpty() && !p->timePlot()->series().isEmpty(), qPrintable(kind->currentText()));
            QVERIFY(!p->grab().isNull());
        }
    // Графики от времени — на оси времени; фаза — в пределах 180° и есть только там, где есть сигнал.
    for (const int i : {int(PULSE_PLOT_TIME_AMPLITUDE), int(PULSE_PLOT_TIME_PHASE)}) {
        kind->setCurrentIndex(i);
        QCOMPARE(p->plot()->series().last().x, p->timePlot()->series().last().x);
        QCOMPARE(p->plot()->axisName(ChartWidget::X), p->timePlot()->axisName(ChartWidget::X));
    }
    const std::vector<double> &phase = p->plot()->series().last().y;
    QVERIFY(std::isnan(phase.back()) && std::any_of(phase.begin(), phase.end(), [](double v) { return v > 170 && v <= 180; }));
    // Доля энергии доходит до 100 %.
    kind->setCurrentIndex(PULSE_PLOT_SHARE);
    QVERIFY(std::fabs(p->plot()->series().last().y.back() - 100) < 0.5);
    sensor->setCurrentIndex(2);
    QCOMPARE(p->timePlot()->series().size(), 2);
    delete p;
    // Выбор графика запомнен; из окна датчиков открывается отмеченный датчик.
    probe::action(w, "actionSensors")->trigger();
    SensorWindow *s = w.findChild<SensorWindow *>();
    s->findChild<QListWidget *>(QStringLiteral("sensors"))->item(0)->setCheckState(Qt::Unchecked);
    s->findChild<QPushButton *>(QStringLiteral("openPulse"))->click();
    p = s->findChild<PulseWindow *>();
    QVERIFY(p);
    QCOMPARE(p->findChild<QComboBox *>(QStringLiteral("sensor"))->currentIndex(), 1);
    delete s;
    probe::action(w, "actionSensorPulse")->trigger();
    QCOMPARE(w.findChild<PulseWindow *>()->findChild<QComboBox *>(QStringLiteral("spectrumKind"))->currentIndex(), int(PULSE_PLOT_SHARE));
    for (const QString &f : files)
        QFile::remove(m_dir.filePath(f));
}

void TestTmcros::inputAsDefined_data()
{
    QTest::addColumn<bool>("file");
    QTest::addColumn<double>("amplitude");
    QTest::addColumn<double>("length");
    QTest::addColumn<double>("delay");
    QTest::newRow("smooth") << true << 1.0 << 1.0 << 0.0;
    QTest::newRow("smooth_delayed") << true << 2.5 << 0.3 << 0.4;
    QTest::newRow("carrier") << false << 1.0 << 1.0 << 0.0;
    QTest::newRow("carrier_delayed") << false << 2.5 << 0.7 << 0.4;
}

void TestTmcros::inputAsDefined()
{
    QFETCH(bool, file);
    QFETCH(double, amplitude);
    QFETCH(double, length);
    QFETCH(double, delay);
    const QString kernel = QStandardPaths::findExecutable(QStringLiteral("planarrt_x"), {QStringLiteral(TMC_KERNEL_DIR)});
    if (kernel.isEmpty())
        QSKIP("the kernel is not built");
    // Плоский волновод с одним входом и датчиком посередине.
    QTemporaryDir dir;
    tpl::Project p;
    p.name = p.output.signalFile = QStringLiteral("pulse");
    p.output.sMatrix = p.output.topology = false;
    p.box = {0, 700, 0, 60};      // отражение от дальнего конца до датчика не успевает
    p.delta = 1;
    p.kernel = tpl::Kernel::X;
    p.timeMax = 3;
    p.freqs = {6.0};
    tpl::Port q;
    q.id = 1;
    q.name = QStringLiteral("in1");
    q.from = 20;
    q.to = 40;
    q.active = true;
    q.mode = tpl::PortMode::Plane;     // ТЕМ-волна: отсечки нет, форма импульса сохраняется
    q.signal.amplitude = amplitude;
    if (file) {
        q.signal.source = tpl::SignalSource::File;
        q.signal.file = QStringLiteral("pulse_in1");
        q.signal.wave.kind = tpl::Waveform::Smooth;
        q.signal.wave.amplitude = amplitude;
        q.signal.wave.start = delay;
        q.signal.wave.duration = length;
    } else {
        q.signal.shape = tpl::SignalShape::Smooth;
        q.signal.center = delay + length / 2;
        q.signal.duration = length;
    }
    p.ports << q;
    const auto rect = [&](tpl::Material m, double x0, double x1, double y0, double y1) {
        tpl::Shape s;
        s.id = p.nextFreeId();
        s.material = m;
        s.xMin = x0;
        s.xMax = x1;
        s.yMin = y0;
        s.yMax = y1;
        p.shapes << s;
    };
    // Нижняя стенка на шаг ниже входа: вплотную к нему она съедает низкие частоты импульса.
    rect(tpl::Material::Magnetic, 0, 700, 0, 19);
    rect(tpl::Material::Magnetic, 0, 700, 40, 60);
    rect(tpl::Material::Absorber, 690, 700, 20, 40);
    tpl::Sensor sensor;
    sensor.id = p.nextFreeId();
    sensor.name = QStringLiteral("mid");
    sensor.a = {150, 30};
    p.sensors << sensor;
    const tpl::Diagnostics d = tpl::validate(p);
    QVERIFY2(d.ok(), qPrintable(d.errors.join(QLatin1Char('\n'))));
    const tpl::WriteResult out = tpl::writeTask(dir.path(), p);
    QVERIFY2(out.ok, qPrintable(out.error));
    QProcess k;
    k.setWorkingDirectory(dir.path());
    k.start(kernel, {dir.filePath(QStringLiteral("pulse.tpl")), QStringLiteral("/Arb")});
    QVERIFY(k.waitForFinished(60000));
    QVERIFY2(k.exitCode() == 0, k.readAll());

    MainWindow w;
    w.show();
    w.openDocument(dir.filePath(QStringLiteral("pulse.t")));
    probe::action(w, "actionSensorPulse")->trigger();
    PulseWindow *win = w.findChild<PulseWindow *>();
    QVERIFY(win);
    win->findChild<QDoubleSpinBox *>(QStringLiteral("amplitude"))->setValue(0);
    win->findChild<QCheckBox *>(QStringLiteral("input"))->setChecked(true);
    const PlotSeries *in = nullptr;
    for (const PlotSeries &s : win->timePlot()->series())
        if (s.right)
            in = &s;
    QVERIFY(in);
    // Кривая: пик — заданная амплитуда, вне заданного участка — ноль.
    double top = -1e30, at = 0, first = NAN, last = NAN, outside = 0;
    for (size_t i = 0; i < in->y.size(); ++i) {
        const double t = in->x[i], a = in->y[i];
        if (a > top) {
            top = a;
            at = t;
        }
        if (std::fabs(a) > 2e-3 * amplitude) {
            first = std::isnan(first) ? t : first;
            last = t;
        }
        if (t < delay - 0.01 || t > delay + length + 0.01)
            outside = std::max(outside, std::fabs(a));
    }
    qInfo("peak %.4f at %.4f ns, %.3f ... %.3f ns", top, at, first, last);
    QVERIFY(std::fabs(top / amplitude - 1) < 0.005 && std::fabs(at - delay - length / 2) < 0.01);
    QVERIFY(outside < 1e-6 * amplitude);
    QVERIFY(first < delay + 0.1 * length && last > delay + 0.9 * length);
    if (qEnvironmentVariableIsSet("TMC_SHOTS")) {
        win->resize(1300, 850);
        win->grab().save(qEnvironmentVariable("TMC_SHOTS") + QStringLiteral("/input_%1.png").arg(QLatin1String(QTest::currentDataTag())));
    }
    // Таблица и подпись — те же числа.
    QTableWidget *table = win->findChild<QTableWidget *>(QStringLiteral("table"));
    const auto value = [&](const QString &begins, int column) {
        for (int r = 0; r < table->rowCount(); ++r)
            if (table->item(r, 0)->text().startsWith(begins))
                return table->item(r, column)->text().toDouble();
        return double(NAN);
    };
    const QByteArray all = tableAsText(table).toUtf8();
    QVERIFY2(std::fabs(value(QStringLiteral("Amplitude"), 1) - amplitude) < 1e-9, all);
    QVERIFY2(std::fabs(value(QStringLiteral("Pulse start"), 1) - delay) < 1e-9, all);
    QVERIFY2(std::fabs(value(QStringLiteral("Duration, start"), 1) - length) < 1e-9, all);
    QVERIFY2(std::fabs(value(QStringLiteral("Duration at half"), 1) - length / 2) < 1e-9, all);
    // Волна в плоском волноводе не меняет формы: у датчика та же длительность.
    QVERIFY2(std::fabs(value(QStringLiteral("Duration at half"), 2) / (length / 2) - 1) < 0.03, all);
    QVERIFY2(win->note().contains(QStringLiteral("smooth pulse, amplitude %1, duration %2 ns, starts at %3 ns").arg(amplitude).arg(length).arg(delay)),
             qPrintable(win->note()));
    delete win;

    // Задание потом изменили: чужие числа окно не показывает.
    p.ports[0].signal.wave.amplitude *= 2;
    p.ports[0].signal.amplitude *= 2;
    QVERIFY(tpl::writeTask(dir.path(), p).ok);
    probe::action(w, "actionSensorPulse")->trigger();
    win = w.findChild<PulseWindow *>();
    QVERIFY2(win->note().contains(QStringLiteral("has changed")), qPrintable(win->note()));
    table = win->findChild<QTableWidget *>(QStringLiteral("table"));
    QVERIFY(std::fabs(value(QStringLiteral("Amplitude"), 1) / amplitude - 1) < 0.005);
}

void TestTmcros::sensorWindow()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    // Датчиков нет — окно говорит об этом.
    probe::action(w, "actionSensors")->trigger();
    SensorWindow *s = w.findChild<SensorWindow *>();
    QVERIFY(s);
    QCOMPARE(s->count(), 0);
    QVERIFY(!s->note().isEmpty());
    delete s;

    const QString file = m_dir.filePath(QStringLiteral("line_z1.sns"));
    probe::writeText(file, sensorText("z1", false, 0, 600));
    probe::writeText(m_dir.filePath(QStringLiteral("line_far.sns")), sensorText("far", false, 0, 0));   // волна не пришла
    probe::writeText(m_dir.filePath(QStringLiteral("line_z9.sns")), sensorText("other", false, 0, 600));    // имя внутри чужое
    probe::action(w, "actionSensors")->trigger();
    s = w.findChild<SensorWindow *>();
    QCOMPARE(s->count(), 2);
    QComboBox *plot = s->findChild<QComboBox *>(QStringLiteral("plot"));
    QCOMPARE(plot->currentIndex(), int(SENSOR_PLOT_S));   // первая величина из задания
    QVERIFY(!s->note().isEmpty());                       // «волна ещё не дошла»
    const auto points = [&]() { return s->plot()->dataAsText().count(QLatin1Char('\n')); };
    QCOMPARE(points(), qsizetype(601));

    // Ядро дописало файл: окно догоняет само.
    QFile f(file);
    QVERIFY(f.open(QIODevice::Append));
    f.write(sensorText("z1", false, 600, 1500));
    f.close();
    QTRY_COMPARE_WITH_TIMEOUT(points(), qsizetype(1501), 4000);

    // Показатели: один датчик, амплитуда входа удваивает поле.
    QListWidget *list = s->findChild<QListWidget *>(QStringLiteral("sensors"));
    list->item(0)->setCheckState(Qt::Unchecked);   // far
    QTableWidget *table = s->findChild<QTableWidget *>(QStringLiteral("table"));
    const auto value = [&](const QString &begins) {
        for (int r = 0; r < table->rowCount(); ++r)
            if (table->item(r, 0)->text().contains(begins))
                return table->item(r, 1)->text();
        return QString();
    };
    const double e = value(QStringLiteral("|E|, ")).toDouble();
    QVERIFY2(e > 0, qPrintable(tableAsText(table)));
    QVERIFY(std::fabs(value(QStringLiteral("|E|/|H|")).toDouble() / 376.73 - 1) < 0.03);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("amplitude"))->setValue(2);
    QVERIFY(std::fabs(value(QStringLiteral("|E|, ")).toDouble() / e - 2) < 1e-3);

    // Каждый график строится; у точки пусты только графики линии.
    for (int i = 0; i < plot->count(); ++i) {
        plot->setCurrentIndex(i);
        const bool line = i == SENSOR_PLOT_POWER || i == SENSOR_PLOT_LINE_ENERGY;
        QVERIFY2(line == (points() < 10), qPrintable(plot->currentText()));
        QVERIFY(!s->grab().isNull());
    }
    // Спектр — на 6 ГГц.
    plot->setCurrentIndex(SENSOR_PLOT_SPECTRUM);
    double best = -1e300, at = 0;
    for (const QString &line : s->plot()->dataAsText().split(QLatin1Char('\n')).mid(1)) {
        const QStringList c = line.split(QLatin1Char('\t'));
        if (c.size() > 1 && !c[1].isEmpty() && c[1].toDouble() > best) {
            best = c[1].toDouble();
            at = c[0].toDouble();
        }
    }
    QVERIFY2(std::fabs(at - 6) < 0.05, qPrintable(QString::number(at)));
    for (const char *name : {"openSpectrum", "openSpectrogram", "openResonances"})
        s->findChild<QPushButton *>(QLatin1String(name))->click();
    QVERIFY(s->findChild<SpectrogramWindow *>() && s->findChild<ResonanceWindow *>() && s->findChild<SpectrumWindow *>());
    for (int i = 0; i < 3; ++i) {
        s->findChild<QComboBox *>(QStringLiteral("tableKind"))->setCurrentIndex(i);
        QVERIFY(table->rowCount() > 0);
    }

    // Пересчёт записал файл заново: прежние строки не остаются.
    probe::writeText(file, sensorText("z1", false, 0, 700));
    plot->setCurrentIndex(SENSOR_PLOT_E);
    QTRY_COMPARE_WITH_TIMEOUT(points(), qsizetype(701), 4000);
    delete s;
    probe::action(w, "actionSensors")->trigger();
    s = w.findChild<SensorWindow *>();
    QCOMPARE(s->findChild<QComboBox *>(QStringLiteral("plot"))->currentIndex(), int(SENSOR_PLOT_E));
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("amplitude"))->value(), 2.0);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("amplitude"))->setValue(1);
}

void TestTmcros::reflections()
{
    // Линия ТЕМ: отражения 0,4 на 100 мм и -0,2 на 300 мм, прошедший импульс 0,85 через 450 мм.
    const auto write = [this](int count) {
        QByteArray t = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000\n#TMC_GROTS_Freq 3e+09\n#TMC_GROTS_InpNum -2\n!nT\tnBlock\tUp\tUo\n"
                       "#TMC_GROTS_Port 7 0.001 0.02 3000000000 0\n#TMC_GROTS_Port 12 0.001 0.02 3000000000 0\n";
        const auto pulse = [](double x) { return std::exp(-std::pow((x - 0.3e-9) / 0.08e-9, 2)); };
        for (int i = 0; i < count; ++i) {
            const double x = i * 2e-12, c = known::kC;
            t += QByteArray::number(i) + ' ' + QByteArray::number(x, 'g', 12) + " 7 " + QByteArray::number(pulse(x), 'g', 9) + ' '
                 + QByteArray::number(0.4 * pulse(x - 0.2 / c) - 0.2 * pulse(x - 0.6 / c), 'g', 9) + " 12 0 "
                 + QByteArray::number(0.85 * pulse(x - 0.45 / c), 'g', 9) + '\n';
        }
        probe::writeText(m_dir.filePath(QStringLiteral("echo.t")), t);
    };
    write(600);     // 1,2 нс: пришло только первое отражение
    const QString doc = m_dir.filePath(QStringLiteral("echo.tos"));
    probe::writeText(doc, "#TMCGROTS\r\necho.t In 1 1 0 1 0\r\necho.t Back 1 1 1 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionReflections")->trigger();
    TdrWindow *r = w.findChildren<TdrWindow *>().last();
    const QTableWidget *t = r->findChild<QTableWidget *>();
    const auto cell = [t](int row, int column) { return t->item(row, column)->text().toDouble(); };
    QCOMPARE(r->findChild<QSpinBox *>(QStringLiteral("mode"))->value(), 0);
    QCOMPARE(r->findChild<QDoubleSpinBox *>(QStringLiteral("width"))->value(), 20.0);
    QCOMPARE(t->rowCount(), 1);
    write(4000);    // ядро досчитало — окно дочитывает само
    QVERIFY(QTest::qWaitFor([t]() { return t->rowCount() == 2; }, 15000));
    QVERIFY2(std::fabs(cell(0, 0) - 100) < 1.5 && std::fabs(cell(0, 2) - 0.4) < 0.01, qPrintable(t->item(0, 0)->text() + QLatin1Char(' ') + t->item(0, 2)->text()));
    QVERIFY2(std::fabs(cell(1, 0) - 300) < 1.5 && std::fabs(cell(1, 2) - 0.2) < 0.01, qPrintable(t->item(1, 0)->text() + QLatin1Char(' ') + t->item(1, 2)->text()));
    QVERIFY(std::fabs(cell(1, 1) - 0.6 / known::kC * 1e9) < 0.02);

    // Окно на первом отражении: второе из таблицы уходит, |S11| — ровная линия 0,4.
    r->findChild<QPushButton *>(QStringLiteral("firstEcho"))->click();
    QVERIFY(r->findChild<QDoubleSpinBox *>(QStringLiteral("to"))->value() > r->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->value());
    QCOMPARE(r->plot()->series().size(), 2);
    QCOMPARE(t->rowCount(), 1);
    QComboBox *view = r->findChild<QComboBox *>(QStringLiteral("view"));
    view->setCurrentIndex(TDR_VIEW_FREQUENCY);
    QCOMPARE(r->plot()->series().size(), 2);
    const auto spread = [r](int k) {
        const std::vector<double> &y = r->plot()->series()[k].y;
        return *std::max_element(y.begin(), y.end()) - *std::min_element(y.begin(), y.end());
    };
    QVERIFY2(spread(0) > 0.35 && spread(1) < 0.02, qPrintable(QStringLiteral("%1 %2").arg(spread(0)).arg(spread(1))));
    view->setCurrentIndex(TDR_VIEW_TIME);
    QCOMPARE(r->plot()->series().size(), 3);
    QVERIFY(!r->grab().isNull());
    r->findChild<QPushButton *>(QStringLiteral("noGate"))->click();
    QCOMPARE(r->plot()->series().size(), 2);
    view->setCurrentIndex(TDR_VIEW_LENGTH);
    // Без маркеров на графике кнопка объясняет, как их поставить.
    r->findChild<QPushButton *>(QStringLiteral("markers"))->click();
    QVERIFY(r->note().contains(QStringLiteral("Ctrl")));
    // Прошедшая волна: длина пути один раз.
    r->findChild<QComboBox *>(QStringLiteral("port"))->setCurrentIndex(1);
    QCOMPARE(t->rowCount(), 1);
    QVERIFY2(std::fabs(cell(0, 0) - 450) < 2 && std::fabs(cell(0, 2) - 0.85) < 0.01, qPrintable(t->item(0, 0)->text()));
    // Волна, которой в линии нет: объяснение вместо графика.
    r->findChild<QSpinBox *>(QStringLiteral("mode"))->setValue(9);
    QVERIFY(r->plot()->series().isEmpty() && !r->note().isEmpty());
}

void TestTmcros::arcWindow()
{
    probe::writeText(m_dir.filePath(QStringLiteral("line_arc.sns")), sensorText("arc", true, 0, 1500));
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    probe::action(w, "actionSensorArc")->trigger();
    ArcWindow *a = w.findChild<ArcWindow *>();
    QVERIFY(a);
    QCOMPARE(a->profile().angle, (std::vector<double>{-45, 0, 45}));
    QCOMPARE(a->profile().best, 1);
    QVERIFY(std::fabs(a->profile().peak[0] / a->profile().peak[1] - 0.5) < 1e-3);
    QComboBox *view = a->findChild<QComboBox *>(QStringLiteral("view"));
    MapWidget *map = a->map();
    a->resize(900, 700);
    for (int i = 0; i < view->count(); ++i) {
        view->setCurrentIndex(i);
        QVERIFY(!a->grab().isNull());
    }
    // Поверхность вращается мышью.
    view->setCurrentIndex(ARC_VIEW_SURFACE);
    QVERIFY(map->surface() && map->data().nx == 3 && map->top() > 0);
    QTest::qWait(50);
    const double azimuth = map->azimuth();
    QTest::mousePress(map, Qt::LeftButton, {}, QPoint(200, 200));
    QMouseEvent move(QEvent::MouseMove, QPointF(260, 200), map->mapToGlobal(QPointF(260, 200)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(map, &move);
    QTest::mouseRelease(map, Qt::LeftButton, {}, QPoint(260, 200));
    QVERIFY(std::fabs(map->azimuth() - azimuth - 24) < 1e-6);
    // Щелчок по картине открывает сигнал под этим углом.
    view->setCurrentIndex(ARC_VIEW_MAP);
    QTest::qWait(50);
    QTest::mouseClick(map, Qt::LeftButton, {}, QPoint(int(map->width() * 0.75), map->height() / 2));
    QCOMPARE(view->currentIndex(), int(ARC_VIEW_SIGNAL));
    QCOMPARE(a->findChild<QDoubleSpinBox *>(QStringLiteral("angle"))->value(), 45.0);
    QVERIFY(a->findChild<QTableWidget *>(QStringLiteral("table"))->rowCount() >= 2);
}

void TestTmcros::fitsWindow()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    const QString wrong = probe::checkAutoFit(w);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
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

void TestTmcros::ringingResonance()
{
    // Импульс на 1 нс, затем «звон» 3 ГГц с Q = 40: амплитуда спадает как exp(-pi*f*t/Q).
    QByteArray t = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000 \r\n#TMC_GROTS_Freq 3e9\r\n#TMC_GROTS_InpNum -2\r\n";
    for (int j = 0; j < 3000; ++j) {
        const double time = j * 5e-12;
        const double pulse = std::exp(-std::pow((time - 1e-9) / 0.1e-9, 2));
        const double tr = time - 1.5e-9;
        const double ring = tr > 0 ? 0.8 * std::exp(-known::kPi * 3e9 * tr / 40) * std::sin(2 * known::kPi * 3e9 * tr) : 0.0;
        t += " " + QByteArray::number(j) + " " + QByteArray::number(time, 'g', 9) + " 7 " + QByteArray::number(pulse + ring, 'g', 9)
             + " 0 12 " + QByteArray::number(ring, 'g', 9) + " 0\r\n";
    }
    probe::writeText(m_dir.filePath(QStringLiteral("ring.t")), t);
    const QString doc = m_dir.filePath(QStringLiteral("ring.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nring.t A 1 1 0 1 0\r\nring.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);

    probe::action(w, "actionResonances")->trigger();
    ResonanceWindow *r = w.findChild<ResonanceWindow *>();
    QVERIFY(r);
    QTableWidget *table = r->findChild<QTableWidget *>();
    // Начало по умолчанию — максимум сигнала (импульс), участок начинается со «звона» не сразу: начало задаём.
    r->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(2.0);
    QVERIFY2(!r->found().empty(), qPrintable(r->note()));
    QVERIFY2(std::fabs(r->found()[0].freq - 3e9) < 5e6, qPrintable(tableAsText(table)));
    QVERIFY2(std::fabs(r->found()[0].q / 40 - 1) < 0.05, qPrintable(tableAsText(table)));
    QVERIFY(table->rowCount() >= 1);
    QVERIFY(std::fabs(table->item(0, 2)->text().toDouble() / 40 - 1) < 0.05);
    QCOMPARE(r->plot()->series().size(), 2);
    // Без начала: участок от максимума — от импульса; резонанс всё равно на 3 ГГц.
    r->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(0);
    QVERIFY(!r->found().empty());
    // Второй сигнал — чистый «звон» с 1,5 нс.
    r->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(1);
    QVERIFY2(std::fabs(r->found()[0].q / 40 - 1) < 0.05, qPrintable(tableAsText(table)));
    r->findChild<QDoubleSpinBox *>(QStringLiteral("floor"))->setValue(-30);
    delete r;
    probe::action(w, "actionResonances")->trigger();
    r = w.findChild<ResonanceWindow *>();
    QCOMPARE(r->findChild<QDoubleSpinBox *>(QStringLiteral("floor"))->value(), -30.0);
    r->findChild<QDoubleSpinBox *>(QStringLiteral("floor"))->setValue(-40);
    delete r;

    probe::action(w, "actionSpectrogram")->trigger();
    SpectrogramWindow *s = w.findChild<SpectrogramWindow *>();
    QVERIFY(s);
    const tmcspec::Spectrogram &g = s->picture()->data();
    QVERIFY(g.frames > 10);
    QCOMPARE(g.bins, 256);
    // В кадре после импульса наибольшая составляющая — на 3 ГГц, и она гаснет от кадра к кадру.
    const auto peakBin = [&g](int i) {
        int best = 1;
        for (int k = 1; k < g.bins; ++k)
            best = g.at(i, k) > g.at(i, best) ? k : best;
        return best;
    };
    const int late = g.frames * 3 / 4, mid = g.frames / 2;
    QVERIFY2(std::fabs(peakBin(mid) * g.df - 3e9) < 2 * g.df + 0.1e9, qPrintable(s->note()));
    QVERIFY(g.at(late, peakBin(late)) < g.at(mid, peakBin(mid)));
    QVERIFY(std::isfinite(s->picture()->top()));
    QVERIFY(!s->picture()->dataAsText().isEmpty());
    QVERIFY(!s->picture()->grab().isNull());
    s->findChild<QDoubleSpinBox *>(QStringLiteral("frame"))->setValue(1.0);
    QCOMPARE(s->picture()->data().window, 1e-9);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("overlap"))->setValue(50);
    QVERIFY(std::fabs(s->picture()->data().hop - 0.5e-9) < 1e-15);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(100);
    QCOMPARE(s->picture()->data().frames, 0);
    QVERIFY(!s->note().isEmpty());
    delete s;
    probe::action(w, "actionSpectrogram")->trigger();
    s = w.findChild<SpectrogramWindow *>();
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("overlap"))->value(), 50.0);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("overlap"))->setValue(75);
}

void TestTmcros::writeSignals(const char *name, double freq, double real, double psi1, double psi2)
{
    QByteArray t = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000 \r\n#TMC_GROTS_Freq " + QByteArray::number(freq, 'g', 10)
                   + "\r\n#TMC_GROTS_InpNum -2\r\n";
    for (int j = 0; j < 3000; ++j) {
        const double time = j * 5e-12;
        const auto u = [&](double psi) {
            return QByteArray::number(std::sin(2 * known::kPi * real * time + psi * known::kPi / 180), 'g', 9);
        };
        t += " " + QByteArray::number(j) + " " + QByteArray::number(time, 'g', 9)
             + " 7 " + u(psi1) + " 0 12 " + u(psi2) + " 0\r\n";
    }
    probe::writeText(m_dir.filePath(QString::fromLatin1(name)), t);
}

void TestTmcros::unwrapFollowsDrift()
{
    // Сигнал на 200 МГц выше частоты заголовка: за 15 нс фаза уходит на три оборота.
    writeSignals("drift.t", 3e9, 3.2e9, 10, -100);
    const QString doc = m_dir.filePath(QStringLiteral("drift.tos"));
    probe::writeText(doc, "#TMCGROTS\r\ndrift.t A 1 1 0 1 0\r\ndrift.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    for (const int y : {TMC_GROTS_TYPE_PHAS_G, TMC_GROTS_TYPE_PHAS_R}) {
        const double turn = y == TMC_GROTS_TYPE_PHAS_G ? 360.0 : 2 * known::kPi;
        probe::action(w, "actionPhaseUnwrap")->setChecked(false);
        probe::setYType(v, y);
        const double lastBefore = v->tmcgrwin.psGraph[0].pPoint[2999].y;
        QVERIFY(v->tmcgrwin.sGrWin.Ymax <= turn);
        probe::action(w, "actionPhaseUnwrap")->setChecked(true);
        for (int i = 0; i < 2; ++i) {
            const TMC_POINT *p = v->tmcgrwin.psGraph[i].pPoint;
            for (int j = 501; j < 3000; ++j)
                QVERIFY2(std::fabs(p[j].y - p[j - 1].y) < 0.1 * turn, qPrintable(QStringLiteral("скачок в точке %1").arg(j)));
            // Фаза держится между переходами через ноль, поэтому допуск — один такой шаг (0,07 оборота).
            const double drift = p[2999].y - p[500].y;
            QVERIFY2(std::fabs(drift + turn * 2e8 * 2499 * 5e-12) < 0.1 * turn, qPrintable(QString::number(drift / turn)));
        }
        QVERIFY(std::fabs(v->tmcgrwin.psGraph[0].pPoint[2999].y - lastBefore) < 1e-9 * turn);
        QVERIFY(v->tmcgrwin.sGrWin.Ymax > 2 * turn);
    }
    probe::action(w, "actionPhaseUnwrap")->setChecked(false);
}

void TestTmcros::unwrapTouchesOnlyPhase()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QString text[2];
    for (int on = 0; on < 2; ++on) {
        probe::action(w, "actionPhaseUnwrap")->setChecked(on == 1);
        for (int y : {TMC_GROTS_TYPE_FULL, TMC_GROTS_TYPE_AMPL, TMC_GROTS_TYPE_WSVR, TMC_GROTS_TYPE_LDB}) {
            probe::setYType(v, y);
            text[on] += probe::dump(v, 23);
        }
    }
    QCOMPARE(text[1], text[0]);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(double(v->tmcgrwin.psGraph[i].pPoint[0].y), 0.0);
    probe::action(w, "actionPhaseUnwrap")->setChecked(false);
}

void TestTmcros::phaseDifferenceWindow()
{
    writeSignals("same.t", 3e9, 3e9, 30, -20);
    writeSignals("other.t", 4e9, 4e9, 30, 30);
    const QString doc = m_dir.filePath(QStringLiteral("diff.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nsame.t A 1 1 0 1 0\r\nsame.t B 1 2 0 1 0\r\nother.t C 1 1 0 1 0\r\n"
                          "{[same.t]} E 1 1 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionPhaseDifference")->trigger();
    PhaseDifferenceWindow *d = w.findChild<PhaseDifferenceWindow *>();
    QVERIFY(d);
    QComboBox *a = d->findChild<QComboBox *>(QStringLiteral("curveA"));
    QComboBox *b = d->findChild<QComboBox *>(QStringLiteral("curveB"));
    QVERIFY2(a->count() == 4, probe::activeView(w)->GetDocument()->grdoc.psGraph[3].szGrapPodp);
    // B (фаза -20°) запаздывает относительно A (30°) на 50°.
    a->setCurrentIndex(1);
    b->setCurrentIndex(0);
    const std::vector<double> y = d->plot()->series()[0].y;
    QVERIFY(std::isnan(y[0]));
    for (size_t j = 500; j < y.size(); ++j)
        QVERIFY2(std::fabs(y[j] - 50) < 0.5, qPrintable(QString::number(y[j])));
    // Кривая-выражение из одного сигнала имеет ту же фазу, что и сам сигнал.
    a->setCurrentIndex(3);
    for (size_t j = 500; j < y.size(); ++j)
        QVERIFY(std::fabs(d->plot()->series()[0].y[j]) < 1e-3);
    a->setCurrentIndex(2);
    QVERIFY(d->plot()->series().isEmpty());
    QVERIFY(!d->note().isEmpty());
    QVERIFY(!d->grab().isNull());
}

void TestTmcros::followsCalculation()
{
    writeSignals("full.t", 3e9, 3e9, 0, 0);
    QFile ready(m_dir.filePath(QStringLiteral("full.t")));
    QVERIFY(ready.open(QIODevice::ReadOnly));
    const QList<QByteArray> lines = ready.readAll().split('\n');
    const QString data = m_dir.filePath(QStringLiteral("live.t")), doc = m_dir.filePath(QStringLiteral("live.tos"));
    probe::writeText(data, lines.mid(0, 3 + 500).join('\n') + '\n');
    probe::writeText(doc, "#TMCGROTS\r\nlive.t A 1 1 0 1 0\r\nlive.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    CTMCGROUTView *v = probe::activeView(w);
    probe::action(w, "actionPhaseUnwrap")->setChecked(true);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    probe::action(w, "actionPhaseDifference")->trigger();
    PhaseDifferenceWindow *d = w.findChild<PhaseDifferenceWindow *>();
    QCOMPARE(v->tmcgrwin.psGraph[0].nPoint, 500);

    // Файл остаётся открытым на запись, как у ядра: каждая порция сбрасывается на диск.
    QFile kernel(data);
    QVERIFY(kernel.open(QIODevice::Append));
    for (int part = 1; part <= 3; ++part) {
        // Последняя строка порции не дописана — она должна быть пропущена, а не испортить график.
        kernel.write(lines.mid(3 + 500 * part, 500).join('\n') + "\n 99999 1e-8 7 0.1");
        kernel.flush();
        QTRY_COMPARE_WITH_TIMEOUT(v->tmcgrwin.psGraph[0].nPoint, 500 * (part + 1), 4000);
        kernel.write("\n");
        kernel.flush();
        QTRY_COMPARE_WITH_TIMEOUT(d->plot()->series()[0].y.size(), size_t(500 * (part + 1)), 4000);
        for (int j = 400; j < v->tmcgrwin.psGraph[0].nPoint; ++j)
            QVERIFY(std::fabs(v->tmcgrwin.psGraph[0].pPoint[j].y - v->tmcgrwin.psGraph[0].pPoint[400].y) < 0.5);
    }
    probe::action(w, "actionPhaseUnwrap")->setChecked(false);
}

void TestTmcros::markers()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    const QString wrong = probe::checkMarkers(w, 2);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcros::markersGivePeriod()
{
    writeSignals("period.t", 3e9, 3e9, 0, 0);
    const QString doc = m_dir.filePath(QStringLiteral("period.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nperiod.t A 1 1 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    CTMCGROUTView *v = probe::activeView(w);
    GraphMarkers *m = probe::activeHost(w)->findChild<GraphMarkers *>();
    QSignalSpy status(m, &GraphMarkers::reported);
    const double period = 1 / 3e9;
    m->add(0, 4.25 * period);
    m->add(0, 14.25 * period);
    for (const auto &[type, unit] : {std::pair(TMC_GROTS_TYPE_ns, 1e9), std::pair(TMC_GROTS_TYPE_ps, 1e12), std::pair(TMC_GROTS_TYPE_nT, 1 / 5e-12)}) {
        v->tmcgrwin.nXType = v->GetDocument()->grdoc.nXType = type;
        probe::setYType(v, TMC_GROTS_TYPE_FULL);
        const QList<MarkerReading> r = m->readings(m->graph());
        QVERIFY(r[0].valid && r[1].valid && r[0].y > 0.999 && r[1].y > 0.999);
        QVERIFY2(std::fabs((r[1].x - r[0].x) / unit - 10 * period) <= 5.1e-12, qPrintable(QString::number(r[1].x - r[0].x)));
        QVERIFY(std::fabs(r[1].param - r[0].param - 10 * period) <= 5.1e-12);
    }
    QVERIFY2(status.last()[0].toString().contains(QStringLiteral("1/Δt = 0.29985")), qPrintable(status.last()[0].toString()));
    // Маркер раньше первого: промежуток отрицателен, частота — нет.
    m->add(0, 2.25 * period);
    QVERIFY2(status.last()[0].toString().contains(QStringLiteral("1/Δt = 1.5")), qPrintable(status.last()[0].toString()));
    m->remove(2);
    // Другая величина оси Y: маркер остаётся в том же времени и показывает её значение.
    const double at = m->readings(m->graph())[1].param;
    QSignalSpy changed(m, &GraphMarkers::changed);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    QTRY_VERIFY(!changed.isEmpty());
    const MarkerReading r = m->readings(m->graph())[1];
    QCOMPARE(r.param, at);
    QCOMPARE(m->graph().yName, QString("Phase, deg"));
    // Скрытая кривая: маркер ждёт её и возвращается.
    v->GetDocument()->grdoc.psGraph[0].OutFlag = FALSE;
    QVERIFY(!m->readings(m->graph())[0].valid);
    QVERIFY(!probe::activeHost(w)->grab().isNull());
    v->GetDocument()->grdoc.psGraph[0].OutFlag = TRUE;
    QVERIFY(m->readings(m->graph())[0].valid);
}

/// Список «График» и надпись о ненайденных данных.
void TestTmcros::graphKindsAndMissingData()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    QCOMPARE(probe::chooseGraphKind(w, "IDC_GREDIT_SFILENAME2"), int(TMC_GROTS_TYPE_AMPL));
    QCOMPARE(probe::chooseGraphKind(w, "IDC_GREDIT_SFILENAME3"), int(TMC_GROTS_TYPE_PHAS_G));
    QCOMPARE(probe::chooseGraphKind(w, "IDC_GRPAR_YSKSV1"), int(TMC_GROTS_TYPE_FULL));
    MissingNote *note = probe::activeHost(w)->findChild<MissingNote *>();
    QVERIFY(note && note->isHidden());      // данные есть — надписи нет

    // Данных нет: названы файлы, предложен документ из results; данные появились — надпись ушла.
    const QString doc = m_dir.filePath(QStringLiteral("later.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nlater.t A 1 1 1 1 1\r\n");
    QVERIFY(QDir(m_dir.path()).mkpath(QStringLiteral("results")));
    const QString ready = m_dir.filePath(QStringLiteral("results/later.tos"));
    probe::writeText(ready, "#TMCGROTS\r\nlater.t A 1 1 1 1 1\r\n");
    QVERIFY(QFile::copy(m_dir.filePath(QStringLiteral("line.t")), m_dir.filePath(QStringLiteral("results/later.t"))));
    w.openDocument(doc);
    note = probe::activeHost(w)->findChild<MissingNote *>();
    QVERIFY(note && note->isVisible());
    QVERIFY2(note->text().contains(QStringLiteral("later.t")) && note->text().contains(QStringLiteral("results/later.tos")), qPrintable(note->text()));
    QVERIFY(probe::activeHost(w)->viewport()->rect().contains(note->geometry()));
    emit note->linkActivated(ready);
    QTRY_VERIFY(probe::activeView(w)->tmcgrwin.psGraph[0].nPoint > 0);
    QVERIFY(probe::activeHost(w)->findChild<MissingNote *>()->isHidden());
    QVERIFY(QFile::copy(m_dir.filePath(QStringLiteral("line.t")), m_dir.filePath(QStringLiteral("later.t"))));
    QTRY_VERIFY_WITH_TIMEOUT(note->isHidden(), 6000);
}

void TestTmcros::spectrumOfKnownSignal()
{
    writeSignals("tone.t", 3e9, 3.2e9, 10, -100);
    const QString doc = m_dir.filePath(QStringLiteral("tone.tos"));
    probe::writeText(doc, "#TMCGROTS\r\ntone.t A 1 1 0 1 0\r\ntone.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionSpectrum")->trigger();
    SpectrumWindow *s = w.findChild<SpectrumWindow *>();
    QVERIFY(s);
    QTableWidget *table = s->findChild<QTableWidget *>();
    QCOMPARE(table->rowCount(), 2);
    for (int i = 0; i < 2; ++i) {
        QVERIFY2(std::fabs(table->item(i, 1)->text().toDouble() - 3.2) < 0.005, qPrintable(tableAsText(table)));
        QVERIFY2(std::fabs(table->item(i, 2)->text().toDouble() - 1) < 0.02, qPrintable(tableAsText(table)));
        // 3000 отсчётов по 5 пс: линия 0,8845/T на уровне -3 дБ.
        QVERIFY2(std::fabs(table->item(i, 6)->text().toDouble() - 0.8845e-6 / 15e-9) < 1, qPrintable(tableAsText(table)));
    }
    const PlotSeries &a = s->plot()->series()[0];
    QVERIFY(a.x.back() > 3.2 && a.x.back() < 6);
    QVERIFY(*std::min_element(a.y.begin(), a.y.end()) >= -101);

    // Фаза от t = 0: sin(x + 10°) = cos(x - 80°), sin(x - 100°) = cos(x + 170°) — и на части сигнала тоже.
    QComboBox *view = s->findChild<QComboBox *>(QStringLiteral("view"));
    view->setCurrentIndex(SPECTRUM_VIEW_PHASE);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("limit"))->setValue(20);   // вдали от линии боковых лепестков уже нет
    for (const double start : {0.0, 4.013}) {
        s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(start);
        const double want[] = {-80, 170};
        for (int i = 0; i < 2; ++i)
            QVERIFY2(std::fabs(table->item(i, 7)->text().toDouble() - want[i]) < 2, qPrintable(tableAsText(table)));
        QCOMPARE(s->plot()->series()[0].jump, 180.0);
        QVERIFY(std::isnan(s->plot()->series()[0].y.back()));     // амплитуды нет — нет и фазы
    }
    s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(0);
    view->setCurrentIndex(SPECTRUM_VIEW_DB);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("limit"))->setValue(0);

    // Участок по маркерам: без них — подсказка, с ними — поля времени.
    QPushButton *between = s->findChild<QPushButton *>(QStringLiteral("betweenMarkers"));
    between->click();
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("to"))->value(), 0.0);
    GraphMarkers *m = probe::activeHost(w)->findChild<GraphMarkers *>();
    m->add(0, 9e-9);
    m->add(0, 4e-9);
    between->click();
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->value(), 4.0);
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("to"))->value(), 9.0);
    QVERIFY2(std::fabs(table->item(0, 6)->text().toDouble() - 0.8845e-6 / 5e-9) < 2, qPrintable(tableAsText(table)));
    s->findChild<QDoubleSpinBox *>(QStringLiteral("limit"))->setValue(2);
    QCOMPARE(s->plot()->series()[0].x.back(), 2.0);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("limit"))->setValue(500);
    QVERIFY(std::isnan(s->plot()->series()[0].y.back()));   // выше половины частоты отсчётов спектра нет
    s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(100);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("to"))->setValue(200);
    QVERIFY(s->plot()->series().isEmpty());
    QVERIFY(!s->note().isEmpty());

    // Уровень и вид возвращаются в следующем окне.
    s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-6);
    s->findChild<QComboBox *>(QStringLiteral("taper"))->setCurrentIndex(1);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_RATIO);
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->value(), -40.0);
    delete s;
    probe::action(w, "actionSpectrum")->trigger();
    s = w.findChild<SpectrumWindow *>();
    QCOMPARE(s->findChild<QComboBox *>(QStringLiteral("view"))->currentIndex(), int(SPECTRUM_VIEW_RATIO));
    QCOMPARE(s->findChild<QComboBox *>(QStringLiteral("taper"))->currentIndex(), 1);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_DB);
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->value(), -6.0);
    s->findChild<QComboBox *>(QStringLiteral("taper"))->setCurrentIndex(0);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-3);
}

void TestTmcros::spectrumRatioIsTransmission()
{
    const QString doc = m_dir.filePath(QStringLiteral("ports.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nline.t In 1 1 0 1 0\r\nline.t Back 1 1 1 1 0\r\nline.t Through 1 2 1 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionSpectrum")->trigger();
    SpectrumWindow *s = w.findChild<SpectrumWindow *>();
    // Установившаяся часть: переходный процесс в начале расчёта в S не входит.
    const TMC_GR_DOC1 &g = probe::activeView(w)->GetDocument()->grdoc.psGraph[0];
    s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(g.pFreq[g.nPoint - 1] * 1e9 - 25 / 3.6);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_RATIO);
    QTableWidget *table = s->findChild<QTableWidget *>();
    QCOMPARE(table->rowCount(), 2);
    QVERIFY2(std::fabs(table->item(0, 1)->text().toDouble() - 3.6) < 0.01, qPrintable(tableAsText(table)));
    QVERIFY2(std::fabs(table->item(1, 2)->text().toDouble() - 1) < 0.01, qPrintable(tableAsText(table)));
    QVERIFY2(table->item(0, 2)->text().toDouble() < 0.02, qPrintable(tableAsText(table)));
    // Вне линии спектра входа отношение не показано.
    const PlotSeries &r = s->plot()->series()[1];
    QVERIFY(std::isnan(r.y.front()) || r.x.front() > 0);
    QVERIFY(std::any_of(r.y.begin(), r.y.end(), [](double v) { return std::fabs(v) < 0.1; }));
    s->findChild<QComboBox *>(QStringLiteral("reference"))->setCurrentIndex(1);
    QVERIFY(s->plot()->series()[0].name.startsWith(QStringLiteral("In / ")));
    // Данные обновились: делитель остаётся выбранным, масштаб — прежним.
    const QPointF at(s->plot()->rect().center());
    QWheelEvent wheel(at, at, QPoint(), QPoint(0, 240), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(s->plot(), &wheel);
    const QRectF zoomed = s->plot()->range();
    probe::activeView(w)->GetDocument()->grdoc.psGraph[2].OutFlag = FALSE;
    QTRY_COMPARE_WITH_TIMEOUT(s->plot()->series().size(), 1, 6000);
    QCOMPARE(s->plot()->series()[0].name, QStringLiteral("In / Back"));
    QCOMPARE(s->plot()->range(), zoomed);
    // Порог отношения и уровень полосы — разные числа в одном поле.
    auto *level = s->findChild<QDoubleSpinBox *>(QStringLiteral("level"));
    level->setValue(-30);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_DB);
    QCOMPARE(level->value(), -3.0);
    level->setValue(-6);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_RATIO);
    QCOMPARE(level->value(), -30.0);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_DB);
    QCOMPARE(level->value(), -6.0);
    level->setValue(-3);
    // Неровный шаг отсчётов назван в пояснении.
    const QString interpolated = tmci18n::tr("интерполяцией", "interpolated");
    QVERIFY(!s->note().contains(interpolated));
    delete s;
    const TMC_GR_DOC1 &a = probe::activeView(w)->GetDocument()->grdoc.psGraph[0];
    a.pFreq[a.nPoint - 2] = a.pFreq[a.nPoint - 2] * 0.6 + a.pFreq[a.nPoint - 1] * 0.4;
    probe::action(w, "actionSpectrum")->trigger();
    QVERIFY(w.findChild<SpectrumWindow *>()->note().contains(interpolated));
}

void TestTmcros::spectrumFollowsCalculation()
{
    writeSignals("grow_full.t", 3e9, 3e9, 0, 0);
    QFile ready(m_dir.filePath(QStringLiteral("grow_full.t")));
    QVERIFY(ready.open(QIODevice::ReadOnly));
    const QList<QByteArray> lines = ready.readAll().split('\n');
    const QString data = m_dir.filePath(QStringLiteral("grow.t")), doc = m_dir.filePath(QStringLiteral("grow.tos"));
    probe::writeText(data, lines.mid(0, 3 + 600).join('\n') + '\n');
    probe::writeText(doc, "#TMCGROTS\r\ngrow.t A 1 1 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    GraphMarkers *m = probe::activeHost(w)->findChild<GraphMarkers *>();
    m->add(0, 2e-9);
    const double value = m->readings(m->graph())[0].y;
    probe::action(w, "actionSpectrum")->trigger();
    QTableWidget *table = w.findChild<SpectrumWindow *>()->findChild<QTableWidget *>();
    const double wide = table->item(0, 6)->text().toDouble();
    QFile kernel(data);
    QVERIFY(kernel.open(QIODevice::Append));
    kernel.write(lines.mid(3 + 600, 1800).join('\n') + '\n');
    kernel.flush();
    QTRY_VERIFY_WITH_TIMEOUT(std::fabs(table->item(0, 6)->text().toDouble() - wide / 4) < 0.05 * wide, 6000);
    QCOMPARE(m->readings(m->graph())[0].y, value);   // маркер остался на своём времени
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
    theme::apply();   // шрифты программы: без них текст рисуется квадратиками
    TestTmcros t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tmcros.moc"
