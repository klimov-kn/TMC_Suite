/// @file focuswindow.cpp
/// @brief Реализация focuswindow.h.
#include "focuswindow.h"

#include "cp1251.h"
#include "emitter.h"
#include "kernelrun.h"
#include "lang.h"
#include "taskfiles.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSplitter>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

using tpl::tr;

namespace {

QString digits(double v, int n)
{
    return std::isfinite(v) ? QString::number(v, 'f', n) : QStringLiteral("—");
}

/// Столбцы, которые можно править.
constexpr int kWeight = 2, kDelay = 7;

double amplitude(const tpl::Signal &s)
{
    return s.source == tpl::SignalSource::File ? s.wave.amplitude : s.amplitude;
}

bool known(const QVector<double> &delays, qsizetype n)
{
    return n > 0 && delays.size() == n && std::all_of(delays.begin(), delays.end(), [](double v) { return std::isfinite(v); });
}

} // namespace

FocusWindow::FocusWindow(const tpl::Project &p, const QString &dir, QWidget *parent)
    : CurveWindow(tpl::tr("Сложение импульсов в точке", "Summing pulses at a point"), parent), m_p(p), m_dir(dir)
{
    setObjectName(QStringLiteral("focusWindow"));
    const auto spin = [this](const char *name, double lo, double hi, const QString &suffix) {
        QDoubleSpinBox *b = new QDoubleSpinBox(this);
        b->setObjectName(QLatin1String(name));
        b->setRange(lo, hi);
        b->setSuffix(suffix);
        b->setKeyboardTracking(false);
        return b;
    };
    const QString mm = tpl::tr(" мм", " mm");
    m_target = new QComboBox(this);
    m_target->setObjectName(QStringLiteral("focusTarget"));
    m_x = spin("focusX", -1e6, 1e6, mm);
    m_y = spin("focusY", -1e6, 1e6, mm);
    m_x->setSingleStep(10);
    m_y->setSingleStep(10);
    m_angle = spin("focusAngle", -180, 180, QStringLiteral("°"));
    m_method = new QComboBox(this);
    m_method->setObjectName(QStringLiteral("focusMethod"));
    m_method->addItems({tpl::tr("Без задержек", "No delays"), tpl::tr("По геометрии", "By geometry"),
                        tpl::tr("По предварительному расчёту", "By the preliminary run"), tpl::tr("Вручную", "Manual")});
    m_method->setCurrentIndex(Measured);
    m_lead = spin("focusLead", 0, 1e6, mm);
    m_lead->setToolTip(tpl::tr("Расстояние от входа до раскрыва рупора. Нужно только способу «По геометрии».",
                               "Distance from the port to the horn aperture. Used only by the «By geometry» method."));
    m_xName = new QLabel(QStringLiteral("X:"), this);
    m_yName = new QLabel(QStringLiteral("Y:"), this);
    m_leadName = new QLabel(tpl::tr("Раскрыв перед входом:", "Aperture ahead of the port:"), this);
    m_view = new QComboBox(this);
    m_view->setObjectName(QStringLiteral("focusView"));
    m_view->addItems({tpl::tr("Каждый вход отдельно", "Every port separately"), tpl::tr("Все входы на одном графике", "All ports on one chart")});
    m_follow = new QCheckBox(tpl::tr("Пересчитывать при переносе датчика", "Recalculate when the sensor moves"), this);
    m_follow->setObjectName(QStringLiteral("focusFollow"));
    m_follow->setChecked(true);
    m_follow->setToolTip(tpl::tr("Датчик можно двигать на чертеже или полями X и Y. После первого предварительного расчёта он повторяется сам; "
                                 "если задержки уже применялись, новые применяются тоже.",
                                 "The sensor can be moved on the drawing or with the X and Y fields. After the first preliminary run it is repeated "
                                 "automatically; if the delays have been applied, the new ones are applied too."));
    m_run = new QPushButton(this);
    m_run->setObjectName(QStringLiteral("focusRun"));
    m_run->setToolTip(tpl::tr("Каждый вход излучает один, импульс записывают сразу все датчики. Одного расчёта хватает для всех датчиков задания.",
                              "Every port radiates alone and all the sensors record its pulse. One run serves all the sensors of the task."));
    m_apply = new QPushButton(tpl::tr("2. Применить задержки", "2. Apply the delays"), this);
    m_apply->setObjectName(QStringLiteral("focusApply"));
    m_apply->setToolTip(tpl::tr("Записать задержки и веса для выбранного датчика в сигналы входов; отменяется командой «Отменить»",
                                "Write the delays and weights for the chosen sensor into the port signals; Undo takes them back"));
    m_field = new QPushButton(tpl::tr("3. Поле для этого датчика", "3. Field for this sensor"), this);
    m_field->setObjectName(QStringLiteral("focusField"));
    m_field->setToolTip(tpl::tr("Записать задание, где у каждого датчика свой шаг со своими задержками, и посчитать шаг выбранного датчика. "
                                "Поле показывает FieldView.",
                                "Write a task where every sensor has its own step with its own delays, and calculate the step of the chosen sensor. "
                                "FieldView shows the field."));
    m_compare = new QPushButton(tpl::tr("Сравнить с расчётом…", "Compare with a run…"), this);
    m_compare->setObjectName(QStringLiteral("focusCompare"));
    m_compare->setToolTip(tpl::tr("Показать датчик основного расчёта (.sns) поверх предсказанной суммы",
                                  "Show the sensor of the main run (.sns) over the predicted sum"));
    for (QPushButton *b : {m_run, m_apply, m_field, m_compare}) {
        b->setAutoDefault(false);
        b->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    }

    controls()->addWidget(new QLabel(tpl::tr("Куда:", "Target:"), this));
    for (QWidget *w : std::initializer_list<QWidget *>{m_target, m_xName, m_x, m_yName, m_y, m_angle})
        controls()->addWidget(w);
    controls()->addWidget(new QLabel(tpl::tr("Задержки:", "Delays:"), this));
    for (QWidget *w : std::initializer_list<QWidget *>{m_method, m_leadName, m_lead})
        controls()->addWidget(w);
    controls()->addStretch(1);
    QHBoxLayout *second = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    for (QWidget *w : std::initializer_list<QWidget *>{m_run, m_apply, m_field, m_compare, m_follow})
        second->addWidget(w);
    second->addStretch(1);
    second->addWidget(m_view);
    m_result = new QLabel(this);
    m_result->setObjectName(QStringLiteral("focusResult"));
    m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_result->setWordWrap(true);
    static_cast<QHBoxLayout *>(addControlsRow()->layout())->addWidget(m_result, 1);

    // Слева графики друг под другом — время у них общее; справа таблица.
    m_inputs = new PlotWidget(this);
    m_inputs->setObjectName(QStringLiteral("focusInputs"));
    m_inputs->setLanes(true);
    addChart([]() { return tpl::tr("Импульсы входов", "Pulses of the ports"); }, m_inputs);
    m_table = addTable(3);
    m_table->setObjectName(QStringLiteral("focusTable"));
    m_table->setEditTriggers(QAbstractItemView::AllEditTriggers);
    m_table->setMinimumHeight(120);
    m_table->setMaximumHeight(QWIDGETSIZE_MAX);
    m_table->verticalHeader()->hide();
    QSplitter *sides = new QSplitter(Qt::Horizontal, this), *charts = new QSplitter(Qt::Vertical, sides);
    delete layout()->replaceWidget(plot(), sides);
    layout()->removeWidget(m_table);
    charts->addWidget(m_inputs);
    charts->addWidget(plot());
    charts->setStretchFactor(0, 3);
    charts->setStretchFactor(1, 2);
    sides->addWidget(charts);
    sides->addWidget(m_table);
    sides->setStretchFactor(0, 1);
    sides->setStretchFactor(1, 0);
    static_cast<QVBoxLayout *>(layout())->setStretchFactor(sides, 1);
    // Увеличение по времени — сразу на обоих графиках.
    const auto share = [](PlotWidget *from, PlotWidget *to) {
        connect(from, &ChartWidget::optionsChanged, to, [from, to]() {
            const auto a = from->visible(ChartWidget::X), b = to->visible(ChartWidget::X);
            if (std::fabs(a.first - b.first) + std::fabs(a.second - b.second) > 1e-6 * (a.second - a.first))
                to->showX(a.first, a.second);
        });
    };
    share(m_inputs, plot());
    share(plot(), m_inputs);

    connect(m_target, &QComboBox::currentIndexChanged, this, [this]() {
        if (m_filling)
            return;
        showPlace();
        m_done.clear();
        m_actual = {};
        m_applied = false;
        if (const tpl::Sensor *s = target())
            m_place = s->a;
        readRun();
        refresh();
    });
    connect(m_method, &QComboBox::currentIndexChanged, this, [this](int method) {
        m_done.clear();
        if (method == Manual && !m_filling)
            m_manual = known(m_used, m_ports.size()) ? m_used : QVector<double>(m_ports.size(), 0.0);
        refresh();
    });
    connect(m_view, &QComboBox::currentIndexChanged, this, [this](int i) { m_inputs->setLanes(i == 0); });
    connect(m_angle, &QDoubleSpinBox::valueChanged, this, &FocusWindow::refresh);
    connect(m_lead, &QDoubleSpinBox::valueChanged, this, &FocusWindow::refresh);
    connect(m_x, &QDoubleSpinBox::valueChanged, this, &FocusWindow::moveSensor);
    connect(m_y, &QDoubleSpinBox::valueChanged, this, &FocusWindow::moveSensor);
    connect(m_run, &QPushButton::clicked, this, [this]() {
        if (m_process) {
            stopRun();
            m_state = tpl::tr("Предварительный расчёт остановлен.", "The preliminary run is stopped.");
            refresh();
        } else {
            startRun();
        }
    });
    connect(m_apply, &QPushButton::clicked, this, [this]() { apply(); });
    connect(m_field, &QPushButton::clicked, this, &FocusWindow::showField);
    connect(m_compare, &QPushButton::clicked, this, &FocusWindow::compare);
    connect(m_table, &QTableWidget::cellChanged, this, [this](int row, int column) {
        if (m_filling || (column != kWeight && column != kDelay) || row >= m_weights.size())
            return;
        bool ok = false;
        const double v = m_table->item(row, column)->text().trimmed().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (ok && std::isfinite(v) && column == kWeight)
            m_weights[row] = v;
        if (ok && std::isfinite(v) && v >= 0 && column == kDelay) {
            if (m_method->currentIndex() != Manual)
                m_manual = known(m_used, m_ports.size()) ? m_used : QVector<double>(m_ports.size(), 0.0);
            m_manual[row] = v;
        }
        m_done.clear();
        const bool manual = ok && column == kDelay;
        // Таблица строится заново, а сигнал пришёл из её же ячейки.
        QTimer::singleShot(0, this, [this, manual]() {
            if (manual && m_method->currentIndex() != Manual) {
                m_filling = true;           // задержки уже взяты
                m_method->setCurrentIndex(Manual);
                m_filling = false;
            }
            refresh();
        });
    });
    m_watch.setInterval(500);
    connect(&m_watch, &QTimer::timeout, this, &FocusWindow::watchRun);
    m_settle.setInterval(400);
    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this, &FocusWindow::settle);

    takePorts();
    fillTargets();
    if (const tpl::Sensor *s = target())
        m_place = s->a;
    const QSize room = screen() ? screen()->availableGeometry().size() - QSize(40, 60) : QSize(1400, 860);
    resize(QSize(1440, 880).boundedTo(room));
    readRun();
    refresh();
    sides->setSizes({width() - 720, 720});
}

