/// @file focuswindow.cpp
/// @brief Реализация focuswindow.h.
#include "focuswindow.h"

#include "cp1251.h"
#include "emitter.h"
#include "kernelrun.h"
#include "lang.h"
#include "taskfiles.h"

#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

using tpl::tr;

namespace {

QString digits(double v, int n)
{
    return std::isfinite(v) ? QString::number(v, 'f', n) : QStringLiteral("—");
}

/// Столбец веса: единственный, который можно править.
constexpr int kWeight = 3;

} // namespace

FocusWindow::FocusWindow(const tpl::Project &p, const QString &dir, QWidget *parent)
    : CurveWindow(tpl::tr("Сложение импульсов в точке", "Summing pulses at a point"), parent), m_p(p), m_dir(dir), m_ports(tpl::focusPorts(p))
{
    setObjectName(QStringLiteral("focusWindow"));
    m_target = new QComboBox(this);
    m_target->setObjectName(QStringLiteral("focusTarget"));
    for (const tpl::Sensor &s : m_p.sensors)
        if (s.kind == tpl::Sensor::Kind::Point)
            m_target->addItem(tpl::tr("Датчик %1 (%2; %3) мм", "Sensor %1 (%2; %3) mm").arg(s.name, QString::number(s.a.x()), QString::number(s.a.y())), s.id);
    m_target->addItem(tpl::tr("Вдали, под углом к оси X", "Far away, at an angle to the X axis"), 0);
    m_angle = new QDoubleSpinBox(this);
    m_angle->setObjectName(QStringLiteral("focusAngle"));
    m_angle->setRange(-180, 180);
    m_angle->setSuffix(QStringLiteral("°"));
    m_method = new QComboBox(this);
    m_method->setObjectName(QStringLiteral("focusMethod"));
    m_method->addItems({tpl::tr("Без задержек", "No delays"), tpl::tr("По геометрии", "By geometry"), tpl::tr("По предварительному расчёту", "By the preliminary run")});
    m_method->setCurrentIndex(Measured);
    m_lead = new QDoubleSpinBox(this);
    m_lead->setObjectName(QStringLiteral("focusLead"));
    m_lead->setRange(0, 1e6);
    m_lead->setSuffix(tpl::tr(" мм", " mm"));
    m_lead->setToolTip(tpl::tr("Расстояние от входа до раскрыва рупора. Нужно только способу «По геометрии».",
                               "Distance from the port to the horn aperture. Used only by the «By geometry» method."));
    QLabel *leadName = new QLabel(tpl::tr("Раскрыв перед входом:", "Aperture ahead of the port:"), this);
    m_run = new QPushButton(tpl::tr("1. Предварительный расчёт", "1. Preliminary run"), this);
    m_run->setObjectName(QStringLiteral("focusRun"));
    m_run->setToolTip(tpl::tr("Каждый вход излучает один, датчик записывает его импульс", "Every port radiates alone and the sensor records its pulse"));
    m_apply = new QPushButton(tpl::tr("2. Применить задержки", "2. Apply the delays"), this);
    m_apply->setObjectName(QStringLiteral("focusApply"));
    m_apply->setToolTip(tpl::tr("Записать задержки и веса в сигналы входов; отменяется командой «Отменить»",
                                "Write the delays and weights into the port signals; Undo takes them back"));
    m_compare = new QPushButton(tpl::tr("Сравнить с расчётом…", "Compare with a run…"), this);
    m_compare->setObjectName(QStringLiteral("focusCompare"));
    m_compare->setToolTip(tpl::tr("Показать датчик основного расчёта (.sns) поверх предсказанной суммы",
                                  "Show the sensor of the main run (.sns) over the predicted sum"));
    for (QPushButton *b : {m_run, m_apply, m_compare}) {
        b->setAutoDefault(false);
        b->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    }

    controls()->addWidget(new QLabel(tpl::tr("Куда:", "Target:"), this));
    controls()->addWidget(m_target);
    controls()->addWidget(m_angle);
    controls()->addWidget(new QLabel(tpl::tr("Задержки:", "Delays:"), this));
    controls()->addWidget(m_method);
    controls()->addWidget(leadName);
    controls()->addWidget(m_lead);
    controls()->addStretch(1);
    QHBoxLayout *second = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    second->addWidget(m_run);
    second->addWidget(m_apply);
    second->addWidget(m_compare);
    m_result = new QLabel(this);
    m_result->setObjectName(QStringLiteral("focusResult"));
    m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    second->addStretch(1);
    static_cast<QHBoxLayout *>(addControlsRow()->layout())->addWidget(m_result, 1);

    m_table = addTable(std::clamp(int(m_ports.size()) + 1, 4, 9));
    m_table->setObjectName(QStringLiteral("focusTable"));
    m_table->setEditTriggers(QAbstractItemView::AllEditTriggers);

    connect(m_target, &QComboBox::currentIndexChanged, this, [this]() {
        m_actual = {};
        readRun();
        refresh();
    });
    connect(m_method, &QComboBox::currentIndexChanged, this, &FocusWindow::refresh);
    connect(m_angle, &QDoubleSpinBox::valueChanged, this, &FocusWindow::refresh);
    connect(m_lead, &QDoubleSpinBox::valueChanged, this, &FocusWindow::refresh);
    connect(m_run, &QPushButton::clicked, this, &FocusWindow::startRun);
    connect(m_apply, &QPushButton::clicked, this, &FocusWindow::apply);
    connect(m_compare, &QPushButton::clicked, this, &FocusWindow::compare);
    connect(m_table, &QTableWidget::cellChanged, this, [this](int row, int column) {
        if (m_filling || column != kWeight || row >= m_weights.size())
            return;
        bool ok = false;
        const double w = m_table->item(row, column)->text().trimmed().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (ok && std::isfinite(w))
            m_weights[row] = w;
        // Таблица строится заново, а сигнал пришёл из её же ячейки.
        QTimer::singleShot(0, this, &FocusWindow::refresh);
    });
    m_watch.setInterval(500);
    connect(&m_watch, &QTimer::timeout, this, &FocusWindow::watchRun);

    // Веса — отношения амплитуд, уже заданных у входов.
    double most = 0;
    const auto amplitude = [](const tpl::Signal &s) { return s.source == tpl::SignalSource::File ? s.wave.amplitude : s.amplitude; };
    const double common = amplitude(tpl::commonPulse(m_p, m_ports));
    most = std::fabs(common);
    for (int id : m_ports)
        for (const tpl::Port &q : m_p.ports)
            if (q.id == id)
                m_weights << (most > 0 ? amplitude(q.signal) / common : 1);
    resize(1160, 820);
    readRun();
    refresh();
}

