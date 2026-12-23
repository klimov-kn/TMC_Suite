// Окно «Свойства шкалы» — описание в colorscaledialog.h.
/// @file colorscaledialog.cpp
/// @brief Реализация `colorscaledialog.h`.
#include "colorscaledialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "colorpicker.h"
#include "i18n/tmci18n.h"
#include "theme.h"

using colorscale::Choice;
using colorscale::Scale;

namespace {

/// Полоса шкалы с рамкой.
QPixmap picture(const Scale &s, const Choice &c, int w, int h)
{
    QPixmap pm(w, h);
    QPainter p(&pm);
    p.drawImage(QRect(0, 0, w, h), colorscale::strip(s, c, w));
    p.setPen(theme::line());
    p.drawRect(0, 0, w - 1, h - 1);
    return pm;
}

QString number(double v) { return QString::number(v, 'g', 6); }

bool read(const QLineEdit *e, double *v)
{
    bool ok = false;
    const double x = e->text().trimmed().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    if (ok && std::isfinite(x))
        *v = x;
    return ok && std::isfinite(x);
}

} // namespace

// --- окно свойств ---

QIcon scaleIcon(const Scale &s)
{
    return QIcon(picture(s, {s.id, false, s.levels > 1 ? 8 : 0}, 32, 32));
}