FocusWindow::~FocusWindow()
{
    stopRun();
}

void FocusWindow::takePorts()
{
    const QVector<int> ports = tpl::focusPorts(m_p);
    if (ports == m_ports && m_weights.size() == ports.size())
        return;
    m_ports = ports;
    m_manual.clear();
    // Веса — отношения амплитуд, уже заданных у входов.
    m_weights.clear();
    const double common = amplitude(tpl::commonPulse(m_p, m_ports));
    for (int id : m_ports)
        for (const tpl::Port &q : m_p.ports)
            if (q.id == id)
                m_weights << (common != 0 ? amplitude(q.signal) / common : 1);
}

void FocusWindow::fillTargets()
{
    const bool before = m_filling;
    m_filling = true;
    const QVariant chosen = m_target->currentData();
    m_target->clear();
    for (const tpl::Sensor &s : m_p.sensors)
        if (s.kind == tpl::Sensor::Kind::Point)
            m_target->addItem(tpl::tr("Датчик %1", "Sensor %1").arg(s.name), s.id);
    m_target->addItem(tpl::tr("Вдали, под углом к оси X", "Far away, at an angle to the X axis"), 0);
    const int at = chosen.isValid() ? m_target->findData(chosen) : 0;
    m_target->setCurrentIndex(std::max(0, at));
    m_filling = before;
    showPlace();
}

