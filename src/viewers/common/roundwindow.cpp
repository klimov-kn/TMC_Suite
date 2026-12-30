// Окно с круглой диаграммой — описание в roundwindow.h.
/// @file roundwindow.cpp
/// @brief Таблица маркеров, копирование и печать круглой диаграммы.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `roundwindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#round
#include "roundwindow.h"

#include "chartsettings.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "curvewindow.h"
#include "i18n/tmci18n.h"

RoundWindow::RoundWindow(const QString &title, RoundWidget *chart, const QString &cursor, QWidget *parent)
    : QDialog(parent), m_chart(chart)
{
    setWindowTitle(title);
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
    setAttribute(Qt::WA_DeleteOnClose);

    m_all = new QVBoxLayout(this);
    m_controls = new QHBoxLayout;
    m_all->addLayout(m_controls);
    m_all->addWidget(m_chart, 1);
    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("markers"));
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->setColumnCount(1);   // без столбцов высота заголовка неизвестна
    // Высота постоянна (три строки, дальше прокрутка): если бы таблица росла с каждым маркером,
    // диаграмма сжималась бы под нажатой кнопкой мыши.
    m_table->setFixedHeight(m_table->horizontalHeader()->sizeHint().height() + 3 * m_table->verticalHeader()->defaultSectionSize()
                            + 2 * m_table->frameWidth());
    m_all->addWidget(m_table);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("note"));
    m_note->setWordWrap(true);
    m_all->addWidget(m_note);
    m_cursor = new QLabel(cursor, this);   // не пустая: высота строки постоянна
    m_cursor->setObjectName(QStringLiteral("cursor"));
    m_all->addWidget(m_cursor);

    // Тема разрешает кнопкам сжиматься; полоса не уже их надписей — и окно тоже.
    QWidget *strip = new QWidget(this);
    strip->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    QHBoxLayout *bottom = m_buttons = new QHBoxLayout(strip);
    bottom->setContentsMargins(0, 0, 0, 0);
    bottom->addStretch(1);
    QPushButton *clear = new QPushButton(QStringLiteral("Remove markers"), this);
    QPushButton *save = new QPushButton(QStringLiteral("Save image..."), this);
    QPushButton *image = new QPushButton(QStringLiteral("Copy image"), this);
    save->setObjectName(QStringLiteral("saveImageButton"));
    save->setToolTip(QStringLiteral("PNG, JPG, BMP or vector SVG and PDF for papers"));
    QPushButton *data = new QPushButton(QStringLiteral("Copy data"), this);
    QPushButton *print = new QPushButton(QStringLiteral("Print..."), this);
    QPushButton *close = new QPushButton(QStringLiteral("Close"), this);
    clear->setObjectName(QStringLiteral("clearMarkers"));
    image->setObjectName(QStringLiteral("copyImage"));
    data->setObjectName(QStringLiteral("copyData"));
    print->setObjectName(QStringLiteral("print"));
    for (QPushButton *b : {clear, save, image, data, print, close}) {
        b->setAutoDefault(false);
        bottom->addWidget(b);
    }
    m_all->addWidget(strip);
    bottom->insertWidget(1, fullScreenButton(this));
    bottom->insertWidget(2, chartSettingsButton(this, [this]() { return QList<std::pair<QString, ChartWidget *>>{{QString(), shown()}}; }));
    m_roundOnly = {clear, print, m_table};

    connect(m_chart, &RoundWidget::markersChanged, this, [this]() { fillMarkers(); });
    connect(clear, &QPushButton::clicked, m_chart, &RoundWidget::clearMarkers);
    connect(save, &QPushButton::clicked, this, [this]() {
        if (m_document)
            saveImageAs(this, shown()->grab().toImage(), m_document(), shown()->vectorPicture());
        else
            saveChart(shown());
    });
    connect(image, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setPixmap(shown()->grab()); });
    connect(data, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setText(m_plotShown ? m_plot->dataAsText() : dataAsText()); });
    connect(print, &QPushButton::clicked, this, [this]() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog dialog(&printer, this);
        if (dialog.exec() == QDialog::Accepted)
            printTo(printer);
    });
    connect(close, &QPushButton::clicked, this, &QWidget::close);
}

ChartWidget *RoundWindow::shown() const
{
    return m_plotShown ? static_cast<ChartWidget *>(m_plot) : m_chart;
}

QWidget *RoundWindow::addControlsRow()
{
    QWidget *row = new QWidget(this);
    (new QHBoxLayout(row))->setContentsMargins(0, 0, 0, 0);
    m_all->insertWidget(m_all->indexOf(m_chart), row);
    return row;
}

void RoundWindow::addPlot(PlotWidget *plot)
{
    m_plot = plot;
    plot->hide();
    m_all->insertWidget(m_all->indexOf(m_chart) + 1, plot, 1);
}