FocusWindow::~FocusWindow()
{
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();      // расчёт запустило это окно
            m_process->waitForFinished(2000);
        }
    }
}

bool FocusWindow::beam() const
{
    return m_target->currentData().toInt() == 0;
}

const tpl::Sensor *FocusWindow::target() const
{
    for (const tpl::Sensor &s : m_p.sensors)
        if (s.id == m_target->currentData().toInt())
            return &s;
    return nullptr;
}

void FocusWindow::readRun()
{
    m_waves.clear();
    m_state.clear();
    const tpl::Sensor *s = target();
    if (!s)
        return;
    QString error;
    const tpl::Project pre = tpl::preliminaryProject(m_p, m_ports, &error);
    if (!error.isEmpty()) {
        m_state = error;
        return;
    }
    const QFileInfo task(QDir(m_dir).filePath(pre.name + QStringLiteral(".tpl")));
    QString text;
    if (m_dir.isEmpty() || !task.exists() || !tpl::readTplFileText(task.filePath(), &text)) {
        m_state = tpl::tr("Предварительного расчёта ещё нет: нажмите кнопку 1.", "There is no preliminary run yet: press button 1.");
        return;
    }
    // Геометрию или импульс могли изменить: прежние записи тогда не годятся.
    // Комментарии не сравниваются: они на языке интерфейса.
    const auto plain = [](QString t) { return t.remove(QLatin1Char('\r')).remove(QRegularExpression(QStringLiteral("[ \\t]*![^\\n]*"))).trimmed(); };
    const QVector<tpl::TaskChunk> now = tpl::emitChunks(pre);
    if (now.size() != 1 || plain(text) != plain(tpl::fromCp1251(tpl::toCp1251(now.first().tpl)))) {
        m_state = tpl::tr("Задание изменилось после предварительного расчёта: повторите его.",
                          "The task has changed since the preliminary run: repeat it.");
        return;
    }
    QVector<tpl::FocusWave> waves;
    for (int id : m_ports) {
        const QFileInfo f(QDir(m_dir).filePath(tpl::preliminaryFile(m_p, id, s->name)));
        tpl::FocusWave w;
        double end = 0;
        if (!f.exists() || f.lastModified() < task.lastModified() || !tpl::readFocusWave(f.filePath(), &w, &end) || end < 0.98 * m_p.timeMax) {
            m_state = tpl::tr("Предварительный расчёт не закончен: нет импульса входа %1.", "The preliminary run is not finished: the pulse of port %1 is missing.")
                          .arg(m_p.portOrdinal(id));
            return;
        }
        waves << w;
    }
    m_waves = waves;
}

