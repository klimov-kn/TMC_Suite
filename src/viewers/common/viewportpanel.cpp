// Графики в окне «Параметры окна» — описание в viewportpanel.h.
/// @file viewportpanel.cpp
/// @brief Построение блока графиков и выполнение его команд.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `viewportpanel.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#viewport
#include "viewportpanel.h"

#include <QAbstractButton>
#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <cfloat>
#include <cmath>
#include <utility>

#include "graphmarkers.h"
#include "i18n/tmci18n.h"
#include "viewportlink.h"

// Точка расширения окон слоя совместимости; хранилище — gui_common/aboutbox.cpp.
/// Тип оформителя окна (то же объявление, что в `compat/include/mfc_dialog.h`).
typedef void (*TmcDialogDecorator)(void *qDialog);
void tmc_set_dialog_decorator(TmcDialogDecorator fn);
TmcDialogDecorator tmc_dialog_decorator();

namespace {

/// Кнопок в ряду.
constexpr int kColumns = 3;

/// Блоки открытых главных окон (в программе одно, в проверках бывает несколько).
QList<ViewportPanel *> g_panels;
/// Блок, поставленный в последнее окно «Параметры окна».
QPointer<ViewportPanel> g_shown;
/// Оформитель, стоявший до блока: окно «О программе».
TmcDialogDecorator g_previous = nullptr;

/// @brief Оформитель окон слоя MFC: прежний, затем блок графиков.
/// @param[in] dialog  окно `QDialog*`
void decorateRaw(void *dialog)
{
    if (g_previous)
        g_previous(dialog);
    ViewportPanel::decorate(static_cast<QDialog *>(dialog));
}

} // namespace

void TmcViewportAccepted()
{
    ViewportPanel::accepted();
}

QString graphAsText(const MarkerGraph &g)
{
    QStringList head;
    std::vector<const tmcmark::Curve *> shown;
    int rows = 0;
    for (size_t k = 0; k < g.curves.size(); ++k) {
        if (g.curves[k].count <= 0)
            continue;
        shown.push_back(&g.curves[k]);
        head << g.xName << g.names.value(int(k)) + QStringLiteral(", ") + g.yName;
        rows = std::max(rows, g.curves[k].count);
    }
    if (shown.empty())
        return QString();
    QString out = head.join(QLatin1Char('\t')) + QLatin1Char('\n');
    for (int i = 0; i < rows; ++i) {
        QStringList row;
        for (const tmcmark::Curve *c : shown) {
            // Нерассчитанный элемент записан как FLT_MAX: на графике его нет.
            const bool ok = i < c->count && std::isfinite(c->x(i)) && std::isfinite(c->y(i)) && std::fabs(c->y(i)) < double(FLT_MAX);
            // Точки графика хранятся с одинарной точностью — семь значащих цифр.
            row << (ok ? QString::number(c->x(i), 'g', 7) : QString()) << (ok ? QString::number(c->y(i), 'g', 7) : QString());
        }
        out += row.join(QLatin1Char('\t')) + QLatin1Char('\n');
    }
    return out;
}

ViewportPanel::ViewportPanel(QWidget *window)
    : QObject(window), m_window(window)
{
    if (tmc_dialog_decorator() != &decorateRaw) {
        g_previous = tmc_dialog_decorator();
        tmc_set_dialog_decorator(&decorateRaw);
    }
    g_panels << this;
}

ViewportPanel::~ViewportPanel()
{
    g_panels.removeAll(this);
}

void ViewportPanel::addChart(const QString &text, const char *name, std::function<void()> open)
{
    QAction *a = new QAction(text, m_window);
    a->setObjectName(QLatin1String(name));
    connect(a, &QAction::triggered, this, std::move(open));
    m_charts << a;
}

void ViewportPanel::addTool(const QString &text, const char *name, std::function<void()> run)
{
    QAction *a = new QAction(text, m_window);
    a->setObjectName(QLatin1String(name));
    connect(a, &QAction::triggered, this, std::move(run));
    m_tools << a;
}

