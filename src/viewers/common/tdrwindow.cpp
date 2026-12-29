// Рефлектограмма — описание в tdrwindow.h.
/// @file tdrwindow.cpp
/// @brief Реализация `tdrwindow.h`.
#include "tdrwindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"

using tmcsens::Values;
using tmctdr::Gate;

namespace {

constexpr int kPoints = 1201;

QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

double decibels(double v)
{
    return v > 0 ? 20 * std::log10(v) : -INFINITY;
}

double energy(const Values &u)
{
    double e = 0;
    for (const double v : u)
        e += v * v;
    return e;
}

} // namespace

TdrWindow::TdrWindow(const Source &source, const std::function<size_t()> &stamp, const Interval &interval, const TdrSettings &settings,
                     const std::function<void(const TdrSettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Reflections along the length, time gate"), parent), m_source(source), m_interval(interval),
      m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("tdrWindow"));
    plot()->setSmallestSpanY(1e-9);
    const auto label = [this](const char *text) { return new QLabel(QString::fromLatin1(text), this); };
    const auto spin = [this](const char *name, double lo, double hi, int digits, double value, double step) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(digits);
        b->setRange(lo, hi);
        b->setSingleStep(step);
        b->setValue(value);
        b->setKeyboardTracking(false);
        return b;
    };
    m_view = new QComboBox(this);
    m_view->setObjectName(QStringLiteral("view"));
    m_view->addItems({QStringLiteral("Reflections along the length"), QStringLiteral("Signal and time gate"),
                      QStringLiteral("S versus frequency: all and in the gate")});
    m_view->setCurrentIndex(std::clamp(settings.view, 0, int(TDR_VIEW_FREQUENCY)));
    m_file = new QComboBox(this);
    m_file->setObjectName(QStringLiteral("file"));
    m_port = new QComboBox(this);
    m_port->setObjectName(QStringLiteral("port"));
    m_db = new QCheckBox(QStringLiteral("Decibels"), this);
    m_db->setObjectName(QStringLiteral("decibels"));
    m_db->setChecked(settings.decibels);
    m_smooth = new QCheckBox(QStringLiteral("Suppress side lobes"), this);
    m_smooth->setObjectName(QStringLiteral("smooth"));
    m_smooth->setToolTip(QStringLiteral("On: false peaks next to a strong reflection are 31 dB below it. Off: peaks are narrower, false ones are only 13 dB below"));
    m_smooth->setChecked(settings.smooth);
    m_level = spin("level", -60, -3, 0, settings.level, 5);
    m_level->setToolTip(QStringLiteral("Frequencies where the incident pulse is weaker than this are not used. A lower level gives a wider band and a sharper picture, "
                                       "but more noise"));
    controls()->addWidget(m_view);
    controls()->addWidget(m_fileLabel = label("File:"));
    controls()->addWidget(m_file, 1);
    controls()->addWidget(label("Signal:"));
    controls()->addWidget(m_port, 1);
    controls()->addWidget(m_db);
    controls()->addWidget(m_smooth);
    controls()->addWidget(label("Band level, dB:"));
    controls()->addWidget(m_level);
    controls()->addStretch(1);

    QHBoxLayout *row = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_from = spin("from", 0, 1e9, 4, 0, 0.1);
    m_to = spin("to", 0, 1e9, 4, 0, 0.1);
    QPushButton *first = new QPushButton(QStringLiteral("First reflection"), this);
    QPushButton *markers = new QPushButton(QStringLiteral("Between markers 1 and 2"), this);
    QPushButton *off = new QPushButton(QStringLiteral("No gate"), this);
    first->setObjectName(QStringLiteral("firstEcho"));
    markers->setObjectName(QStringLiteral("markers"));
    off->setObjectName(QStringLiteral("noGate"));
    row->addWidget(label("Time gate, ns: from"));
    row->addWidget(m_from);
    row->addWidget(label("to"));
    row->addWidget(m_to);
    for (QPushButton *b : {first, markers, off}) {
        b->setAutoDefault(false);
        row->addWidget(b);
    }
    row->addStretch(1);

    row = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_mode = new tmcui::CountBox(this);
    m_mode->setObjectName(QStringLiteral("mode"));
    m_mode->setRange(0, 20);
    m_mode->setToolTip(QStringLiteral("0 - TEM wave (no dispersion), 1 - Hm0 with m = 1, and so on"));
    m_width = spin("width", 0, 1e6, 3, 0, 1);
    m_eps = spin("eps", 1, 1000, 3, 1, 0.1);
    row->addWidget(label("Feeding line: mode"));
    row->addWidget(m_mode);
    row->addWidget(label("width, mm:"));
    row->addWidget(m_width);
    row->addWidget(label("eps:"));
    row->addWidget(m_eps);
    row->addStretch(1);
    m_table = addTable(4);

    reload();
    const auto redraw = [this]() { rebuild(false); };
    connect(m_view, &QComboBox::currentIndexChanged, this, &TdrWindow::settingsChanged);
    connect(m_db, &QCheckBox::toggled, this, &TdrWindow::settingsChanged);
    connect(m_smooth, &QCheckBox::toggled, this, &TdrWindow::settingsChanged);
    connect(m_level, &QDoubleSpinBox::valueChanged, this, &TdrWindow::settingsChanged);
    connect(m_file, &QComboBox::currentIndexChanged, this, [this]() {
        m_lineChosen = false;
        fillPorts();
        rebuild(false);
    });
    connect(m_port, &QComboBox::currentIndexChanged, this, redraw);
    connect(m_from, &QDoubleSpinBox::valueChanged, this, redraw);
    connect(m_to, &QDoubleSpinBox::valueChanged, this, redraw);
    const auto lineChanged = [this]() {
        m_lineChosen = true;
        rebuild(false);
    };
    connect(m_mode, &QSpinBox::valueChanged, this, lineChanged);
    connect(m_width, &QDoubleSpinBox::valueChanged, this, lineChanged);
    connect(m_eps, &QDoubleSpinBox::valueChanged, this, lineChanged);
    connect(first, &QPushButton::clicked, this, [this]() {
        if (!file())
            return;
        const Values env = tmcsens::envelope(answer());
        const Values &t = file()->ports.t;
        const tmcsens::Pulse in = tmcsens::pulse(t, file()->ports.port[size_t(file()->ports.source())].up, t.size() > 1 ? t[1] - t[0] : 0);
        const double width = std::isfinite(in.width) ? in.width : 0;
        const Gate found = tmctdr::firstEcho(t, env, -30, width, std::isfinite(in.topTime) ? in.topTime + width : 0);
        setGate(found);
        if (!found.on())
            setNote(text2("Отражений, отделённых от падающего импульса, пока нет.", "There are no reflections separate from the incident pulse yet."));
    });
    connect(markers, &QPushButton::clicked, this, [this]() {
        const std::pair<double, double> m = m_interval ? m_interval() : std::pair(0.0, 0.0);
        if (m.second > m.first)
            setGate({m.first, m.second, 0});
        else
            setNote(text2("Поставьте на графике маркеры 1 и 2: Ctrl + щелчок по кривой.", "Place markers 1 and 2 on the graph: Ctrl + click on a curve."));
    });
    connect(off, &QPushButton::clicked, this, [this]() { setGate({}); });
    follow(stamp, [this]() { reload(); });
}

