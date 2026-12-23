// Баланс мощности — описание в balancewindow.h.
/// @file balancewindow.cpp
/// @brief Реализация `balancewindow.h`.
#include "balancewindow.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"

namespace {

/// Сумма больше единицы на столько — уже не погрешность счёта.
constexpr double kExcess = 0.02;

QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

/// Есть ли в задании поглощающие среды.
bool lossy(const TaskFile &t)
{
    return std::any_of(t.project.shapes.begin(), t.project.shapes.end(), [&t](const tpl::Shape &s) {
        return (t.variant < 0 || t.project.variants[t.variant].isEnabled(s.id)) && (s.plasma.hasS || s.plasma.collides() || tpl::hasLossTangent(s));
    });
}

/// Есть ли в задании поглотитель на границах: без него излучению некуда уйти.
bool leaky(const TaskFile &t)
{
    return std::any_of(t.project.shapes.begin(), t.project.shapes.end(), [&t](const tpl::Shape &s) {
        return (t.variant < 0 || t.project.variants[t.variant].isEnabled(s.id)) && s.material == tpl::Material::Absorber;
    });
}

} // namespace

BalanceWindow::BalanceWindow(const Source &source, const std::function<size_t()> &stamp, QWidget *parent)
    : CurveWindow(QStringLiteral("Power balance and efficiency"), parent), m_source(source)
{
    setObjectName(QStringLiteral("balanceWindow"));
    plot()->setSmallestSpanY(1);
    m_file = new QComboBox(this);
    m_file->setObjectName(QStringLiteral("file"));
    m_input = new QComboBox(this);
    m_input->setObjectName(QStringLiteral("input"));
    controls()->addWidget(new QLabel(QStringLiteral("File:"), this));
    controls()->addWidget(m_file, 1);
    controls()->addWidget(new QLabel(QStringLiteral("Excited input:"), this));
    controls()->addWidget(m_input);
    m_table = addTable(6);
    m_table->setObjectName(QStringLiteral("balance"));
    connect(m_file, &QComboBox::currentIndexChanged, this, [this]() {
        fileChanged();
        rebuild(false);
    });
    connect(m_input, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    resize(820, 640);
    reload();
    follow(stamp, [this]() { reload(); });
}

void BalanceWindow::reload()
{
    const QString path = m_file->currentData().toString();
    m_files = m_source();
    {
        const QSignalBlocker quiet(m_file);
        m_file->clear();
        for (const NetworkFile &f : m_files)
            m_file->addItem(f.name, f.path);
        m_file->setCurrentIndex(m_file->count() ? std::max(0, m_file->findData(path)) : -1);
    }
    fileChanged();
    rebuild(true);
}

void BalanceWindow::fileChanged()
{
    const QSignalBlocker quiet(m_input);
    const QVariant chosen = m_input->currentData();
    m_input->clear();
    m_task = TaskFile();
    m_radiated = Radiated();
    const int k = m_file->currentIndex();
    if (k < 0)
        return;
    const NetworkFile &f = m_files[size_t(k)];
    const size_t dim = size_t(f.ports.size());
    for (size_t c = 0; c < dim; ++c)
        if (std::any_of(f.s.begin(), f.s.end(), [=](const auto &s) { return std::isfinite(s[c * dim + c].real()); }))
            m_input->addItem(f.ports[qsizetype(c)], int(c));
    m_input->setCurrentIndex(m_input->count() ? std::max(0, m_input->findData(chosen)) : -1);
    m_task = taskOf(f.path);
    m_radiated = radiatedPower(f.path, m_task);
}

void BalanceWindow::rebuild(bool keepZoom)
{
    const QString frequency = text2("Частота, ГГц", "Frequency, GHz");
    plot()->setAxisNames(frequency, text2("Доля падающей мощности, %", "Part of the incident power, %"));
    const int k = m_file->currentIndex(), column = m_input->currentData().toInt();
    if (k < 0 || m_input->currentIndex() < 0) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(k < 0 ? text2("В документе нет файла .s программ PlanarRT с данными.", "The document has no .s file of the PlanarRT programs with data.")
                      : text2("В файле нет рассчитанных частот.", "The file has no calculated frequencies."));
        return;
    }
    const NetworkFile &f = m_files[size_t(k)];
    const size_t dim = size_t(f.ports.size()), n = f.freq.size();
    const bool several = m_input->count() > 1;
    // ДН относится к одному расчёту: при нескольких возбуждённых входах в одном файле неизвестно, к какому.
    const bool known = !m_radiated.part.empty() && !several;
    std::vector<double> back(n, NAN), through(n, NAN), out(n, NAN), rest(n, NAN), useful(n, NAN);
    double most = 0;
    for (size_t i = 0; i < n; ++i) {
        const auto power = [&](size_t row) { return std::norm(f.s[i][row * dim + size_t(column)]); };
        back[i] = 100 * power(size_t(column));
        through[i] = 0;
        for (size_t r = 0; r < dim; ++r)
            if (r != size_t(column))
                through[i] += 100 * power(r);
        rest[i] = 100 - back[i] - through[i];
        if (known)
            for (size_t j = 0; j < m_radiated.freq.size(); ++j)
                if (std::fabs(m_radiated.freq[j] - f.freq[i]) <= 1e-4 * f.freq[i])     // в файле ДН шесть знаков
                    out[i] = 100 * m_radiated.part[j];
        if (known) {
            useful[i] = rest[i] > 0 ? 100 * out[i] / rest[i] : NAN;
            rest[i] -= out[i];
        }
        if (std::isfinite(rest[i]))
            most = std::max(most, -rest[i]);
    }

    const bool task = !m_task.path.isEmpty(), absorbs = task && lossy(m_task), leaves = task && leaky(m_task);
    const QString left = known || (task && !leaves) ? text2("Поглощено", "Absorbed")
                         : task && !absorbs         ? text2("Излучено (остаток)", "Radiated (the rest)")
                                                    : text2("Поглощено и излучено", "Absorbed and radiated");
    QList<PlotSeries> series;
    QStringList head{frequency};
    std::vector<const std::vector<double> *> columns;
    const auto add = [&](const QString &name, const std::vector<double> &y, bool dash = false) {
        PlotSeries s;
        s.name = name;
        s.color = seriesColor(int(series.size()));
        s.x = f.freq;
        s.y = y;
        s.dash = dash;
        s.dots = n < 60 && !dash;
        series << s;
        head << name + QStringLiteral(", %");
        columns.push_back(&y);
    };
    add(text2("Отражено", "Reflected"), back);
    if (dim > 1)
        add(text2("Прошло в другие входы", "Passed to other ports"), through);
    if (known)
        add(text2("Излучено", "Radiated"), out);
    add(left, rest);
    if (known)
        add(text2("КПД излучения", "Radiation efficiency"), useful, true);
    QList<QStringList> rows;
    for (size_t i = 0; i < n; ++i) {
        QStringList r{numberText(f.freq[i], 6)};
        for (const auto *c : columns)
            r << numberText((*c)[i], 4);
        rows << r;
    }
    plot()->setSeries(series, keepZoom);
    fillTable(m_table, head, rows);

    QStringList note;
    if (!m_radiated.problem.isEmpty())
        note << text2("ВНИМАНИЕ: ", "WARNING: ") + m_radiated.problem;
    if (100 * kExcess < most)
        note << text2("ВНИМАНИЕ: сумма больше падающей мощности на %1 %. Окно накопления S или ДН слишком раннее.",
                      "WARNING: the sum exceeds the incident power by %1 %. The averaging window of S or of the pattern starts too early.")
                    .arg(numberText(most, 3));
    if (known) {
        note << text2("Излучено — поток через контур ДН. КПД излучения — излучённая мощность к принятой (падающая без отражённой и прошедшей).",
                      "Radiated is the flux through the pattern contour. The radiation efficiency is the radiated power over the accepted one (incident minus reflected and passed).");
        if (task && !absorbs)
            note << text2("Поглощающих сред в задании нет: «Поглощено» здесь — погрешность счёта.",
                          "The task has no absorbing media: 'Absorbed' here is the calculation error.");
    } else if (several && !m_radiated.part.empty()) {
        note << text2("ДН есть, но в файле .s возбуждались разные входы: к какому она относится, неизвестно.",
                      "There is a pattern, but different ports were excited in the .s file, and it is not known which one it belongs to.");
    } else if (!task) {
        note << text2("Задание .tpl рядом не найдено: поглощённое и излучённое не разделить.", "No .tpl task was found: absorbed and radiated power cannot be separated.");
    } else if (leaves && absorbs) {
        note << text2("Чтобы отделить излучённое от поглощённого, включите в задании расчёт диаграммы направленности (FIELD_DISTRIBUTION_M).",
                      "To separate radiated from absorbed power, turn on the radiation pattern in the task (FIELD_DISTRIBUTION_M).");
    } else if (leaves) {
        note << text2("Поглощающих сред в задании нет: вся остальная мощность ушла в поглотитель на границе — излучена.",
                      "The task has no absorbing media: all the remaining power went into the boundary absorber, that is, it was radiated.");
    } else {
        note << (absorbs ? text2("Поглотителя на границах в задании нет: остаток поглощён средой.", "The task has no boundary absorber: the rest was absorbed by the medium.")
                         : text2("Ни поглощающих сред, ни поглотителя на границах нет: остаток — погрешность счёта.",
                                 "There are neither absorbing media nor a boundary absorber: the rest is the calculation error."));
    }
    setNote(note.join(QLatin1Char(' ')));
}
