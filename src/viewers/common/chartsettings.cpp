// Окно «Настройки графика» — описание в chartsettings.h.
/// @file chartsettings.cpp
/// @brief Реализация `chartsettings.h`.
#include "chartsettings.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include "colorpicker.h"
#include "curvewindow.h"
#include "fullscreen.h"
#include "i18n/tmci18n.h"
#include "theme.h"

namespace {

QIcon swatch(const QColor &c)
{
    QPixmap p(26, 14);
    p.fill(c);
    QPainter q(&p);
    q.setPen(theme::textDim());
    q.drawRect(0, 0, p.width() - 1, p.height() - 1);
    return QIcon(p);
}

} // namespace

ChartSettings::ChartSettings(ChartWidget *chart)
    : QDialog(chart->window()), m_chart(chart)
{
    setObjectName(QStringLiteral("chartSettingsWindow"));
    setWindowTitle(tmci18n::tr("Настройки графика", "Chart settings"));
    setAttribute(Qt::WA_DeleteOnClose);
    connect(chart, &QObject::destroyed, this, &QObject::deleteLater);

    QVBoxLayout *all = new QVBoxLayout(this);
    if (chart->hasAxes())
        all->addWidget(axesGroup());
    all->addWidget(colorsGroup());
    if (!chart->curveNames().isEmpty())
        all->addWidget(curvesGroup(), 1);
    if (chart->hasMarkers())
        all->addWidget(markersGroup(), 1);
    QHBoxLayout *bottom = new QHBoxLayout;
    bottom->addStretch(1);
    QPushButton *close = new QPushButton(tmci18n::tr("Закрыть", "Close"), this);
    close->setAutoDefault(false);
    bottom->addWidget(close);
    all->addLayout(bottom);
    connect(close, &QPushButton::clicked, this, &QWidget::close);
    connect(chart, &ChartWidget::optionsChanged, this, &ChartSettings::fill);
    connect(chart, &ChartWidget::optionsChanged, this, &ChartSettings::fillMarkers);
    connect(chart, &ChartWidget::markersChanged, this, &ChartSettings::fillMarkers);
    fill();
    fillMarkers();
}

QWidget *ChartSettings::axesGroup()
{
    QGroupBox *box = new QGroupBox(tmci18n::tr("Оси", "Axes"), this);
    QGridLayout *g = new QGridLayout(box);
    g->setColumnStretch(0, 1);
    g->addWidget(new QLabel(tmci18n::tr("Единицы", "Units"), box), 0, 1);
    g->addWidget(new QLabel(tmci18n::tr("От", "From"), box), 0, 3);
    g->addWidget(new QLabel(tmci18n::tr("До", "To"), box), 0, 4);
    for (int a = 0; a < 2; ++a) {
        AxisRow &r = m_axis[a];
        const QString id = a ? QStringLiteral("y") : QStringLiteral("x");
        r.name = new QLabel(box);
        r.name->setProperty("tmcNoTranslate", true);
        r.unit = new QComboBox(box);
        r.unit->setObjectName(id + QStringLiteral("Unit"));
        r.unit->setMinimumWidth(90);
        r.automatic = new QCheckBox(tmci18n::tr("Пределы сами", "Auto limits"), box);
        r.automatic->setObjectName(id + QStringLiteral("Auto"));
        r.from = new QLineEdit(box);
        r.to = new QLineEdit(box);
        r.from->setObjectName(id + QStringLiteral("From"));
        r.to->setObjectName(id + QStringLiteral("To"));
        r.log = new QCheckBox(tmci18n::tr("Логарифм", "Logarithmic"), box);
        r.log->setObjectName(id + QStringLiteral("Log"));
        r.log->setVisible(m_chart->hasLog());
        g->addWidget(r.name, a + 1, 0);
        g->addWidget(r.unit, a + 1, 1);
        g->addWidget(r.automatic, a + 1, 2);
        g->addWidget(r.from, a + 1, 3);
        g->addWidget(r.to, a + 1, 4);
        g->addWidget(r.log, a + 1, 5);
        const auto axis = ChartWidget::Axis(a);
        connect(r.unit, &QComboBox::activated, this, [this, axis](int i) { m_chart->setUnit(axis, i); });
        connect(r.log, &QCheckBox::clicked, this, [this, axis](bool on) { m_chart->setLog(axis, on); });
        connect(r.automatic, &QCheckBox::clicked, this, [this, axis](bool on) {
            if (on)
                m_chart->clearLimits(axis);
            else
                applyLimits(axis);
        });
        for (QLineEdit *e : {r.from, r.to})
            connect(e, &QLineEdit::editingFinished, this, [this, axis, e]() {
                if (e->isModified())
                    applyLimits(axis);
            });
    }
    return box;
}

