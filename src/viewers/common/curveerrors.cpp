// Щелчок по ошибке в подписи кривой — описание в curveerrors.h.
/// @file curveerrors.cpp
/// @brief Реализация `curveerrors.h`.
#include "curveerrors.h"

#include <QAbstractScrollArea>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QMouseEvent>
#include <QScrollBar>

#include "i18n/tmci18n.h"

void CurveErrorDialog::setFaults(const QList<tmcerr::Fault> &faults, int current)
{
    m_faults = faults;
    setPages(int(faults.size()), current);
}

DetailsDialog::Page CurveErrorDialog::page(int index) const
{
    using tmci18n::tr;
    const tmcerr::Report r = tmcerr::explain(m_faults.value(index));
    Page p;
    p.window = tr("Почему нет кривой", "Why the curve is missing");
    p.title = r.title;
    p.brief = r.title;
    p.message = r.message;
    p.meaning = r.meaning;
    p.fix = r.fix;
    if (!r.path.isEmpty()) {
        const QFileInfo file(r.path);
        p.placeTitle = tr("Файл", "File");
        // Длинный путь переносится после разделителей.
        p.code = r.path.toHtmlEscaped().replace(QLatin1Char('\\'), QStringLiteral("\\\u200b"));
        if (file.isFile())
            p.code += QStringLiteral("<br>") + tr("Размер %1, изменён %2", "Size %1, changed %2")
                                                   .arg(QLocale::c().formattedDataSize(file.size()),
                                                        file.lastModified().toString(QStringLiteral("dd.MM.yyyy HH:mm:ss")));
        p.note = r.note;
        if (file.dir().exists())
            p.folder = file.absolutePath();
    }
    QStringList copy{r.title, r.message};
    if (!r.path.isEmpty())
        copy << r.path;
    p.copy = copy.join(QLatin1Char('\n'));
    return p;
}

CurveErrors::CurveErrors(QAbstractScrollArea *area, Source source) : QObject(area), m_area(area), m_source(std::move(source))
{
    area->viewport()->setMouseTracking(true);
    area->viewport()->installEventFilter(this);
}

int CurveErrors::faultAt(const QPointF &p) const
{
    const QPointF at = p + QPointF(m_area->horizontalScrollBar()->value(), m_area->verticalScrollBar()->value());
    for (const CurveFault &f : m_source())
        if (f.row.contains(at))
            return f.fault.curve;
    return -1;
}

void CurveErrors::show(int curve)
{
    QList<tmcerr::Fault> faults;
    int current = 0;
    for (const CurveFault &f : m_source()) {
        if (f.fault.curve == curve)
            current = int(faults.size());
        faults << f.fault;
    }
    if (faults.isEmpty())
        return;
    if (!m_dialog) {
        m_dialog = new CurveErrorDialog(m_area->window());
        m_dialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    m_dialog->setFaults(faults, current);
    m_dialog->show();
    m_dialog->raise();
    m_dialog->activateWindow();
}

bool CurveErrors::eventFilter(QObject *watched, QEvent *event)
{
    Q_UNUSED(watched);
    switch (event->type()) {
    case QEvent::MouseMove: {
        const QMouseEvent *e = static_cast<QMouseEvent *>(event);
        if (e->buttons() != Qt::NoButton)
            return m_pressed >= 0;
        const bool over = faultAt(e->position()) >= 0;
        if (over != m_hand) {
            m_hand = over;
            if (over)
                m_area->viewport()->setCursor(Qt::PointingHandCursor);
            else
                m_area->viewport()->unsetCursor();
            m_area->viewport()->setToolTip(over ? tmci18n::tr("Щёлкните, чтобы увидеть, что случилось и как исправить",
                                                              "Click to see what happened and how to fix it")
                                                : QString());
        }
        return false;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        const QMouseEvent *e = static_cast<QMouseEvent *>(event);
        m_pressed = e->button() == Qt::LeftButton ? faultAt(e->position()) : -1;
        return m_pressed >= 0;      // иначе вид начал бы выделять область графика
    }
    case QEvent::MouseButtonRelease: {
        if (m_pressed < 0)
            return false;
        const int curve = std::exchange(m_pressed, -1);
        if (faultAt(static_cast<QMouseEvent *>(event)->position()) == curve)
            show(curve);
        return true;
    }
    default:
        return false;
    }
}