void ViewportPanel::addTools(const QList<QAction *> &actions)
{
    m_tools << actions;
}

void ViewportPanel::addGraphTools(const ViewportGraph &graph)
{
    addTool(QStringLiteral("Save image..."), "actionSaveImage", [this, graph]() { saveImage(graph); });
    addTool(QStringLiteral("Copy image"), "actionCopyImage", [this, graph]() {
        QGuiApplication::clipboard()->setImage(graph.image());
        emit reported(tmci18n::tr("Рисунок скопирован в буфер обмена", "The image is copied to the clipboard"));
    });
    addTool(QStringLiteral("Copy data"), "actionCopyData", [this, graph]() {
        const QString text = graphAsText(graph.graph());
        if (text.isEmpty()) {
            emit reported(tmci18n::tr("Кривых с данными пока нет.", "There are no curves with data yet."));
            return;
        }
        QGuiApplication::clipboard()->setText(text);
        emit reported(tmci18n::tr("Данные кривых скопированы в буфер обмена", "The curve data are copied to the clipboard"));
    });
}

void ViewportPanel::addChoice(const QString &label, QActionGroup *group, const QStringList &radios, QAction *firstOnly)
{
    m_choices << Choice{label, group, radios, firstOnly};
}

void ViewportPanel::addFlag(QAction *action)
{
    m_flags << action;
}

void ViewportPanel::setDocumentOpen(bool open)
{
    for (QAction *a : m_charts + m_tools)
        a->setEnabled(open);
}

void ViewportPanel::saveImage(const ViewportGraph &graph)
{
    const QImage image = graph.image();   // до окна выбора файла: расчёт может идти дальше
    const QFileInfo document(graph.path());
    QFileDialog dialog(m_window, tmci18n::tr("Сохранить рисунок", "Save image"), document.absolutePath(),
                       QStringLiteral("PNG (*.png);;JPEG (*.jpg);;BMP (*.bmp)"));
    dialog.setObjectName(QStringLiteral("saveImage"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(QStringLiteral("png"));
    connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog](const QString &filter) {
        dialog.setDefaultSuffix(filter.startsWith(QLatin1String("PNG")) ? QStringLiteral("png")
                                : filter.startsWith(QLatin1String("JPEG")) ? QStringLiteral("jpg") : QStringLiteral("bmp"));
    });
    dialog.selectFile((document.completeBaseName().isEmpty() ? QStringLiteral("graph") : document.completeBaseName())
                      + QStringLiteral(".png"));
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return;
    const QString file = dialog.selectedFiles().constFirst();
    if (image.save(file))
        emit reported(tmci18n::tr("Сохранено: %1", "Saved: %1").arg(QDir::toNativeSeparators(file)));
    else
        QMessageBox::warning(m_window, m_window->windowTitle(),
                             tmci18n::tr("Не удалось записать %1", "Cannot write %1").arg(QDir::toNativeSeparators(file)));
}

QGroupBox *ViewportPanel::buttons(const QString &title, const QList<QAction *> &actions, QDialog *dialog)
{
    QGroupBox *box = new QGroupBox(title, dialog);
    QGridLayout *grid = new QGridLayout(box);
    grid->setContentsMargins(4, 4, 4, 4);
    for (int i = 0; i < actions.size(); ++i) {
        QAction *a = actions[i];
        QPushButton *b = new QPushButton(a->text(), box);
        b->setObjectName(a->objectName());
        b->setMinimumHeight(28);
        b->setAutoDefault(false);   // Enter в поле ввода по-прежнему нажимает OK
        b->setEnabled(a->isEnabled());
        if (!a->shortcut().isEmpty())
            b->setToolTip(a->shortcut().toString(QKeySequence::NativeText));
        connect(b, &QPushButton::clicked, dialog, [this, dialog, a]() {
            m_pending = a;
            if (QAbstractButton *ok = dialog->findChild<QAbstractButton *>(QStringLiteral("IDOK")))
                ok->click();
        });
        grid->addWidget(b, i / kColumns, i % kColumns);
    }
    return box;
}