ColorScaleDialog::ColorScaleDialog(const ColorScaleSetup &setup, const ColorScaleState &state, Apply apply, QWidget *parent)
    : QDialog(parent), m_setup(setup), m_state(state), m_before(state), m_apply(std::move(apply))
{
    setObjectName(QStringLiteral("colorScaleDialog"));
    setWindowTitle(tmci18n::tr("Свойства шкалы", "Color scale properties") + (setup.title.isEmpty() ? QString() : QStringLiteral(" — ") + setup.title));
    auto *all = new QVBoxLayout(this);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("scales"));
    m_list->setIconSize(QSize(170, 18));
    m_list->setSpacing(2);
    m_list->setMinimumSize(460, 300);
    all->addWidget(m_list, 1);

    auto *own = new QHBoxLayout;
    auto *create = new QPushButton(tmci18n::tr("Своя шкала…", "Own scale..."), this);
    create->setObjectName(QStringLiteral("createScale"));
    create->setToolTip(tmci18n::tr("Составить свою шкалу; начало — копия выбранной", "Make your own scale, starting from a copy of the selected one"));
    m_edit = new QPushButton(tmci18n::tr("Изменить…", "Edit..."), this);
    m_edit->setObjectName(QStringLiteral("editScale"));
    m_remove = new QPushButton(tmci18n::tr("Удалить", "Delete"), this);
    m_remove->setObjectName(QStringLiteral("removeScale"));
    for (QPushButton *b : {create, m_edit, m_remove})
        own->addWidget(b);
    own->addStretch(1);
    all->addLayout(own);

    m_preview = new QLabel(this);
    m_preview->setScaledContents(true);
    m_preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_preview->setFixedHeight(26);
    all->addWidget(m_preview);

    m_steps = new QCheckBox(tmci18n::tr("Ступенями, уровней:", "In bands, levels:"), this);
    m_steps->setObjectName(QStringLiteral("steps"));
    m_levels = new QSpinBox(this);
    m_levels->setObjectName(QStringLiteral("levels"));
    m_levels->setRange(2, 64);
    m_levels->setValue(state.choice.levels > 1 ? state.choice.levels : 16);
    m_reversed = new QCheckBox(tmci18n::tr("Обратный порядок цветов", "Reverse the colors"), this);
    m_reversed->setObjectName(QStringLiteral("reversed"));
    auto *look = new QHBoxLayout, *limits = new QHBoxLayout;
    look->addWidget(m_steps);
    look->addWidget(m_levels);
    look->addSpacing(24);
    look->addWidget(m_reversed);
    look->addStretch(1);
    m_automatic = new QCheckBox(tmci18n::tr("Пределы по данным", "Limits from the data"), this);
    m_automatic->setObjectName(QStringLiteral("automatic"));
    m_lo = new QLineEdit(number(state.lo), this);
    m_lo->setObjectName(QStringLiteral("lo"));
    m_hi = new QLineEdit(number(state.hi), this);
    m_hi->setObjectName(QStringLiteral("hi"));
    auto *from = new QLabel(tmci18n::tr("минимум", "minimum"), this), *to = new QLabel(tmci18n::tr("максимум", "maximum"), this);
    limits->addWidget(m_automatic);
    limits->addSpacing(24);
    limits->addWidget(from);
    limits->addWidget(m_lo);
    limits->addSpacing(8);
    limits->addWidget(to);
    limits->addWidget(m_hi);
    for (QWidget *w : std::initializer_list<QWidget *>{m_automatic, from, m_lo, to, m_hi})
        w->setVisible(setup.limits);
    all->addLayout(look);
    all->addLayout(limits);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults, this);
    box->button(QDialogButtonBox::Ok)->setText(tmci18n::tr("ОК", "OK"));
    box->button(QDialogButtonBox::Cancel)->setText(tmci18n::tr("Отмена", "Cancel"));
    box->button(QDialogButtonBox::RestoreDefaults)->setText(tmci18n::tr("По умолчанию", "Default"));
    all->addWidget(box);

    m_steps->setChecked(state.choice.levels > 1);
    m_reversed->setChecked(state.choice.reversed);
    m_automatic->setChecked(state.automatic);
    fill(state.choice.id);
    changed();

    connect(m_list, &QListWidget::currentRowChanged, this, [this]() {
        const Scale *s = current();
        if (m_filling || !s)
            return;
        // У каждой шкалы свой обычный вид: «как в HFSS» — ступени.
        m_filling = true;
        m_steps->setChecked(s->levels > 1);
        if (s->levels > 1)
            m_levels->setValue(s->levels);
        m_filling = false;
        changed();
    });
    connect(m_steps, &QCheckBox::toggled, this, [this]() { changed(); });
    connect(m_levels, &QSpinBox::valueChanged, this, [this]() { changed(); });
    connect(m_reversed, &QCheckBox::toggled, this, [this]() { changed(); });
    connect(m_automatic, &QCheckBox::toggled, this, [this]() { changed(); });
    connect(m_lo, &QLineEdit::editingFinished, this, [this]() { changed(); });
    connect(m_hi, &QLineEdit::editingFinished, this, [this]() { changed(); });
    connect(create, &QPushButton::clicked, this, [this]() { edit(true); });
    connect(m_edit, &QPushButton::clicked, this, [this]() { edit(false); });
    connect(m_remove, &QPushButton::clicked, this, [this]() {
        if (const Scale *s = current(); s && s->own) {
            colorscale::removeOwn(s->id);
            fill(m_setup.standard.id);
            changed();
        }
    });
    connect(box->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, [this]() {
        m_filling = true;
        m_steps->setChecked(m_setup.standard.levels > 1);
        if (m_setup.standard.levels > 1)
            m_levels->setValue(m_setup.standard.levels);
        m_reversed->setChecked(m_setup.standard.reversed);
        m_automatic->setChecked(true);
        m_filling = false;
        fill(m_setup.standard.id);
        changed();
    });
    connect(box, &QDialogButtonBox::accepted, this, [this]() {
        changed();      // число в поле могло остаться без подтверждения
        accept();
    });
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(this, &QDialog::rejected, this, [this]() {
        // Шкалу, выбранную до открытия окна, могли удалить: тогда — шкала по умолчанию.
        const bool there = std::any_of(m_scales.begin(), m_scales.end(), [this](const Scale &s) { return s.id == m_before.choice.id; });
        if (!there)
            m_before.choice = m_setup.standard;
        if (m_apply)
            m_apply(m_before);
    });
}