void FocusWindow::refresh()
{
    const int n = int(m_ports.size()), method = m_method->currentIndex();
    const tpl::Sensor *s = target();
    m_angle->setVisible(beam());
    m_run->setEnabled(s && !m_process && n > 1);
    m_compare->setEnabled(s);
    const QVector<double> geometry = s ? tpl::pointDelays(m_p, m_ports, s->a, m_lead->value()) : tpl::beamDelays(m_p, m_ports, m_angle->value(), m_lead->value());
    const tpl::FocusTimes measured = tpl::measuredDelays(m_waves, m_weights);
    m_used = method == None ? QVector<double>(n, 0.0) : method == Geometry ? geometry : measured.delay;
    if (m_used.size() != n)
        m_used = QVector<double>(n, NAN);
    m_apply->setEnabled(n > 0 && std::all_of(m_used.begin(), m_used.end(), [](double v) { return std::isfinite(v); }));

    // Таблица.
    m_filling = true;
    QList<QStringList> rows;
    for (int i = 0; i < n; ++i) {
        const auto port = std::find_if(m_p.ports.begin(), m_p.ports.end(), [&](const tpl::Port &q) { return q.id == m_ports[i]; });
        const QPointF c = tpl::portCenter(m_p, *port);
        rows << QStringList{QString::number(m_p.portOrdinal(port->id)), QStringLiteral("%1; %2").arg(c.x(), 0, 'g', 6).arg(c.y(), 0, 'g', 6),
                            s ? digits(std::hypot(s->a.x() - c.x(), s->a.y() - c.y()), 1) : QStringLiteral("—"), QString::number(m_weights[i], 'g', 5),
                            digits(m_waves.isEmpty() ? NAN : tpl::focusPeak(m_waves[i]), 4), digits(measured.arrival.value(i, NAN), 4),
                            digits(geometry[i], 4), digits(measured.delay.value(i, NAN), 4), digits(m_used[i], 4)};
    }
    fillTable(m_table, {tpl::tr("Вход", "Port"), tpl::tr("Середина X; Y, мм", "Centre X; Y, mm"), tpl::tr("До датчика, мм", "To the sensor, mm"),
                        tpl::tr("Вес", "Weight"), tpl::tr("Пик один, В/м", "Peak alone, V/m"), tpl::tr("Приход, нс", "Arrival, ns"),
                        tpl::tr("По геометрии, нс", "By geometry, ns"), tpl::tr("По расчёту, нс", "By the run, ns"), tpl::tr("Применится, нс", "To apply, ns")},
              rows);
    for (int i = 0; i < m_table->rowCount(); ++i)
        for (int j = 0; j < m_table->columnCount(); ++j)
            if (QTableWidgetItem *item = m_table->item(i, j))
                item->setFlags(j == kWeight ? item->flags() | Qt::ItemIsEditable : item->flags() & ~Qt::ItemIsEditable);
    m_filling = false;

    // График: сумма с задержками, сумма без них, один вход; датчик основного расчёта — если открыт.
    QList<PlotSeries> curves;
    const auto add = [&](const QString &name, const tpl::FocusWave &w, const QColor &color) {
        PlotSeries c;
        c.name = name;
        c.color = color;
        c.y = tpl::focusValues(w);
        for (size_t k = 0; k < c.y.size(); ++k)
            c.x.push_back(w.t0 + double(k) * w.dt);
        curves << c;
    };
    m_result->clear();
    if (!m_waves.isEmpty()) {
        const tpl::FocusWave together = tpl::superpose(m_waves, QVector<double>(n, 0.0), m_weights);
        double limit = 0, best = 0;
        int strongest = 0;
        for (int i = 0; i < n; ++i) {
            const double v = tpl::focusPeak(m_waves[i]) * std::fabs(m_weights[i]);
            limit += v;
            if (v > best) {
                best = v;
                strongest = i;
            }
        }
        const double plain = tpl::focusPeak(together);
        if (std::isfinite(m_used.value(0, NAN))) {
            const tpl::FocusWave sum = tpl::superpose(m_waves, m_used, m_weights);
            double time = 0;
            const double peak = tpl::focusPeak(sum, &time);
            if (method != None)
                add(tpl::tr("с задержками", "with delays"), sum, seriesColor(0));
            m_result->setText(tpl::tr("Пик %1 В/м при t = %2 нс: %3 от одного входа, %4 от суммы без задержек, %5 % от предела %6 В/м",
                                      "Peak %1 V/m at t = %2 ns: %3 of one port, %4 of the sum without delays, %5 % of the limit %6 V/m")
                                  .arg(peak, 0, 'g', 4).arg(time, 0, 'f', 3).arg(QStringLiteral("×%1").arg(best > 0 ? peak / best : 0, 0, 'f', 2))
                                  .arg(QStringLiteral("×%1").arg(plain > 0 ? peak / plain : 0, 0, 'f', 2)).arg(limit > 0 ? 100 * peak / limit : 0, 0, 'f', 1)
                                  .arg(limit, 0, 'g', 4));
        }
        add(tpl::tr("без задержек", "no delays"), together, seriesColor(1));
        tpl::FocusWave one = m_waves[strongest];
        for (std::vector<double> *v : {&one.a, &one.b})
            for (double &x : *v)
                x *= m_weights[strongest];
        add(tpl::tr("один вход %1", "port %1 alone").arg(m_p.portOrdinal(m_ports[strongest])), one, seriesColor(2));
    }
    if (!m_actual.a.empty())
        add(tpl::tr("расчёт: %1", "run: %1").arg(m_actualName), m_actual, seriesColor(3));
    plot()->setAxisNames(tpl::tr("Время, нс", "Time, ns"), tpl::tr("E, В/м", "E, V/m"));
    plot()->setSeries(curves, true);

    QString note = m_state;
    if (n < 2)
        note = tpl::tr("Нужно не меньше двух активных входов: отметьте их активными и задайте импульс.",
                       "At least two active ports are needed: make them active and give them a pulse.");
    else if (m_process)
        note = tpl::tr("Идёт предварительный расчёт: %1 входов по одному.", "The preliminary run is going: %1 ports one by one.").arg(n);
    else if (beam())
        note = tpl::tr("Вдали волны плоские: задержки зависят только от угла. Предварительный расчёт здесь не нужен — выберите «По геометрии».",
                       "Far away the waves are plane: the delays depend only on the angle. No preliminary run is needed: choose «By geometry».");
    else if (note.isEmpty())
        note = tpl::tr("Сумма получена сложением импульсов, записанных по одному: среда линейна, и расчёт всех входов вместе даст то же.",
                       "The sum is built from the pulses recorded one by one: the medium is linear, so a run of all ports together gives the same.");
    setNote(note);
}