QWidget *ChartSettings::colorsGroup()
{
    QGroupBox *box = new QGroupBox(tmci18n::tr("Цвета всех дополнительных окон", "Colours of all chart windows"), this);
    QHBoxLayout *row = new QHBoxLayout(box);
    const auto button = [&](const char *name, const QString &text, QColor ChartLook::*part) {
        QPushButton *b = new QPushButton(text, box);
        b->setObjectName(QLatin1String(name));
        b->setAutoDefault(false);
        m_colors << std::pair(b, part);
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, part]() {
            ChartLook look = chartLook();
            if (tmcPickColor(this, look.*part, &(look.*part)))
                setChartLook(look);
        });
    };
    button("colorBack", tmci18n::tr("Фон", "Background"), &ChartLook::back);
    button("colorGrid", tmci18n::tr("Сетка", "Grid"), &ChartLook::grid);
    button("colorAxes", tmci18n::tr("Оси", "Axes"), &ChartLook::axes);
    button("colorText", tmci18n::tr("Подписи", "Captions"), &ChartLook::text);
    row->addWidget(new QLabel(tmci18n::tr("Толщина кривых:", "Curve width:"), box));
    QDoubleSpinBox *width = new QDoubleSpinBox(box);
    width->setObjectName(QStringLiteral("curveWidth"));
    width->setRange(0.5, 10);
    width->setSingleStep(0.5);
    width->setDecimals(1);
    width->setValue(chartLook().width);
    row->addWidget(width);
    connect(width, &QDoubleSpinBox::valueChanged, this, [](double v) {
        ChartLook look = chartLook();
        look.width = v;
        setChartLook(look);
    });
    row->addStretch(1);
    QPushButton *usual = new QPushButton(tmci18n::tr("Как было", "Default"), box);
    usual->setObjectName(QStringLiteral("colorDefault"));
    usual->setAutoDefault(false);
    row->addWidget(usual);
    connect(usual, &QPushButton::clicked, this, [width]() {
        setChartLook(ChartLook());
        width->setValue(ChartLook().width);
    });
    return box;
}

QWidget *ChartSettings::curvesGroup()
{
    QGroupBox *box = new QGroupBox(tmci18n::tr("Кривые", "Curves"), this);
    QHBoxLayout *row = new QHBoxLayout(box);
    m_curves = new QListWidget(box);
    m_curves->setObjectName(QStringLiteral("curves"));
    m_curves->setProperty("tmcNoTranslate", true);
    m_curves->setIconSize(QSize(26, 14));
    m_curves->setMinimumHeight(90);
    m_curves->setToolTip(tmci18n::tr("Флажок — показывать кривую, двойной щелчок — цвет", "Check box - show the curve, double click - colour"));
    row->addWidget(m_curves, 1);
    QVBoxLayout *side = new QVBoxLayout;
    QPushButton *color = new QPushButton(tmci18n::tr("Цвет…", "Colour..."), box), *own = new QPushButton(tmci18n::tr("Вернуть цвета", "Reset colours"), box);
    color->setObjectName(QStringLiteral("curveColor"));
    own->setObjectName(QStringLiteral("curveReset"));
    for (QPushButton *b : {color, own}) {
        b->setAutoDefault(false);
        side->addWidget(b);
    }
    side->addStretch(1);
    row->addLayout(side);
    const auto pick = [this]() {
        const int i = m_curves->currentRow();
        QColor c;
        if (i >= 0 && tmcPickColor(this, m_chart->shownColor(i), &c))
            m_chart->setCurveColor(i, c);
    };
    connect(color, &QPushButton::clicked, this, pick);
    connect(m_curves, &QListWidget::itemDoubleClicked, this, pick);
    connect(own, &QPushButton::clicked, this, [this]() {
        for (int i = 0; i < m_curves->count(); ++i)
            m_chart->setCurveColor(i, QColor());
    });
    connect(m_curves, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        if (!m_filling)
            m_chart->setCurveHidden(m_curves->row(item), item->checkState() != Qt::Checked);
    });
    return box;
}

