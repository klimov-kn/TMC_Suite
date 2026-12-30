/// @file modedialog.cpp
/// @brief Окно «Смена ядра» (`ModeDialog`).
#include "modedialog.h"

#include "dtheme.h"
#include "lang.h"
#include "numberinput.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

using namespace tpl;

namespace {

QString list(const QString &title, const QStringList &items)
{
    if (items.isEmpty())
        return {};
    QString out = QStringLiteral("<p><b>%1</b></p><ul>").arg(title.toHtmlEscaped());
    for (const QString &s : items)
        out += QStringLiteral("<li>%1</li>").arg(s.toHtmlEscaped());
    return out + QStringLiteral("</ul>");
}

} // namespace

ModeDialog::ModeDialog(const Project &project, QWidget *parent) : QDialog(parent), m_project(project)
{
    setObjectName(QStringLiteral("modeDialog"));
    const bool toX = project.kernel == Kernel::H;
    setWindowTitle(toX ? tpl::tr("Смена ядра: H-мода → X-мода", "Change of kernel: H-mode → X-mode")
                       : tpl::tr("Смена ядра: X-мода → H-мода", "Change of kernel: X-mode → H-mode"));
    setMinimumWidth(600);
    auto *root = new QVBoxLayout(this);
    m_head = new QLabel;
    m_head->setObjectName(QStringLiteral("modeHead"));
    m_head->setWordWrap(true);
    root->addWidget(m_head);

    m_narrowRow = new QWidget;
    auto *row = new QHBoxLayout(m_narrowRow);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(new QLabel(tpl::tr("Узкая стенка волновода b, мм:", "Narrow wall of the waveguide b, mm:")));
    m_narrow = new QLineEdit;
    m_narrow->setObjectName(QStringLiteral("modeNarrow"));
    m_narrow->setMaximumWidth(110);
    m_narrow->setToolTip(tpl::tr("По чертежу H-моды b неизвестна. На ответ она не влияет: поле вдоль b не меняется.",
                                 "The H-mode drawing does not contain b. It does not affect the answer: the field does not vary along b."));
    row->addWidget(m_narrow);
    row->addStretch();
    root->addWidget(m_narrowRow);

    m_text = new QLabel;
    m_text->setObjectName(QStringLiteral("modeText"));
    m_text->setWordWrap(true);
    m_text->setTextFormat(Qt::RichText);
    m_text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_text->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(m_text);
    scroll->setMinimumHeight(230);
    root->addWidget(scroll, 1);

    auto *buttons = new QDialogButtonBox;
    m_convert = buttons->addButton(tpl::tr("Перевести", "Convert"), QDialogButtonBox::AcceptRole);
    m_convert->setObjectName(QStringLiteral("modeConvert"));
    m_convert->setProperty("accent", true);
    auto *only = buttons->addButton(tpl::tr("Только сменить ядро", "Change the kernel only"), QDialogButtonBox::ActionRole);
    only->setObjectName(QStringLiteral("modeKernelOnly"));
    only->setToolTip(tpl::tr("Чертёж останется как есть. Та же картинка в другом ядре — другая задача: стенка METAL в X-моде для волновода не стенка.",
                             "The drawing stays as it is. The same picture in the other kernel is a different problem: in the X-mode a METAL wall is not the wall of a waveguide."));
    buttons->addButton(tpl::tr("Отмена", "Cancel"), QDialogButtonBox::RejectRole);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(only, &QPushButton::clicked, this, [this] { done(KernelOnly); });

    m_switch = switchMode(m_project);
    m_narrowRow->setVisible(toX && m_switch.scene == ModeScene::Waveguide);
    m_narrow->setText(QString::number(m_switch.narrow, 'g', 6));
    connect(m_narrow, &QLineEdit::textChanged, this, &ModeDialog::refresh);
    refresh();
    dtheme::fitToScreen(this);
}

void ModeDialog::refresh()
{
    double b = 0.0;
    if (!m_narrowRow->isHidden()) {
        if (!tmcui::readNumber(m_narrow->text(), &b) || !(b > 0.0)) {
            m_convert->setEnabled(false);
            m_text->setText(tpl::tr("Размер b — число больше нуля, в миллиметрах.", "The size b is a number above zero, in millimeters.").toHtmlEscaped());
            return;
        }
        m_switch = switchMode(m_project, b);
    }
    m_convert->setEnabled(m_switch.ok);
    if (!m_switch.ok) {
        m_head->setText(tpl::tr("Это задание программа сама не переводит.", "The program does not convert this task by itself."));
        m_text->setText(QStringLiteral("<p>%1.</p>").arg((m_switch.refusal.left(1).toUpper() + m_switch.refusal.mid(1)).toHtmlEscaped()) + list(tpl::tr("О чём помнить", "Remember"), m_switch.notes));
        return;
    }
    m_head->setText(m_switch.scene == ModeScene::Waveguide
                        ? tpl::tr("Это волновод с a = %1 мм, критическая частота %2 ГГц. В другой моде он чертится иначе; программа перечертит его, ответ останется тем же.",
                                  "This is a waveguide with a = %1 mm, cutoff frequency %2 GHz. In the other mode it is drawn differently; the program will redraw it, the answer stays the same.")
                              .arg(QString::number(m_switch.wide, 'g', 5), QString::number(m_switch.cutoff, 'g', 5))
                        : tpl::tr("Тела останутся на месте, но поляризация волны станет другой — это другая задача.",
                                  "The bodies stay in place, but the wave polarization becomes different: this is a different problem."));
    m_text->setText(list(tpl::tr("Что изменится", "What will change"), m_switch.changes) + list(tpl::tr("О чём помнить", "Remember"), m_switch.notes));
}
