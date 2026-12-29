/// @file numberinput.cpp
/// @brief Поля для чисел: чтение, показ ошибки, правка ячеек.
#include "numberinput.h"

#include "i18n/tmci18n.h"
#include "theme.h"

#include <QKeyEvent>
#include <QAbstractSpinBox>
#include <QToolTip>

#include <cmath>

namespace tmcui {

namespace {

/// Возвращает прежнее число, если правку закончили на неверном.
class NumberWatch : public QObject
{
public:
    explicit NumberWatch(QLineEdit *edit) : QObject(edit), m_edit(edit), m_before(edit->text())
    {
        edit->installEventFilter(this);
        connect(edit, &QLineEdit::textChanged, this, [this](const QString &text) {
            const bool ok = good(text);
            markNumber(m_edit, ok);
            if (!m_edit->isModified())
                m_before = text;        // текст поставила программа
            else if (!ok && !unfinished(text))
                explainNumber(m_edit, text, false);
        });
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress && keypadPoint(static_cast<QKeyEvent *>(event), m_edit))
            return true;
        const bool enter = event->type() == QEvent::KeyPress
            && (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Return || static_cast<QKeyEvent *>(event)->key() == Qt::Key_Enter);
        if (event->type() == QEvent::FocusIn && good(m_edit->text()))
            m_before = m_edit->text();
        // До обработки самим полем: editingFinished получит уже верное число.
        if ((event->type() == QEvent::FocusOut || enter) && !good(m_edit->text())) {
            const QString bad = m_edit->text();
            m_edit->setText(m_before);
            explainNumber(m_edit, bad, true);
        }
        return QObject::eventFilter(watched, event);
    }

private:
    static bool good(const QString &text)
    {
        double v = 0;
        return text.trimmed().isEmpty() || readNumber(text, &v);
    }
    /// Начало верного числа («-», «1e», «1.5e-») — о нём не предупреждаем.
    static bool unfinished(const QString &text)
    {
        double v = 0;
        return readNumber(text + QLatin1Char('0'), &v);
    }

    QLineEdit *m_edit;
    QString m_before;
};

/// Точка с цифрового блока в редакторе ячейки.
class KeypadFilter : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        return (event->type() == QEvent::KeyPress && keypadPoint(static_cast<QKeyEvent *>(event), static_cast<QLineEdit *>(watched)))
            || QObject::eventFilter(watched, event);
    }
};

} // namespace

QLocale numberLocale()
{
    QLocale l = QLocale::c();
    l.setNumberOptions(QLocale::OmitGroupSeparator | QLocale::RejectGroupSeparator);
    return l;
}

bool readNumber(const QString &text, double *value)
{
    bool ok = false;
    const double v = text.trimmed().toDouble(&ok);     // QString читает по правилам «C»: только точка
    if (!ok || !std::isfinite(v))
        return false;
    *value = v;
    return true;
}

void markNumber(QLineEdit *edit, bool good)
{
    if (edit->property("tmcBadNumber").toBool() != good)
        return;
    edit->setProperty("tmcBadNumber", !good);
    // Строка внутри счётчика берёт стиль у него: свой Qt не применяет.
    QWidget *w = edit;
    if (auto *box = qobject_cast<QAbstractSpinBox *>(edit->parentWidget()))
        w = box;
    if (!good)
        edit->setProperty("tmcGoodStyle", w->styleSheet());
    w->setStyleSheet(good ? edit->property("tmcGoodStyle").toString() : QStringLiteral("color: %1;").arg(theme::danger().name()));
}

bool keypadPoint(QKeyEvent *event, QLineEdit *edit)
{
    if (!(event->modifiers() & Qt::KeypadModifier) || event->text() != QLatin1String(","))
        return false;
    edit->insert(QStringLiteral("."));
    return true;
}

void explainNumber(QWidget *field, const QString &text, bool kept)
{
    if (!field->isVisible())
        return;
    QString s = text.contains(QLatin1Char(','))
        ? tmci18n::tr("Дробная часть отделяется точкой: 2.5", "Use a point for the decimal part: 2.5")
        : tmci18n::tr("«%1» — не число", "\"%1\" is not a number").arg(text);
    if (kept)
        s += tmci18n::tr(". Оставлено прежнее значение.", ". The previous value is kept.");
    QToolTip::showText(field->mapToGlobal(QPoint(0, field->height())), s, field, QRect(), 6000);
}

void watchNumber(QLineEdit *edit)
{
    if (edit->property("tmcNumber").toBool())
        return;
    edit->setProperty("tmcNumber", true);
    new NumberWatch(edit);
}

QWidget *NumberDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &) const
{
    auto *edit = new QLineEdit(parent);
    edit->setFrame(false);
    edit->installEventFilter(new KeypadFilter(edit));
    connect(edit, &QLineEdit::textChanged, edit, [edit](const QString &text) {
        double v = 0;
        markNumber(edit, text.trimmed().isEmpty() || readNumber(text, &v));
    });
    return edit;
}

void NumberDelegate::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
    const QString text = static_cast<QLineEdit *>(editor)->text();
    double v = 0;
    if (text.trimmed().isEmpty() || readNumber(text, &v))
        model->setData(index, text.trimmed(), Qt::EditRole);
    else
        explainNumber(editor->parentWidget(), text, true);
}

} // namespace tmcui
