// Сравнение с точным решением — описание в referencewindow.h.
/// @file referencewindow.cpp
/// @brief Реализация `referencewindow.h`.
#include "referencewindow.h"
#include "numberinput.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"
#include "taskinfo.h"

using tmcslab::Complex;
using tmcslab::Layer;
using tmcslab::Response;

namespace {

/// Точек точной кривой: она глаже расчётной и видна между его частотами.
constexpr int kPoints = 401;
constexpr double kDegrees = 57.29577951308232;

QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

/// Столбцы таблицы слоёв.
double *cell(Layer &l, int column)
{
    double *const all[] = {&l.thickness, &l.eps, &l.tanD, &l.sigma, &l.n, &l.nu, &l.b};
    return all[column];
}

bool finite(Complex v)
{
    return std::isfinite(v.real()) && std::isfinite(v.imag());
}

} // namespace

ReferenceWindow::ReferenceWindow(const Source &source, const std::function<size_t()> &stamp, int view, const std::function<void(int)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Comparison with the exact solution (flat layers)"), parent), m_source(source)
{
    setObjectName(QStringLiteral("referenceWindow"));
    const auto label = [this](const char *text) { return new QLabel(QString::fromLatin1(text), this); };
    const auto spin = [this](const char *name, double hi) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(3);
        b->setRange(0, hi);
        b->setKeyboardTracking(false);
        connect(b, &QDoubleSpinBox::valueChanged, this, [this]() {
            readSlab();
            rebuild(true);
        });
        return b;
    };
    const auto button = [this](const char *name, const char *text, auto action) {
        QPushButton *b = new QPushButton(QString::fromLatin1(text), this);
        b->setObjectName(QLatin1String(name));
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, action);
        return b;
    };
    m_file = new QComboBox(this);
    m_file->setObjectName(QStringLiteral("file"));
    m_view = new QComboBox(this);
    m_view->setObjectName(QStringLiteral("view"));
    m_view->addItems({QStringLiteral("|S|, dB"), QStringLiteral("|S|"), QStringLiteral("Phase, deg"), QStringLiteral("Absorbed power, %")});
    m_view->setCurrentIndex(std::clamp(view, 0, int(REFERENCE_VIEW_ABSORBED)));
    controls()->addWidget(label("File:"));
    controls()->addWidget(m_file, 1);
    controls()->addWidget(m_view);

    QHBoxLayout *row = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_width = spin("width", 1e6);
    m_width->setToolTip(QStringLiteral("0 - TEM wave, no cutoff"));
    m_before = spin("before", 1e7);
    m_after = spin("after", 1e7);
    row->addWidget(label("Guide width, mm:"));
    row->addWidget(m_width);
    row->addWidget(label("before the layers, mm:"));
    row->addWidget(m_before);
    row->addWidget(label("after them, mm:"));
    row->addWidget(m_after);
    row->addStretch(1);

    QHBoxLayout *second = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    second->addWidget(label("Layers from input 1 to input 2:"));
    second->addStretch(1);
    second->addWidget(button("fromTask", "Take from the task", [this]() {
        takeFromTask();
        rebuild(true);
    }));
    second->addWidget(button("addLayer", "Add a layer", [this]() {
        Layer l;
        l.thickness = 10;
        l.eps = 2;
        m_slab.layers.insert(m_slab.layers.begin() + (m_layers->currentRow() + 1), l);
        m_edited = true;
        showSlab();
        rebuild(true);
    }));
    second->addWidget(button("removeLayer", "Remove the layer", [this]() {
        const int r = m_layers->currentRow();
        if (r < 0 || r >= int(m_slab.layers.size()))
            return;
        m_slab.layers.erase(m_slab.layers.begin() + r);
        m_edited = true;
        showSlab();
        rebuild(true);
    }));

    QHBoxLayout *third = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_layers = createTable(3, this);
    m_layers->setObjectName(QStringLiteral("layers"));
    m_layers->setItemDelegate(new tmcui::NumberDelegate(m_layers));
    m_layers->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::AnyKeyPressed | QAbstractItemView::EditKeyPressed);
    third->addWidget(m_layers);
    m_table = addTable(3);
    m_table->setObjectName(QStringLiteral("deviation"));

    connect(m_layers, &QTableWidget::cellChanged, this, [this]() {
        readSlab();
        showSlab();
        rebuild(true);
    });
    connect(m_file, &QComboBox::currentIndexChanged, this, [this]() {
        if (!m_edited)
            takeFromTask();
        rebuild(false);
    });
    connect(m_view, &QComboBox::currentIndexChanged, this, [this, save](int v) {
        rebuild(false);
        if (save)
            save(v);
    });
    resize(900, 760);
    reload();
    follow(stamp, [this]() { reload(); });
}