void FocusWindow::startRun()
{
    QString error;
    const tpl::Project pre = tpl::preliminaryProject(m_p, m_ports, &error);
    if (error.isEmpty()) {
        const tpl::Diagnostics d = tpl::validate(pre);
        if (!d.ok())
            error = d.errors.join(QStringLiteral("; "));
    }
    const QString exe = kernelrun::kernelExecutable(m_p.kernel);
    if (error.isEmpty() && exe.isEmpty())
        error = tpl::tr("Рядом с TPL Designer нет программы расчёта.", "There is no solver next to TPL Designer.");
    if (error.isEmpty() && m_dir.isEmpty()) {
        m_dir = QFileDialog::getExistingDirectory(this, tpl::tr("Папка для предварительного расчёта", "Folder for the preliminary run"));
        if (m_dir.isEmpty())
            return;
    }
    if (error.isEmpty()) {
        const tpl::WriteResult w = tpl::writeTask(m_dir, pre);
        if (!w.ok)
            error = w.error;
    }
    if (!error.isEmpty()) {
        m_state = error;
        refresh();
        return;
    }
    m_waves.clear();
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_dir);
    connect(m_process, &QProcess::finished, this, [this](int code) {
        finishRun(code == 0 ? QString() : tpl::tr("Ядро остановилось с ошибкой (код %1).", "The kernel stopped with an error (code %1).").arg(code));
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finishRun(tpl::tr("Ядро не запустилось.", "The kernel did not start."));
    });
