// Окно «Дуга датчиков» — описание в arcwindow.h.
/// @file arcwindow.cpp
/// @brief Реализация `arcwindow.h`.
#include "arcwindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "chartsettings.h"
#include "curvewindow.h"
#include "i18n/tmci18n.h"
#include "lobetools.h"
#include "polarwidget.h"
#include "theme.h"

/// Текст на языке интерфейса. Не `tr`: внутри класса окна это имя занято функцией Qt, и она вернула бы русский текст.
static QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}
using tmcsens::Values;

namespace {

constexpr double kNs = 1e9;
constexpr double kNoAngle = -100000;

Values scaled(const Values &v, double k)
{
    Values r(v);
    for (double &x : r)
        x *= k;
    return r;
}

/// Угол с сотыми долями; ноль — без минуса.
QString degrees(double v)
{
    return std::isfinite(v) ? QString::number(std::round(v * 100) / 100 + 0.0, 'f', 2) : QStringLiteral("—");
}

/// Доля наибольшего; корень — чтобы энергия читалась как амплитуда.
Values relative(const Values &v, bool root)
{
    double most = 0;
    for (const double x : v)
        most = std::isfinite(x) ? std::max(most, x) : most;
    Values r(v);
    for (double &x : r)
        x = most > 0 ? (root ? std::sqrt(x / most) : x / most) : NAN;
    return r;
}

} // namespace