void ReferenceWindow::reload()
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
    if (!m_edited)
        takeFromTask();
    else
        showSlab();     // заголовки — на новом языке
    rebuild(true);
}

void ReferenceWindow::takeFromTask()
{
    m_edited = false;
    m_slab = tmcslab::Slab();
    m_taskNote.clear();
    const int k = m_file->currentIndex();
    if (k >= 0) {
        const NetworkFile &f = m_files[size_t(k)];
        const TaskFile t = taskOf(f.path);
        if (t.path.isEmpty()) {
            m_taskNote = text2("Задание .tpl рядом с файлом не найдено: введите слои сами.", "No .tpl task was found next to the file: enter the layers yourself.");
        } else {
            const SlabTask s = slabFromTask(t.project, t.variant, f.freq.empty() ? 0 : f.freq[f.freq.size() / 2]);
            const QString name = QFileInfo(t.path).fileName();
            if (s.error.isEmpty()) {
                m_slab = s.slab;
                m_taskNote = text2("Слои взяты из задания %1.", "The layers come from the task %1.").arg(name)
                             + (s.note.isEmpty() ? QString() : QLatin1Char(' ') + s.note);
            } else {
                m_taskNote = text2("Для задания %1 точного решения нет: %2. Слои можно ввести самому.",
                                   "There is no exact solution for the task %1: %2. You can enter layers yourself.").arg(name, s.error);
            }
        }
    }
    showSlab();
}

void ReferenceWindow::showSlab()
{
    const QSignalBlocker a(m_width), b(m_before), c(m_after);
    m_width->setValue(m_slab.width);
    m_before->setValue(m_slab.before);
    m_after->setValue(m_slab.after);
    QList<QStringList> rows;
    for (Layer &l : m_slab.layers) {
        QStringList r;
        for (int i = 0; i < 7; ++i)
            r << QString::number(*cell(l, i), 'g', 7);
        rows << r;
    }
    fillTable(m_layers, {text2("Толщина, мм", "Thickness, mm"), QStringLiteral("eps"), QStringLiteral("tg δ"), text2("σ, См/м", "σ, S/m"),
                         text2("N, м⁻³", "N, m⁻³"), text2("ν, 1/с", "ν, 1/s"), text2("B, Тл", "B, T")}, rows);
}

void ReferenceWindow::readSlab()
{
    m_edited = true;
    m_slab.width = m_width->value();
    m_slab.before = m_before->value();
    m_slab.after = m_after->value();
    for (int r = 0; r < m_layers->rowCount() && r < int(m_slab.layers.size()); ++r)
        for (int c = 0; c < m_layers->columnCount(); ++c) {
            const QTableWidgetItem *i = m_layers->item(r, c);
            double v = 0;
            const bool ok = i && tmcui::readNumber(i->text(), &v);
            // Отрицательными бывают только eps и B.
            if (ok && (v >= 0 || c == 1 || c == 6))
                *cell(m_slab.layers[size_t(r)], c) = v;
        }
}