ColorScaleDialog *ColorScaleDialog::openFor(const ColorScaleSetup &setup, const ColorScaleState &state, Apply apply, QWidget *parent)
{
    auto *d = new ColorScaleDialog(setup, state, std::move(apply), parent);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->open();
    return d;
}

const Scale *ColorScaleDialog::current() const
{
    const int i = m_list->currentRow();
    return i >= 0 && i < m_scales.size() ? &m_scales[i] : nullptr;
}

void ColorScaleDialog::fill(const QString &select)
{
    m_filling = true;
    m_scales = m_setup.first + colorscale::scales(m_setup.uses);
    m_list->clear();
    int row = 0;
    for (int i = 0; i < m_scales.size(); ++i) {
        const Scale &s = m_scales[i];
        Choice c;
        c.levels = s.levels;
        QIcon icon(picture(s, c, 170, 18));
        icon.addPixmap(picture(s, c, 170, 18), QIcon::Selected);    // иначе выбранная полоса подкрашивается
        auto *item = new QListWidgetItem(icon, s.name, m_list);
        item->setData(Qt::UserRole, s.id);
        if (s.id == select)
            row = i;
    }
    m_list->setCurrentRow(row);
    m_list->scrollToItem(m_list->currentItem());
    m_filling = false;
}

void ColorScaleDialog::changed()
{
    const Scale *s = current();
    if (m_filling || !s)
        return;
    m_levels->setEnabled(m_steps->isChecked());
    m_lo->setEnabled(!m_automatic->isChecked());
    m_hi->setEnabled(!m_automatic->isChecked());
    m_edit->setEnabled(s->own);
    m_remove->setEnabled(s->own);
    ColorScaleState next = m_state;
    next.choice = {s->id, m_reversed->isChecked(), m_steps->isChecked() ? m_levels->value() : 0};
    next.automatic = !m_setup.limits || m_automatic->isChecked();
    double lo = next.lo, hi = next.hi;
    if (read(m_lo, &lo) && read(m_hi, &hi) && lo < hi) {
        // Нетронутое поле не меняет предел: в нём число округлено.
        next.lo = m_lo->text() == number(next.lo) ? next.lo : lo;
        next.hi = m_hi->text() == number(next.hi) ? next.hi : hi;
    } else if (!next.automatic) {
        // Неверные числа не применяются: поля возвращаются к действующим.
        m_lo->setText(number(next.lo));
        m_hi->setText(number(next.hi));
    }
    m_preview->setPixmap(picture(*s, next.choice, 1024, 26));
    const bool news = next.choice != m_state.choice || next.automatic != m_state.automatic || next.lo != m_state.lo || next.hi != m_state.hi;
    m_state = next;
    if (news && m_apply)
        m_apply(m_state);
}

void ColorScaleDialog::edit(bool copy)
{
    const Scale *s = current();
    if (!s || (!copy && !s->own))
        return;
    Scale start = *s;
    if (copy) {
        start.id.clear();
        start.name = tmci18n::tr("Моя шкала", "My scale");
        start.uses = start.uses & m_setup.uses ? start.uses : m_setup.uses;
        start.even = false;
        start.own = true;
        // Плавная шкала между теми же цветами: равномерный по светлоте переход заменён частыми опорными цветами.
        if (s->even) {
            start.stops.clear();
            const int n = int(s->stops.size() - 1) * 2;
            for (int i = 0; i <= n; ++i)
                start.stops << colorscale::Stop{double(i) / n, colorscale::colorAt(*s, double(i) / n)};
        }
    }
    auto *e = new ColorScaleEditor(start, this);
    e->setAttribute(Qt::WA_DeleteOnClose);
    connect(e, &QDialog::accepted, this, [this, e]() {
        const QString id = colorscale::saveOwn(e->result());
        fill(id);
        m_state.choice.id.clear();  // цвета той же шкалы могли измениться: рисунок обновляется в любом случае
        changed();
    });
    e->open();
}