ArcWindow::ArcWindow(std::function<QStringList()> files, const ArcSettings &settings, std::function<void(const ArcSettings &)> save,
                     QWidget *parent)
    : QDialog(parent), m_store(std::move(files)), m_settings(settings), m_save(std::move(save))
{
    setObjectName(QStringLiteral("arcWindow"));
    setWindowTitle(text2("Дуга датчиков", "Sensor arc"));
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
    setAttribute(Qt::WA_DeleteOnClose);
    resize(1000, 760);

    const auto spin = [this](const char *name, double lo, double hi, int decimals, double value, const QString &special) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(decimals);
        b->setRange(lo, hi);
        b->setSpecialValueText(special);
        b->setValue(value);
        b->setKeyboardTracking(false);
        b->setMaximumWidth(120);
        return b;
    };
    const auto box = [this](const char *name, const QStringList &items, int index) {
        QComboBox *b = new QComboBox(this);
        b->setObjectName(QLatin1String(name));
        b->addItems(items);
        b->setCurrentIndex(std::clamp(index, 0, std::max(0, int(items.size()) - 1)));
        return b;
    };
    m_arc = box("arc", {}, 0);
    m_view = box("view", {text2("Поверхность «угол — время»", "Surface angle - time"), text2("Картина «угол — время»", "Map angle - time"),
                          text2("Картина «угол — частота»", "Map angle - frequency"), text2("Пик и энергия на круге", "Peak and energy, polar"),
                          text2("Диаграмма на частоте", "Pattern at a frequency"), text2("Пик |E| по углу", "Peak |E| by angle"),
                          text2("Энергия по углу", "Energy by angle"), text2("Длительность по углу", "Width by angle"),
                          text2("Приход по углу", "Arrival by angle"), text2("Средняя частота по углу", "Mean frequency by angle"),
                          text2("Верность формы по углу", "Shape fidelity by angle"), text2("Сигнал под углом", "Signal at an angle")},
                 m_settings.view);
    m_view->setMaxVisibleItems(ARC_VIEW_COUNT);
    m_show = box("show", {text2("Поле со знаком", "Signed field"), text2("Огибающая", "Envelope"), text2("Огибающая, дБ", "Envelope, dB")}, m_settings.show);
    m_depth = spin("depth", 1, 200, 0, m_settings.depth, QString());
    m_start = spin("from", 0, 1e9, 4, 0, text2("авто", "auto"));
    m_end = spin("to", 0, 1e9, 4, 0, text2("авто", "auto"));
    m_angle = spin("angle", kNoAngle, 100000, 2, kNoAngle, text2("максимум", "maximum"));
    m_freq = spin("freq", 0, 1e6, 4, 0, text2("FREQ задания", "task FREQ"));
    m_amplitude = spin("amplitude", 0, 1e9, 6, m_settings.amplitude, text2("как в задании", "as in the task"));
    m_amplitude->setMaximumWidth(150);

    QVBoxLayout *all = new QVBoxLayout(this);
    QHBoxLayout *top = new QHBoxLayout, *second = new QHBoxLayout;
    const auto label = [this](const QString &text) { return new QLabel(text, this); };
    top->addWidget(label(text2("Дуга:", "Arc:")));
    top->addWidget(m_arc);
    top->addWidget(m_view);
    top->addWidget(m_showLabel = label(text2("Величина:", "Quantity:")));
    top->addWidget(m_show);
    top->addStretch(1);
    top->addWidget(label(text2("Амплитуда входа:", "Input amplitude:")));
    top->addWidget(m_amplitude);
    second->addWidget(m_startLabel = label(text2("Время, нс: от", "Time, ns: from")));
    second->addWidget(m_start);
    second->addWidget(m_endLabel = label(text2("до", "to")));
    second->addWidget(m_end);
    second->addWidget(m_depthLabel = label(text2("Глубина шкалы, дБ:", "Scale depth, dB:")));
    second->addWidget(m_depth);
    second->addWidget(m_marks = createLevelMarksBox(m_settings.marks, this));
    second->addWidget(m_angleLabel = label(text2("Угол, град:", "Angle, deg:")));
    second->addWidget(m_angle);
    second->addWidget(m_freqLabel = label(text2("Частота, ГГц:", "Frequency, GHz:")));
    second->addWidget(m_freq);
    second->addStretch(1);
    all->addLayout(top);
    all->addLayout(second);

    m_stack = new QStackedWidget(this);
    m_map = new MapWidget(this);
    m_polar = new PolarWidget(this);
    m_polar->setOrientation(90, false);     // 0° — вверху
    m_polar->setLevel(-3);
    m_polar->setMarks(m_settings.marks);
    m_plot = new PlotWidget(this);
    m_plot->setSmallestSpanY(0);
    m_stack->addWidget(m_map);
    m_stack->addWidget(m_polar);
    m_stack->addWidget(m_plot);
    all->addWidget(m_stack, 1);
    m_table = createTable(3, this);
    all->addWidget(m_table);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("note"));
    m_note->setWordWrap(true);
    all->addWidget(m_note);

    QHBoxLayout *bottom = new QHBoxLayout;
    m_cursor = new QLabel(this);
    m_cursor->setObjectName(QStringLiteral("cursor"));
    bottom->addWidget(m_cursor, 1);
    const auto button = [&](const char *name, const QString &text, const std::function<void()> &run) {
        QPushButton *b = new QPushButton(text, this);
        b->setObjectName(QLatin1String(name));
        b->setAutoDefault(false);
        bottom->addWidget(b);
        connect(b, &QPushButton::clicked, this, run);
    };
    bottom->addWidget(fullScreenButton(this));
    bottom->addWidget(chartSettingsButton(this, [this]() { return QList<std::pair<QString, ChartWidget *>>{{QString(), static_cast<ChartWidget *>(m_stack->currentWidget())}}; }));
    button("copyImage", text2("Копировать рисунок", "Copy image"),
           [this]() { QGuiApplication::clipboard()->setPixmap(m_stack->currentWidget()->grab()); });
    button("saveImage", text2("Сохранить рисунок…", "Save image..."), [this]() {
        const int i = m_arc->currentIndex();
        if (i >= 0)
            saveImageAs(this, m_stack->currentWidget()->grab().toImage(), m_items[size_t(i)].path,
                        static_cast<ChartWidget *>(m_stack->currentWidget())->vectorPicture());
    });
    button("copyData", text2("Копировать данные", "Copy data"), [this]() {
        QString text;
        if (m_stack->currentWidget() == m_map)
            text = m_map->dataAsText();
        else if (m_stack->currentWidget() == m_plot)
            text = m_plot->dataAsText();
        else
            for (const PolarPattern &p : m_polar->patterns())
                for (size_t k = 0; k < p.angle.size(); ++k)
                    text += QStringLiteral("%1\t%2\t%3\n").arg(p.name).arg(p.angle[k]).arg(p.value[k]);
        QGuiApplication::clipboard()->setText(text);
    });
    button("copyTable", text2("Копировать таблицу", "Copy table"), [this]() { QGuiApplication::clipboard()->setText(tableAsText(m_table)); });
    button("close", text2("Закрыть", "Close"), [this]() { close(); });
    all->addLayout(bottom);

    const auto changed = [this](bool save) {
        m_settings.view = m_view->currentIndex();
        m_settings.show = m_show->currentIndex();
        m_settings.depth = m_depth->value();
        m_settings.amplitude = m_amplitude->value();
        if (save)
            m_save(m_settings);
        rebuild(false);
    };
    connect(m_view, &QComboBox::currentIndexChanged, this, [changed]() { changed(true); });
    connect(m_show, &QComboBox::currentIndexChanged, this, [changed]() { changed(true); });
    connect(m_depth, &QDoubleSpinBox::valueChanged, this, [changed]() { changed(true); });
    connect(m_marks, &QCheckBox::toggled, this, [this](bool on) {
        m_settings.marks = on;
        m_polar->setMarks(on);
        if (m_save)
            m_save(m_settings);
    });
    connect(m_amplitude, &QDoubleSpinBox::valueChanged, this, [this, changed]() {
        measure();
        changed(true);
    });
    for (QDoubleSpinBox *b : {m_start, m_end, m_angle, m_freq})
        connect(b, &QDoubleSpinBox::valueChanged, this, [changed]() { changed(false); });
    connect(m_arc, &QComboBox::currentIndexChanged, this, [this]() {
        measure();
        rebuild(false);
    });
    connect(m_map, &MapWidget::cursorMoved, this, [this](double x, double y, double v) {
        const bool f = m_view->currentIndex() == ARC_VIEW_FREQUENCY;
        m_cursor->setText(text2("Угол %1°;  %2 %3;  %4", "Angle %1°;  %2 %3;  %4")
                              .arg(numberText(x, 5), numberText(y, 5), f ? text2("ГГц", "GHz") : text2("нс", "ns"), numberText(v, 5)));
    });
    connect(m_map, &MapWidget::picked, this, [this](double x, double) {
        // Щелчок выбирает направление для вида «Сигнал под углом».
        const QSignalBlocker quiet(m_angle);
        m_angle->setValue(x);
        m_view->setCurrentIndex(ARC_VIEW_SIGNAL);
    });
    connect(m_plot, &PlotWidget::cursorMoved, this, [this](double x, double y) {
        m_cursor->setText(m_plot->cursorText(x, y));
    });
    reload();
    followData(this, [this]() { return m_store.refresh(); }, [this]() { reload(); });
}