QWidget *ChartSettings::markersGroup()
{
    QGroupBox *box = new QGroupBox(tmci18n::tr("Маркеры: Ctrl + щелчок по графику", "Markers: Ctrl + click on the chart"), this);
    QVBoxLayout *all = new QVBoxLayout(box);
    m_markers = createTable(5, box);
    m_markers->setObjectName(QStringLiteral("markers"));
    m_markers->setMaximumHeight(QWIDGETSIZE_MAX);
    all->addWidget(m_markers, 1);
    QHBoxLayout *row = new QHBoxLayout;
    const auto button = [&](const char *name, const QString &text, auto run) {
        QPushButton *b = new QPushButton(text, box);
        b->setObjectName(QLatin1String(name));
        b->setAutoDefault(false);
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, run);
    };
    const auto curve = [this]() { return m_curves ? std::max(0, m_curves->currentRow()) : 0; };
    button("atMaximum", tmci18n::tr("В наибольшее", "At maximum"), [this, curve]() { m_chart->addExtreme(curve(), true); });
    button("atMinimum", tmci18n::tr("В наименьшее", "At minimum"), [this, curve]() { m_chart->addExtreme(curve(), false); });
    button("removeMarker", tmci18n::tr("Убрать выбранный", "Remove selected"), [this]() { m_chart->removeMarker(m_markers->currentRow()); });
    button("removeAll", tmci18n::tr("Убрать все", "Remove all"), [this]() { m_chart->clearMarkers(); });
    row->addStretch(1);
    button("copyMarkers", tmci18n::tr("Копировать таблицу", "Copy table"), [this]() { QGuiApplication::clipboard()->setText(tableAsText(m_markers)); });
    all->addLayout(row);
    connect(m_markers, &QTableWidget::cellClicked, this, [this](int r, int) { m_chart->selectMarker(r); });
    return box;
}

void ChartSettings::applyLimits(int axis)
{
    const AxisRow &r = m_axis[axis];
    const auto a = ChartWidget::Axis(axis);
    const auto number = [](const QLineEdit *e, bool *ok) { return e->text().trimmed().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(ok); };
    bool one = false, two = false;
    const double lo = number(r.from, &one) / m_chart->factor(a), hi = number(r.to, &two) / m_chart->factor(a);
    if (one && two && lo < hi && !(m_chart->log(a) && lo <= 0))
        m_chart->setLimits(a, lo, hi);
    else
        fill();     // вернуть прежние числа
}

