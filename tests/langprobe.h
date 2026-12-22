// Язык интерфейса: во всех открытых окнах нет текста на другом языке.
/// @file langprobe.h
/// @brief Поиск русского текста в окнах английского интерфейса.
///
/// Часть проверок (`tests`).
#pragma once

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QTabBar>
#include <QTableWidget>
#include <QRegularExpression>

namespace langprobe {

/// @brief Собирает русские тексты всех окон программы: подписи, кнопки, списки, таблицы, меню, подсказки.
/// @param[in] where  что делалось — попадает в отчёт
/// @return Строки «где | элемент | текст» без повторов.
inline QStringList russianTexts(const QString &where)
{
    static const QRegularExpression cyrillic(QStringLiteral("[\\x{0400}-\\x{04FF}]"));
    QStringList found;
    const auto look = [&](const QObject *o, const QString &text) {
        // Имена языков в меню выбора языка не переводятся.
        if (!text.contains(cyrillic) || o->property("tmcNoTranslate").toBool())
            return;
        QString window;
        for (const QObject *p = o; p; p = p->parent())
            if (p->isWidgetType() && static_cast<const QWidget *>(p)->isWindow()) {
                window = p->objectName().isEmpty() ? QString::fromLatin1(p->metaObject()->className()) : p->objectName();
                break;
            }
        const QString line = where + QStringLiteral(" | ") + window + QLatin1Char('/') + o->objectName() + QStringLiteral(" | ")
                             + QString(text).replace(QLatin1Char('\n'), QStringLiteral("\\n")).left(110);
        if (!found.contains(line))
            found << line;
    };
    for (QWidget *w : QApplication::allWidgets()) {
        look(w, w->windowTitle());
        look(w, w->toolTip());
        look(w, w->statusTip());
        if (auto *l = qobject_cast<QLabel *>(w))
            look(w, l->text());
        if (auto *b = qobject_cast<QAbstractButton *>(w))
            look(w, b->text());
        if (auto *g = qobject_cast<QGroupBox *>(w))
            look(w, g->title());
        if (auto *m = qobject_cast<QMenu *>(w))
            look(w, m->title());
        if (auto *e = qobject_cast<QLineEdit *>(w))
            look(w, e->placeholderText() + e->text());
        if (auto *c = qobject_cast<QComboBox *>(w))
            for (int i = 0; i < c->count(); ++i)
                look(w, c->itemText(i));
        if (auto *t = qobject_cast<QTabBar *>(w))
            for (int i = 0; i < t->count(); ++i)
                look(w, t->tabText(i));
        if (auto *l = qobject_cast<QListWidget *>(w))
            for (int i = 0; i < l->count(); ++i)
                look(w, l->item(i)->text());
        if (auto *t = qobject_cast<QTableWidget *>(w)) {
            for (int c = 0; c < t->columnCount(); ++c) {
                if (auto *h = t->horizontalHeaderItem(c))
                    look(w, h->text());
                for (int r = 0; r < t->rowCount(); ++r)
                    if (auto *i = t->item(r, c))
                        look(w, i->text());
            }
        }
        for (QAction *a : w->actions()) {
            look(a, a->text());
            look(a, a->toolTip());
        }
    }
    return found;
}

/// @brief Записывает найденное в файл из переменной `TMC_LANG_REPORT` (для разбора), если она задана.
inline void report(const QStringList &lines)
{
    const QString path = qEnvironmentVariable("TMC_LANG_REPORT");
    QFile f(path);
    if (!path.isEmpty() && f.open(QIODevice::WriteOnly | QIODevice::Append))
        f.write((lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
}

} // namespace langprobe