const TdrFile *TdrWindow::file() const
{
    const int k = m_file->currentIndex();
    return k >= 0 && k < int(m_files.size()) && m_port->currentIndex() >= 0 ? &m_files[size_t(k)] : nullptr;
}

const Values &TdrWindow::answer() const
{
    return file()->ports.port[size_t(m_port->currentIndex())].uo;
}

int TdrWindow::passes() const
{
    return m_port->currentIndex() == file()->ports.source() ? 2 : 1;
}

QString TdrWindow::element() const
{
    return QStringLiteral("S%1%2").arg(m_port->currentIndex() + 1).arg(file()->ports.source() + 1);
}

Gate TdrWindow::gate() const
{
    Gate g{m_from->value() * 1e-9, m_to->value() * 1e-9, 0};
    g.edge = 0.05 * (g.to - g.from);
    return g;
}

void TdrWindow::setGate(const Gate &gate)
{
    {
        const QSignalBlocker a(m_from), b(m_to);
        m_from->setValue(gate.from * 1e9);
        m_to->setValue(gate.to * 1e9);
    }
    rebuild(false);
}

tmctdr::Line TdrWindow::line() const
{
    return {m_width->value() * 1e-3, m_mode->value(), m_eps->value()};
}

void TdrWindow::settingsChanged()
{
    m_settings.view = m_view->currentIndex();
    m_settings.decibels = m_db->isChecked();
    m_settings.smooth = m_smooth->isChecked();
    m_settings.level = m_level->value();
    rebuild(false);
    if (m_save)
        m_save(m_settings);
}

