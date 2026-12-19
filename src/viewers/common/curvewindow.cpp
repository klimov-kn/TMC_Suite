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

PhaseDifferenceWindow::PhaseDifferenceWindow(const std::vector<PhaseCurve> &curves, const QString &xName,
                                             const QString &signNote, QWidget *parent)
    : CurveWindow(QStringLiteral("Phase difference of two curves"), parent), m_curves(curves), m_signNote(signNote)
{
    setObjectName(QStringLiteral("phaseDifference"));
    plot()->setAxisNames(xName, tmci18n::tr("Разность фаз, град", "Phase difference, deg"));
    m_a = new QComboBox(this);
    m_b = new QComboBox(this);
    m_a->setObjectName(QStringLiteral("curveA"));
    m_b->setObjectName(QStringLiteral("curveB"));
    for (const PhaseCurve &c : m_curves) {
        m_a->addItem(c.name);
        m_b->addItem(c.name);
    }
    m_b->setCurrentIndex(m_curves.size() > 1 ? 1 : 0);
    m_continuous = new QCheckBox(QStringLiteral("Continuous"), this);
    m_continuous->setObjectName(QStringLiteral("continuous"));
    controls()->addWidget(new QLabel(QStringLiteral("A:"), this));
    controls()->addWidget(m_a, 1);
    controls()->addWidget(new QLabel(QStringLiteral("B:"), this));
    controls()->addWidget(m_b, 1);
    controls()->addWidget(m_continuous);
    connect(m_a, &QComboBox::currentIndexChanged, this, &PhaseDifferenceWindow::rebuild);
    connect(m_b, &QComboBox::currentIndexChanged, this, &PhaseDifferenceWindow::rebuild);
    connect(m_continuous, &QCheckBox::toggled, this, &PhaseDifferenceWindow::rebuild);
    rebuild();
}

void PhaseDifferenceWindow::rebuild()
{
    const int ia = m_a->currentIndex(), ib = m_b->currentIndex();
    if (ia < 0 || ib < 0)
        return;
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
    plot()->setSeries({s});
    setNote(any ? m_signNote
                : tmci18n::tr("У кривых нет общего участка с определённой фазой.",
                              "The curves have no common range with a defined phase."));
}
