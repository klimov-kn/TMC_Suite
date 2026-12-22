// Окно «Дальний датчик» — описание в farwindow.h.
/// @file farwindow.cpp
/// @brief Реализация `farwindow.h`.
#include "farwindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>

#include "i18n/tmci18n.h"
#include "tplreader.h"

/// Текст на языке интерфейса. Не `tr`: внутри класса окна это имя занято функцией Qt, и она вернула бы русский текст.
static QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}
using tmcfar::Complex;

namespace {

/// @brief Выполняет работу для i = 0…count-1 на половине ядер процессора: рядом может идти расчёт.
void parallel(size_t count, const std::function<void(size_t)> &work)
{
    std::atomic<size_t> next{0};
    const auto run = [&]() {
        for (size_t i = next++; i < count; i = next++)
            work(i);
    };
    // QThread, а не std::thread: поток читает файлы средствами Qt, а чужой поток Qt при завершении даёт ошибку памяти (MinGW).
    std::vector<std::unique_ptr<QThread>> pool;
    for (size_t i = 1; i < std::min<size_t>(count, std::clamp(QThread::idealThreadCount() / 2, 1, 8)); ++i) {
        pool.emplace_back(QThread::create(run));
        pool.back()->start();
    }
    run();
    for (const auto &t : pool)
        t->wait();
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

/// Файл записан прошлым расчётом этого окна.
bool isOurs(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) && f.read(400).contains(tmcfar::kMark);
}

/// Имя датчика по углу: `deg30`, `degm12p5`.
std::string sensorName(double angle)
{
    QString s = QString::number(std::fabs(angle), 'g', 8);
    s.replace(QLatin1Char('.'), QLatin1Char('p'));
    return (QLatin1String(angle < 0 ? "degm" : "deg") + s).toStdString();
}

QDoubleSpinBox *spin(QWidget *parent, const char *name, double lo, double hi, int decimals, double value, const QString &suffix)
{
    QDoubleSpinBox *b = new QDoubleSpinBox(parent);
    b->setObjectName(QLatin1String(name));
    b->setDecimals(decimals);
    b->setRange(lo, hi);
    b->setSuffix(suffix);
    b->setValue(value);
    return b;
}

} // namespace

FarSource farSource(const QString &path)
{
    FarSource s;
    const QFileInfo chosen(path);
    s.folder = chosen.absolutePath();
    s.files = frequencyFiles(path);
    static const QRegularExpression tail(QStringLiteral("_\\d+(?:\\.\\d+)?MHz$"), QRegularExpression::CaseInsensitiveOption);
    s.base = chosen.completeBaseName().remove(tail);

    // Задание лежит рядом или на уровень выше (папка results в примерах); своё имя — первым.
    QStringList tasks;
    for (const QString &folder : {s.folder, QFileInfo(s.folder).absolutePath()}) {
        QStringList names = QDir(folder).entryList({QStringLiteral("*.tpl")}, QDir::Files, QDir::Name);
        std::stable_sort(names.begin(), names.end(), [&s](const QString &a, const QString &b) {
            const auto own = [&s](const QString &n) { return QFileInfo(n).completeBaseName().compare(s.base, Qt::CaseInsensitive) == 0; };
            return own(a) && !own(b);
        });
        for (const QString &n : names)
            tasks << QDir(folder).filePath(n);
    }
    QString signal = s.base;
    for (const QString &task : tasks) {
        const QByteArray text = readAll(task);
        if (text.size() > (4 << 20) || !text.toLower().contains(s.base.toLower().toLocal8Bit()))
            continue;
        const tpl::ReadResult r = tpl::readTplFile(task);
        const tpl::OutputSettings &o = r.project.output;
        if (!r.ok() || !o.directionalPattern || o.patternFile.compare(s.base, Qt::CaseInsensitive) != 0)
            continue;
        s.task = true;
        s.from = o.patternTMin * 1e-9;
        s.to = o.patternTMax * 1e-9;
        s.freq = r.project.freqs.isEmpty() ? 0 : r.project.freqs.first() * 1e9;
        s.xKernel = r.project.kernel == tpl::Kernel::X;
        signal = o.signalFile;
        break;
    }
    for (const QString &name : {signal, s.base}) {
        const QString file = QDir(s.folder).filePath(name + QStringLiteral(".t"));
        if (s.signalFile.isEmpty() && QFileInfo(file).isFile())
            s.signalFile = file;
    }
    return s;
}

