// Надпись на пустом графике — описание в missingnote.h.
/// @file missingnote.cpp
/// @brief Реализация `missingnote.h`.
#include "missingnote.h"

#include <QDir>
#include <QEvent>
#include <QTimer>

#include "i18n/tmci18n.h"
#include "theme.h"

MissingNote::MissingNote(QWidget *area, const QString &document, std::function<MissingData()> missing, std::function<void(const QString &)> open)
    : QLabel(area), m_document(document), m_missing(std::move(missing))
{
    setObjectName(QStringLiteral("missingNote"));
    setTextFormat(Qt::RichText);
    setWordWrap(true);
    setMargin(10);
    setStyleSheet(QStringLiteral("QLabel#missingNote { background: %1; color: %2; border: 1px solid %3; border-radius: 6px; }")
                      .arg(theme::surface().name(), theme::text().name(), theme::warn().name()));
    hide();
    connect(this, &QLabel::linkActivated, this, [this, open = std::move(open)](const QString &link) {
        if (link == QLatin1String("hide")) {
            m_hidden = true;
            hide();
            return;
        }
        // Открытие документа меняет окна программы: сначала закончить обработку щелчка.
        QTimer::singleShot(0, this, [open, link]() { open(link); });
    });
    area->installEventFilter(this);
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MissingNote::refresh);
    timer->start(1000);
    refresh();
}

void MissingNote::refresh()
{
    const MissingData now = m_missing();
    if (now == m_shown)
        return;
    m_shown = now;
    m_hidden = false;
    if (now.absent.isEmpty() && now.bad.isEmpty()) {
        hide();
        return;
    }
    const auto names = [](const QStringList &list) { return QStringLiteral("<b>") + list.join(QStringLiteral(", ")).toHtmlEscaped() + QStringLiteral("</b>"); };
    QStringList lines;
    if (!now.absent.isEmpty())
        lines << tmci18n::tr("Нет файлов с данными графика: %1. Рассчитайте задание — кривые появятся сами.",
                             "The data files of this graph are missing: %1. Run the calculation - the curves will appear by themselves.")
                     .arg(names(now.absent));
    if (!now.bad.isEmpty())
        lines << tmci18n::tr("В файлах нет нужных данных: %1. Расчёт ещё не дошёл до них, или в документе указан другой порт или тип волны.",
                             "The files do not hold the needed data: %1. The calculation has not reached them yet, or the document names another port or mode.")
                     .arg(names(now.bad));
    const QFileInfo doc(m_document);
    const QString ready = doc.dir().filePath(QStringLiteral("results/") + doc.fileName());
    if (!m_document.isEmpty() && QFileInfo(ready).isFile())
        lines << QStringLiteral("<a style='color:%1' href=\"%2\">%3</a>")
                     .arg(theme::accent().name(), ready.toHtmlEscaped(),
                          tmci18n::tr("Открыть готовые результаты: %1", "Open the finished results: %1").arg(QStringLiteral("results\\") + doc.fileName()).toHtmlEscaped());
    lines << QStringLiteral("<a style='color:%1' href=\"hide\">%2</a>").arg(theme::textDim().name(), tmci18n::tr("Скрыть", "Hide"));
    setText(lines.join(QStringLiteral("<br>")));
    place();
    show();
    raise();
}

void MissingNote::place()
{
    const int width = qMin(parentWidget()->width() - 24, 720);
    if (width < 80)
        return;
    setGeometry((parentWidget()->width() - width) / 2, 12, width, heightForWidth(width));
}

bool MissingNote::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::Resize)
        place();
    return QLabel::eventFilter(object, event);
}
