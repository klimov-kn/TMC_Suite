/// @file errordialog.cpp
/// @brief Окно «Ошибка» ядра: построение, показ сообщения, выделение места, копирование.
#include "errordialog.h"

#include "i18n/tmci18n.h"
#include "theme.h"

#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

using errorhelp::Kind;

namespace {

/// Ширина текста в окне, точек.
const int kTextWidth = 540;
/// Длина показываемой части строки задания, символов.
const int kCodeChars = 62;
/// Предел исходного сообщения в окне, символов; целиком оно в подсказке и при копировании.
const int kMessageChars = 330;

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

ErrorDialog::ErrorDialog(QWidget *parent) : QDialog(parent)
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
        "QLabel#errorNote { color: %8; }")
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
    m_prev = button("errorPrev", QStringLiteral("‹"));
    m_prev->setAccessibleName(tmci18n::tr("Предыдущее сообщение", "Previous message"));
    m_count = new QLabel(this);
    m_count->setObjectName(QStringLiteral("errorCount"));
    m_count->setProperty("tmcNoTranslate", true);
    row->addWidget(m_count);
    m_next = button("errorNext", QStringLiteral("›"));
    m_next->setAccessibleName(tmci18n::tr("Следующее сообщение", "Next message"));
    row->addStretch(1);
    QPushButton *copy = button("errorCopy", tmci18n::tr("Копировать", "Copy"));
    QPushButton *close = button("errorClose", tmci18n::tr("Закрыть", "Close"));
    close->setDefault(true);
    root->addLayout(row);

    connect(m_prev, &QPushButton::clicked, this, [this] { step(-1); });
    connect(m_next, &QPushButton::clicked, this, [this] { step(1); });
    connect(copy, &QPushButton::clicked, this, &ErrorDialog::copyText);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
}

void ErrorDialog::setProblems(const QVector<KernelProblem> &problems, int current)
{
    if (problems.isEmpty())
        return;
    m_problems = problems;
    m_current = qBound(0, current, int(problems.size()) - 1);
    showCurrent();
}

void ErrorDialog::step(int delta)
{
    m_current = qBound(0, m_current + delta, int(m_problems.size()) - 1);
    showCurrent();
}

void ErrorDialog::showCurrent()
{
    using tmci18n::tr;
    const KernelProblem &p = m_problems[m_current];
    const bool warning = p.message.kind == Kind::Warning;
    const errorhelp::Place place = errorhelp::locate(p.task, p.message);
    const errorhelp::Help help = errorhelp::explain(p.message, place);

    const QString kind = warning ? tr("Предупреждение", "Warning") : tr("Ошибка", "Error");
    setWindowTitle(kind + QStringLiteral(" — ") + QFileInfo(p.task).fileName());
    m_title->setText(p.message.step > 0 ? tr("%1 в шаге %2", "%1 at step %2").arg(kind).arg(p.message.step) : kind);
    m_title->setStyleSheet(QStringLiteral("color: %1;").arg((warning ? theme::warn() : theme::danger()).name()));

    QString text = p.message.text.simplified();
    m_message->setToolTip(text.size() > kMessageChars ? text : QString());
    if (text.size() > kMessageChars)
        text = text.left(kMessageChars) + QStringLiteral("…");
    // Длинные формулы без пробелов: разрешаем перенос после «;» и скобок.
    text.replace(QRegularExpression(QStringLiteral("([;,{}()+*/])(?=\\S)")), QStringLiteral("\\1\u200b"));
    m_message->setText(text);

    m_meaningTitle->setText(tr("Описание", "What it means"));
    m_meaning->setText(help.known() ? help.meaning
                                    : tr("Для этого сообщения пояснения пока нет.", "There is no explanation for this message yet."));
    m_fixTitle->setText(tr("Что сделать", "How to fix"));
    m_fix->setText(help.fix);
    m_fixTitle->setVisible(help.known());
    m_fix->setVisible(help.known());

    m_placeTitle->setVisible(place.found());
    m_code->setVisible(place.found());
    m_note->setVisible(place.found() && !(place.note.isEmpty() && !place.fromMacro));
    if (place.found()) {
        const QString file = QFileInfo(place.file).fileName();
        m_placeTitle->setText(tr("Место: %1, строка %2", "Place: %1, line %2").arg(file).arg(place.line));
        const int width = QString::number(place.context.last().number).size();
        QStringList rows;
        for (const errorhelp::SourceLine &l : place.context)
            rows << codeLine(l, place, width);
        m_code->setText(rows.join(QStringLiteral("<br>")));
        QString note = place.note;
        if (place.fromMacro)
            note += (note.isEmpty() ? QString() : QStringLiteral(" "))
                  + tr("Текст подставлен через #define.", "The text comes from a #define.");
        m_note->setText(note);
    }

    const bool many = m_problems.size() > 1;
    m_prev->setVisible(many);
    m_next->setVisible(many);
    m_count->setVisible(many);
    m_prev->setEnabled(m_current > 0);
    m_next->setEnabled(m_current + 1 < m_problems.size());
    m_count->setText(tr("%1 из %2", "%1 of %2").arg(m_current + 1).arg(m_problems.size()));
}

void ErrorDialog::copyText()
{
    const KernelProblem &p = m_problems[m_current];
    QStringList out;
    out << tmci18n::tr("Задание: %1", "Task: %1").arg(QFileInfo(p.task).fileName());
    if (p.message.step > 0)
        out << tmci18n::tr("Шаг: %1", "Step: %1").arg(p.message.step);
    out << p.message.text;
    QGuiApplication::clipboard()->setText(out.join(QLatin1Char('\n')));
}