void ReferenceWindow::rebuild(bool keepZoom)
{
    const int k = m_file->currentIndex(), view = m_view->currentIndex();
    const auto nothing = [this](const QString &why) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(why);
    };
    if (k < 0)
        return nothing(text2("В документе нет файла .s программ PlanarRT с данными.", "The document has no .s file of the PlanarRT programs with data."));
    const NetworkFile &f = m_files[size_t(k)];
    if (f.ports.size() != 2)
        return nothing(text2("Точное решение — для двух входов с одной волной.", "The exact solution is for two ports with one mode."));
    // Возбуждённый вход: первый, если он считался.
    const auto element = [&f](size_t i, int to, int from) { return f.s[i][size_t(2 * to + from)]; };
    int from = -1;
    for (int c = 1; c >= 0; --c)
        for (size_t i = 0; i < f.freq.size(); ++i)
            if (finite(element(i, c, c)))
                from = c;
    if (from < 0)
        return nothing(text2("В файле нет рассчитанных частот.", "The file has no calculated frequencies."));
    tmcslab::Slab slab = m_slab;
    if (from == 1) {    // волна идёт со стороны входа 2
        std::reverse(slab.layers.begin(), slab.layers.end());
        std::swap(slab.before, slab.after);
    }

    const auto shown = [view](Complex s) {
        const double m = std::abs(s);
        return view == REFERENCE_VIEW_DB ? (m > 0 ? std::max(-120.0, 20 * std::log10(m)) : NAN) : view == REFERENCE_VIEW_PHASE ? std::arg(s) * kDegrees : m;
    };
    const QString names[2] = {QStringLiteral("S%1%1").arg(from + 1), QStringLiteral("S%1%2").arg(2 - from).arg(from + 1)};
    const QString exact = text2("точно", "exact"), kernel = text2("ядро", "kernel");
    QList<PlotSeries> series;
    QList<QStringList> rows;
    const double lo = f.freq.front(), hi = f.freq.back();
    const auto add = [&](const QString &name, int color, bool dash, auto value, bool dense) {
        PlotSeries s;
        s.name = name;
        s.color = seriesColor(color);
        s.dash = dash;
        s.dots = !dash && f.freq.size() < 60;
        s.jump = view == REFERENCE_VIEW_PHASE ? 180 : 0;
        const size_t n = dense && hi > lo ? size_t(kPoints) : f.freq.size();
        for (size_t i = 0; i < n; ++i) {
            s.x.push_back(dense && hi > lo ? lo + (hi - lo) * double(i) / double(n - 1) : f.freq[i]);
            s.y.push_back(value(i, s.x.back()));
        }
        series << s;
    };
    if (view == REFERENCE_VIEW_ABSORBED) {
        add(kernel, 0, false, [&](size_t i, double) { return 100 * (1 - std::norm(element(i, from, from)) - std::norm(element(i, 1 - from, from))); }, false);
        add(exact, 1, true, [&](size_t, double x) { return 100 * tmcslab::slabResponse(slab, x).absorbed(); }, true);
    }
    for (int e = 0; e < 2; ++e) {
        const int to = e ? 1 - from : from;
        const auto truth = [&slab, e](double x) {
            const Response r = tmcslab::slabResponse(slab, x);
            return e ? r.s21 : r.s11;
        };
        if (view != REFERENCE_VIEW_ABSORBED) {
            add(names[e] + QStringLiteral(", ") + kernel, 2 * e, false, [&](size_t i, double) { return shown(element(i, to, from)); }, false);
            add(names[e] + QStringLiteral(", ") + exact, 2 * e + 1, true, [&](size_t, double x) { return shown(truth(x)); }, true);
        }
        double worst = 0, where = 0, sum = 0, whole = 0;
        int count = 0;
        for (size_t i = 0; i < f.freq.size(); ++i) {
            const Complex s = element(i, to, from), t = truth(f.freq[i]);
            if (!finite(s) || !finite(t))
                continue;
            const double d = std::fabs(std::abs(s) - std::abs(t));
            if (d >= worst) {
                worst = d;
                where = f.freq[i];
            }
            sum += d * d;
            whole = std::max(whole, std::abs(s - t));
            ++count;
        }
        rows << (count ? QStringList{names[e], numberText(worst, 3), numberText(where, 5), numberText(std::sqrt(sum / count), 3), numberText(whole, 3),
                                     QString::number(count)}
                       : QStringList{names[e]});
    }
    plot()->setAxisNames(text2("Частота, ГГц", "Frequency, GHz"),
                         view == REFERENCE_VIEW_DB ? text2("|S|, дБ", "|S|, dB")
                         : view == REFERENCE_VIEW_PHASE ? text2("Фаза, град", "Phase, deg")
                         : view == REFERENCE_VIEW_ABSORBED ? text2("Поглощено, %", "Absorbed, %") : QStringLiteral("|S|"));
    plot()->setSeries(series, keepZoom);
    fillTable(m_table, {text2("Элемент", "Element"), text2("Наибольшее отличие |S|", "Largest |S| difference"), text2("на частоте, ГГц", "at, GHz"),
                        text2("Среднеквадратичное", "RMS"), text2("Наибольшее отличие с фазой", "Largest difference with phase"), text2("Частот", "Frequencies")}, rows);

    QString note = m_edited ? text2("Слои введены вручную.", "The layers were entered by hand.") : m_taskNote;
    if (!tmcslab::slabExact(slab))
        note += text2(" ВНИМАНИЕ: при поле B в волноводе решение приближённое — волна H10 связана там с другими.",
                      " WARNING: with a field B in a waveguide the solution is approximate, because the H10 wave is coupled to others there.");
    if (slab.width > 0 && lo < tmcslab::kC / (2 * slab.width))
        note += text2(" Ниже %1 ГГц волна по тракту не идёт, точной кривой там нет.", " Below %1 GHz the wave does not propagate and there is no exact curve.")
                    .arg(numberText(tmcslab::kC / (2 * slab.width), 4));
    setNote(note);
}