// --- полоса с движками ---

ColorStopStrip::ColorStopStrip(const Scale &s, QWidget *parent)
    : QWidget(parent), m_scale(s)
{
    setObjectName(QStringLiteral("stops"));
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(sizeHint());
    setToolTip(tmci18n::tr("Щелчок по полосе — новый цвет, движок — сдвиг, двойной щелчок по движку — выбор цвета, Delete — убрать",
                  "Click the bar to add a color, drag a handle to move it, double-click it to pick a color, Delete removes it"));
}

void ColorStopStrip::select(int index)
{
    m_selected = std::clamp(index, 0, int(m_scale.stops.size()) - 1);
    update();
    emit changed();
}

void ColorStopStrip::setColor(int index, const QColor &c)
{
    m_scale.stops[index].color = c;
    if ((m_scale.uses & colorscale::Phase) && !inner(index)) {
        m_scale.stops.first().color = c;
        m_scale.stops.last().color = c;
    }
    update();
    emit changed();
}

void ColorStopStrip::setPlace(int index, double at)
{
    if (!inner(index))
        return;
    m_scale.stops[index].at = std::clamp(at, m_scale.stops[index - 1].at + 0.001, m_scale.stops[index + 1].at - 0.001);
    update();
    emit changed();
}

void ColorStopStrip::add(double at)
{
    int i = 1;
    while (i < m_scale.stops.size() - 1 && m_scale.stops[i].at < at)
        ++i;
    if (m_scale.stops[i].at - m_scale.stops[i - 1].at < 0.004)
        return;
    m_scale.stops.insert(i, {at, colorscale::colorAt(m_scale, at)});
    m_selected = i;
    setPlace(i, at);
}

void ColorStopStrip::remove(int index)
{
    if (!inner(index))
        return;
    m_scale.stops.removeAt(index);
    select(index - 1);
}

int ColorStopStrip::stopAt(const QPointF &p) const
{
    const QRectF r = bar();
    int best = -1;
    double near = 9;
    for (int i = 0; i < m_scale.stops.size(); ++i) {
        const double d = std::fabs(r.left() + m_scale.stops[i].at * r.width() - p.x());
        if (p.y() > r.bottom() && d < near) {
            near = d;
            best = i;
        }
    }
    return best;
}

void ColorStopStrip::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QRectF r = bar();
    p.drawImage(r, colorscale::strip(m_scale, Choice(), int(r.width())));
    p.setPen(theme::line());
    p.drawRect(r);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < m_scale.stops.size(); ++i) {
        const double x = r.left() + m_scale.stops[i].at * r.width();
        p.setPen(QPen(i == m_selected ? theme::accent() : theme::textDim(), i == m_selected ? 2.2 : 1));
        p.setBrush(m_scale.stops[i].color);
        p.drawPolygon(QPolygonF({{x, r.bottom() + 2}, {x + 6, r.bottom() + 10}, {x + 6, r.bottom() + 22}, {x - 6, r.bottom() + 22}, {x - 6, r.bottom() + 10}}));
    }
}

void ColorStopStrip::mousePressEvent(QMouseEvent *e)
{
    const int i = stopAt(e->position());
    if (e->button() != Qt::LeftButton)
        return;
    if (i >= 0)
        select(i);
    else if (bar().contains(e->position()))
        add((e->position().x() - bar().left()) / bar().width());
    else
        return;
    m_drag = true;
}

void ColorStopStrip::mouseMoveEvent(QMouseEvent *e)
{
    if (m_drag && (e->buttons() & Qt::LeftButton))
        setPlace(m_selected, (e->position().x() - bar().left()) / bar().width());
}

void ColorStopStrip::mouseDoubleClickEvent(QMouseEvent *e)
{
    m_drag = false;
    if (const int i = stopAt(e->position()); i >= 0)
        emit colorWanted(i);
}