void TdrWindow::reload()
{
    const QString chosen = m_file->currentText();
    m_files = m_source();
    // Без падающей волны отражение не к чему относить.
    m_files.erase(std::remove_if(m_files.begin(), m_files.end(), [](const TdrFile &f) { return f.ports.source() < 0; }), m_files.end());
    {
        const QSignalBlocker quiet(m_file);
        m_file->clear();
        for (const TdrFile &f : m_files)
            m_file->addItem(f.name);
        m_file->setCurrentIndex(m_files.empty() ? -1 : std::max(0, m_file->findText(chosen)));
    }
    m_fileLabel->setVisible(m_files.size() > 1);
    m_file->setVisible(m_files.size() > 1);
    fillPorts();
    rebuild(true);
}

void TdrWindow::fillPorts()
{
    const QSignalBlocker quiet(m_port);
    const int chosen = m_port->currentIndex(), k = m_file->currentIndex();
    m_port->clear();
    if (k < 0)
        return;
    const tmcsens::Ports &p = m_files[size_t(k)].ports;
    const int source = p.source();
    for (int i = 0; i < int(p.port.size()); ++i)
        m_port->addItem((i == source ? text2("Отражённый, блок %1", "Reflected, block %1") : text2("Прошедший, блок %1", "Transmitted, block %1")).arg(p.port[size_t(i)].block));
    m_port->setCurrentIndex(chosen >= 0 && chosen < m_port->count() ? chosen : source);
    if (m_lineChosen)
        return;
    const tmcsens::Port &in = p.port[size_t(source)];
    const QSignalBlocker a(m_mode), b(m_width);
    m_width->setValue(in.width * 1000);
    // Импульс без несущей по волноводу не идёт: такая линия — ТЕМ.
    const tmctdr::Line guide{in.width, 1, 1};
    const double centre = tmcsens::pulse(p.t, in.up, p.t.size() > 1 ? p.t[1] - p.t[0] : 0).centre;
    m_mode->setValue(in.width > 0 && centre > guide.cutoff() ? 1 : 0);
}

void TdrWindow::rebuild(bool keepZoom)
{
    m_db->setVisible(m_settings.view != TDR_VIEW_TIME);
    m_smooth->setVisible(m_settings.view == TDR_VIEW_LENGTH);
    if (!file()) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(text2("В документе нет файла .t с падающей волной.", "The document has no .t file with an incident wave."));
        return;
    }
    if (m_settings.view == TDR_VIEW_TIME)
        showTime(keepZoom);
    else if (m_settings.view == TDR_VIEW_FREQUENCY)
        showFrequency(keepZoom);
    else
        showLength(keepZoom);
    if (file()->ports.t.empty() || !gate().on())
        return;
    Values part = answer();
    const double whole = energy(part);
    for (size_t i = 0; i < part.size(); ++i)
        part[i] *= gate().at(file()->ports.t[i]);
    if (whole > 0)
        setNote(note() + text2(" В окне %1 % энергии сигнала.", " The gate holds %1 % of the signal energy.").arg(numberText(100 * energy(part) / whole, 3)));
}