FarWindow::FarWindow(const FarSource &source, const FarSettings &settings, std::function<void(const FarSettings &)> save,
                     std::function<void(const QString &, bool)> show, QWidget *parent)
    : QDialog(parent), m_source(source), m_settings(settings), m_save(std::move(save)), m_show(std::move(show))
{
    setObjectName(QStringLiteral("farWindow"));
    setWindowTitle(text2("Дальний датчик", "Far sensor"));
    setAttribute(Qt::WA_DeleteOnClose);
    QFormLayout *form = new QFormLayout(this);

    QLabel *about = new QLabel(this);
    about->setObjectName(QStringLiteral("about"));
    about->setWordWrap(true);
    form->addRow(about);

    const QString mm = text2(" мм", " mm"), deg = QStringLiteral("°"), ns = text2(" нс", " ns");
    const auto row = [this, form](const QString &label, const QList<QWidget *> &widgets) {
        QWidget *box = new QWidget(this);
        QHBoxLayout *line = new QHBoxLayout(box);
        line->setContentsMargins(0, 0, 0, 0);
        for (QWidget *w : widgets)
            line->addWidget(w);
        line->addStretch(1);
        form->addRow(label, box);
    };
    m_r = spin(this, "distance", 0.001, 1e6, 3, m_settings.r, text2(" м", " m"));
    m_x = spin(this, "centreX", -1e6, 1e6, 2, 0, mm);
    m_y = spin(this, "centreY", -1e6, 1e6, 2, 0, mm);
    m_angles = new QLineEdit(m_settings.angles, this);
    m_angles->setObjectName(QStringLiteral("angles"));
    m_angles->setToolTip(text2("Углы от оси X против часовой стрелки через «;»: 0; 30; -45", "Angles from the X axis, counterclockwise, separated by ';': 0; 30; -45"));
    m_arc = new QCheckBox(text2("Дуга", "Arc"), this);
    m_arc->setObjectName(QStringLiteral("arc"));
    m_arc->setChecked(m_settings.arc);
    m_arcFrom = spin(this, "arcFrom", -360, 360, 1, m_settings.from, deg);
    m_arcTo = spin(this, "arcTo", -360, 720, 1, m_settings.to, deg);
    m_arcStep = spin(this, "arcStep", 0.1, 90, 1, m_settings.step, deg);
    m_pulse = new QComboBox(this);
    m_pulse->setObjectName(QStringLiteral("pulse"));
    m_pulse->addItems({text2("Как в расчёте", "As calculated"), text2("Гауссов на всю полосу", "Gaussian over the whole band")});
    m_pulse->setCurrentIndex(m_settings.pulse);
    m_field = new QComboBox(this);
    m_field->setObjectName(QStringLiteral("field"));
    m_field->addItems({text2("Ez, Hx, Hy — ядро H", "Ez, Hx, Hy - H kernel"), text2("Hz, Ex, Ey — ядро X", "Hz, Ex, Ey - X kernel")});
    m_field->setCurrentIndex(m_source.xKernel);
    m_field->setToolTip(text2("Каким ядром посчитано. В файлах ДН и сигналов этого нет: если задание не называет ядро X, выберите его сами.",
                           "The kernel that did the calculation. The pattern and signal files do not tell it: if the task does not name the X kernel, choose it yourself."));
    m_begin = spin(this, "windowFrom", 0, 1e9, 4, m_source.from * 1e9, ns);
    m_end = spin(this, "windowTo", 0, 1e9, 4, m_source.to * 1e9, ns);
    m_end->setSpecialValueText(text2("до конца записи", "to the end of the record"));
    m_begin->setEnabled(!m_source.task);
    m_end->setEnabled(!m_source.task);

    row(text2("Расстояние от центра:", "Distance from the center:"), {m_r});
    row(text2("Центр X, Y:", "Center X, Y:"), {m_x, m_y});
    form->addRow(text2("Датчики под углами:", "Sensors at angles:"), m_angles);
    row(text2("Дуга датчиков:", "Sensor arc:"), {m_arc, m_arcFrom, m_arcTo, m_arcStep});
    row(text2("Импульс на входе:", "Input pulse:"), {m_pulse});
    row(text2("Поле:", "Field:"), {m_field});
    row(text2("Окно накопления ДН:", "Pattern window:"), {m_begin, m_end});
    for (QDoubleSpinBox *b : {m_arcFrom, m_arcTo, m_arcStep}) {
        b->setEnabled(m_settings.arc);
        connect(m_arc, &QCheckBox::toggled, b, &QWidget::setEnabled);
    }

    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("note"));
    m_note->setWordWrap(true);
    m_note->setMinimumWidth(520);
    form->addRow(m_note);
    m_run = new QPushButton(text2("Рассчитать", "Calculate"), this);
    m_run->setObjectName(QStringLiteral("run"));
    m_run->setDefault(true);
    QPushButton *close = new QPushButton(text2("Закрыть", "Close"), this);
    close->setAutoDefault(false);
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(m_run);
    buttons->addWidget(close);
    form->addRow(buttons);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    connect(m_run, &QPushButton::clicked, this, [this]() {
        const QString file = calculate();
        if (!file.isEmpty())
            m_show(file, m_arc->isChecked());
    });

    // Условия, без которых считать нечего, известны сразу.
    tmcfar::Values freq;
    for (const FrequencyFile &f : m_source.files)
        freq.push_back(f.mhz * 1e6);
    const double df = tmcfar::step(freq);
    QString error;
    if (freq.size() < 8 || df <= 0)
        error = text2("Нужны файлы ДН не меньше чем на 8 частотах с одинаковым шагом: <имя>_<частота>MHz.DAT. Их пишет многочастотный расчёт "
                   "с FIELD_DISTRIBUTION_M.",
                   "Pattern files at 8 or more evenly spaced frequencies are needed: <name>_<frequency>MHz.DAT. A multi-frequency calculation "
                   "with FIELD_DISTRIBUTION_M writes them.");
    else if (m_source.signalFile.isEmpty())
        error = text2("Рядом с файлами ДН нет файла сигналов .t этого расчёта: по нему определяется падающая волна.",
                   "There is no .t signal file of this calculation next to the pattern files; the incident wave is taken from it.");
    about->setText(text2("%1: частот %2, %3…%4 ГГц, шаг %5 МГц", "%1: %2 frequencies, %3...%4 GHz, step %5 MHz")
                       .arg(m_source.base).arg(freq.size()).arg(freq.empty() ? 0 : freq.front() / 1e9).arg(freq.empty() ? 0 : freq.back() / 1e9)
                       .arg(df / 1e6)
                   + (df > 0 ? text2("; длина записи %1 нс", "; record length %1 ns").arg(1e9 / df, 0, 'g', 4) : QString()));
    if (error.isEmpty()) {
        // Центр по умолчанию — середина контура: от неё расстояние до контура наименьшее.
        const QByteArray first = readAll(QDir(m_source.folder).filePath(m_source.files.first().name));
        const tmcfar::Array a = tmcfar::readArray(first.constData(), size_t(first.size()));
        if (!a.valid)
            error = text2("В файле ДН не контур ядра: %1", "The pattern file is not a kernel contour: %1").arg(m_source.files.first().name);
        m_x->setValue(500 * (a.box[0] + a.box[1]));
        m_y->setValue(500 * (a.box[2] + a.box[3]));
        QString text = text2("Модель двумерная: поле убывает как 1/√R, и форма импульса не такая, как у трёхмерной антенны.",
                          "The model is two-dimensional: the field decays as 1/√R and the pulse shape differs from that of a 3D antenna.");
        if (!m_source.task)
            text.prepend(text2("Задание .tpl этого расчёта не найдено: проверьте поле и окно накопления (Tmin и Tmax строки FIELD_DISTRIBUTION_M).",
                            "The .tpl task of this calculation was not found: check the field and the pattern window (Tmin and Tmax of FIELD_DISTRIBUTION_M).")
                         + QLatin1Char('\n'));
        m_note->setText(text);
    }
    if (!error.isEmpty()) {
        fail(error);
        m_run->setEnabled(false);
    }
}