void FocusWindow::showPlace()
{
    const bool before = m_filling;
    m_filling = true;
    if (const tpl::Sensor *s = target()) {
        m_x->setValue(s->a.x());
        m_y->setValue(s->a.y());
    }
    m_filling = before;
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

void FocusWindow::setProject(const tpl::Project &p, const QString &dir)
{
    m_p = p;
    if (!dir.isEmpty())
        m_dir = dir;
    takePorts();
    fillTargets();
    m_settle.start();
}

void FocusWindow::moveSensor()
{
    if (m_filling)
        return;
    for (tpl::Sensor &s : m_p.sensors)
        if (s.id == m_target->currentData().toInt())
            s.a = QPointF(m_x->value(), m_y->value());
    emit applied(m_p, true);
    m_settle.start();
}

void FocusWindow::settle()
{
    // Датчик ещё тянут мышью.
    if (QGuiApplication::mouseButtons() != Qt::NoButton) {
        m_settle.start();
        return;
    }
    const tpl::Sensor *s = target();
    const bool moved = s && s->a != m_place;
    if (s)
        m_place = s->a;
    if (moved) {
        m_actual = {};
        m_done.clear();
    }
    const bool wasRunning = m_process;
    if (m_process && m_processText != preliminaryText(true))
        stopRun();
    if (m_process)
        return;
    readRun();
    // Сдвинут только датчик — расчёт повторяется сам; изменилась геометрия — решает пользователь.
    const bool again = m_follow->isChecked() && (moved || wasRunning) && !m_runScene.isEmpty() && m_runScene == preliminaryText(false);
    if (s && m_waves.isEmpty() && again) {
        startRun();
        return;
    }
    refresh();
    if (moved && m_applied && m_follow->isChecked() && m_method->currentIndex() != Manual)
        apply(false);
}

QString FocusWindow::preliminaryText(bool sensors) const
{
    QString error;
    tpl::Project pre = tpl::preliminaryProject(m_p, m_ports, &error);
    if (!error.isEmpty())
        return QString();
    if (!sensors)
        pre.sensors.clear();
    const QVector<tpl::TaskChunk> now = tpl::emitChunks(pre);
    // Комментарии не сравниваются: они на языке интерфейса.
    static const QRegularExpression comment(QStringLiteral("[ \\t]*![^\\n]*"));
    return now.size() == 1 ? tpl::fromCp1251(tpl::toCp1251(now.first().tpl)).remove(QLatin1Char('\r')).remove(comment).trimmed() : QString();
}

QVector<tpl::FocusWave> FocusWindow::wavesOf(const QString &sensor) const
{
    QVector<tpl::FocusWave> waves;
    const QDateTime from = QFileInfo(QDir(m_dir).filePath(m_p.name + QStringLiteral("_pre.tpl"))).lastModified();
    for (int id : m_ports) {
        const QFileInfo f(QDir(m_dir).filePath(tpl::preliminaryFile(m_p, id, sensor)));
        tpl::FocusWave w;
        double end = 0;
        if (!f.exists() || f.lastModified() < from || !tpl::readFocusWave(f.filePath(), &w, &end) || end < 0.98 * m_p.timeMax)
            return {};
        waves << w;
    }
    return waves;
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
    const QString task = QDir(m_dir).filePath(pre.name + QStringLiteral(".tpl"));
    QString text;
    if (m_dir.isEmpty() || !QFileInfo::exists(task) || !tpl::readTplFileText(task, &text)) {
        m_state = tpl::tr("Предварительного расчёта ещё нет: нажмите кнопку 1.", "There is no preliminary run yet: press button 1.");
        return;
    }
    // Геометрию или импульс могли изменить: прежние записи тогда не годятся.
    static const QRegularExpression comment(QStringLiteral("[ \\t]*![^\\n]*"));
    if (text.remove(QLatin1Char('\r')).remove(comment).trimmed() != preliminaryText(true)) {
        m_state = tpl::tr("Задание изменилось после предварительного расчёта: повторите его.",
                          "The task has changed since the preliminary run: repeat it.");
        return;
    }
    m_waves = wavesOf(s->name);
    if (m_waves.isEmpty())
        m_state = tpl::tr("Предварительный расчёт не закончен: повторите его.", "The preliminary run is not finished: repeat it.");
    else
        m_runScene = preliminaryText(false);
}

QVector<double> FocusWindow::delaysFor(const tpl::Sensor &s, int method) const
{
    switch (method) {
    case None:
        return QVector<double>(m_ports.size(), 0.0);
    case Geometry:
        return tpl::pointDelays(m_p, m_ports, s.a, m_lead->value());
    case Manual:
        if (s.id == m_target->currentData().toInt())
            return m_manual;
        break;
    default:
        break;
    }
    return tpl::measuredDelays(wavesOf(s.name), m_weights).delay;
}

void FocusWindow::refresh()
{
    if (m_filling)
        return;
    const int n = int(m_ports.size()), method = m_method->currentIndex();
    const tpl::Sensor *s = target();
    for (QWidget *w : std::initializer_list<QWidget *>{m_xName, m_x, m_yName, m_y})
        w->setVisible(s);
    m_angle->setVisible(beam());
    m_leadName->setVisible(method == Geometry);
    m_lead->setVisible(method == Geometry);
    m_run->setText(m_process ? tpl::tr("Остановить", "Stop") : tpl::tr("1. Предварительный расчёт", "1. Preliminary run"));
    m_run->setEnabled(m_process || (s && n > 1));
    m_compare->setEnabled(s);
    const QVector<double> geometry = s ? tpl::pointDelays(m_p, m_ports, s->a, m_lead->value()) : tpl::beamDelays(m_p, m_ports, m_angle->value(), m_lead->value());
    const tpl::FocusTimes measured = tpl::measuredDelays(m_waves, m_weights);
    m_used = method == None ? QVector<double>(n, 0.0) : method == Geometry ? geometry : method == Manual ? m_manual : measured.delay;
    if (m_used.size() != n)
        m_used = QVector<double>(n, NAN);
    const bool ready = known(m_used, n);
    m_apply->setEnabled(ready);
    m_field->setEnabled(ready && s && !m_process && n > 1);

    // Таблица.
    m_filling = true;
    QList<QStringList> rows;
    for (int i = 0; i < n; ++i) {
        const auto port = std::find_if(m_p.ports.begin(), m_p.ports.end(), [&](const tpl::Port &q) { return q.id == m_ports[i]; });
        const QPointF c = tpl::portCenter(m_p, *port);
        rows << QStringList{QString::number(m_p.portOrdinal(port->id)), s ? digits(std::hypot(s->a.x() - c.x(), s->a.y() - c.y()), 1) : QStringLiteral("—"),
                            QString::number(m_weights[i], 'g', 5), digits(m_waves.isEmpty() ? NAN : tpl::focusPeak(m_waves[i]), 3),
                            digits(measured.arrival.value(i, NAN), 4), digits(geometry[i], 4), digits(measured.delay.value(i, NAN), 4), digits(m_used[i], 4),
                            digits(measured.arrival.value(i, NAN) + m_used[i], 4)};
    }
    fillTable(m_table, {tpl::tr("Вход", "Port"), tpl::tr("Путь,\nмм", "Path,\nmm"), tpl::tr("Вес", "Weight"), tpl::tr("Пик,\nВ/м", "Peak,\nV/m"),
                        tpl::tr("Пришёл,\nнс", "Arrived,\nns"), tpl::tr("По геометрии,\nнс", "By geometry,\nns"),
                        tpl::tr("По расчёту,\nнс", "By the run,\nns"), tpl::tr("Задержка,\nнс", "Delay,\nns"),
                        tpl::tr("Придёт,\nнс", "Will\narrive, ns")},
              rows);
    for (int i = 0; i < m_table->rowCount(); ++i)
        for (int j = 0; j < m_table->columnCount(); ++j)
            if (QTableWidgetItem *item = m_table->item(i, j)) {
                item->setFlags(j == kWeight || j == kDelay ? item->flags() | Qt::ItemIsEditable : item->flags() & ~Qt::ItemIsEditable);
                if (j == 0)
                    item->setForeground(seriesColor(i));
            }
    m_filling = false;

    // Графики: сверху импульс каждого входа с его задержкой и весом, снизу их сумма.
    QList<PlotSeries> pulses, sums;
    const auto curve = [](const QString &name, const tpl::FocusWave &w, const QColor &color) {
        PlotSeries c;
        c.name = name;
        c.color = color;
        c.y = tpl::focusValues(w);
        for (size_t k = 0; k < c.y.size(); ++k)
            c.x.push_back(w.t0 + double(k) * w.dt);
        return c;
    };
    m_result->clear();
    if (!m_waves.isEmpty()) {
        const QVector<double> shift = ready ? m_used : QVector<double>(n, 0.0);
        double limit = 0, best = 0;
        for (int i = 0; i < n; ++i) {
            const double peak = tpl::focusPeak(m_waves[i]) * std::fabs(m_weights[i]);
            limit += peak;
            best = std::max(best, peak);
            tpl::FocusWave one = m_waves[i];
            one.t0 += shift[i];
            PlotSeries c = curve(tpl::tr("вход %1", "port %1").arg(m_p.portOrdinal(m_ports[i])), one, seriesColor(i));
            for (double &v : c.y)
                v *= m_weights[i];
            const double arrived = measured.arrival.value(i, NAN);
            c.ghost = -shift[i];
            c.note = shift[i] == 0 ? tpl::tr("пик %1 В/м, пришёл в %2 нс, без задержки", "peak %1 V/m, arrived at %2 ns, no delay").arg(digits(peak, 2), digits(arrived, 3))
                                   : tpl::tr("пик %1 В/м, пришёл в %2 нс + задержка %3 = %4 нс", "peak %1 V/m, arrived at %2 ns + delay %3 = %4 ns")
                                         .arg(digits(peak, 2), digits(arrived, 3), digits(shift[i], 3), digits(arrived + shift[i], 3));
            pulses << c;
        }
        const tpl::FocusWave together = tpl::superpose(m_waves, QVector<double>(n, 0.0), m_weights), sum = tpl::superpose(m_waves, shift, m_weights);
        double time = 0;
        const double plain = tpl::focusPeak(together), peak = tpl::focusPeak(sum, &time);
        if (method != None && ready)
            sums << curve(tpl::tr("сумма с задержками", "sum with delays"), sum, seriesColor(0));
        sums << curve(tpl::tr("сумма без задержек", "sum without delays"), together, seriesColor(1));
        const auto times = [](double a, double b) { return QStringLiteral("×%1").arg(b > 0 ? a / b : 0, 0, 'f', 2); };
        m_result->setText(tpl::tr("Пик суммы %1 В/м при t = %2 нс: %3 от самого сильного входа, %4 от суммы без задержек, %5 % от предела %6 В/м (сумма пиков)",
                                  "Peak of the sum %1 V/m at t = %2 ns: %3 of the strongest port, %4 of the sum without delays, %5 % of the limit %6 V/m (sum of peaks)")
                              .arg(peak, 0, 'g', 4).arg(time, 0, 'f', 3).arg(times(peak, best), times(peak, plain)).arg(limit > 0 ? 100 * peak / limit : 0, 0, 'f', 1)
                              .arg(limit, 0, 'g', 4));
        const auto [first, last] = std::minmax_element(measured.arrival.cbegin(), measured.arrival.cend());
        QString more = tpl::tr("Без задержек импульсы приходят с %1 по %2 нс, разброс %3 нс.", "Without delays the pulses arrive from %1 to %2 ns, a spread of %3 ns.")
                           .arg(*first, 0, 'f', 3).arg(*last, 0, 'f', 3).arg(*last - *first, 0, 'f', 3);
        if (method != None && ready && s) {
            double main = 0, spacing = 0;
            QStringList beams;
            for (const tpl::SideBeam &b : tpl::sideBeams(m_p, m_ports, m_used, m_weights, s->a, m_lead->value(), &main, &spacing))
                beams << tpl::tr("%1° (%2 % главного)", "%1° (%2 % of the main one)").arg(b.angle, 0, 'f', 0).arg(100 * b.level, 0, 'f', 0);
            const double wave = 299.792458 / m_p.freqs.value(0, 1);
            if (!beams.isEmpty())
                more += QLatin1Char('\n')
                        + tpl::tr("Луч на датчик — под углом %1°. Кроме него поле уйдёт под углами %2. Входы стоят через %3 мм, это много при длине волны %4 мм. "
                                  "Углы — от оси X, оценка без диаграммы рупоров.",
                                  "The beam to the sensor goes at %1°. Besides it the field also goes at %2. The ports are %3 mm apart, which is a lot for a "
                                  "wavelength of %4 mm. Angles are from the X axis; the pattern of the horns is not included.")
                              .arg(main, 0, 'f', 0).arg(beams.join(QStringLiteral(", "))).arg(spacing, 0, 'f', 0).arg(wave, 0, 'f', 0);
        }
        m_result->setText(m_result->text() + QLatin1Char('\n') + more);
    }
    if (!m_actual.a.empty())
        sums << curve(tpl::tr("расчёт: %1", "run: %1").arg(m_actualName), m_actual, seriesColor(3));
    // Общий участок времени: от начала первого импульса до затухания последнего.
    double from = INFINITY, to = -INFINITY;
    for (const QList<PlotSeries> *list : {&pulses, &sums})
        for (const PlotSeries &c : *list) {
            double top = 0;
            for (double v : c.y)
                top = std::max(top, std::fabs(v));
            for (size_t k = 0; k < c.y.size(); ++k)
                if (std::fabs(c.y[k]) > 0.03 * top) {
                    from = std::min(from, c.x[k] + std::min(0.0, c.ghost));
                    to = std::max(to, c.x[k]);
                }
        }
    const double edge = 0.05 * (to - from);
    for (QList<PlotSeries> *list : {&pulses, &sums})
        for (PlotSeries &c : *list) {
            PlotSeries part = c;
            part.x.clear();
            part.y.clear();
            for (size_t k = 0; k < c.y.size(); ++k)
                if (c.x[k] >= from - edge && c.x[k] <= to + edge) {
                    part.x.push_back(c.x[k]);
                    part.y.push_back(c.y[k]);
                }
            // Запись начинается с приходом волны; до неё поля нет.
            if (!part.x.empty() && part.x.front() > from - edge) {
                part.x.insert(part.x.begin(), {from - edge, part.x.front()});
                part.y.insert(part.y.begin(), {0.0, 0.0});
            }
            if (!part.x.empty() && part.x.back() < to + edge) {
                part.x.push_back(to + edge);
                part.y.push_back(part.y.back());
            }
            c = part;
        }
    const QString time = tpl::tr("Время, нс", "Time, ns");
    m_inputs->setAxisNames(time, tpl::tr("Импульсы входов в датчике: E, В/м. Бледные — как пришли, яркие — с задержкой",
                                          "Pulses of the ports at the sensor: E, V/m. Pale: as they arrived, bright: with the delay"));
    plot()->setAxisNames(time, tpl::tr("Сумма: E, В/м", "Sum: E, V/m"));
    m_inputs->setSeries(pulses);
    plot()->setSeries(sums);

    QString note = m_state;
    if (n < 2)
        note = tpl::tr("Нужно не меньше двух активных входов: отметьте их активными и задайте импульс.",
                       "At least two active ports are needed: make them active and give them a pulse.");
    else if (m_process)
        note = tpl::tr("Идёт предварительный расчёт: %1 входов по одному.", "The preliminary run is going: %1 ports one by one.").arg(n);
    else if (beam())
        note = tpl::tr("Вдали волны плоские: задержки зависят только от угла. Предварительный расчёт здесь не нужен — выберите «По геометрии».",
                       "Far away the waves are plane: the delays depend only on the angle. No preliminary run is needed: choose «By geometry».");
    else if (note.isEmpty() && !m_done.isEmpty())
        note = m_done;
    else if (note.isEmpty())
        note = tpl::tr("Сумма получена сложением импульсов, записанных по одному: среда линейна, и расчёт всех входов вместе даст то же. "
                       "Вес и задержку можно ввести в таблице.",
                       "The sum is built from the pulses recorded one by one: the medium is linear, so a run of all ports together gives the same. "
                       "Weights and delays can be typed into the table.");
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
    m_waves.clear();
    if (!error.isEmpty()) {
        m_state = error;
        refresh();
        return;
    }
    m_done.clear();
    m_processText = preliminaryText(true);
    m_runScene = preliminaryText(false);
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

void FocusWindow::stopRun()
{
    m_watch.stop();
    if (!m_process)
        return;
    m_process->disconnect(this);
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();      // расчёт запустило это окно
        m_process->waitForFinished(2000);
    }
    m_process->deleteLater();
    m_process = nullptr;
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
    // Задержки уже применялись, а датчик с тех пор передвинули.
    if (m_applied && m_follow->isChecked() && m_method->currentIndex() == Measured && known(m_used, m_ports.size()))
        apply(false);
}

void FocusWindow::apply(bool step)
{
    tpl::Project p = m_p;
    const tpl::Sensor *const own = target();
    if (own && !p.signalSteps.isEmpty()) {
        // В задании с шагами задержки идут в шаг своего датчика; нет такого шага — он добавляется.
        if (p.signalStepOf(own->id) < 0) {
            tpl::SignalStep add;
            add.name = own->name;
            add.file = tpl::stepName(p, own->name);
            add.sensors << own->id;
            p.signalSteps << add;
        }
        p.selectSignalStep(p.signalStepOf(own->id));
    }
    const QString error = tpl::applyDelays(&p, m_ports, m_used, m_weights);
    if (!error.isEmpty()) {
        setNote(error);
        return;
    }
    m_p = p;
    m_applied = true;
    const tpl::Sensor *s = target();
    m_done = s ? tpl::tr("Задержки для датчика %1 записаны в сигналы входов. Рассчитайте задание; для карты поля включите в ядре топологию, поля и "
                        "синхронизацию. Кнопка 3 делает это сама.",
                        "The delays for sensor %1 are written into the port signals. Calculate the task; for a field map turn on topology, fields and "
                        "synchronization in the kernel. Button 3 does this by itself.").arg(s->name)
              : tpl::tr("Задержки записаны в сигналы входов.", "The delays are written into the port signals.");
    if (s && !m_p.signalSteps.isEmpty())
        m_done = tpl::tr("Задержки для датчика %1 записаны в его шаг: %2 из %3. Сохраните задание и рассчитайте этот шаг в ядре или нажмите кнопку 3.",
                         "The delays for sensor %1 are written into its step: %2 of %3. Save the task and run this step in the kernel, or press button 3.")
                     .arg(s->name).arg(m_p.signalStep + 1).arg(m_p.signalSteps.size());
    else if (s && m_p.sensors.size() > 1)
        m_done += tpl::tr(" В задании теперь один шаг — задержки только этого датчика. Все датчики по шагам даёт кнопка 3: файл %1.",
                          " The task now has one step: the delays of this sensor only. Button 3 gives all the sensors by steps: the file %1.")
                      .arg(tpl::stepsTaskName(m_p) + QStringLiteral(".tpl"));
    setNote(m_done);
    emit applied(p, step);
}

void FocusWindow::showField()
{
    // Все датчики, для которых задержки известны: у каждого свой шаг, считается шаг выбранного.
    QVector<tpl::FocusStep> steps;
    int chosen = 0;
    QStringList names;
    for (const tpl::Sensor &s : m_p.sensors) {
        if (s.kind != tpl::Sensor::Kind::Point)
            continue;
        const QVector<double> d = delaysFor(s, m_method->currentIndex());
        if (!known(d, m_ports.size()))
            continue;
        steps << tpl::FocusStep{s.id, d};
        names << s.name;
        if (s.id == m_target->currentData().toInt())
            chosen = int(steps.size());
    }
    if (m_dir.isEmpty())
        m_dir = QFileDialog::getExistingDirectory(this, tpl::tr("Папка для задания", "Folder for the task"));
    if (m_dir.isEmpty() || chosen == 0)
        return;
    QMap<QString, QByteArray> files;
    QString error;
    const QString text = tpl::stepsTask(m_p, m_ports, steps, m_weights, &files, &error), name = tpl::stepsTaskName(m_p) + QStringLiteral(".tpl");
    const QString base = tpl::stepName(m_p, target()->name);
    bool lossy = false;
    if (error.isEmpty())
        tpl::writeCp1251File(QDir(m_dir).filePath(name), text, &error, &lossy);
    for (auto it = files.constBegin(); error.isEmpty() && it != files.constEnd(); ++it) {
        QFile f(QDir(m_dir).filePath(it.key()));
        if (!f.open(QIODevice::WriteOnly) || f.write(it.value()) != it.value().size())
            error = tpl::tr("Не удалось записать %1.", "Could not write %1.").arg(f.fileName());
    }
    // Открыто само задание с шагами: в редакторе должно быть то же, что записано.
    if (error.isEmpty() && !m_p.signalSteps.isEmpty()) {
        const QVector<tpl::Sensor> all = m_p.sensors;
        tpl::Project p = tpl::stepsProject(m_p, m_ports, steps, m_weights, &error);
        p.sensors = all;
        p.selectSignalStep(chosen - 1);
        m_p = p;
        emit applied(p, true);
    }
    if (error.isEmpty())
        kernelrun::startStepWithField(m_p.kernel, QDir(m_dir).filePath(name), chosen, QDir(m_dir).filePath(base + QStringLiteral(".ex")), &error);
    m_done = !error.isEmpty() ? error
                             : tpl::tr("Записано задание %1, шаги: %2. Считается шаг %3 — датчик %4; поле в FieldView, файл %5.ex. Карта максимумов там — Ctrl+M.",
                                       "The task %1 is written, steps: %2. Step %3 is calculated: sensor %4; the field is in FieldView, file %5.ex. Ctrl+M there gives "
                                       "the map of maximums.")
                                   .arg(name, names.join(QStringLiteral(", "))).arg(chosen).arg(target()->name, base);
    setNote(m_done);
}

void FocusWindow::compare()
{
    const tpl::Sensor *s = target();
    if (!s)
        return;
    // Запись того же датчика: шаг задания «по датчикам» или обычный расчёт.
    QString start = m_dir;
    for (const QString &base : {tpl::stepName(m_p, s->name), m_p.output.signalFile, m_p.name}) {
        const QString path = QDir(m_dir).filePath(QStringLiteral("%1_%2.sns").arg(base, s->name));
        if (!base.isEmpty() && QFileInfo::exists(path)) {
            start = path;
            break;
        }
    }
    const QString path = QFileDialog::getOpenFileName(this, tpl::tr("Датчик основного расчёта", "Sensor of the main run"), start,
                                                      QStringLiteral("*_%1.sns").arg(s->name));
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
