// Окно «Диаграмма Смита» — описание в smithwindow.h.
/// @file smithwindow.cpp
/// @brief Окно диаграммы Смита: настройки, маркеры, копирование, печать.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `smithwindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#include "smithwindow.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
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
#include "phasetools.h"

using tmcsmith::Complex;

namespace {

/// @brief Число для таблицы.
/// @param[in] v       значение
/// @param[in] digits  значащих цифр
/// @return Текст; бесконечность — знак бесконечности, нечисло — прочерк.
QString number(double v, int digits)
{
    if (std::isnan(v))
        return QStringLiteral("—");
    if (std::isinf(v))
        return v > 0 ? QStringLiteral("∞") : QStringLiteral("-∞");
    return QString::number(std::fabs(v) < 1e-12 ? 0.0 : v, 'g', digits);
}

/// @brief Комплексное число вида «0.5 + j0.2».
/// @param[in] z  число
/// @return Текст; холостой ход — знак бесконечности.
QString complexText(Complex z)
{
    if (!std::isfinite(z.real()) || !std::isfinite(z.imag()))
        return QStringLiteral("∞");
    return number(z.real(), 4) + (z.imag() < 0 ? QStringLiteral(" - j") : QStringLiteral(" + j")) + number(std::fabs(z.imag()), 4);
}

} // namespace

SmithWindow::SmithWindow(const Source &source, const std::function<size_t()> &stamp, const SmithSettings &settings,
                         const std::function<void(const SmithSettings &)> &save, QWidget *parent)
    : QDialog(parent), m_source(source), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("smithWindow"));
    setWindowTitle(QStringLiteral("Smith chart"));
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
    setAttribute(Qt::WA_DeleteOnClose);

    QVBoxLayout *all = new QVBoxLayout(this);
    QHBoxLayout *top = new QHBoxLayout;
    all->addLayout(top);
    m_grid = new QComboBox(this);
    m_grid->setObjectName(QStringLiteral("grid"));
    m_grid->addItems({QStringLiteral("Impedance grid Z"), QStringLiteral("Admittance grid Y"), QStringLiteral("Both grids Z and Y")});
    m_grid->setCurrentIndex(std::clamp(settings.grid, int(SMITH_GRID_Z), int(SMITH_GRID_ZY)));
    m_vswr = new QDoubleSpinBox(this);
    m_vswr->setObjectName(QStringLiteral("vswr"));
    m_vswr->setRange(1, 100);
    m_vswr->setSingleStep(0.1);
    m_vswr->setSpecialValueText(QStringLiteral("—"));   // КСВ = 1: окружность — точка, то есть её нет
    m_vswr->setValue(settings.vswr);
    m_vswr->setToolTip(QStringLiteral("Circle of constant VSWR; 1 - no circle"));
    m_z0 = new QDoubleSpinBox(this);
    m_z0->setObjectName(QStringLiteral("z0"));
    m_z0->setRange(0, 1e6);
    m_z0->setSpecialValueText(QStringLiteral("—"));   // 0 — не задано
    m_z0->setValue(settings.z0);
    m_z0->setToolTip(QStringLiteral("Wave impedance of the port, the same for all frequencies; needed only to show R and X in ohms. 0 - not set"));
    m_xKernel = new QCheckBox(QStringLiteral("Calculated by PlanarRT_X"), this);
    m_xKernel->setObjectName(QStringLiteral("xKernel"));
    m_xKernel->setToolTip(QStringLiteral("PlanarRT_X writes the reflection of the field H: a metal wall gives +1. The box changes the sign, "
                                         "so that a short circuit is on the left as usual"));
    top->addWidget(m_grid);
    top->addWidget(new QLabel(QStringLiteral("VSWR circle:"), this));
    top->addWidget(m_vswr);
    top->addWidget(new QLabel(QStringLiteral("Z0, ohm:"), this));
    top->addWidget(m_z0);
    top->addWidget(m_xKernel);
    top->addStretch(1);

    m_chart = new SmithWidget(this);
    all->addWidget(m_chart, 1);
    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("markers"));
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    all->addWidget(m_table);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("note"));
    m_note->setWordWrap(true);
    all->addWidget(m_note);
    m_cursor = new QLabel(QStringLiteral("z = —"), this);   // не пустая: высота строки постоянна
    m_cursor->setObjectName(QStringLiteral("cursor"));
    all->addWidget(m_cursor);

    QHBoxLayout *bottom = new QHBoxLayout;
    bottom->addStretch(1);
    QPushButton *clear = new QPushButton(QStringLiteral("Remove markers"), this);
    QPushButton *image = new QPushButton(QStringLiteral("Copy image"), this);
    QPushButton *data = new QPushButton(QStringLiteral("Copy data"), this);
    QPushButton *print = new QPushButton(QStringLiteral("Print..."), this);
    QPushButton *close = new QPushButton(QStringLiteral("Close"), this);
    clear->setObjectName(QStringLiteral("clearMarkers"));
    image->setObjectName(QStringLiteral("copyImage"));
    data->setObjectName(QStringLiteral("copyData"));
    print->setObjectName(QStringLiteral("print"));
    for (QPushButton *b : {clear, image, data, print, close}) {
        b->setAutoDefault(false);
        bottom->addWidget(b);
    }
    all->addLayout(bottom);

    m_chart->setGrid(SmithGrid(m_grid->currentIndex()));
    m_chart->setVswr(m_vswr->value());
    reload();
    // Высота постоянна (три строки, дальше прокрутка): если бы таблица росла с каждым маркером,
    // диаграмма сжималась бы под нажатой кнопкой мыши.
    m_table->setFixedHeight(m_table->horizontalHeader()->sizeHint().height() + 3 * m_table->verticalHeader()->defaultSectionSize()
                            + 2 * m_table->frameWidth());

    connect(m_grid, &QComboBox::currentIndexChanged, this, &SmithWindow::settingsChanged);
    connect(m_vswr, &QDoubleSpinBox::valueChanged, this, &SmithWindow::settingsChanged);
    connect(m_z0, &QDoubleSpinBox::valueChanged, this, &SmithWindow::settingsChanged);
    connect(m_xKernel, &QCheckBox::toggled, this, &SmithWindow::reload);
    connect(m_chart, &SmithWidget::markersChanged, this, &SmithWindow::fillTable);
    connect(m_chart, &SmithWidget::cursorMoved, this, &SmithWindow::showCursor);
    connect(clear, &QPushButton::clicked, m_chart, &SmithWidget::clearMarkers);
    connect(image, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setPixmap(m_chart->grab()); });
    connect(data, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setText(dataAsText()); });
    connect(print, &QPushButton::clicked, this, [this]() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog dialog(&printer, this);
        if (dialog.exec() == QDialog::Accepted)
            printTo(printer);
    });
    connect(close, &QPushButton::clicked, this, &QWidget::close);
    followData(this, stamp, [this]() { reload(); });
}