void ColorStopStrip::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Delete)
        remove(m_selected);
    else
        QWidget::keyPressEvent(e);
}

// --- редактор ---

ColorScaleEditor::ColorScaleEditor(const Scale &s, QWidget *parent)
    : QDialog(parent), m_strip(new ColorStopStrip(s, this))
{
    setObjectName(QStringLiteral("colorScaleEditor"));
    setWindowTitle(tmci18n::tr("Своя шкала", "Own color scale"));
    auto *all = new QVBoxLayout(this);
    m_name = new QLineEdit(s.name, this);
    m_name->setObjectName(QStringLiteral("name"));
    auto *top = new QHBoxLayout;
    top->addWidget(new QLabel(tmci18n::tr("Название", "Name"), this));
    top->addWidget(m_name, 1);
    all->addLayout(top);
    all->addWidget(m_strip);

    auto *row = new QHBoxLayout;
    m_color = new QPushButton(tmci18n::tr("Цвет…", "Color..."), this);
    m_color->setObjectName(QStringLiteral("color"));
    m_place = new QDoubleSpinBox(this);
    m_place->setObjectName(QStringLiteral("place"));
    m_place->setRange(0, 100);
    m_place->setDecimals(1);
    m_place->setSuffix(QStringLiteral(" %"));
    m_place->setKeyboardTracking(false);
    m_remove = new QPushButton(tmci18n::tr("Убрать цвет", "Remove color"), this);
    m_remove->setObjectName(QStringLiteral("removeStop"));
    row->addWidget(m_color);
    row->addWidget(new QLabel(tmci18n::tr("Место от минимума", "Position from the minimum"), this));
    row->addWidget(m_place);
    row->addWidget(m_remove);
    row->addStretch(1);
    all->addLayout(row);
    auto *hint = new QLabel(tmci18n::tr("Слева — минимум, справа — максимум. Щелчок по полосе добавляет цвет.",
                               "The minimum is on the left, the maximum on the right. Click the bar to add a color."), this);
    hint->setWordWrap(true);
    all->addWidget(hint);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    box->button(QDialogButtonBox::Save)->setText(tmci18n::tr("Сохранить", "Save"));
    box->button(QDialogButtonBox::Cancel)->setText(tmci18n::tr("Отмена", "Cancel"));
    all->addWidget(box);

    connect(m_strip, &ColorStopStrip::changed, this, &ColorScaleEditor::refresh);
    connect(m_strip, &ColorStopStrip::colorWanted, this, &ColorScaleEditor::pick);
    connect(m_color, &QPushButton::clicked, this, [this]() { pick(m_strip->selected()); });
    connect(m_remove, &QPushButton::clicked, this, [this]() { m_strip->remove(m_strip->selected()); });
    connect(m_place, &QDoubleSpinBox::valueChanged, this, [this](double v) { m_strip->setPlace(m_strip->selected(), v / 100); });
    connect(m_name, &QLineEdit::textChanged, this, [box](const QString &t) { box->button(QDialogButtonBox::Save)->setEnabled(!t.trimmed().isEmpty()); });
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    refresh();
}

Scale ColorScaleEditor::result() const
{
    Scale s = m_strip->scale();
    s.name = m_name->text().trimmed();
    return s;
}

void ColorScaleEditor::refresh()
{
    const int i = m_strip->selected();
    const QSignalBlocker quiet(m_place);
    m_place->setValue(100 * m_strip->scale().stops[i].at);
    m_place->setEnabled(m_strip->inner(i));
    m_remove->setEnabled(m_strip->inner(i));
    QPixmap pm(22, 14);
    pm.fill(m_strip->scale().stops[i].color);
    m_color->setIcon(QIcon(pm));
}

void ColorScaleEditor::pick(int index)
{
    QColor c;
    if (tmcPickColor(this, m_strip->scale().stops[index].color, &c))
        m_strip->setColor(index, c);
}
