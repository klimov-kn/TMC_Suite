/// @file detailsdialog.cpp
/// @brief Окно с подробностями ошибки: построение и показ страницы.
#include "detailsdialog.h"

#include "i18n/tmci18n.h"
#include "theme.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QUrl>
#include <QVBoxLayout>

namespace {

/// Ширина текста в окне, точек.
const int kTextWidth = 540;
/// Предел исходного сообщения в окне, символов; целиком оно в подсказке и при копировании.
const int kMessageChars = 330;
/// Строк списка ошибок, видимых без прокрутки.
const int kListRows = 8;

} // namespace

DetailsDialog::DetailsDialog(QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("errorDialog"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setStyleSheet(QStringLiteral(
        "QDialog#errorDialog { background: %1; }"
        "QLabel { color: %2; background: transparent; font-family: '%3'; font-size: 10.5pt; }"
        "QLabel[role=\"section\"] { color: %4; font-size: 9pt; font-weight: 600; }"
        "QLabel#errorTitle { font-size: 13pt; font-weight: 600; }"
        "QLabel#errorMessage, QLabel#errorCode { background: %5; border: 1px solid %6; border-radius: 6px;"
        " padding: 8px 10px; font-family: '%7'; font-size: 9.5pt; }"
        "QLabel#errorFix { font-weight: 600; }"
        "QLabel#errorNote { color: %8; }"
        "QListWidget#errorList { background: %5; color: %2; border: 1px solid %6; border-radius: 6px;"
        " font-family: '%3'; font-size: 10pt; outline: none; }"
        "QListWidget#errorList::item { padding: 3px 8px; }"
        "QListWidget#errorList::item:selected { background: %8; color: %1; }")
        .arg(theme::bg().name(), theme::text().name(), theme::uiFontFamily(), theme::textMute().name(),
             theme::surface().name(), theme::line().name(), theme::monoFontFamily(), theme::danger().name()));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(4);
    root->setSizeConstraint(QLayout::SetFixedSize);     // окно по содержимому, без прокрутки
    const auto add = [&](const char *name, bool section = false) {
        auto *l = new QLabel(this);
        l->setObjectName(QLatin1String(name));
        l->setProperty("tmcNoTranslate", true);         // тексты уже на языке интерфейса
        l->setWordWrap(true);
        l->setFixedWidth(kTextWidth);
        l->setTextFormat(Qt::PlainText);
        if (section) {
            l->setProperty("role", QStringLiteral("section"));
            l->setContentsMargins(0, 8, 0, 0);
        } else {
            l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        }
        root->addWidget(l);
        return l;
    };
    m_listTitle = add("errorListTitle", true);
    m_listTitle->setContentsMargins(0, 0, 0, 0);
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("errorList"));
    m_list->setProperty("tmcNoTranslate", true);
    m_list->setFixedWidth(kTextWidth);
    m_list->setTextElideMode(Qt::ElideRight);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setUniformItemSizes(true);
    root->addWidget(m_list);
    root->addSpacing(6);
    m_title = add("errorTitle");
    m_message = add("errorMessage");
    m_message->setTextInteractionFlags(Qt::NoTextInteraction);  // в тексте есть знаки переноса — копирует кнопка
    m_meaningTitle = add("errorMeaningTitle", true);
    m_meaning = add("errorMeaning");
    m_fixTitle = add("errorFixTitle", true);
    m_fix = add("errorFix");
    m_placeTitle = add("errorPlaceTitle", true);
    m_code = add("errorCode");
    m_code->setTextFormat(Qt::RichText);
    m_code->setWordWrap(false);
    m_note = add("errorNote");

    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 12, 0, 0);
    const auto button = [&](const char *name, const QString &text) {
        auto *b = new QPushButton(text, this);
        b->setObjectName(QLatin1String(name));
        b->setProperty("tmcNoTranslate", true);
        b->setAutoDefault(false);
        row->addWidget(b);
        return b;
    };
    row->addStretch(1);
    m_open = button("errorFolder", tmci18n::tr("Открыть папку", "Open the folder"));
    QPushButton *copy = button("errorCopy", tmci18n::tr("Копировать", "Copy"));
    QPushButton *close = button("errorClose", tmci18n::tr("Закрыть", "Close"));
    close->setDefault(true);
    root->addLayout(row);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int n) {
        if (n < 0 || n == m_current)
            return;
        m_current = n;
        showPage();
    });
    connect(copy, &QPushButton::clicked, this, [this] { QGuiApplication::clipboard()->setText(m_copy); });
    connect(m_open, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_folder)); });
    connect(close, &QPushButton::clicked, this, &QDialog::close);
}

void DetailsDialog::setPages(int count, int current)
{
    m_count = qMax(1, count);
    m_current = qBound(0, current, m_count - 1);
    const bool many = m_count > 1;
    m_list->clear();
    for (int i = 0; many && i < m_count; ++i) {
        const QString text = QStringLiteral("%1: %2").arg(i + 1).arg(page(i).brief);
        auto *item = new QListWidgetItem(text, m_list);
        item->setToolTip(text);
    }
    if (many) {
        m_list->setFixedHeight(m_list->sizeHintForRow(0) * qMin(m_count, kListRows) + 2 * m_list->frameWidth() + 2);
        m_list->setCurrentRow(m_current);
        m_list->setFocus();
    }
    m_listTitle->setText(tmci18n::tr("Найдено: %1. Выберите строку, чтобы увидеть подробности.",
                                     "Found: %1. Select a line to see the details.").arg(m_count));
    m_listTitle->setVisible(many);
    m_list->setVisible(many);
    showPage();
    if (many)
        m_list->scrollToItem(m_list->currentItem());
}

void DetailsDialog::showPage()
{
    using tmci18n::tr;
    const Page p = page(m_current);
    m_copy = p.copy;
    m_folder = p.folder;
    setWindowTitle(p.window);
    m_title->setText(p.title);
    m_title->setStyleSheet(QStringLiteral("color: %1;").arg((p.warning ? theme::warn() : theme::danger()).name()));

    QString text = p.message.simplified();
    m_message->setToolTip(text.size() > kMessageChars ? text : QString());
    if (text.size() > kMessageChars)
        text = text.left(kMessageChars) + QStringLiteral("…");
    // Длинные формулы и пути без пробелов: разрешаем перенос после знаков.
    static const QRegularExpression breaks(QStringLiteral("([;,{}()+*/\\\\_])(?=\\S)"));
    m_message->setText(text.replace(breaks, QStringLiteral("\\1\u200b")));

    m_meaningTitle->setText(tr("Описание", "What it means"));
    m_meaning->setText(p.meaning);
    m_fixTitle->setText(tr("Что сделать", "How to fix"));
    m_fix->setText(p.fix);
    m_fixTitle->setVisible(!p.fix.isEmpty());
    m_fix->setVisible(!p.fix.isEmpty());

    m_placeTitle->setText(p.placeTitle);
    m_code->setText(p.code);
    m_note->setText(p.note);
    m_placeTitle->setVisible(!p.placeTitle.isEmpty());
    m_code->setVisible(!p.placeTitle.isEmpty());
    m_note->setVisible(!p.note.isEmpty());
    m_open->setVisible(!p.folder.isEmpty());
}