QString SmithWindow::note() const
{
    return m_note->text();
}

void SmithWindow::settingsChanged()
{
    m_settings.grid = m_grid->currentIndex();
    m_settings.vswr = m_vswr->value();
    m_settings.z0 = m_z0->value();
    m_chart->setGrid(SmithGrid(m_settings.grid));
    m_chart->setVswr(m_settings.vswr);
    fillTable();
    if (m_save)
        m_save(m_settings);
}

void SmithWindow::reload()
{
    SmithData data = m_source();
    const double sign = m_xKernel->isChecked() ? -1 : 1;
    int empty = 0;
    QStringList active, absent;
    QList<SmithCurve> curves;
    for (SmithCurve &c : data.curves) {
        bool above = false;
        int missing = 0;
        for (Complex &g : c.gamma) {
            // Нули на частоте с ошибкой расчёта — не согласование, FLT_MAX — не отражение.
            if (!tmcphase::calculated(g.real(), g.imag())) {
                g = Complex(std::nan(""), 0);
                ++missing;
            }
            g *= sign;
            above = above || std::abs(g) > 1.001;   // запас — погрешность расчёта
        }
        if (missing == int(c.gamma.size())) {
            absent << c.name;
            continue;
        }
        empty += missing;
        if (above)
            active << c.name;
        curves << c;
    }
    m_chart->setCurves(curves);
    fillTable();

    QStringList note;
    if (curves.isEmpty())
        note << tmci18n::tr("Кривых отражения (S11, S22, …) с данными нет.", "There are no reflection curves (S11, S22, ...) with data.");
    else
        note << tmci18n::tr("Щелчок по кривой ставит маркер. Пустой кружок — первая точка, сплошной — последняя.",
                            "Click a curve to place a marker. The hollow dot is the first point, the solid one is the last.");
    if (!data.skipped.isEmpty())
        note << tmci18n::tr("Не показаны, так как это не отражение: ", "Not shown because they are not a reflection: ")
                    + data.skipped.join(QStringLiteral(", ")) + QLatin1Char('.');
    if (!absent.isEmpty())
        note << tmci18n::tr("Не рассчитаны (вход не возбуждался): ", "Not calculated (the port was not excited): ")
                    + absent.join(QStringLiteral(", ")) + QLatin1Char('.');
    if (empty)
        note << tmci18n::tr("Пропущено точек, где S не рассчитан: %1.",
                            "Points skipped because S is not calculated there: %1.").arg(empty);
    if (!active.isEmpty())
        note << tmci18n::tr("Модуль отражения больше 1: ", "The reflection magnitude exceeds 1: ")
                    + active.join(QStringLiteral(", ")) + QLatin1Char('.');
    if (m_xKernel->isChecked())
        note << tmci18n::tr("Знак S изменён: угол отличается от графика фазы на 180°.",
                            "The sign of S is changed: the angle differs from the phase graph by 180°.");
    m_note->setText(note.join(QLatin1Char(' ')));
}

