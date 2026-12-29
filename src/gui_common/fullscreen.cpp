// Полный экран — описание в fullscreen.h.
/// @file fullscreen.cpp
/// @brief Скрытие и возврат частей окна, полоска с кнопками, гаснущие сообщения.
///
/// Часть модуля «Общие средства интерфейса». Описание — в `fullscreen.h`.
#include "fullscreen.h"

#include <QAction>
#include <QCursor>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QMainWindow>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QShortcut>
#include <QSplitterHandle>
#include <QStyle>
#include <QToolButton>

#include <utility>

#include "i18n/tmci18n.h"
#include "theme.h"

namespace {

constexpr int kWatch = 150;     ///< шаг слежения за мышью, мс
constexpr int kStill = 18;      ///< шагов без движения, после которых полоска гаснет

QString panelStyle(const char *name, const QColor &line)
{
    return QStringLiteral("QFrame#%1, QLabel#%1 { background: %2; color: %3; border: 1px solid %4; border-radius: 8px; }")
        .arg(QLatin1String(name), theme::surface().name(), theme::text().name(), line.name());
}

} // namespace

FullScreenBar::FullScreenBar(QWidget *window, const QList<QAction *> &actions) : QFrame(window)
{
    setObjectName(QStringLiteral("fullScreenBar"));
    setStyleSheet(panelStyle("fullScreenBar", theme::line()));
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(5, 4, 5, 4);
    row->setSpacing(4);
    for (QAction *a : actions) {
        if (!a) {
            row->addSpacing(8);
            continue;
        }
        auto *b = new QToolButton(this);
        b->setDefaultAction(a);
        b->setFocusPolicy(Qt::NoFocus);
        b->setToolButtonStyle(a->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
        b->setIconSize(QSize(22, 22));
        row->addWidget(b);
    }
    auto *out = new QToolButton(this);
    out->setObjectName(QStringLiteral("leaveFullScreenButton"));
    out->setText(QStringLiteral("✕"));
    out->setToolTip(tmci18n::tr("Выйти из полного экрана (F11 или Esc)", "Leave full screen (F11 or Esc)"));
    out->setFocusPolicy(Qt::NoFocus);
    out->setMinimumSize(30, 28);
    row->addWidget(out);
    connect(out, &QToolButton::clicked, this, &FullScreenBar::leave);
    hide();
    window->installEventFilter(this);

    // Опрос вместо событий: у части окон слежение за мышью без нажатой кнопки выключено.
    connect(&m_watch, &QTimer::timeout, this, [this]() {
        const QPoint now = QCursor::pos();
        const bool over = isVisible() && rect().contains(mapFromGlobal(now));
        m_still = now != m_mouse || over ? 0 : m_still + 1;
        const bool inside = parentWidget()->rect().contains(parentWidget()->mapFromGlobal(now));
        if (now != m_mouse && inside && !isVisible()) {
            place();
            show();
        }
        m_mouse = now;
        if (m_still > kStill)
            hide();
    });
}

bool FullScreenBar::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::Resize && isVisible())
        place();
    return QFrame::eventFilter(o, e);
}

void FullScreenBar::place()
{
    adjustSize();
    move(parentWidget()->width() - width() - 10, 10);
    raise();
}

void FullScreenBar::start()
{
    m_mouse = QCursor::pos();
    m_still = 0;
    place();
    show();
    m_watch.start(kWatch);
}

void FullScreenBar::stop()
{
    m_watch.stop();
    hide();
}

void showToast(QWidget *window, const QString &text, const QColor &color, int msec)
{
    delete window->findChild<QLabel *>(QStringLiteral("toast"), Qt::FindDirectChildrenOnly);
    if (text.isEmpty())
        return;
    auto *l = new QLabel(text, window);
    l->setObjectName(QStringLiteral("toast"));
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    l->setStyleSheet(panelStyle("toast", color) + QStringLiteral("QLabel#toast { padding: 10px 18px; }"));
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
    // Размер — по шрифту оформления: сама надпись узнаёт его только при показе.
    l->ensurePolished();
    const QFontMetrics fm = l->fontMetrics();
    const int width = std::min(fm.size(0, text).width() + 48, std::max(240, window->width() * 2 / 3));
    l->resize(width, fm.boundingRect(0, 0, width - 48, 10000, Qt::TextWordWrap, text).height() + 28);
    l->move((window->width() - l->width()) / 2, window->height() - l->height() - 40);
    l->show();
    l->raise();
    QTimer::singleShot(msec, l, &QObject::deleteLater);
}

FullScreen::FullScreen(QWidget *window, Content content) : QObject(window), m_window(window), m_content(std::move(content))
{
    setObjectName(QStringLiteral("fullScreen"));
    m_out = new QShortcut(QKeySequence(Qt::Key_Escape), window);
    m_out->setEnabled(false);
    connect(m_out, &QShortcut::activated, this, [this]() {
        if (!m_escape || !m_escape())
            setActive(false);
    });
    window->installEventFilter(this);
}

FullScreen *FullScreen::of(const QWidget *window)
{
    return window->findChild<FullScreen *>(QStringLiteral("fullScreen"), Qt::FindDirectChildrenOnly);
}

void FullScreen::setActive(bool on)
{
    if (on == m_active)
        return;
    QWidget *content = on ? m_content() : nullptr;
    if (on && !content)
        return;
    m_active = on;
    m_out->setEnabled(on);
    if (on)
        enter(content);
    else
        leave();
    emit changed(on);
}