void FarWindow::fail(const QString &text)
{
    m_note->setText(QStringLiteral("⚠ ") + text);
}

bool FarWindow::load(QString *error)
{
    if (!m_arrays.empty())
        return true;
    std::vector<tmcfar::Array> arrays(size_t(m_source.files.size()));
    parallel(arrays.size(), [&](size_t i) {
        const QByteArray text = readAll(QDir(m_source.folder).filePath(m_source.files.at(qsizetype(i)).name));
        arrays[i] = tmcfar::readArray(text.constData(), size_t(text.size()));
    });
    for (size_t i = 0; i < arrays.size(); ++i) {
        if (!arrays[i].valid) {
            *error = text2("Файл не прочитан: %1", "The file was not read: %1").arg(m_source.files.at(qsizetype(i)).name);
            return false;
        }
        arrays[i].freq = m_source.files.at(qsizetype(i)).mhz * 1e6;     // в имени больше знаков, чем в файле
    }
    const QByteArray text = readAll(m_source.signalFile);
    m_ports = tmcsens::readPorts(text.constData(), size_t(text.size()));
    if (m_ports.source() < 0) {
        *error = text2("В файле %1 нет падающей волны.", "There is no incident wave in %1.").arg(QFileInfo(m_source.signalFile).fileName());
        return false;
    }
    m_arrays = std::move(arrays);
    return true;
}

