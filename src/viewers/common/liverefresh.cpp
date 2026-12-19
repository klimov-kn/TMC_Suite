// Обновление графиков по ходу расчёта — описание в liverefresh.h.
/// @file liverefresh.cpp
/// @brief Таймер слежения за расчётом.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `liverefresh.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#live
#include "liverefresh.h"

#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QMenu>
#include <QTimer>

LiveRefresh::LiveRefresh(QMenu *menu, bool on, std::function<void()> refresh, std::function<void(bool)> save, QObject *parent)
    : QObject(parent), m_refresh(std::move(refresh))
{
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &LiveRefresh::tick);

    m_action = menu->addAction(QStringLiteral("Follow the calculation (refresh every second)"));
    m_action->setObjectName(QStringLiteral("actionLiveRefresh"));
    m_action->setCheckable(true);
    m_action->setChecked(on);
    connect(m_action, &QAction::toggled, this, [this, save](bool checked) {
        save(checked);
        if (checked)
            m_timer->start(0);
        else
            m_timer->stop();
    });
    if (on)
        m_timer->start(pauseAfter(0));
}

int LiveRefresh::pauseAfter(qint64 spentMs)
{
    return int(qBound(qint64(1000), 10 * spentMs, qint64(10000)));
}

void LiveRefresh::tick()
{
    QElapsedTimer clock;
    clock.start();
    // Перечитывание под открытым окном параметров или во время растягивания рамки сбило бы человека.
    if (QApplication::mouseButtons() == Qt::NoButton && !QApplication::activeModalWidget())
        m_refresh();
    if (m_action->isChecked())
        m_timer->start(pauseAfter(clock.elapsed()));
}