void FullScreen::open(QWidget *content)
{
    if (m_active)
        return;
    const Content usual = std::exchange(m_content, [content]() { return content; });
    setActive(true);
    m_content = usual;
}

QIcon fullScreenIcon()
{
    return tmcskin::drawnIcon([](QPainter &p, int side, bool disabled) {
        p.scale(side / 44.0, side / 44.0);
        if (disabled)
            p.setOpacity(0.35);
        p.setPen(QPen(theme::text(), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (int i = 0; i < 4; ++i) {
            p.drawPolyline(QPolygonF{QPointF(8, 17), QPointF(8, 8), QPointF(17, 8)});
            p.translate(44, 0);
            p.rotate(90);
        }
    });
}

QAction *addDocumentFullScreen(QMainWindow *window, QMdiArea *documents, QMenu *menu)
{
    auto *full = new FullScreen(window, [documents]() { return documents->activeSubWindow() ? documents->activeSubWindow()->widget() : nullptr; });
    auto *a = new QAction(fullScreenIcon(), QString(), window);
    tmci18n::setOwnText(a, "Во весь &экран", "&Full Screen");
    a->setObjectName(QStringLiteral("fullScreenAction"));
    a->setShortcut(QKeySequence(Qt::Key_F11));
    a->setCheckable(true);
    a->setEnabled(documents->activeSubWindow());
    QObject::connect(a, &QAction::triggered, full, [full](bool on) { full->setActive(on); });
    QObject::connect(full, &FullScreen::changed, a, &QAction::setChecked);
    QObject::connect(documents, &QMdiArea::subWindowActivated, a, [a, documents, full]() {
        const bool any = !documents->subWindowList().isEmpty();
        a->setEnabled(any);
        if (!any)
            full->setActive(false);
    });
    window->addAction(a);   // меню в полном экране сжато, клавиша должна работать
    menu->addAction(a);
    return a;
}

void FullScreen::enter(QWidget *content)
{
    auto *main = qobject_cast<QMainWindow *>(m_window);
    m_geometry = m_window->saveGeometry();
    m_state = main ? main->saveState() : QByteArray();
    m_maximized = m_window->isMaximized();
    m_hidden.clear();
    m_margins.clear();
    m_document = nullptr;

    // От содержимого вверх до окна: на каждой ступени остаётся только та часть, в которой оно лежит.
    for (QWidget *part = content; part != m_window; part = part->parentWidget()) {
        if (auto *sub = qobject_cast<QMdiSubWindow *>(part)) {
            // Соседние документы закроет развёрнутое окно: скрытые окна документов сбивают порядок в QMdiArea.
            if (!sub->isMaximized()) {
                m_document = sub;
                sub->showMaximized();
            }
            continue;
        }
        QWidget *parent = part->parentWidget();
        const bool documents = part->parentWidget()->inherits("QMdiArea") || qobject_cast<QMdiSubWindow *>(parent);
        if (!documents)
            for (QObject *o : parent->children()) {
                auto *w = qobject_cast<QWidget *>(o);
                if (!w || w == part || w->isWindow() || w->isHidden() || qobject_cast<QSplitterHandle *>(w))
                    continue;
                auto *menu = qobject_cast<QMenuBar *>(w);
                m_hidden << Hidden{w, menu != nullptr};
                if (menu)
                    menu->setMaximumHeight(0);
                else
                    w->hide();
                w->installEventFilter(this);
            }
        if (QLayout *l = parent->layout(); l && !documents && !main) {
            m_margins << Margins{l, l->contentsMargins()};
            l->setContentsMargins(0, 0, 0, 0);
        }
    }
    m_window->showFullScreen();
    if (m_withBar) {
        m_bar = new FullScreenBar(m_window, m_actions);
        connect(m_bar, &FullScreenBar::leave, this, [this]() { setActive(false); }, Qt::QueuedConnection);
        // Размер экрана окно получает после обработки сообщений системы.
        QTimer::singleShot(0, m_bar, [bar = m_bar]() { bar->start(); });
    }
    content->setFocus();
}

void FullScreen::leave()
{
    delete m_bar;
    m_bar = nullptr;
    showToast(m_window, QString(), QColor(), 0);
    for (const Margins &m : std::as_const(m_margins))
        if (m.layout)
            m.layout->setContentsMargins(m.margins);
    for (const Hidden &h : std::as_const(m_hidden)) {
        if (!h.widget)
            continue;
        h.widget->removeEventFilter(this);
        if (h.menu)
            h.widget->setMaximumHeight(QWIDGETSIZE_MAX);
        else
            h.widget->show();
    }
    if (m_document)
        m_document->showNormal();
    if (m_maximized) {
        m_window->showMaximized();
    } else {
        m_window->showNormal();
        m_window->restoreGeometry(m_geometry);
    }
    if (auto *main = qobject_cast<QMainWindow *>(m_window))
        main->restoreState(m_state);
    m_hidden.clear();
    m_margins.clear();
}

bool FullScreen::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_window) {
        // Закрытие в полном экране: программа должна запомнить обычные место и панели окна.
        if (e->type() == QEvent::Close && m_active)
            setActive(false);
    } else if (m_active && e->type() == QEvent::Show) {
        // Программа показала скрытую часть, например таблицу после новых данных: до выхода она остаётся скрытой.
        QTimer::singleShot(0, this, [this, w = QPointer<QWidget>(static_cast<QWidget *>(o))]() {
            if (m_active && w)
                w->hide();
        });
    }
    return QObject::eventFilter(o, e);
}
