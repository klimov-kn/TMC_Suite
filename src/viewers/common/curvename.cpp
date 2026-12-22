// Выбор «Имя файла в подписи» — описание в curvename.h.
/// @file curvename.cpp
/// @brief Реализация `curvename.h`.
#include "curvename.h"

#include <QAction>

QActionGroup *createFileLabelChoice(QObject *parent, int saved, const std::function<void(int)> &changed)
{
    static const struct
    {
        int mode;
        const char *name;
        const char *text;
    } items[] = {{tmclabel::SEVERAL, "actionFileLabelSeveral", "When there are several files"},
                 {tmclabel::ALWAYS, "actionFileLabelAlways", "Always"},
                 {tmclabel::NEVER, "actionFileLabelNever", "Never"}};
    tmclabel::g_mode = saved >= tmclabel::SEVERAL && saved <= tmclabel::NEVER ? saved : tmclabel::SEVERAL;
    QActionGroup *group = new QActionGroup(parent);
    group->setObjectName(QStringLiteral("fileLabel"));
    for (const auto &it : items) {
        QAction *a = new QAction(QString::fromLatin1(it.text), parent);
        a->setObjectName(QString::fromLatin1(it.name));
        a->setCheckable(true);
        a->setChecked(it.mode == tmclabel::g_mode);
        group->addAction(a);
        QObject::connect(a, &QAction::triggered, parent, [mode = it.mode, changed]() {
            tmclabel::g_mode = mode;
            changed(mode);
        });
    }
    return group;
}
