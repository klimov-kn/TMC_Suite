/// @file welcomepanel.cpp
/// @brief Реализация начального экрана.
#include "welcomepanel.h"

#include "i18n/tmci18n.h"
#include "recentpanel.h"
#include "theme.h"
#include "skin/tmcskin.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace {
constexpr int kMostWidth = 900;     // шире строки списка читать неудобно
constexpr int kMargin = 24;
}

WelcomePanel::WelcomePanel(QMdiArea *area, std::function<void()> browse)
    : QWidget(area), m_area(area)
{
    setObjectName(QStringLiteral("welcomePanel"));
    area->setBackground(theme::bg());     // иначе область серая, не в тон окну
    QVBoxLayout *all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(14);
    QHBoxLayout *top = new QHBoxLayout;
    m_open = new QPushButton(this);
    m_open->setObjectName(QStringLiteral("welcomeOpen"));
    m_open->setMinimumHeight(34);
    m_open->setProperty("tmcNoTranslate", true);
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("welcomeHint"));
    m_hint->setProperty("tmcNoTranslate", true);
    top->addWidget(m_open);
    top->addSpacing(10);
    top->addWidget(m_hint, 1);
    all->addLayout(top);
    m_list = new RecentPanel(this);
    all->addWidget(m_list);
    all->addStretch(1);

    // Открытие документа меняет окна программы: сначала закончить обработку щелчка.
    connect(m_open, &QPushButton::clicked, this, [this, browse = std::move(browse)]() { QTimer::singleShot(0, this, browse); });
    connect(m_list, &RecentPanel::openRequested, this, [this](const QString &path) {
        QTimer::singleShot(0, this, [this, path]() { emit openRequested(path); });
    });
    connect(m_list, &RecentPanel::removeRequested, this, &WelcomePanel::removeRequested);
    connect(m_list, &RecentPanel::clearRequested, this, &WelcomePanel::clearRequested);
    // Закрытое окно документа не удаляется, а прячется: каждое слышно через свой фильтр.
    connect(m_area, &QMdiArea::subWindowActivated, this, [this](QMdiSubWindow *w) {
        if (w)
            w->installEventFilter(this);
        refresh();
    });
    connect(tmcskin::notifier(), &tmcskin::Notifier::changed, this, [this] { m_area->setBackground(theme::bg()); });
    m_area->installEventFilter(this);
    retranslate();
    refresh();
}

void WelcomePanel::setFiles(const QStringList &files)
{
    m_list->setFiles(files);
    refresh();
}

void WelcomePanel::retranslate()
{
    m_open->setText(tmci18n::tr("Открыть файл…", "Open a file…"));
    m_hint->setText(tmci18n::tr("или перетащите его в это окно", "or drop it into this window"));
}

void WelcomePanel::refresh()
{
    for (const QMdiSubWindow *w : m_area->subWindowList())
        if (!w->isHidden()) {
            hide();
            return;
        }
    const int width = qMin(m_area->width() - 2 * kMargin, kMostWidth);
    const int height = qMin(m_area->height() - 2 * kMargin, sizeHint().height());
    // В сжатом окне места для списка нет.
    if (width < 260 || height < 90) {
        hide();
        return;
    }
    setGeometry((m_area->width() - width) / 2, qMax(kMargin, (m_area->height() - height) / 3), width, height);
    show();
    raise();
}

bool WelcomePanel::event(QEvent *e)
{
    if (e->type() == QEvent::Show) {
        window()->removeEventFilter(this);      // смену языка сообщают окну
        window()->installEventFilter(this);
        retranslate();
    }
    return QWidget::event(e);
}

bool WelcomePanel::eventFilter(QObject *watched, QEvent *e)
{
    switch (e->type()) {
    case QEvent::Resize:
        if (watched == m_area)
            refresh();
        break;
    case QEvent::LanguageChange:
        if (watched == window())
            retranslate();
        break;
    case QEvent::Hide:
    case QEvent::Show:
        // Состояние окна меняется после события.
        QTimer::singleShot(0, this, &WelcomePanel::refresh);
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, e);
}