void ViewportPanel::build(QDialog *dialog)
{
    m_pending = nullptr;
    m_onAccept.clear();

    QWidget *panel = new QWidget(dialog);
    panel->setObjectName(QStringLiteral("viewportPanel"));
    QVBoxLayout *all = new QVBoxLayout(panel);
    all->setContentsMargins(6, 0, 8, 8);
    all->addWidget(buttons(QStringLiteral("Charts in separate windows"), m_charts, dialog));
    all->addWidget(buttons(QStringLiteral("Image, data, markers"), m_tools, dialog));

    // Флажки строятся раньше списков: список управляет доступностью своего флажка.
    QHash<QAction *, QCheckBox *> boxes;
    for (QAction *a : m_flags) {
        QCheckBox *box = new QCheckBox(a->text(), panel);
        box->setObjectName(a->objectName());
        box->setChecked(a->isChecked());
        box->setEnabled(a->isEnabled());
        boxes.insert(a, box);
        // Окна к тому времени уже нет: состояние читается при закрытии.
        connect(dialog, &QDialog::accepted, this, [this, a, on = QPointer<QCheckBox>(box)]() {
            const bool value = on && on->isChecked();
            m_onAccept << [a, value]() { a->setChecked(value); };
        });
    }
    for (const Choice &choice : m_choices) {
        QHBoxLayout *row = new QHBoxLayout;
        QLabel *label = new QLabel(choice.label, panel);
        QComboBox *list = new QComboBox(panel);
        list->setObjectName(choice.group->objectName());
        const QList<QAction *> actions = choice.group->actions();
        for (QAction *a : actions)
            list->addItem(a->text());
        const int now = int(actions.indexOf(choice.group->checkedAction()));
        list->setCurrentIndex(now);
        label->setBuddy(list);
        row->addWidget(label);
        row->addWidget(list, 1);
        all->addLayout(row);
        QCheckBox *dependent = boxes.value(choice.firstOnly);
        connect(list, &QComboBox::activated, dialog, [dialog, dependent, radios = choice.radios](int index) {
            if (dependent)
                dependent->setEnabled(index == 0);
            QAbstractButton *first = nullptr;
            for (const QString &name : radios) {
                QAbstractButton *b = dialog->findChild<QAbstractButton *>(name);
                if (b && b->isChecked())
                    return;
                first = first ? first : b;
            }
            if (index > 0 && first)
                first->click();
        });
        connect(dialog, &QDialog::accepted, this, [this, actions, now, chosen = QPointer<QComboBox>(list)]() {
            const int index = chosen ? chosen->currentIndex() : now;
            if (index != now && index >= 0)
                m_onAccept.prepend([a = actions[index]]() { a->trigger(); });   // раньше флажков
        });
    }
    for (QAction *a : m_flags)
        all->addWidget(boxes.value(a));
    dialog->layout()->addWidget(panel);
}

void ViewportPanel::decorate(QDialog *dialog)
{
    if (!dialog || !dialog->layout() || dialog->objectName() != QLatin1String("IDD_DIALOG1") || g_panels.isEmpty())
        return;
    ViewportPanel *mine = g_panels.constLast();
    for (ViewportPanel *p : std::as_const(g_panels))
        if (dialog->parentWidget() && dialog->parentWidget()->window() == p->m_window)
            mine = p;
    g_shown = mine;
    mine->build(dialog);
}

void ViewportPanel::accepted()
{
    if (g_shown)
        g_shown->apply();
}

void ViewportPanel::apply()
{
    const QList<std::function<void()>> chosen = std::exchange(m_onAccept, {});
    QAction *command = std::exchange(m_pending, nullptr);
    m_applying = true;
    for (const std::function<void()> &step : chosen)
        step();
    m_applying = false;
    if (command)
        command->trigger();
}