void RoundWindow::showPlot(bool on)
{
    m_plotShown = on;
    m_plot->setVisible(on);
    m_chart->setVisible(!on);
    for (QWidget *w : m_roundOnly)
        w->setVisible(!on);
}

void RoundWindow::addTable(QTableWidget *table)
{
    m_extra = table;
    m_all->insertWidget(m_all->indexOf(m_table), table);
}

QString RoundWindow::note() const
{
    return m_note->text();
}

void RoundWindow::setNote(const QString &text)
{
    m_note->setText(text);
}

void RoundWindow::setCursorText(const QString &text)
{
    m_cursor->setText(text);
}

void RoundWindow::fillMarkers()
{
    const QList<RoundMarker> &markers = m_chart->markers();
    QStringList head = headers();
    for (QString &h : head)
        h = tmci18n::translate(h);
    m_table->setColumnCount(int(head.size()));
    m_table->setHorizontalHeaderLabels(head);
    m_table->setRowCount(int(markers.size()));
    for (int k = 0; k < markers.size(); ++k) {
        const RoundCurve *c = nullptr;
        const int i = m_chart->pointOf(markers[k], &c);
        QStringList row;
        if (i >= 0)
            row << c->name << cells(*c, i, 5);
        for (int j = 0; j < head.size(); ++j)
            m_table->setItem(k, j, new QTableWidgetItem(j < row.size() ? row[j] : QStringLiteral("—")));
    }
    m_table->scrollToBottom();
}

QString RoundWindow::dataAsText() const
{
    QString out = headers().join(QLatin1Char('\t')) + QLatin1Char('\n');
    for (const RoundCurve &c : m_chart->curves())
        for (size_t i = 0; i < c.point.size(); ++i)
            if (std::isfinite(c.point[i].real()) && std::isfinite(c.point[i].imag()))
                out += c.name + QLatin1Char('\t') + cells(c, int(i), 10).join(QLatin1Char('\t')) + QLatin1Char('\n');
    return out;
}

bool RoundWindow::printTo(QPrinter &printer) const
{
    QPainter p;
    if (!p.begin(&printer))
        return false;
    // Единица рисования — 1/96 дюйма при любом разрешении принтера.
    const double k = printer.resolution() / 96.0;
    p.scale(k, k);
    // У принтеров без полей (печать в PDF) текст встал бы вплотную к краю: отступ 6 мм свой.
    const QRectF page = QRectF(0, 0, printer.width() / k, printer.height() / k).adjusted(24, 24, -24, -24);
    QFont f = font();
    f.setPixelSize(11);
    const QFontMetricsF fm(f);
    const double line = 1.4 * fm.height();
    double tableHeight = 0;
    for (const QTableWidget *t : {m_extra, m_table})
        if (t && t->rowCount())
            tableHeight += (t->rowCount() + 1) * line + 8;
    const QRectF area(page.left(), page.top(), page.width(), page.height() - std::min(tableHeight, 0.5 * page.height()));
    m_chart->paintOnPaper(p, area);

    p.setFont(f);
    p.setPen(Qt::black);
    double y = area.bottom() + 8;
    for (const QTableWidget *t : {m_extra, m_table}) {
        if (!t || !t->rowCount())
            continue;
        // Ширина столбцов — по содержимому; если не помещается, все сжимаются поровну.
        const int rows = t->rowCount(), columns = t->columnCount();
        const auto text = [this, t](int r, int c) {
            if (r < 0)
                return t->horizontalHeaderItem(c)->text();
            return (t == m_table && c == 0 ? QString::number(r + 1) + QStringLiteral(". ") : QString()) + t->item(r, c)->text();
        };
        std::vector<double> widths(size_t(columns), 0.0);
        double total = 0;
        for (int c = 0; c < columns; ++c) {
            for (int r = -1; r < rows; ++r)
                widths[size_t(c)] = std::max(widths[size_t(c)], fm.horizontalAdvance(text(r, c)) + 14);
            total += widths[size_t(c)];
        }
        const double squeeze = std::min(1.0, page.width() / std::max(1.0, total));
        for (int r = -1; r < rows; ++r) {
            if (y + line > page.bottom() + 0.5) {   // место отведено впритык: доли точки — не повод для нового листа
                printer.newPage();
                y = page.top();
            }
            double x = page.left();
            for (int c = 0; c < columns; ++c) {
                const double w = widths[size_t(c)] * squeeze;
                p.drawText(QRectF(x, y, w - 4, line), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(text(r, c), Qt::ElideMiddle, w - 4));
                x += w;
            }
            y += line;
        }
        y += 8;
    }
    return p.end();
}