QString FarWindow::calculate()
{
    m_settings.r = m_r->value();
    m_settings.angles = m_angles->text();
    m_settings.arc = m_arc->isChecked();
    m_settings.from = m_arcFrom->value();
    m_settings.to = m_arcTo->value();
    m_settings.step = m_arcStep->value();
    m_settings.pulse = m_pulse->currentIndex();
    m_save(m_settings);

    std::vector<tmcfar::Far> all;
    const auto place = [this](const std::string &name) {
        tmcfar::Far f;
        f.name = name;
        f.xc = m_x->value() / 1000;
        f.yc = m_y->value() / 1000;
        f.r = m_r->value();
        return f;
    };
    for (const QString &part : m_settings.angles.split(QRegularExpression(QStringLiteral("[;\\s]+")), Qt::SkipEmptyParts)) {
        bool ok = false;
        const double v = QString(part).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (!ok || std::fabs(v) > 360) {
            fail(text2("Угол не прочитан: %1", "The angle was not read: %1").arg(part));
            return QString();
        }
        tmcfar::Far f = place(sensorName(v));
        f.angle = {v};
        if (std::none_of(all.begin(), all.end(), [&f](const tmcfar::Far &q) { return q.name == f.name; }))
            all.push_back(f);
    }
    if (m_settings.arc) {
        if (m_settings.to <= m_settings.from || m_settings.to - m_settings.from > 360) {
            fail(text2("Конец дуги должен быть больше начала, раскрыв — не больше 360°.", "The arc must end after it starts and span at most 360°."));
            return QString();
        }
        tmcfar::Far f = place("arc");
        f.arc = true;
        const int n = int((m_settings.to - m_settings.from) / m_settings.step + 1e-6);
        for (int i = 0; i <= n; ++i)
            if (i * m_settings.step < 360 - 1e-6)
                f.angle.push_back(m_settings.from + i * m_settings.step);
        all.push_back(f);
    }
    if (all.empty()) {
        fail(text2("Задайте углы датчиков или дугу.", "Set the sensor angles or the arc."));
        return QString();
    }

    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    struct Restore { ~Restore() { QGuiApplication::restoreOverrideCursor(); } } restore;
    QString error;
    if (!load(&error)) {
        fail(error);
        return QString();
    }
    // Датчик — снаружи контура: внутри него сумма излучателей поля не даёт.
    const double *box = m_arrays.front().box;
    double reach = 0;
    for (const double x : {box[0], box[1]})
        for (const double y : {box[2], box[3]})
            reach = std::max(reach, std::hypot(x - all[0].xc, y - all[0].yc));
    const double wave = 299792458.0 / m_arrays.front().freq;
    if (m_settings.r < reach + wave) {
        fail(text2("Датчик должен стоять за контуром ДН хотя бы на длину волны: расстояние не меньше %1 м. Ближе — обычный датчик в задании (SENSOR).",
                "The sensor must be at least a wavelength outside the pattern contour: the distance is %1 m or more. Closer, use a sensor in the task (SENSOR).")
                 .arg(std::ceil((reach + wave) * 1000) / 1000));
        return QString();
    }

    tmcfar::Job job;
    for (const tmcfar::Array &a : m_arrays)
        job.freq.push_back(a.freq);
    job.df = tmcfar::step(job.freq);
    job.pulse = m_settings.pulse == 1 ? tmcfar::Pulse::Gaussian : tmcfar::Pulse::AsCalculated;
    job.xKernel = m_field->currentIndex() == 1;
    const tmcsens::Port &port = m_ports.port[size_t(m_ports.source())];
    double from = m_begin->value() * 1e-9, to = m_end->value() * 1e-9;
    if (!(to > from)) {     // окно неизвестно: вся запись
        from = 0;
        to = m_ports.t.back();
    } else {
        to = tmcfar::windowEnd(from, to, m_source.freq);
    }
    job.window = to - from;
    double inBand = 0, total = 0;
    for (const double f : job.freq) {
        job.incident.push_back(tmcfar::tone(m_ports.t, port.up, f, from, to));
        job.reflected.push_back(tmcfar::tone(m_ports.t, port.uo, f, from, to));
        inBand += std::norm(job.incident.back());
    }
    const double dt = m_ports.t.size() > 1 ? (m_ports.t.back() - m_ports.t.front()) / double(m_ports.t.size() - 1) : 0;
    for (size_t i = 0; i < port.up.size(); ++i)
        if (m_ports.t[i] >= from && m_ports.t[i] < to)
            total += port.up[i] * port.up[i] * dt;
    inBand *= 0.5 * job.window * job.window * job.df;
    if (!(inBand > 0)) {
        fail(text2("На частотах файлов ДН падающей волны нет.", "There is no incident wave at the frequencies of the pattern files."));
        return QString();
    }

    // Прежние файлы этого расчёта заменяются; чужие с таким же именем не трогаются.
    const QDir dir(m_source.folder);
    QString base = m_source.base + QStringLiteral("-far");
    const auto files = [&dir](const QString &name) {
        QStringList out = dir.entryList({name + QStringLiteral("_*.sns")}, QDir::Files);
        if (dir.exists(name + QStringLiteral(".t")))
            out << name + QStringLiteral(".t");
        return out;
    };
    for (int n = 2;; ++n) {
        const QStringList old = files(base);
        if (std::all_of(old.begin(), old.end(), [&dir](const QString &f) { return isOurs(dir.filePath(f)); }))
            break;
        base = m_source.base + QStringLiteral("-far") + QString::number(n);
    }
    const QStringList old = files(base);

    std::vector<std::string> texts(all.size());
    double start = std::max(0.0, (m_settings.r - reach) / 299792458.0);
    for (size_t j = 0; j < all.size(); ++j) {
        std::vector<std::vector<Complex>> field(m_arrays.size());
        parallel(m_arrays.size(), [&](size_t k) {
            for (const double angle : all[j].angle) {
                const double fi = angle * 3.14159265358979323846 / 180;
                field[k].push_back(tmcfar::fieldAt(m_arrays[k], all[j].xc + all[j].r * std::cos(fi), all[j].yc + all[j].r * std::sin(fi)));
            }
        });
        texts[j] = tmcfar::sensorFile(job, all[j], field, start);
    }
    QStringList written;
    const auto write = [&](const QString &name, const std::string &text) {
        QSaveFile f(dir.filePath(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(text.data(), qint64(text.size())) != qint64(text.size()) || !f.commit()) {
            fail(text2("Не удалось записать файл:\n%1", "Cannot write the file:\n%1").arg(QDir::toNativeSeparators(dir.filePath(name))));
            return false;
        }
        written << name;
        return true;
    };
    const QString signal = base + QStringLiteral(".t");
    for (size_t j = 0; j < all.size(); ++j)
        if (!write(base + QLatin1Char('_') + QString::fromStdString(all[j].name) + QStringLiteral(".sns"), texts[j]))
            return QString();
    if (!write(signal, tmcfar::signalFile(job, port.block)))
        return QString();
    for (const QString &f : old)
        if (!written.contains(f, Qt::CaseInsensitive))
            QFile::remove(dir.filePath(f));

    QStringList note{text2("Записано: %1.t и датчиков: %2. Файлы открывает и TMCROS.", "Written: %1.t and %2 sensors. TMCROS opens the files too.")
                         .arg(base).arg(all.size())};
    if (job.pulse == tmcfar::Pulse::AsCalculated && total > 0)
        note << text2("В полосу файлов ДН попадает %1 % энергии импульса расчёта.", "The band of the pattern files holds %1 % of the energy of the calculated pulse.")
                    .arg(std::min(100.0, 100 * inBand / total), 0, 'f', 1);
    note << text2("Модель двумерная: поле убывает как 1/√R, и форма импульса не такая, как у трёхмерной антенны.",
               "The model is two-dimensional: the field decays as 1/√R and the pulse shape differs from that of a 3D antenna.");
    m_note->setText(note.join(QLatin1Char('\n')));
    return dir.filePath(signal);
}
