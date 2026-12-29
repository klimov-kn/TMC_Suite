/// @file epstabledialog.cpp
/// @brief Реализация окна «eps по частотам» `EpsTableDialog`.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
#include "epstabledialog.h"
#include "numberinput.h"

#include "dtheme.h"
#include "emitter.h"
#include "expr.h"
#include "lang.h"
#include "project.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cmath>

using namespace tpl;

namespace {

/// @brief Читает число из ячейки; дробная часть — через точку.
/// @param[in]  text  текст ячейки
/// @param[out] ok    true — это число
/// @return Число; 0 при ошибке.
double cellNumber(const QString &text, bool *ok)
{
    double v = 0;
    *ok = tmcui::readNumber(text, &v);
    return v;
}

} // namespace

EpsTableDialog::EpsTableDialog(const QString &title, const QVector<double> &freqs, double base,
                               const QVector<QPointF> &table, QWidget *parent)
    : QDialog(parent), m_freqs(freqs), m_result(table)
{
    setWindowTitle(tpl::tr("eps по частотам", "eps per frequency"));
    setMinimumSize(460, 420);
    auto *root = new QVBoxLayout(this);

    auto *what = new QLabel(tpl::tr("«%1»: на каждом шаге расчёта — своя проницаемость. Так считают среду с "
        "дисперсией и E-плоскостные волноводы. Пишите саму eps: добавку eps-1 программа "
        "поставит в файл сама.",
        "\"%1\": each computation step has its own permittivity. This is how a dispersive "
        "medium and E-plane waveguides are computed. Enter eps itself: the program writes "
        "the increment eps-1 to the file.").arg(title));
    what->setWordWrap(true);
    root->addWidget(what);

    m_table = new QTableWidget(int(m_freqs.size()), 2);
    m_table->setItemDelegate(new tmcui::NumberDelegate(m_table));
    m_table->setObjectName(QStringLiteral("epsTable"));
    m_table->setHorizontalHeaderLabels({tpl::tr("Частота, ГГц", "Frequency, GHz"),
                                        QStringLiteral("eps")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    for (int i = 0; i < m_freqs.size(); ++i) {
        auto *f = new QTableWidgetItem(formatFreq(m_freqs.at(i)));
        f->setFlags(f->flags() & ~Qt::ItemIsEditable); // частоты — со страницы «Расчёт»
        m_table->setItem(i, 0, f);
        m_table->setItem(i, 1, new QTableWidgetItem(
                                   formatCompact(valueAtFreq(table, base, m_freqs.at(i)))));
    }
    root->addWidget(m_table, 1);

    auto *row = new QHBoxLayout;
    m_formula = new QLineEdit;
    m_formula->setObjectName(QStringLiteral("epsTableFormula"));
    m_formula->setPlaceholderText(tpl::tr("например  1-(6.5172/f)^2", "e.g.  1-(6.5172/f)^2"));
    m_formula->setToolTip(tpl::tr("f — частота строки, ГГц. Для прямоугольного волновода шириной a мм: "
        "eps = 1-(149.896/(a*f))^2.",
        "f is the row frequency, GHz. For a rectangular waveguide of width a mm: "
        "eps = 1-(149.896/(a*f))^2."));
    auto *fill = new QPushButton(tpl::tr("Заполнить", "Fill"));
    fill->setObjectName(QStringLiteral("epsTableFill"));
    row->addWidget(new QLabel(QStringLiteral("eps(f) =")));
    row->addWidget(m_formula, 1);
    row->addWidget(fill);
    root->addLayout(row);

    m_hint = new QLabel;
    m_hint->setWordWrap(true);
    m_hint->setProperty("mute", true);
    root->addWidget(m_hint);

    auto *buttons = new QDialogButtonBox;
    auto *ok = buttons->addButton(tpl::tr("Применить", "Apply"), QDialogButtonBox::AcceptRole);
    ok->setProperty("accent", true);
    auto *one = buttons->addButton(tpl::tr("Одно значение на все частоты", "One value for all frequencies"),
                                   QDialogButtonBox::ResetRole);
    one->setObjectName(QStringLiteral("epsTableClear"));
    buttons->addButton(tpl::tr("Отмена", "Cancel"), QDialogButtonBox::RejectRole);
    root->addWidget(buttons);

    for (QPushButton *b : {fill, one})
        b->setAutoDefault(false);
    connect(fill, &QPushButton::clicked, this, &EpsTableDialog::fillByFormula);
    connect(m_formula, &QLineEdit::returnPressed, this, &EpsTableDialog::fillByFormula);
    connect(ok, &QPushButton::clicked, this, &EpsTableDialog::apply);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(one, &QPushButton::clicked, this, [this] {
        m_result.clear();
        accept();
    });
    // Enter в формуле — «заполнить», а не «применить и закрыть».
    ok->setAutoDefault(false);
    ok->setDefault(false);
    dtheme::fitToScreen(this);
}

void EpsTableDialog::fillByFormula()
{
    const QString text = m_formula->text().trimmed();
    const ExprProgram prog = ExprProgram::compile(text);
    for (int i = 0; i < m_freqs.size(); ++i) {
        const auto v = prog.valid() ? prog.eval({{QStringLiteral("f"), m_freqs.at(i)}})
                                    : std::optional<double>();
        if (!v || !std::isfinite(*v)) {
            m_hint->setText(tpl::tr("Формулу «%1» вычислить не удалось: переменная одна — f, ГГц.",
                                    "Could not evaluate the formula \"%1\": the only variable is f, GHz.")
                                .arg(text));
            return;
        }
        m_table->item(i, 1)->setText(formatCompact(*v));
    }
    m_hint->clear();
}

void EpsTableDialog::apply()
{
    QVector<QPointF> out;
    for (int i = 0; i < m_freqs.size(); ++i) {
        bool ok = false;
        const double v = cellNumber(m_table->item(i, 1)->text(), &ok);
        if (!ok) {
            m_table->setCurrentCell(i, 1);
            m_hint->setText(tpl::tr("На частоте %1 ГГц стоит не число.", "The value at %1 GHz is not a number.")
                                .arg(formatFreq(m_freqs.at(i))));
            return;
        }
        out << QPointF(m_freqs.at(i), v);
    }
    m_result = out;
    accept();
}

bool EpsTableDialog::edit(QWidget *parent, const QString &title, const QVector<double> &freqs,
                          double base, QVector<QPointF> *table)
{
    EpsTableDialog dlg(title, freqs, base, *table, parent);
    if (dlg.exec() != QDialog::Accepted)
        return false;
    *table = dlg.table();
    return true;
}

QString EpsTableDialog::summary(const QVector<QPointF> &table)
{
    if (table.isEmpty())
        return {};
    double lo = table.first().y(), hi = lo;
    for (const QPointF &pt : table) {
        lo = std::min(lo, pt.y());
        hi = std::max(hi, pt.y());
    }
    return tpl::tr("%1 знач. по частотам: %2…%3", "%1 values per frequency: %2…%3")
        .arg(table.size()).arg(lo, 0, 'g', 4).arg(hi, 0, 'g', 4);
}
