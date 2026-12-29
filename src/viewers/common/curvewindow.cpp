// Дополнительные окна вьюверов — описание в curvewindow.h.
/// @file curvewindow.cpp
/// @brief Окно с графиком и окно «Разность фаз двух кривых».
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `curvewindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#windows
#include "curvewindow.h"

#include "chartsettings.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

#include "i18n/tmci18n.h"
#include "mapwidget.h"
#include "phasetools.h"
#include "theme.h"
#include "skin/tmcskin.h"

QString numberText(double v, int digits)
{
    if (std::isnan(v))
        return QStringLiteral("—");
    if (std::isinf(v))
        return v > 0 ? QStringLiteral("∞") : QStringLiteral("-∞");
    return QString::number(std::fabs(v) < 1e-12 ? 0.0 : v, 'g', digits);
}

void fillTable(QTableWidget *table, const QStringList &headers, const QList<QStringList> &rows)
{
    table->setVisible(!headers.isEmpty());   // без столбцов — пустая рамка на пол-окна
    const QSignalBlocker quiet(table);
    if (table->columnCount() != headers.size())
        table->setCurrentItem(nullptr);   // другая таблица — прежний выбор не имеет смысла
    table->setColumnCount(int(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setRowCount(int(rows.size()));
    for (int r = 0; r < rows.size(); ++r)
        for (int c = 0; c < headers.size(); ++c)
            table->setItem(r, c, new QTableWidgetItem(c < rows[r].size() ? rows[r][c] : QStringLiteral("—")));
}

QColor distinctColor(const QList<QColor> &used)
{
    const auto distance = [](const QColor &a, const QColor &b) {
        return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
    };
    QColor best;
    int most = -1;
    for (const QColor &c : {theme::warn(), theme::accent(), theme::text(), tmcskin::color(0xe06cc8)}) {
        int nearest = 3 * 255;
        for (const QColor &u : used)
            nearest = std::min(nearest, distance(c, u));
        if (nearest > most) {
            most = nearest;
            best = c;
        }
    }
    return best;
}

QTableWidget *createTable(int rows, QWidget *parent)
{
    QTableWidget *t = new QTableWidget(parent);
    t->setObjectName(QStringLiteral("table"));
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setHighlightSections(false);
    // Стиль Windows 11 рисует у выбранных ячеек полоску поверх первой буквы.
    t->setStyleSheet(QStringLiteral("QTableWidget::item { padding: 0 5px; } QTableWidget::item:selected { background: %1; color: %2; }")
                         .arg(theme::line().name(), theme::text().name()));
    t->setColumnCount(1);   // без столбцов высота заголовка неизвестна
    t->setFixedHeight(t->horizontalHeader()->sizeHint().height() + rows * t->verticalHeader()->defaultSectionSize() + 2 * t->frameWidth());
    return t;
}

QColor seriesColor(int i)
{
    const QColor c[] = {tmcskin::color(0x34e3c4), tmcskin::color(0xe3b341), tmcskin::color(0x6ca8ff), tmcskin::color(0xe06cc8),
                               tmcskin::color(0xff7a59), tmcskin::color(0x9be35c), tmcskin::color(0xb39dff), tmcskin::color(0xe7eef7)};
    return c[i % 8];
}

QString tableAsText(const QTableWidget *table)
{
    QString out;
    for (int r = -1; r < table->rowCount(); ++r) {
        for (int c = 0; c < table->columnCount(); ++c) {
            const QTableWidgetItem *cell = r < 0 ? table->horizontalHeaderItem(c) : table->item(r, c);
            out += (c ? QStringLiteral("\t") : QString()) + (cell ? cell->text() : QString());
        }
        out += QLatin1Char('\n');
    }
    return out;
}

CurveWindow::CurveWindow(const QString &title, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(title);
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
    setAttribute(Qt::WA_DeleteOnClose);

    QVBoxLayout *all = new QVBoxLayout(this);
    m_controls = new QHBoxLayout;
    all->addLayout(m_controls);
    m_plot = new PlotWidget(this);
    m_plot->setSmallestSpanY(1e-6);   // углы в градусах: меньше — шум округления
    all->addWidget(m_plot, 1);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("note"));
    m_note->setWordWrap(true);
    m_note->hide();
    all->addWidget(m_note);

    QHBoxLayout *bottom = m_buttons = new QHBoxLayout;
    QLabel *cursor = m_cursor = new QLabel(this);
    cursor->setObjectName(QStringLiteral("cursor"));
    bottom->addWidget(cursor, 1);
    m_charts << std::pair([this]() { return m_plot->axisName(ChartWidget::X); }, static_cast<ChartWidget *>(m_plot));
    bottom->addWidget(fullScreenButton(this));
    bottom->addWidget(chartSettingsButton(this, [this]() {
        QList<std::pair<QString, ChartWidget *>> list;
        for (const auto &[name, chart] : m_charts)
            if (chart->isVisibleTo(this))
                list << std::pair(name(), chart);
        return list;
    }));
    QPushButton *save = new QPushButton(QStringLiteral("Save image..."), this);
    QPushButton *image = new QPushButton(QStringLiteral("Copy image"), this);
    save->setObjectName(QStringLiteral("saveImageButton"));
    save->setToolTip(QStringLiteral("PNG, JPG, BMP or vector SVG and PDF for papers"));
    QPushButton *data = new QPushButton(QStringLiteral("Copy data"), this);
    QPushButton *close = new QPushButton(QStringLiteral("Close"), this);
    image->setObjectName(QStringLiteral("copyImage"));
    data->setObjectName(QStringLiteral("copyData"));
    for (QPushButton *b : {save, image, data, close}) {
        b->setAutoDefault(false);
        bottom->addWidget(b);
    }
    all->addLayout(bottom);

    connect(m_plot, &PlotWidget::cursorMoved, cursor, [this, cursor](double x, double y) {
        cursor->setText(m_plot->cursorText(x, y));
    });
    connect(save, &QPushButton::clicked, this, [this]() { saveChart(shown()); });
    connect(image, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setPixmap(shown()->grab()); });
    connect(data, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setText(m_map && shown() == m_map ? m_map->dataAsText() : m_plot->dataAsText()); });
    connect(close, &QPushButton::clicked, this, &QWidget::close);
}

MapWidget *CurveWindow::addMap()
{
    m_map = new MapWidget(this);
    QVBoxLayout *all = static_cast<QVBoxLayout *>(layout());
    all->insertWidget(all->indexOf(m_plot) + 1, m_map, 1);
    m_map->hide();
    m_charts << std::pair([this]() { return m_map->axisName(ChartWidget::Y); }, static_cast<ChartWidget *>(m_map));
    return m_map;
}

void CurveWindow::showMap(bool on)
{
    if (on == (shown() == m_map))
        return;
    m_plot->setVisible(!on);
    m_map->setVisible(on);
    m_cursor->clear();
}

ChartWidget *CurveWindow::shown() const
{
    return m_map && m_map->isVisibleTo(this) ? static_cast<ChartWidget *>(m_map) : m_plot;
}

void CurveWindow::setCursorText(const QString &text)
{
    m_cursor->setText(text);
}

QTableWidget *CurveWindow::addTable(int rows)
{
    QTableWidget *table = createTable(rows, this);
    QVBoxLayout *all = static_cast<QVBoxLayout *>(layout());
    all->insertWidget(all->indexOf(m_note), table);
    QPushButton *copy = new QPushButton(QStringLiteral("Copy table"), this);
    copy->setObjectName(QStringLiteral("copyTable"));
    copy->setAutoDefault(false);
    m_buttons->insertWidget(m_buttons->count() - 1, copy);
    connect(copy, &QPushButton::clicked, this, [table]() { QGuiApplication::clipboard()->setText(tableAsText(table)); });
    return table;
}

QCheckBox *createLevelMarksBox(bool on, QWidget *parent)
{
    QCheckBox *box = new QCheckBox(tmci18n::tr("Отметки уровня", "Level marks"), parent);
    box->setObjectName(QStringLiteral("levelMarks"));
    box->setChecked(on);
    box->setToolTip(tmci18n::tr("Линия уровня, границы и ширина на графике. Без флажка график чистый — и на экране, и в сохранённом рисунке; таблица остаётся",
                                "The level line, limits and width on the graph. Without it the graph is clean, on the screen and in the saved image; the table remains"));
    return box;
}

QWidget *CurveWindow::addControlsRow()
{
    QWidget *row = new QWidget(this);
    (new QHBoxLayout(row))->setContentsMargins(0, 0, 0, 0);
    QVBoxLayout *all = static_cast<QVBoxLayout *>(layout());
    all->insertWidget(all->indexOf(m_plot), row);
    return row;
}

void CurveWindow::setNote(const QString &text)
{
    m_note->setText(text);
    m_note->setVisible(!text.isEmpty());
}

QString CurveWindow::note() const
{
    return m_note->text();
}

namespace {

/// Перестраивает окно после смены языка: подписи осей, таблицы и замечания оно составляет само.
class LanguageWatch : public QObject
{
public:
    LanguageWatch(QObject *owner, std::function<void()> refresh) : QObject(owner), m_refresh(std::move(refresh)) {}
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::LanguageChange)
            m_refresh();
        return false;
    }

private:
    std::function<void()> m_refresh;
};

} // namespace

void followData(QObject *owner, std::function<size_t()> stamp, std::function<void()> refresh)
{
    QTimer *timer = new QTimer(owner);
    QObject::connect(timer, &QTimer::timeout, owner, [shown = stamp(), stamp, refresh]() mutable {
        const size_t now = stamp();
        if (now == 0 || now == shown)
            return;
        shown = now;
        refresh();
    });
    timer->start(1000);
    owner->installEventFilter(new LanguageWatch(owner, refresh));
}

PhaseDifferenceWindow::PhaseDifferenceWindow(const Source &source, const std::function<size_t()> &stamp,
                                             const std::function<QString()> &xName, const std::function<QString()> &signNote, QWidget *parent)
    : CurveWindow(QStringLiteral("Phase difference of two curves"), parent), m_source(source), m_signNote(signNote), m_xName(xName)
{
    setObjectName(QStringLiteral("phaseDifference"));
    m_a = new QComboBox(this);
    m_b = new QComboBox(this);
    m_a->setObjectName(QStringLiteral("curveA"));
    m_b->setObjectName(QStringLiteral("curveB"));
    m_continuous = new QCheckBox(QStringLiteral("Continuous"), this);
    m_continuous->setObjectName(QStringLiteral("continuous"));
    controls()->addWidget(new QLabel(QStringLiteral("A:"), this));
    controls()->addWidget(m_a, 1);
    controls()->addWidget(new QLabel(QStringLiteral("B:"), this));
    controls()->addWidget(m_b, 1);
    controls()->addWidget(m_continuous);
    reload();
    connect(m_a, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    connect(m_b, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    connect(m_continuous, &QCheckBox::toggled, this, [this]() { rebuild(false); });
    follow(stamp, [this]() { reload(); });
}

void PhaseDifferenceWindow::reload()
{
    m_curves = m_source();
    const int count = int(m_curves.size());
    int index = 0;   // по умолчанию A — первая кривая, B — вторая
    for (QComboBox *box : {m_a, m_b}) {
        const QSignalBlocker quiet(box);
        const int chosen = box->currentIndex() >= 0 ? box->currentIndex() : index;
        box->clear();
        for (const PhaseCurve &c : m_curves)
            box->addItem(c.name);
        box->setCurrentIndex(qMin(chosen, count - 1));
        ++index;
    }
    rebuild(true);
}

void PhaseDifferenceWindow::rebuild(bool keepZoom)
{
    plot()->setAxisNames(m_xName(), tmci18n::tr("Разность фаз, град", "Phase difference, deg"));
    const int ia = m_a->currentIndex(), ib = m_b->currentIndex();
    if (ia < 0 || ib < 0) {
        plot()->setSeries({});
        setNote(tmci18n::tr("Кривых с данными пока нет.", "There are no curves with data yet."));
        return;
    }
    const PhaseCurve &a = m_curves[size_t(ia)], &b = m_curves[size_t(ib)];
    // Фазы сигналов разных частот расходятся со временем сами по себе: их разность смысла не имеет.
    if (std::fabs(a.freq - b.freq) > 1e-6 * std::max(a.freq, b.freq)) {
        plot()->setSeries({});
        setNote(tmci18n::tr("Частоты кривых различаются: разность фаз не определена.",
                            "The curves have different frequencies: the phase difference is undefined."));
        return;
    }
    PlotSeries s;
    s.name = a.name + QStringLiteral(" - ") + b.name;
    s.color = theme::accent();
    s.x = a.x;
    s.y = tmcphase::difference(a.x, a.phase, b.x, b.phase, 360);
    bool any = false;
    for (const double v : s.y)
        any = any || std::isfinite(v);
    if (m_continuous->isChecked())
        tmcphase::unwrap(s.y, 360);
    else
        s.jump = 180;
    plot()->setSeries({s}, keepZoom);
    setNote(any ? m_signNote()
                : tmci18n::tr("У кривых нет общего участка с определённой фазой.",
                              "The curves have no common range with a defined phase."));
}