QStringList SmithWindow::headers() const
{
    QStringList h = {QStringLiteral("Curve"), QStringLiteral("f, GHz"), QStringLiteral("|S|"), QStringLiteral("Angle, deg"),
                     QStringLiteral("r"), QStringLiteral("x"), QStringLiteral("VSWR"), QStringLiteral("Return loss, dB")};
    if (m_settings.z0 > 0)
        h << QStringLiteral("R, ohm") << QStringLiteral("X, ohm");
    return h;
}

QStringList SmithWindow::cells(double freq, Complex gamma, int digits) const
{
    const Complex z = tmcsmith::impedance(gamma);
    const double m = std::abs(gamma);
    QStringList out;
    for (const double v : {freq, m, std::arg(gamma) * 180 / 3.14159265358979323846, z.real(), z.imag(), tmcsmith::vswr(m), tmcsmith::returnLoss(m)})
        out << number(v, digits);
    if (m_settings.z0 > 0)
        out << number(z.real() * m_settings.z0, digits) << number(z.imag() * m_settings.z0, digits);
    return out;
}

void SmithWindow::fillTable()
{
    const QList<SmithMarker> &markers = m_chart->markers();
    QStringList head = headers();
    for (QString &h : head)
        h = tmci18n::translate(h);
    m_table->setColumnCount(int(head.size()));
    m_table->setHorizontalHeaderLabels(head);
    m_table->setRowCount(int(markers.size()));
    for (int k = 0; k < markers.size(); ++k) {
        const SmithCurve *c = nullptr;
        const int i = m_chart->pointOf(markers[k], &c);
        QStringList row;
        if (i >= 0)
            row << c->name << cells(c->freq[size_t(i)], c->gamma[size_t(i)], 5);
        for (int j = 0; j < head.size(); ++j)
            m_table->setItem(k, j, new QTableWidgetItem(j < row.size() ? row[j] : QStringLiteral("—")));
    }
    m_table->scrollToBottom();
}

void SmithWindow::showCursor(double re, double im)
{
    const Complex g(re, im);
    const double m = std::abs(g);
    if (m > 1) {
        m_cursor->setText(QStringLiteral("z = —"));
        return;
    }
    const Complex z = tmcsmith::impedance(g);
    QString text = QStringLiteral("z = ") + complexText(z) + QStringLiteral(";  |S| = ") + number(m, 4) + QStringLiteral(";  ")
                   + tmci18n::tr("КСВ", "VSWR") + QStringLiteral(" = ") + number(tmcsmith::vswr(m), 4);
    if (m_settings.z0 > 0)
        text += QStringLiteral(";  Z = ") + complexText(z * m_settings.z0) + tmci18n::tr(" Ом", " ohm");
    m_cursor->setText(text);
}

QString SmithWindow::dataAsText() const
{
    QString out = headers().join(QLatin1Char('\t')) + QLatin1Char('\n');
    for (const SmithCurve &c : m_chart->curves())
        for (size_t i = 0; i < c.gamma.size(); ++i)
            if (std::isfinite(c.gamma[i].real()) && std::isfinite(c.gamma[i].imag()))
                out += c.name + QLatin1Char('\t') + cells(c.freq[i], c.gamma[i], 10).join(QLatin1Char('\t')) + QLatin1Char('\n');
    return out;
}

bool SmithWindow::printTo(QPrinter &printer) const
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
    const int rows = m_table->rowCount(), columns = m_table->columnCount();
    const double tableHeight = rows ? (rows + 1) * line + 8 : 0;
    const QRectF area(page.left(), page.top(), page.width(), page.height() - std::min(tableHeight, 0.5 * page.height()));
    m_chart->paintOnPaper(p, area);

    // Таблица маркеров: ширина столбцов — по содержимому; если не помещается, все сжимаются поровну.
    const auto text = [this](int r, int c) {
        if (r < 0)
            return m_table->horizontalHeaderItem(c)->text();
        return (c == 0 ? QString::number(r + 1) + QStringLiteral(". ") : QString()) + m_table->item(r, c)->text();
    };
    std::vector<double> widths(size_t(columns), 0.0);
    double total = 0;
    for (int c = 0; c < columns; ++c) {
        for (int r = -1; r < rows; ++r)
            widths[size_t(c)] = std::max(widths[size_t(c)], fm.horizontalAdvance(text(r, c)) + 14);
        total += widths[size_t(c)];
    }
    const double squeeze = std::min(1.0, page.width() / std::max(1.0, total));
    p.setFont(f);
    p.setPen(Qt::black);
    for (int r = -1; r < rows && rows; ++r) {
        double x = page.left();
        for (int c = 0; c < columns; ++c) {
            const double w = widths[size_t(c)] * squeeze;
            p.drawText(QRectF(x, area.bottom() + 8 + (r + 1) * line, w - 4, line), Qt::AlignLeft | Qt::AlignVCenter,
                       fm.elidedText(text(r, c), Qt::ElideMiddle, w - 4));
            x += w;
        }
    }
    return p.end();
}
