/// @file seriesdialog.cpp
/// @brief Окно «Серия по параметру» (`SeriesDialog`).
#include "seriesdialog.h"
#include "numberinput.h"

#include "lang.h"
#include "physics.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using namespace tpl;

namespace {

constexpr SeriesParam kParams[] = {SeriesParam::N, SeriesParam::Nu, SeriesParam::B, SeriesParam::Eps};

QString title(SeriesParam p)
{
    switch (p) {
    case SeriesParam::N:   return tpl::tr("концентрация N, м^-3", "density N, m^-3");
    case SeriesParam::Nu:  return tpl::tr("частота столкновений ν, 1/с", "collision frequency ν, 1/s");
    case SeriesParam::B:   return tpl::tr("индукция B, Тл", "flux density B, T");
    case SeriesParam::Eps: return QStringLiteral("eps");
    }
    return {};
}

bool any(const Shape &s)
{
    return std::any_of(std::begin(kParams), std::end(kParams), [&s](SeriesParam p) { return seriesApplies(s, p); });
}

} // namespace

bool SeriesDialog::possible(const Project &project)
{
    return std::any_of(project.shapes.begin(), project.shapes.end(), any);
}

SeriesDialog::SeriesDialog(const Project &project, QWidget *parent) : QDialog(parent), m_project(project), m_result(project)
{
    setObjectName(QStringLiteral("seriesDialog"));
    setWindowTitle(tpl::tr("Серия по параметру", "Parameter series"));
    setMinimumWidth(520);
    auto *root = new QVBoxLayout(this);
    auto *about = new QLabel(tpl::tr("Фигура заменяется копиями с разными значениями, по варианту на каждую. Один прогон даёт файл .s на каждое значение; "
                                     "семейство кривых и цветную карту показывает TMCGROUT: «Параметры окна» → «Семейство кривых».",
                                     "The shape is replaced with copies that have different values, one variant each. A single run gives an .s file for every value; "
                                     "TMCGROUT shows the family of curves and the color map: Viewport settings, Family of curves."));
    about->setProperty("mute", true);
    about->setWordWrap(true);
    root->addWidget(about);
    auto *form = new QFormLayout;
    root->addLayout(form);
    m_shape = new QComboBox;
    m_shape->setObjectName(QStringLiteral("seriesShape"));
    for (const Shape &s : m_project.shapes)
        if (any(s))
            m_shape->addItem(tpl::tr("%1: %2", "%1: %2").arg(s.id).arg(s.name.isEmpty() ? tpl::tr("фигура", "shape") : s.name), s.id);
    form->addRow(tpl::tr("Фигура:", "Shape:"), m_shape);
    m_param = new QComboBox;
    m_param->setObjectName(QStringLiteral("seriesParam"));
    form->addRow(tpl::tr("Менять:", "Vary:"), m_param);
    m_from = new QLineEdit;
    tmcui::watchNumber(m_from);
    m_from->setObjectName(QStringLiteral("seriesFrom"));
    form->addRow(tpl::tr("От:", "From:"), m_from);
    m_to = new QLineEdit;
    tmcui::watchNumber(m_to);
    m_to->setObjectName(QStringLiteral("seriesTo"));
    form->addRow(tpl::tr("До:", "To:"), m_to);
    m_count = new tmcui::CountBox;
    m_count->setObjectName(QStringLiteral("seriesCount"));
    m_count->setRange(2, 60);
    m_count->setValue(6);
    form->addRow(tpl::tr("Сколько значений:", "Number of values:"), m_count);
    m_log = new QCheckBox(tpl::tr("равные отношения (логарифмический шаг)", "equal ratios (logarithmic step)"));
    m_log->setObjectName(QStringLiteral("seriesLog"));
    form->addRow(QString(), m_log);
    m_note = new QLabel;
    m_note->setObjectName(QStringLiteral("seriesNote"));
    m_note->setProperty("mute", true);
    m_note->setWordWrap(true);
    root->addWidget(m_note);
    root->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    m_ok->setText(tpl::tr("Построить", "Build"));
    m_ok->setProperty("accent", true);
    buttons->button(QDialogButtonBox::Cancel)->setText(tpl::tr("Отмена", "Cancel"));
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_shape, &QComboBox::currentIndexChanged, this, &SeriesDialog::fillParams);
    connect(m_param, &QComboBox::currentIndexChanged, this, &SeriesDialog::suggest);
    for (QLineEdit *e : {m_from, m_to})
        connect(e, &QLineEdit::textChanged, this, &SeriesDialog::refresh);
    connect(m_count, &QSpinBox::valueChanged, this, &SeriesDialog::refresh);
    connect(m_log, &QCheckBox::toggled, this, &SeriesDialog::refresh);
    fillParams();
}

