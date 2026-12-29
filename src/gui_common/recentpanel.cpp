/// @file recentpanel.cpp
/// @brief Реализация панели «Недавно открытые файлы».
#include "recentpanel.h"

#include "i18n/tmci18n.h"
#include "theme.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

constexpr int kRow = 36;                 // высота строки, пиксели
constexpr int kGoneRole = Qt::UserRole + 1;
constexpr int kDateRole = Qt::UserRole + 2;

/// Крестик строки: виден под курсором.
QRect crossRect(const QRect &row) { return QRect(row.right() - 30, row.center().y() - 10, 20, 20); }

/// @brief Строка списка: значок расширения, имя, папка, дата и крестик под курсором.
class RowDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return {200, kRow}; }
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        const QRect r = opt.rect.adjusted(2, 1, -2, -1);
        const bool hover = opt.state & QStyle::State_MouseOver;
        const bool focus = (opt.state & QStyle::State_HasFocus) && (opt.state & QStyle::State_Selected);
        const bool gone = index.data(kGoneRole).toBool();
        if (hover || focus) {
            p->setPen(focus ? QPen(theme::accent(), 1) : QPen(Qt::NoPen));
            QColor fill = theme::line();
            fill.setAlpha(130);
            p->setBrush(fill);
            p->drawRoundedRect(r, 7, 7);
        }
        const QFileInfo fi(index.data(Qt::UserRole).toString());

        QFont small = opt.font;
        small.setPointSizeF(opt.font.pointSizeF() * 0.8);
        small.setBold(true);
        const QRect tag(r.left() + 10, r.center().y() - 9, 40, 19);
        p->setFont(small);
        p->setPen(QPen(gone ? theme::textMute() : theme::accent(), 1));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(tag, 5, 5);
        p->drawText(tag, Qt::AlignCenter, fi.suffix().left(5).toUpper());

        const int right = r.right() - 38;
        const QString date = index.data(kDateRole).toString();
        QFont plain = opt.font;
        const int dateW = QFontMetrics(plain).horizontalAdvance(date);
        p->setFont(plain);
        p->setPen(theme::textMute());
        p->drawText(QRect(right - dateW, r.top(), dateW, r.height()), Qt::AlignVCenter, date);

        QFont bold = opt.font;
        bold.setBold(true);
        const QFontMetrics bm(bold);
        const int x = tag.right() + 12, free = right - dateW - 20 - x;
        const QString name = bm.elidedText(fi.fileName(), Qt::ElideMiddle, qMax(60, free * 6 / 10));
        const int nameW = bm.horizontalAdvance(name);
        p->setFont(bold);
        p->setPen(gone ? theme::textMute() : hover ? theme::accent() : theme::text());
        p->drawText(QRect(x, r.top(), nameW + 2, r.height()), Qt::AlignVCenter, name);
        p->setFont(plain);
        p->setPen(theme::textMute());
        const int dirW = free - nameW - 14;
        if (dirW > 40)
            p->drawText(QRect(x + nameW + 14, r.top(), dirW, r.height()), Qt::AlignVCenter,
                        QFontMetrics(plain).elidedText(QDir::toNativeSeparators(fi.absolutePath()), Qt::ElideMiddle, dirW));
        if (hover) {
            const QRect c = crossRect(opt.rect).adjusted(6, 6, -6, -6);
            p->setPen(QPen(theme::textDim(), 1.6, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(c.topLeft(), c.bottomRight());
            p->drawLine(c.topRight(), c.bottomLeft());
        }
        p->restore();
    }
};

} // namespace