void TdrWindow::showLength(bool keepZoom)
{
    const tmcsens::Ports &p = file()->ports;
    const Values &up = p.port[size_t(p.source())].up;
    const tmctdr::Line l = line();
    const int n = passes();
    const bool db = m_settings.decibels, back = n == 2;
    plot()->setAxisNames(back ? text2("Расстояние от порта, мм", "Distance from the port, mm") : text2("Длина пути, мм", "Path length, mm"),
                         db ? text2("Уровень, дБ", "Level, dB") : back ? text2("Коэффициент отражения", "Reflection coefficient") : text2("Коэффициент передачи", "Transmission coefficient"));
    const tmctdr::Response all = tmctdr::response(p.t, up, answer(), l, {}, m_settings.level);
    if (all.value.empty()) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(text2("В полосе падающего импульса волна этого типа не распространяется или полоса слишком узкая: проверьте волну и ширину линии.",
                      "A wave of this type does not propagate in the band of the incident pulse, or the band is too narrow: check the mode and the line width."));
        return;
    }
    const double step = tmctdr::resolution(all, l, n, m_settings.smooth), centre = 0.5 * (all.f0 + all.upper());
    const double floor = tmctdr::echoFloor(m_settings.smooth);
    // Сначала вся длина, которую волна проходит за время записи, затем — до последнего заметного отражения.
    const auto grid = [](double to) {
        Values z(kPoints);
        for (int i = 0; i < kPoints; ++i)
            z[size_t(i)] = to * i / (kPoints - 1);
        return z;
    };
    double reach = l.velocity(centre) * (p.t.back() - p.t.front()) / n;
    Values z = grid(reach);
    const std::vector<tmctdr::Echo> rough = tmctdr::echoes(z, tmctdr::profile(all, l, z, n, m_settings.smooth), floor, step);
    if (!rough.empty())
        reach = std::min(reach, 1.3 * rough.back().z + 2 * step);
    z = grid(reach);

    QList<PlotSeries> list;
    Values shown;
    const auto add = [&](const tmctdr::Response &r, const QString &name, int color) {
        PlotSeries s;
        s.name = name;
        s.color = seriesColor(color);
        shown = tmctdr::profile(r, l, z, n, m_settings.smooth);
        for (int i = 0; i < kPoints; ++i) {
            s.x.push_back(z[size_t(i)] * 1000);
            s.y.push_back(db ? std::max(-80.0, decibels(shown[size_t(i)])) : shown[size_t(i)]);
        }
        list << s;
    };
    add(all, text2("весь сигнал", "whole signal"), 0);
    if (gate().on())
        add(tmctdr::response(p.t, up, answer(), l, gate(), m_settings.level), text2("в окне", "in the gate"), 1);

    // Таблица и подписи пиков — по последней кривой: с окном показаны отражения из окна.
    QList<QStringList> rows;
    const std::vector<tmctdr::Echo> found = tmctdr::echoes(z, shown, floor, step);
    for (const tmctdr::Echo &e : found)
        list.last().tags.emplace_back(size_t(std::lround(e.z / (z[1] - z[0]))), text2("%1 мм", "%1 mm").arg(numberText(e.z * 1000, 4)));
    plot()->setSeries(list, keepZoom);
    for (const tmctdr::Echo &e : found)
        rows << QStringList{numberText(e.z * 1000, 4), numberText(n * e.z / l.velocity(centre) * 1e9, 4), numberText(e.level, 4), numberText(decibels(e.level), 4)};
    fillTable(m_table, {back ? text2("Расстояние, мм", "Distance, mm") : text2("Путь, мм", "Path, mm"), text2("Задержка, нс", "Delay, ns"), text2("Модуль", "Magnitude"),
                        text2("Уровень, дБ", "Level, dB")}, rows);
    const bool port = back && shown.front() > 0.02 && shown.front() > shown[size_t(std::min<double>(kPoints - 1, 0.5 * step / (z[1] - z[0])))];
    setNote(text2("Полоса %1–%2 ГГц. Порознь видны неоднородности дальше %3 мм друг от друга, ближе они сливаются в одну. ",
                  "Band %1-%2 GHz. Discontinuities more than %3 mm apart are seen separately; closer ones merge into one. ")
                .arg(numberText(all.f0 * 1e-9, 4), numberText(all.upper() * 1e-9, 4), numberText(step * 1000, 3))
            + (back ? text2("Дальние отражения ослаблены ближними, часть из них — многократные.", "Far reflections are weakened by the near ones; some of them are multiple.")
                           + (port ? text2(" Отклик у нуля — рассогласование порта: ядро согласует его только на частоте FREQ.",
                                           " The response at zero is the port mismatch: the kernel matches the port only at FREQ.") : QString())
                    : text2("Первый максимум — прямой путь, следующие — после повторных отражений.", "The first maximum is the direct path, the next ones come after repeated reflections.")));
}