void SeriesDialog::fillParams()
{
    {
        const QSignalBlocker quiet(m_param);
        m_param->clear();
        for (const Shape &s : m_project.shapes)
            if (s.id == m_shape->currentData().toInt() && m_shape->currentIndex() >= 0)
                for (const SeriesParam p : kParams)
                    if (seriesApplies(s, p))
                        m_param->addItem(title(p), int(p));
    }
    suggest();
}

void SeriesDialog::suggest()
{
    const SeriesParam what = SeriesParam(m_param->currentData().toInt());
    for (const Shape &s : m_project.shapes)
        if (s.id == m_shape->currentData().toInt() && m_param->currentIndex() >= 0) {
            const double now = seriesValue(s, what);
            const QSignalBlocker a(m_from), b(m_to), c(m_log);
            const auto text = [](double v) { return QString::number(v, 'g', 4); };
            m_from->setText(text(what == SeriesParam::Eps ? 1 : what == SeriesParam::Nu ? 0 : now / 5));
            m_to->setText(text(what == SeriesParam::Eps ? std::max(2.0, now) : what == SeriesParam::Nu && !(now > 0) ? 1e10 : now));
            m_log->setChecked(false);
        }
    refresh();
}

void SeriesDialog::refresh()
{
    const SeriesParam what = SeriesParam(m_param->currentData().toInt());
    const auto number = [](const QLineEdit *e) {
        double v = NAN;
        tmcui::readNumber(e->text(), &v);
        return v;
    };
    const QVector<double> values = seriesValues(number(m_from), number(m_to), m_count->value(), m_log->isChecked());
    m_result = m_project;
    const QString error = m_param->currentIndex() < 0 ? tpl::tr("в задании нет плазмы и диэлектриков", "the task has no plasma or dielectrics")
                          : values.isEmpty() ? tpl::tr("нужны два разных числа (для равных отношений — больше нуля)", "two different numbers are needed (above zero for equal ratios)")
                                             : addSeries(&m_result, m_shape->currentData().toInt(), what, values);
    m_ok->setEnabled(error.isEmpty());
    if (!error.isEmpty()) {
        m_note->setText(tpl::tr("Серию построить нельзя: %1.", "The series cannot be built: %1.").arg(error));
        return;
    }
    QStringList list;
    for (const double v : values)
        list << QString::number(v, 'g', 4);
    QString text = tpl::tr("Значения: %1. Вариантов в задании: %2, шагов расчёта: %3.", "Values: %1. Variants in the task: %2, calculation steps: %3.")
                       .arg(list.join(QStringLiteral("; "))).arg(m_result.variants.size()).arg(m_result.stepCount());
    if (what == SeriesParam::N)
        text += tpl::tr(" Плазменная частота: %1…%2 ГГц.", " Plasma frequency: %1...%2 GHz.")
                    .arg(plasmaFreqGHz(values.first()), 0, 'g', 3).arg(plasmaFreqGHz(values.last()), 0, 'g', 3);
    if (what == SeriesParam::B)
        text += tpl::tr(" Циклотронная частота: %1…%2 ГГц.", " Cyclotron frequency: %1...%2 GHz.")
                    .arg(std::fabs(cyclotronFreqGHz(values.first())), 0, 'g', 3).arg(std::fabs(cyclotronFreqGHz(values.last())), 0, 'g', 3);
    m_note->setText(text);
}