RecentPanel::RecentPanel(QWidget *parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("recentPanel"));
    setProperty("card", true);
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(16, 12, 16, 12);
    l->setSpacing(8);
    auto *top = new QHBoxLayout;
    m_title = new QLabel;
    m_title->setObjectName(QStringLiteral("recentTitle"));
    m_title->setProperty("h2", true);
    top->addWidget(m_title);
    top->addStretch();
    m_clear = new QToolButton;
    m_clear->setObjectName(QStringLiteral("recentClear"));
    m_clear->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(m_clear, &QToolButton::clicked, this, &RecentPanel::clearRequested);
    top->addWidget(m_clear);
    l->addLayout(top);
    m_empty = new QLabel;
    m_empty->setObjectName(QStringLiteral("recentEmpty"));
    m_empty->setProperty("mute", true);
    m_empty->setWordWrap(true);
    l->addWidget(m_empty);
    m_list = new QListWidget;
    m_list->setObjectName(QStringLiteral("recentList"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setStyleSheet(QStringLiteral("QListWidget#recentList { background: transparent; border: none; padding: 0; }"));
    m_list->setItemDelegate(new RowDelegate(m_list));
    m_list->setMouseTracking(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->viewport()->setCursor(Qt::PointingHandCursor);
    m_list->viewport()->installEventFilter(this);
    m_list->installEventFilter(this);
    l->addWidget(m_list, 1);
    l->addStretch();
    setEmptyText(QStringLiteral("Здесь появятся файлы, которые вы открывали и сохраняли."),
                 QStringLiteral("Files you open and save will appear here."));
    setFiles({});
}

void RecentPanel::setEmptyText(const QString &ru, const QString &en)
{
    m_emptyRu = ru;
    m_emptyEn = en;
    retranslate();
}

void RecentPanel::retranslate()
{
    m_title->setText(tmci18n::tr("Недавно открытые файлы", "Recently opened files"));
    m_clear->setText(tmci18n::tr("Очистить список", "Clear the list"));
    m_empty->setText(tmci18n::russian() ? m_emptyRu : m_emptyEn);
    const QString gone = tmci18n::tr("файл не найден", "file not found");
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem *it = m_list->item(i);
        const QFileInfo fi(it->data(Qt::UserRole).toString());
        it->setData(kGoneRole, !fi.exists());
        it->setData(kDateRole, fi.exists() ? (tmci18n::russian()
                                                  ? fi.lastModified().toString(QStringLiteral("dd.MM.yyyy HH:mm"))
                                                  : QLocale(QLocale::English).toString(fi.lastModified(), QStringLiteral("MMM d, yyyy h:mm AP")))
                                           : gone);
    }
}

void RecentPanel::setFiles(const QStringList &files)
{
    m_files = files;
    m_list->clear();
    for (const QString &f : files) {
        auto *it = new QListWidgetItem(QFileInfo(f).fileName(), m_list);
        it->setData(Qt::UserRole, f);
        it->setToolTip(QDir::toNativeSeparators(f));
    }
    retranslate();
    m_list->setVisible(!files.isEmpty());
    m_clear->setVisible(!files.isEmpty());
    m_empty->setVisible(files.isEmpty());
    m_list->setMaximumHeight(int(files.size()) * kRow + 4);
    updateGeometry();
}

QSize RecentPanel::sizeHint() const
{
    const int body = m_files.isEmpty() ? m_empty->sizeHint().height() : int(m_files.size()) * kRow + 4;
    return {640, 24 + m_clear->sizeHint().height() + 8 + body + 8};
}

bool RecentPanel::event(QEvent *e)
{
    if (e->type() == QEvent::Show) {
        window()->removeEventFilter(this);      // смену языка и оформления сообщают окну
        window()->installEventFilter(this);
        retranslate();
    }
    return QFrame::event(e);
}

bool RecentPanel::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::LanguageChange && o == window())
        retranslate();
    if (o == m_list && e->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent *>(e)->key();
        QListWidgetItem *it = m_list->currentItem();
        if (it && (key == Qt::Key_Return || key == Qt::Key_Enter)) {
            emit openRequested(it->data(Qt::UserRole).toString());
            return true;
        }
        if (it && key == Qt::Key_Delete) {
            emit removeRequested(it->data(Qt::UserRole).toString());
            return true;
        }
    }
    if (o == m_list->viewport() && e->type() == QEvent::MouseButtonRelease) {
        auto *me = static_cast<QMouseEvent *>(e);
        QListWidgetItem *it = m_list->itemAt(me->position().toPoint());
        if (it && me->button() == Qt::LeftButton) {
            const QString path = it->data(Qt::UserRole).toString();
            const bool cross = crossRect(m_list->visualItemRect(it)).contains(me->position().toPoint());
            // Список после сигнала строится заново — отложенно, чтобы не удалить строку под обработчиком.
            QMetaObject::invokeMethod(this, [this, path, cross] {
                if (cross)
                    emit removeRequested(path);
                else
                    emit openRequested(path);
            }, Qt::QueuedConnection);
            return true;
        }
    }
    return QFrame::eventFilter(o, e);
}