double ArcWindow::factor() const
{
    const int i = m_arc->currentIndex();
    const double peak = i >= 0 ? m_items[size_t(i)].run->peak : 0;
    return amplitudeFactor(m_amplitude->value(), peak);
}

void ArcWindow::reload()
{
    m_store.refresh();
    m_items.clear();
    for (const SensorItem &i : m_store.items())
        if (i.data->kind == tmcsens::Kind::Arc)
            m_items.push_back(i);
    {
        const QSignalBlocker quiet(m_arc);
        const QString chosen = m_arc->currentData().toString();
        m_arc->clear();
        for (const SensorItem &i : m_items)
            m_arc->addItem(i.label, i.path);
        m_arc->setCurrentIndex(m_items.empty() ? -1 : std::max(0, m_arc->findData(chosen)));
    }
    measure();
    rebuild(true);
}

void ArcWindow::measure()
{
    m_profile = tmcsens::ArcProfile();
    m_upper = m_from = m_to = 0;
    const int at = m_arc->currentIndex();
    if (at < 0)
        return;
    const tmcsens::Sensor &s = *m_items[size_t(at)].data;
    m_profile = tmcsens::arcProfile(s, factor());
    if (m_profile.best < 0)
        return;
    const Values &u = s.column[size_t(m_profile.index[size_t(m_profile.best)])];
    m_upper = std::min(0.5 / s.dt, 1.2 * tmcspec::usefulLimit(tmcspec::cut(s.t, u, -INFINITY, INFINITY), 0.01));
    // Участок по умолчанию: где поле больше трёх сотых пика, с небольшим запасом.
    size_t first = s.t.size(), last = 0;
    double most = 0;
    for (const Values &c : s.column)
        for (const double v : c)
            most = std::max(most, std::fabs(v));
    for (const Values &c : s.column) {
        for (size_t k = 0; k < first; ++k)
            if (std::fabs(c[k]) > 0.03 * most) {
                first = k;
                break;
            }
        for (size_t k = c.size(); k > last; --k)
            if (std::fabs(c[k - 1]) > 0.03 * most) {
                last = k;
                break;
            }
    }
    const double pad = 0.05 * double(last - std::min(first, last)) * s.dt;
    m_from = std::max(s.t.front(), s.t[std::min(first, s.t.size() - 1)] - pad);
    m_to = std::min(s.t.back(), s.t[last ? last - 1 : 0] + pad);
}