void ChartSettings::fill()
{
    if (m_filling)
        return;
    m_filling = true;
    if (m_chart->hasAxes()) {
        for (int k = 0; k < 2; ++k) {
            const auto a = ChartWidget::Axis(k);
            const AxisRow &r = m_axis[k];
            r.name->setText(QStringLiteral("%1:  %2").arg(k ? QLatin1Char('Y') : QLatin1Char('X')).arg(m_chart->axisName(a)));
            r.unit->clear();
            for (const AxisUnit &u : m_chart->units(a))
                r.unit->addItem(u.name.isEmpty() ? QStringLiteral("—") : u.name);
            r.unit->setCurrentIndex(m_chart->unit(a));
            r.unit->setEnabled(r.unit->count() > 1);
            r.automatic->setChecked(!m_chart->hasLimits(a));
            r.log->setChecked(m_chart->log(a));
            const auto [lo, hi] = m_chart->hasLimits(a) ? m_chart->limits(a) : m_chart->visible(a);
            r.from->setText(QString::number(lo * m_chart->factor(a), 'g', 6));
            r.to->setText(QString::number(hi * m_chart->factor(a), 'g', 6));
        }
    }
    for (const auto &[button, part] : m_colors) {
        button->setIcon(swatch(chartLook().*part));
        button->setIconSize(QSize(26, 14));
    }
    if (m_curves) {
        const QStringList names = m_chart->curveNames();
        const int row = std::max(0, m_curves->currentRow());
        m_curves->clear();
        for (int i = 0; i < names.size(); ++i) {
            QListWidgetItem *item = new QListWidgetItem(swatch(m_chart->shownColor(i)), names[i], m_curves);
            item->setCheckState(m_chart->curveHidden(i) ? Qt::Unchecked : Qt::Checked);
        }
        m_curves->setCurrentRow(std::min(row, m_curves->count() - 1));
    }
    m_filling = false;
}

void ChartSettings::fillMarkers()
{
    if (!m_markers)
        return;
    const bool map = m_chart->curveNames().isEmpty();
    QStringList head{QStringLiteral("№"), map ? tmci18n::tr("Значение", "Value") : tmci18n::tr("Кривая", "Curve"), m_chart->axisName(ChartWidget::X),
                     m_chart->axisName(ChartWidget::Y), QStringLiteral("ΔX"), QStringLiteral("ΔY")};
    QList<QStringList> rows;
    const QList<ChartReading> all = m_chart->readings();
    for (int i = 0; i < all.size(); ++i) {
        const ChartReading &r = all[i];
        QStringList row{QString::number(i + 1)};
        if (r.valid) {
            row << (map ? numberText(r.value, 6) : r.curve) << numberText(r.x, 7) << numberText(r.y, 6);
            if (i > 0 && all[0].valid)
                row << numberText(r.x - all[0].x, 6) << numberText(r.y - all[0].y, 6);
        }
        rows << row;
    }
    fillTable(m_markers, head, rows);
    if (m_chart->selectedMarker() >= 0)
        m_markers->selectRow(m_chart->selectedMarker());
}

void ChartSettings::changeEvent(QEvent *e)
{
    QDialog::changeEvent(e);
    if (e->type() == QEvent::LanguageChange) {
        fill();
        fillMarkers();
    }
}

QPushButton *chartSettingsButton(QWidget *parent, std::function<QList<std::pair<QString, ChartWidget *>>()> charts)
{
    QPushButton *b = new QPushButton(tmci18n::tr("Настройки графика…", "Chart settings..."), parent);
    b->setObjectName(QStringLiteral("chartSettings"));
    b->setAutoDefault(false);
    b->setToolTip(tmci18n::tr("Пределы и единицы осей, цвета, кривые, маркеры. То же — правым щелчком по графику",
                              "Axis limits and units, colours, curves, markers. The same menu opens by a right click on the chart"));
    QObject::connect(b, &QPushButton::clicked, parent, [b, charts]() {
        const auto list = charts();
        if (list.size() == 1) {
            list[0].second->openSettings();
            return;
        }
        QMenu *menu = new QMenu(b);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (const auto &[name, chart] : list)
            QObject::connect(menu->addAction(name), &QAction::triggered, chart, [c = chart]() { c->openSettings(); });
        menu->popup(b->mapToGlobal(QPoint(0, 0)) - QPoint(0, menu->sizeHint().height()));
    });
    return b;
}

QPushButton *fullScreenButton(QWidget *parent)
{
    QPushButton *b = new QPushButton(fullScreenIcon(), QString(), parent);
    b->setObjectName(QStringLiteral("fullScreenButton"));
    b->setAutoDefault(false);
    b->setToolTip(tmci18n::tr("График во весь экран (F11)", "Chart in full screen (F11)"));
    QObject::connect(b, &QPushButton::clicked, parent, [parent]() {
        if (FullScreen *f = FullScreen::of(parent->window()))
            f->toggle();
    });
    return b;
}
