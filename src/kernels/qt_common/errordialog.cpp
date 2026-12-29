/// @file errordialog.cpp
/// @brief Окно «Ошибка» ядра: построение, показ сообщения, выделение места, копирование.
#include "errordialog.h"

#include "i18n/tmci18n.h"
#include "theme.h"

#include <QFileInfo>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

using errorhelp::Kind;

namespace {

/// Длина показываемой части строки задания, символов.
const int kCodeChars = 62;

QString html(const QString &s) { return s.toHtmlEscaped().replace(QLatin1Char(' '), QStringLiteral("&nbsp;")); }

/// @brief Строка задания с выделенным местом; длинная обрезается вокруг него.
QString codeLine(const errorhelp::SourceLine &line, const errorhelp::Place &place, int numberWidth)
{
    QString s = line.text;
    s.replace(QLatin1Char('\t'), QLatin1Char(' '));
    s.remove(QLatin1Char('\r'));
    const bool here = line.number == place.line;
    int from = 0, col = here ? place.column : -1, len = place.length;
    if (here && col < 0) {                      // выделяется вся строка без отступа
        while (col + 1 < s.size() && s[col + 1].isSpace())
            ++col;
        ++col;
        len = s.trimmed().size();
    }
    if (here && s.size() > kCodeChars && col + qMin(len, kCodeChars) > kCodeChars)
        from = qBound(0, col - kCodeChars / 3, int(s.size()) - kCodeChars);
    const int to = qMin(int(s.size()), from + kCodeChars);
    const QString head = from > 0 ? QStringLiteral("…") : QString();
    const QString tail = to < s.size() ? QStringLiteral("…") : QString();
    QString body;
    if (here) {
        const int a = qBound(from, col, to), b = qBound(a, col + len, to);
        body = html(s.mid(from, a - from))
             + QStringLiteral("<span style='background:%1; color:%2;'>").arg(theme::danger().name(), theme::bg().name())
             + html(s.mid(a, b - a)) + QStringLiteral("</span>") + html(s.mid(b, to - b));
    } else {
        body = html(s.mid(from, to - from));
    }
    return QStringLiteral("<span style='color:%1;'>%2&nbsp;&nbsp;</span><span style='color:%3;'>%4%5%6</span>")
        .arg((here ? theme::danger() : theme::textMute()).name(),
             html(QString::number(line.number).rightJustified(numberWidth)),
             (here ? theme::text() : theme::textDim()).name(), head, body, tail);
}

} // namespace

// --- Надпись строки состояния -------------------------------------------------------------

ProblemLabel::ProblemLabel(const QString &text, QWidget *parent) : QLabel(text, parent) {}

void ProblemLabel::setProblem(Kind kind)
{
    if (kind == m_kind)
        return;
    m_kind = kind;
    const bool link = kind != Kind::None;
    setCursor(link ? Qt::PointingHandCursor : Qt::ArrowCursor);
    setFocusPolicy(link ? Qt::TabFocus : Qt::NoFocus);
    setToolTip(link ? tmci18n::tr("Щёлкните, чтобы увидеть, что случилось и как исправить",
                                  "Click to see what happened and how to fix it")
                    : QString());
    update();
}

QSize ProblemLabel::minimumSizeHint() const
{
    return QSize(40, QLabel::minimumSizeHint().height());
}

void ProblemLabel::paintEvent(QPaintEvent *event)
{
    if (m_kind == Kind::None) {
        QLabel::paintEvent(event);
        return;
    }
    QPainter p(this);
    QFont f = font();
    f.setUnderline(true);
    p.setFont(f);
    p.setPen(m_kind == Kind::Error ? theme::danger() : theme::warn());
    const QRect r = contentsRect().adjusted(4, 0, -4, 0);
    p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
               QFontMetrics(f).elidedText(text().simplified(), Qt::ElideRight, r.width()));
    if (hasFocus()) {
        p.setPen(QPen(theme::accent(), 1, Qt::DotLine));
        p.drawRect(contentsRect().adjusted(0, 0, -1, -1));
    }
}

void ProblemLabel::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_kind != Kind::None && event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()))
        emit clicked();
    QLabel::mouseReleaseEvent(event);
}

void ProblemLabel::keyPressEvent(QKeyEvent *event)
{
    if (m_kind != Kind::None
        && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space))
        emit clicked();
    else
        QLabel::keyPressEvent(event);
}

// --- Окно ---------------------------------------------------------------------------------

ErrorDialog::ErrorDialog(QWidget *parent) : DetailsDialog(parent) {}

void ErrorDialog::setProblems(const QVector<KernelProblem> &problems, int current)
{
    if (problems.isEmpty())
        return;
    m_problems = problems;
    setPages(int(problems.size()), current);
}

DetailsDialog::Page ErrorDialog::page(int index) const
{
    using tmci18n::tr;
    const KernelProblem &p = m_problems[index];
    const errorhelp::Place place = p.placed ? p.place : errorhelp::locate(p.task, p.message);
    const errorhelp::Help help = errorhelp::explain(p.message, place);

    Page out;
    out.warning = p.message.kind == Kind::Warning;
    const QString kind = out.warning ? tr("Предупреждение", "Warning") : tr("Ошибка", "Error");
    out.window = kind + QStringLiteral(" — ") + QFileInfo(p.task).fileName();
    out.title = p.message.step > 0 ? tr("%1 в шаге %2", "%1 at step %2").arg(kind).arg(p.message.step) : kind;
    out.message = p.message.text;
    out.meaning = help.known() ? help.meaning : tr("Для этого сообщения пояснения пока нет.", "There is no explanation for this message yet.");
    out.fix = help.known() ? help.fix : QString();
    QStringList where;
    if (p.message.step > 0)
        where << tr("шаг %1", "step %1").arg(p.message.step);
    if (place.found())
        where << (QFileInfo(place.file) == QFileInfo(p.task) ? QString() : QFileInfo(place.file).fileName() + QStringLiteral(", "))
                     + tr("строка %1", "line %1").arg(place.line);
    out.brief = (where.isEmpty() ? QString() : where.join(QStringLiteral(", ")) + QStringLiteral(" — "))
              + (help.known() ? help.meaning : p.message.text.simplified());
    if (place.found()) {
        out.placeTitle = tr("Место: %1, строка %2", "Place: %1, line %2").arg(QFileInfo(place.file).fileName()).arg(place.line);
        const int width = QString::number(place.context.last().number).size();
        QStringList rows;
        for (const errorhelp::SourceLine &l : place.context)
            rows << codeLine(l, place, width);
        out.code = rows.join(QStringLiteral("<br>"));
        out.note = place.note;
        if (place.fromMacro)
            out.note += (place.note.isEmpty() ? QString() : QStringLiteral(" "))
                      + tr("Текст подставлен через #define.", "The text comes from a #define.");
    }
    QStringList copy{tr("Задание: %1", "Task: %1").arg(QFileInfo(p.task).fileName())};
    if (p.message.step > 0)
        copy << tr("Шаг: %1", "Step: %1").arg(p.message.step);
    out.copy = (copy << p.message.text).join(QLatin1Char('\n'));
    return out;
}