void ArcWindow::rebuild(bool keepZoom)
{
    const int view = m_view->currentIndex();
    const bool timed = view == ARC_VIEW_SURFACE || view == ARC_VIEW_MAP;
    const bool levels = (timed && m_show->currentIndex() == 2) || view == ARC_VIEW_FREQUENCY;
    for (QWidget *w : {static_cast<QWidget *>(m_show), static_cast<QWidget *>(m_showLabel), static_cast<QWidget *>(m_start),
                       static_cast<QWidget *>(m_startLabel), static_cast<QWidget *>(m_end), static_cast<QWidget *>(m_endLabel)})
        w->setVisible(timed);
    const bool polar = view == ARC_VIEW_PEAK_POLAR || view == ARC_VIEW_PATTERN;
    m_depth->setVisible(levels || polar);
    m_depthLabel->setVisible(levels || polar);
    m_marks->setVisible(polar);
    m_angle->setVisible(view == ARC_VIEW_SIGNAL);
    m_angleLabel->setVisible(view == ARC_VIEW_SIGNAL);
    m_freq->setVisible(view == ARC_VIEW_PATTERN);
    m_freqLabel->setVisible(view == ARC_VIEW_PATTERN);
    m_stack->setCurrentWidget(timed || view == ARC_VIEW_FREQUENCY ? static_cast<QWidget *>(m_map)
                              : polar ? static_cast<QWidget *>(m_polar) : static_cast<QWidget *>(m_plot));

    QStringList notes;
    const int at = m_arc->currentIndex();
    const auto nothing = [&](const QString &why) {
        m_map->setData({}, MapWidget::Scale::Signed, 40);
        m_polar->setPatterns({});
        m_plot->setSeries({});
        fillTable(m_table, {}, {});
        m_note->setText(why);
    };
    if (at < 0)
        return nothing(text2("Дуг датчиков нет. Дуга задаётся строкой SENSOR_ARC раздела #OUTPUT; ядро пишет её в файл «задание_имя.sns».",
                          "There are no sensor arcs. An arc is set by a SENSOR_ARC line of the #OUTPUT section; the kernel writes it to a "
                          "task_name.sns file."));
    const tmcsens::Sensor &s = *m_items[size_t(at)].data;
    if (m_profile.best < 0)
        return nothing(text2("До дуги волна ещё не дошла: запись начинается с её приходом.",
                          "The wave has not reached the arc yet: recording starts when it arrives."));

    const tmcsens::ArcProfile &a = m_profile;
    // У X-ядра на дуге записано Hz; Z0*Hz имеет размерность и величину E бегущей волны.
    const QString field = s.xKernel ? QStringLiteral("Z0·Hz") : QStringLiteral("Ez");
    const QString angleName = text2("Угол, град", "Angle, deg"), unit = text2(", В/м", ", V/m");
    const auto curve = [&](const QString &name, const Values &y, const QColor &color) {
        PlotSeries c;
        c.name = name;
        c.color = color;
        c.x = a.angle;
        c.y = y;
        return c;
    };
    const double freq = m_freq->value() > 0 ? m_freq->value() * 1e9 : s.freq;
    const std::vector<std::complex<double>> front = freq > 0 ? tmcsens::patternAt(s, a, freq) : std::vector<std::complex<double>>();
    Values pattern;
    for (const std::complex<double> &v : front)
        pattern.push_back(std::abs(v));
    const tmcsens::Centre centre = tmcsens::phaseCentre(s, a, front, freq);

    if (timed) {
        const tmcsens::Show show = tmcsens::Show(m_show->currentIndex());
        const double from = m_start->value() > 0 ? m_start->value() / kNs : m_from, to = m_end->value() > 0 ? m_end->value() / kNs : m_to;
        tmcsens::Grid g = tmcsens::timeAngle(s, a, factor(), show, from, to, 1200);
        g.y0 *= kNs;
        g.dy *= kNs;
        m_map->setSurface(view == ARC_VIEW_SURFACE);
        m_map->setAxisNames(angleName, text2("Время, нс", "Time, ns"),
                            show == tmcsens::Show::Decibels ? text2("дБ от максимума", "dB from the peak") : field + unit);
        m_map->setData(g, show == tmcsens::Show::Signed ? MapWidget::Scale::Signed
                          : show == tmcsens::Show::Envelope ? MapWidget::Scale::Positive : MapWidget::Scale::Levels, m_depth->value());
        if (g.nx == 0)
            notes << text2("На этом участке времени нет записи.", "There is no record on this time range.");
        notes << (view == ARC_VIEW_SURFACE ? text2("Поверхность вращается мышью, колесо меняет размер, двойной щелчок возвращает исходный вид.",
                                                "Drag to rotate the surface, use the wheel to scale it, double-click to restore the view.")
                                           : text2("Щелчок по картине открывает сигнал в этом направлении.", "Click the map to open the signal at that angle."));
    } else if (view == ARC_VIEW_FREQUENCY) {
        tmcsens::Grid g = tmcsens::frequencyAngle(s, a, m_upper, 400);
        g.dy *= 1e-9;
        m_map->setSurface(false);
        m_map->setAxisNames(angleName, text2("Частота, ГГц", "Frequency, GHz"), text2("дБ от максимума", "dB from the peak"));
        m_map->setData(g, MapWidget::Scale::Levels, m_depth->value());
    } else if (polar) {
        QList<PolarPattern> list;
        const auto add = [&](const QString &name, const QColor &color, const Values &v) {
            PolarPattern p;
            p.id = int(list.size());
            p.name = name;
            p.color = color;
            p.angle = a.angle;
            p.value = v;
            list << p;
        };
        if (view == ARC_VIEW_PEAK_POLAR) {
            add(text2("пик |E|", "peak |E|"), theme::accent(), relative(a.peak, false));
            add(text2("энергия", "energy"), theme::warn(), relative(a.energy, true));
        } else {
            add(text2("%1 ГГц", "%1 GHz").arg(numberText(freq * 1e-9, 5)), theme::accent(), relative(pattern, false));
            notes << text2("Диаграмма на радиусе дуги; дальняя зона начинается с R > 2D²/λ.", "Pattern at the arc radius; the far zone starts at R > 2D²/λ.");
        }
        m_polar->setScale(true, m_depth->value());
        m_polar->setPatterns(list);
    } else {
        QList<PlotSeries> list;
        QString x = angleName, y;
        switch (view) {
        case ARC_VIEW_PEAK:
            list << curve(QStringLiteral("|") + field + QStringLiteral("|"), a.peak, theme::accent());
            y = text2("Пик ", "Peak ") + field + unit;
            break;
        case ARC_VIEW_ENERGY:
            list << curve(text2("энергия", "energy"), a.energy, theme::accent());
            y = text2("Плотность энергии, Дж/м²", "Energy density, J/m²");
            break;
        case ARC_VIEW_WIDTH:
            list << curve(text2("длительность", "width"), scaled(a.width, kNs), theme::accent());
            y = text2("Длительность по полувысоте огибающей, нс", "Width at half the envelope peak, ns");
            break;
        case ARC_VIEW_ARRIVAL:
            list << curve(text2("приход", "arrival"), scaled(a.arrival, kNs), theme::accent());
            y = text2("Приход волны, нс", "Wave arrival, ns");
            break;
        case ARC_VIEW_CENTRE:
            list << curve(text2("средняя частота", "mean frequency"), scaled(a.centre, 1e-9), theme::accent());
            y = text2("Средняя частота энергии, ГГц", "Mean frequency of energy, GHz");
            break;
        case ARC_VIEW_FIDELITY:
            list << curve(text2("верность", "fidelity"), a.fidelity, theme::accent());
            y = text2("Сходство формы с направлением максимума", "Shape likeness to the direction of maximum");
            break;
        default: {
            int best = a.best;
            if (m_angle->value() > kNoAngle) {
                best = 0;
                for (int i = 1; i < int(a.angle.size()); ++i)
                    if (std::fabs(a.angle[size_t(i)] - m_angle->value()) < std::fabs(a.angle[size_t(best)] - m_angle->value()))
                        best = i;
            }
            PlotSeries c;
            c.x = scaled(s.t, kNs);
            c.y = scaled(s.column[size_t(a.index[size_t(best)])], s.scale * factor());
            c.color = theme::accent();
            c.name = field + QStringLiteral(", ") + numberText(a.angle[size_t(best)], 5) + QStringLiteral("°");
            PlotSeries e = c;
            e.y = tmcsens::envelope(c.y);
            e.color = theme::warn();
            e.name = text2("огибающая", "envelope");
            list << c << e;
            x = text2("Время, нс", "Time, ns");
            y = field + unit;
        }
        }
        m_plot->setAxisNames(x, y);
        m_plot->setSeries(list, keepZoom);
    }

    // Лепесток: по пику, по энергии и на частоте.
    QList<QStringList> rows;
    const auto lobe = [&](const QString &name, const Values &v, const QString &top) {
        if (v.empty())
            return;
        const tmclobe::Report r = tmclobe::analyse(a.angle, v, -3);
        if (r.main.empty())
            return;
        const tmclobe::Lobe &m = r.main[0];
        const QString wide = r.uniform ? QStringLiteral("—")
                                       : (m.openLow || m.openHigh ? QStringLiteral("> ") : QString()) + numberText(m.high - m.low, 4);
        rows << QStringList{name, top, degrees(m.angle), wide, degrees(m.low) + QStringLiteral(" … ") + degrees(m.high),
                            r.hasSide ? numberText(r.side.level, 4) : QStringLiteral("—"),
                            r.hasSide ? degrees(r.side.angle) : QStringLiteral("—")};
    };
    lobe(text2("Пик |E|", "Peak |E|"), a.peak, numberText(*std::max_element(a.peak.begin(), a.peak.end()), 5) + text2(" В/м", " V/m"));
    lobe(text2("Энергия", "Energy"), relative(a.energy, true), numberText(a.energy[size_t(a.best)], 5) + text2(" Дж/м²", " J/m²"));
    lobe(text2("На %1 ГГц", "At %1 GHz").arg(numberText(freq * 1e-9, 5)), pattern, QStringLiteral("—"));
    fillTable(m_table, {text2("Диаграмма", "Pattern"), text2("Максимум", "Maximum"), text2("Направление, град", "Direction, deg"),
                        text2("Ширина −3 дБ, град", "Width -3 dB, deg"), text2("Границы, град", "Limits, deg"), text2("Боковой, дБ", "Side lobe, dB"),
                        text2("его угол, град", "its angle, deg")}, rows);
    if (s.xKernel)
        notes << text2("X-ядро на дуге пишет Hz; показано Z0·Hz — E бегущей волны.", "The X kernel writes Hz on an arc; Z0·Hz, E of a travelling wave, is shown.");
    if (centre.found)
        notes << text2("Фазовый центр на %1 ГГц: x = %2, y = %3 мм (отклонение фронта от окружности %4 мм).",
                    "Phase centre at %1 GHz: x = %2, y = %3 mm (deviation of the front from a circle %4 mm).")
                     .arg(numberText(freq * 1e-9, 5), numberText(centre.x * 1e3, 4), numberText(centre.y * 1e3, 4), numberText(centre.error * 1e3, 2));
    m_note->setText(notes.join(QLatin1Char(' ')));
}
