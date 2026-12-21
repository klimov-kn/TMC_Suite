/// @file autofit.cpp
/// @brief Полосы прокрутки подогнанного графика и флажок подгона.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `autofit.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#fit
#include "autofit.h"

#include <QAbstractScrollArea>
#include <QAction>
#include <QEvent>
#include <QScrollBar>
#include <QTimer>

#include "graphfit.h"

AutoFitScroll::AutoFitScroll(QAbstractScrollArea *area, std::function<QSize()> size, std::function<void()> restore)
    : QObject(area), m_area(area), m_size(std::move(size)), m_restore(std::move(restore))
{
    area->viewport()->installEventFilter(this);
}

QAction *AutoFitScroll::createAction(QObject *owner, bool on, std::function<void(bool)> changed)
{
    g_nTmcAutoFit = on ? 1 : 0;
    QAction *a = new QAction(QStringLiteral("Fit the graph to the window"), owner);
    a->setObjectName(QStringLiteral("actionAutoFit"));
    a->setCheckable(true);
    a->setChecked(on);
    connect(a, &QAction::toggled, owner, [changed](bool checked) {
        g_nTmcAutoFit = checked ? 1 : 0;
        changed(checked);
    });
    return a;
}

bool AutoFitScroll::eventFilter(QObject *, QEvent *event)
{
    if ((event->type() == QEvent::Paint || event->type() == QEvent::Resize) && !m_pending) {
        // Менять полосы внутри рисования нельзя: они меняют размер рисуемой области.
        m_pending = true;
        QTimer::singleShot(0, this, &AutoFitScroll::sync);
    }
    return false;
}

void AutoFitScroll::sync()
{
    m_pending = false;
    if (!g_nTmcAutoFit) {
        if (m_fitted)
            m_restore();
        m_fitted = false;
        return;
    }
    m_fitted = true;
    const QSize need = m_size(), have = m_area->viewport()->size();
    m_area->horizontalScrollBar()->setRange(0, qMax(0, need.width() - have.width()));
    m_area->verticalScrollBar()->setRange(0, qMax(0, need.height() - have.height()));
    m_area->horizontalScrollBar()->setPageStep(have.width());
    m_area->verticalScrollBar()->setPageStep(have.height());
}