void TdrWindow::showTime(bool keepZoom)
{
    const Values &t = file()->ports.t, &u = answer();
    plot()->setAxisNames(text2("Время, нс", "Time, ns"), text2("Сигнал", "Signal"));
    PlotSeries signal, env, window;
    signal.name = text2("сигнал", "signal");
    env.name = text2("огибающая", "envelope");
    window.name = text2("окно", "gate");
    const Values e = tmcsens::envelope(u);
    const double top = e.empty() ? 1 : *std::max_element(e.begin(), e.end());
    for (size_t i = 0; i < u.size(); ++i) {
        signal.x.push_back(t[i] * 1e9);
        window.y.push_back(top * gate().at(t[i]));
    }
    signal.y = u;
    env.x = window.x = signal.x;
    env.y = e;
    env.dash = true;
    int i = 0;
    for (PlotSeries *s : {&signal, &env, &window})
        s->color = seriesColor(i++);
    QList<PlotSeries> list{signal, env};
    if (gate().on())
        list << window;
    plot()->setSeries(list, keepZoom);
    fillTable(m_table, {}, {});
    setNote(gate().on() ? text2("В отражения и S войдёт только сигнал внутри окна; края окна плавные.", "Only the signal inside the gate is used for the reflections and S; the edges of the gate are smooth.")
                        : text2("Окно не задано. «Первое отражение» ставит его от начала первого отклика до минимума перед следующим.",
                                "No gate. \"First reflection\" sets it from the start of the first response to the minimum before the next one."));
}

void TdrWindow::showFrequency(bool keepZoom)
{
    const tmcsens::Ports &p = file()->ports;
    const Values &up = p.port[size_t(p.source())].up;
    const bool db = m_settings.decibels;
    const QString s = element();
    plot()->setAxisNames(text2("Частота, ГГц", "Frequency, GHz"), QStringLiteral("|%1|").arg(s) + (db ? text2(", дБ", ", dB") : QString()));
    QList<PlotSeries> list;
    const auto add = [&](const Gate &g, const QString &name, int color) {
        const tmctdr::Response r = tmctdr::response(p.t, up, answer(), line(), g, m_settings.level);
        PlotSeries q;
        q.name = name;
        q.color = seriesColor(color);
        for (size_t k = 0; k < r.value.size(); ++k) {
            q.x.push_back((r.f0 + r.df * double(k)) * 1e-9);
            q.y.push_back(db ? std::max(-120.0, decibels(std::abs(r.value[k]))) : std::abs(r.value[k]));
        }
        if (!q.x.empty())
            list << q;
    };
    add({}, text2("весь сигнал", "whole signal"), 0);
    if (gate().on())
        add(gate(), text2("в окне", "in the gate"), 1);
    plot()->setSeries(list, keepZoom);
    fillTable(m_table, {}, {});
    setNote(list.isEmpty() ? text2("В полосе падающего импульса волна этого типа не распространяется.", "A wave of this type does not propagate in the band of the incident pulse.")
                           : text2("Отношение спектров отклика и падающей волны. Если к концу записи сигнал не затух, кривая «весь сигнал» волнистая.",
                                   "The ratio of the response spectrum to the incident one. If the signal has not decayed by the end of the record, the whole-signal curve has ripples."));
}