#if defined(Q_OS_WIN)
    const QString key = QStringLiteral("/Ar");
#else
    const QString key = QStringLiteral("-Ar");
#endif
    m_process->start(exe, {QDir(m_dir).filePath(pre.name + QStringLiteral(".tpl")), key});
    m_watch.start();
    refresh();
}

void FocusWindow::watchRun()
{
    // Сколько входов уже записано: файл датчика появляется в начале своего шага.
    const tpl::Sensor *s = target();
    int ready = 0;
    if (s)
        for (int id : m_ports) {
            const QFileInfo f(QDir(m_dir).filePath(tpl::preliminaryFile(m_p, id, s->name)));
            ready += f.exists() && f.lastModified() >= QFileInfo(QDir(m_dir).filePath(m_p.name + QStringLiteral("_pre.tpl"))).lastModified();
        }
    if (m_process)
        setNote(tpl::tr("Идёт предварительный расчёт: вход %1 из %2.", "The preliminary run is going: port %1 of %2.").arg(std::max(1, ready)).arg(m_ports.size()));
}

void FocusWindow::finishRun(const QString &problem)
{
    m_watch.stop();
    m_process->deleteLater();
    m_process = nullptr;
    readRun();
    if (!problem.isEmpty() && m_waves.isEmpty())
        m_state = problem;
    refresh();
}

void FocusWindow::apply()
{
    tpl::Project p = m_p;
    const QString error = tpl::applyDelays(&p, m_ports, m_used, m_weights);
    if (!error.isEmpty()) {
        setNote(error);
        return;
    }
    m_p = p;
    emit applied(p);
    setNote(tpl::tr("Задержки записаны в сигналы входов. Теперь рассчитайте задание как обычно; для карт поля включите в ядре топологию, поля и синхронизацию.",
                    "The delays are written into the port signals. Now calculate the task as usual; for field maps turn on topology, fields and synchronization in the kernel."));
}

void FocusWindow::compare()
{
    const tpl::Sensor *s = target();
    const QString path = QFileDialog::getOpenFileName(this, tpl::tr("Датчик основного расчёта", "Sensor of the main run"), m_dir,
                                                      QStringLiteral("*_%1.sns").arg(s ? s->name : QStringLiteral("*")));
    if (path.isEmpty())
        return;
    tpl::FocusWave w;
    if (!tpl::readFocusWave(path, &w)) {
        setNote(tpl::tr("В файле %1 нет записи точечного датчика.", "The file %1 holds no point sensor record.").arg(QFileInfo(path).fileName()));
        return;
    }
    m_actual = w;
    m_actualName = QFileInfo(path).completeBaseName();
    refresh();
}
