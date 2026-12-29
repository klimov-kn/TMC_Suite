// Выбор «Имя файла в подписи» — описание в curvename.h.
/// @file curvename.cpp
/// @brief Реализация `curvename.h`.
#include "curvename.h"

#include <QAction>
#include <QEvent>

#include "axisnames.h"
#include "taskinfo.h"

namespace {

/// Одна строка списка правил.
struct Rule
{
    int mode;
    const char *name;
    const char *text;
};

/// @brief Собирает список из трёх правил и хранит выбранное в `rule`.
QActionGroup *ruleChoice(QObject *parent, const char *name, const Rule (&items)[3], int saved, int *rule,
                         const std::function<void(int)> &changed)
{
    *rule = saved >= tmclabel::SEVERAL && saved <= tmclabel::NEVER ? saved : tmclabel::SEVERAL;
    QActionGroup *group = new QActionGroup(parent);
    group->setObjectName(QString::fromLatin1(name));
    for (const Rule &it : items) {
        QAction *a = new QAction(QString::fromLatin1(it.text), parent);
        a->setObjectName(QString::fromLatin1(it.name));
        a->setCheckable(true);
        a->setChecked(it.mode == *rule);
        group->addAction(a);
        QObject::connect(a, &QAction::triggered, parent, [mode = it.mode, rule, changed]() {
            *rule = mode;
            changed(mode);
        });
    }
    return group;
}

/// @brief Сообщает о смене языка интерфейса.
class LanguageFilter : public QObject
{
public:
    LanguageFilter(QObject *parent, const std::function<void()> &changed) : QObject(parent), m_changed(changed) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == parent() && event->type() == QEvent::LanguageChange)
            m_changed();
        return false;
    }

private:
    std::function<void()> m_changed;
};

} // namespace

QActionGroup *createFileLabelChoice(QObject *parent, int saved, const std::function<void(int)> &changed)
{
    static const Rule items[] = {{tmclabel::SEVERAL, "actionFileLabelSeveral", "When there are several files"},
                                 {tmclabel::ALWAYS, "actionFileLabelAlways", "Always"},
                                 {tmclabel::NEVER, "actionFileLabelNever", "Never"}};
    return ruleChoice(parent, "fileLabel", items, saved, &tmclabel::g_mode, changed);
}

QActionGroup *createTaskLabelChoice(QObject *parent, int saved, const std::function<void(int)> &changed)
{
    static const Rule items[] = {{tmclabel::SEVERAL, "actionTaskLabelDiffer", "Those that differ"},
                                 {tmclabel::ALWAYS, "actionTaskLabelAlways", "All: .tpl, N, nu, B, DELTA"},
                                 {tmclabel::NEVER, "actionTaskLabelNever", "Never"}};
    return ruleChoice(parent, "taskLabel", items, saved, &tmclabel::g_taskMode, changed);
}

void tmcInstallLabels(QWidget *window, const std::function<void()> &refresh)
{
    tmclabel::g_taskField = taskField;
    tmclabel::g_axisText = tmcAxisText;
    tmclabel::g_errorText = tmcErrorText;
    window->installEventFilter(new LanguageFilter(window, refresh));
}
