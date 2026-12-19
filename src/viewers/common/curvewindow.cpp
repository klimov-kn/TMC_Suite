// Дополнительные окна вьюверов — описание в curvewindow.h.
/// @file curvewindow.cpp
/// @brief Окно с графиком и окно «Разность фаз двух кривых».
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `curvewindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#windows
#include "curvewindow.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

#include "i18n/tmci18n.h"
#include "phasetools.h"
#include "theme.h"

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

    QHBoxLayout *bottom = new QHBoxLayout;
    QLabel *cursor = new QLabel(this);
    cursor->setObjectName(QStringLiteral("cursor"));
    bottom->addWidget(cursor, 1);
    QPushButton *image = new QPushButton(QStringLiteral("Copy image"), this);
    QPushButton *data = new QPushButton(QStringLiteral("Copy data"), this);
    QPushButton *close = new QPushButton(QStringLiteral("Close"), this);
    image->setObjectName(QStringLiteral("copyImage"));
    data->setObjectName(QStringLiteral("copyData"));
    for (QPushButton *b : {image, data, close}) {
        b->setAutoDefault(false);
        bottom->addWidget(b);
    }
    all->addLayout(bottom);

    connect(m_plot, &PlotWidget::cursorMoved, cursor, [cursor](double x, double y) {
        cursor->setText(QStringLiteral("X = %1;  Y = %2").arg(x, 0, 'g', 7).arg(y, 0, 'g', 6));
    });
    connect(image, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setPixmap(m_plot->grab()); });
    connect(data, &QPushButton::clicked, this, [this]() { QGuiApplication::clipboard()->setText(m_plot->dataAsText()); });
    connect(close, &QPushButton::clicked, this, &QWidget::close);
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
}

PhaseDifferenceWindow::PhaseDifferenceWindow(const Source &source, const std::function<size_t()> &stamp, const QString &xName,
                                             const QString &signNote, QWidget *parent)
    : CurveWindow(QStringLiteral("Phase difference of two curves"), parent), m_source(source), m_signNote(signNote)
{
    setObjectName(QStringLiteral("phaseDifference"));
    plot()->setAxisNames(xName, tmci18n::tr("Разность фаз, град", "Phase difference, deg"));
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
    setNote(any ? m_signNote
                : tmci18n::tr("У кривых нет общего участка с определённой фазой.",
                              "The curves have no common range with a defined phase."));
}
