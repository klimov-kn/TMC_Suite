/// @file portdialog.cpp
/// @brief Реализация диалога «Свойства порта» (`PortDialog`).
///
/// Часть интерфейса редактора заданий.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-dialogs
#include "portdialog.h"
#include "numberinput.h"

#include "cp1251.h"
#include "emitter.h"
#include "epstabledialog.h"
#include "physics.h"
#include "sigfile.h"
#include "spinkeep.h"
#include "signalgallery.h"
#include "signalpreview.h"
#include "dtheme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSplitter>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include "lang.h"

using namespace tpl;

namespace {

/// Счётчик с единицей и нужной точностью — их в этом окне два десятка.
/// @brief Создаёт числовое поле с диапазоном, единицей и точностью.
/// @param[in] value     начальное значение.
/// @param[in] lo        нижняя граница.
/// @param[in] hi        верхняя граница.
/// @param[in] suffix    подпись единиц после числа.
/// @param[in] decimals  знаков после запятой.
/// @param[in] step      шаг стрелок.
/// @return Новый `QDoubleSpinBox` без родителя.
QDoubleSpinBox *spin(double value, double lo, double hi, const QString &suffix, int decimals = 3,
                     double step = 0.1)
{
    auto *s = new tmcui::NumberBox;
    s->setRange(lo, hi);
    s->setDecimals(decimals);
    s->setSingleStep(step);
    s->setSuffix(suffix);
    s->setValue(value);
    return s;
}

} // namespace

PortDialog::PortDialog(const Port &p, const Project &project, QWidget *parent)
    : QDialog(parent), m_port(p), m_project(project)
{
    setWindowTitle(tpl::tr("Свойства порта", "Port properties"));
    setSizeGripEnabled(true);
    m_points = p.signal.wave.points;
    m_tableTones = p.signal.wave.tableTones;

    // Слева поля в прокрутке, справа форма импульса: она видна при любой правке.
    auto *content = new QWidget;
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(0, 0, 0, 0);

    buildPlacement(content);
    buildExcitation(content);
    root->insertWidget(0, root->itemAt(1)->widget());    // сигнал первым: рядом с его графиком
    root->addStretch();
    auto *side = new QWidget;
    auto *sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    buildPreview(side);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMinimumWidth(content->minimumSizeHint().width() + 48);
    auto *split = new QSplitter(Qt::Horizontal);
    split->addWidget(scroll);
    split->addWidget(side);
    split->setChildrenCollapsible(false);
    split->setStretchFactor(1, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tpl::tr("Применить", "Apply"));
    buttons->button(QDialogButtonBox::Ok)->setProperty("accent", true);
    buttons->button(QDialogButtonBox::Cancel)->setText(tpl::tr("Отмена", "Cancel"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *outer = new QVBoxLayout(this);
    outer->addWidget(split, 1);
    outer->addWidget(buttons);

    refresh();
    dtheme::fitToScreen(this);
}

void PortDialog::buildPlacement(QWidget *parent)
{
    const Port &p = m_port;
    auto *place = new QGroupBox(tpl::tr("Размещение", "Placement"), parent);
    parent->layout()->addWidget(place);
    auto *pf = new QFormLayout(place);

    m_name = new QLineEdit(p.name);
    m_side = new QComboBox;
    m_side->addItem(tpl::tr("Левая граница", "Left boundary"), int(PortSide::Left));
    m_side->addItem(tpl::tr("Правая граница", "Right boundary"), int(PortSide::Right));
    m_side->addItem(tpl::tr("Нижняя граница", "Bottom boundary"), int(PortSide::Bottom));
    m_side->addItem(tpl::tr("Верхняя граница", "Top boundary"), int(PortSide::Top));
    m_side->setCurrentIndex(m_side->findData(int(p.side)));

    m_from = spin(p.from, -100000, 100000, tpl::tr(" мм", " mm"));
    m_to = spin(p.to, -100000, 100000, tpl::tr(" мм", " mm"));

    pf->addRow(tpl::tr("Название:", "Name:"), m_name);
    pf->addRow(tpl::tr("Сторона:", "Side:"), m_side);
    pf->addRow(tpl::tr("Апертура от:", "Aperture from:"), m_from);
    pf->addRow(tpl::tr("Апертура до:", "Aperture to:"), m_to);

    // Среда в сечении входа. Пользователь вводит саму eps, добавку (eps-1) в файл
    // подставит эмиттер. Нижняя граница НЕ ноль: ядро отвергает файл при eps <= 0,
    // поэтому ноль просто нечем ввести — ловушка закрыта полем, а не памятью человека.
    //
    // 🔑 По умолчанию eps берётся из фигуры, в которой стоит вход: восьмой параметр
    // входа — это Δε его среды (диссертация К. Н. Климова, (7.54)), и вход в диэлектрике
    // с вакуумом в этом параметре согласован не со своей средой. Руками — только если
    // среду в сечении задаёт не фигура, а модель (эффективная eps микрополоски).
    m_epsAuto = new QCheckBox(tpl::tr("По среде, в которой стоит вход", "From the medium the port sits in"));
    m_epsAuto->setChecked(p.epsAuto);
    m_epsAuto->setToolTip(tpl::tr("Программа берёт eps той фигуры, что накрывает середину апертуры в плоскости входа. "
        "Снимите галочку, чтобы задать eps руками.",
        "The program takes the eps of the shape that covers the middle of the aperture "
        "in the port plane. Clear the check box to set eps by hand."));
    pf->addRow(QString(), m_epsAuto);
    m_eps = spin(p.eps, 0.001, 10000.0, QString(), 4);
    auto *epsRow = new QWidget;
    auto *er = new QHBoxLayout(epsRow);
    er->setContentsMargins(0, 0, 0, 0);
    m_epsByFreq = p.epsTable;
    m_epsTable = new QPushButton(tpl::tr("По частотам…", "Per frequency…"));
    er->addWidget(m_eps, 1);
    er->addWidget(m_epsTable);
    pf->addRow(tpl::tr("Проницаемость на входе:", "Permittivity at the port:"), epsRow);
    connect(m_epsTable, &QPushButton::clicked, this, [this] {
        if (EpsTableDialog::edit(this, m_name->text(), m_project.freqs, m_eps->value(), &m_epsByFreq))
            refresh();
    });

    m_epsHint = new QLabel;
    m_epsHint->setProperty("mute", true);
    m_epsHint->setWordWrap(true);
    pf->addRow(QString(), m_epsHint);

    m_cutoff = new QLabel;
    m_cutoff->setProperty("mute", true);
    m_cutoff->setWordWrap(true);
    pf->addRow(QString(), m_cutoff);

    const auto touch = [this] { refresh(); };
    connect(m_from, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_to, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_eps, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_epsAuto, &QCheckBox::toggled, this, touch);
}

void PortDialog::buildExcitation(QWidget *parent)
{
    const Port &p = m_port;
    const Waveshape &w = p.signal.wave;
    auto *exc = new QGroupBox(tpl::tr("Возбуждение", "Excitation"), parent);
    parent->layout()->addWidget(exc);
    auto *box = new QVBoxLayout(exc);

    auto *head = new QFormLayout;
    head->setContentsMargins(0, 0, 0, 0);
    auto *actRow = new QWidget;
    auto *al = new QHBoxLayout(actRow);
    al->setContentsMargins(0, 0, 0, 0);
    m_active = new QRadioButton(tpl::tr("Активный (излучает)", "Active (radiates)"));
    m_passive = new QRadioButton(tpl::tr("Пассивный (только принимает)", "Passive (receives only)"));
    m_active->setChecked(p.active);
    m_passive->setChecked(!p.active);
    al->addWidget(m_active);
    al->addWidget(m_passive);
    al->addStretch();
    head->addRow(actRow);

    m_mode = new QComboBox;
    m_mode->addItem(tpl::tr("Волна H10 (волноводная)", "H10 wave (waveguide)"), int(PortMode::H10));
    m_mode->addItem(tpl::tr("Плоская волна", "Plane wave"), int(PortMode::Plane));
    m_mode->setCurrentIndex(m_mode->findData(int(p.mode)));
    head->addRow(tpl::tr("Тип волны:", "Wave type:"), m_mode);

    auto *srcRow = new QWidget;
    auto *sl = new QHBoxLayout(srcRow);
    sl->setContentsMargins(0, 0, 0, 0);
    m_byFormula = new QRadioButton(tpl::tr("Формулой ядра", "By kernel formula"));
    m_byFormula->setToolTip(tpl::tr("Ядро само считает a = Amp(t)*sin(2*pi*FREQ*t - Faza). Дёшево и точно, но "
        "выразить так можно только несущую под огибающей.",
        "The kernel itself computes a = Amp(t)*sin(2*pi*FREQ*t - Faza). Cheap and "
        "exact, but only a carrier under an envelope can be expressed this way."));
    m_byFile = new QRadioButton(tpl::tr("Файлом сигнала (любая форма)", "By signal file (any shape)"));
    m_byFile->setMinimumWidth(m_byFile->sizeHint().width() + 16);     // выбранная подпись шире
    m_byFile->setToolTip(tpl::tr("Падающую волну задаёт файл .sig, который программа напишет сама. Так задаются "
        "формы, которых в языке нет: гребёнка тонов на всю полосу за один проход, ЛЧМ, "
        "пила, видеоимпульс, своя формула, свои точки.",
        "The incident wave is set by a .sig file that the program writes itself. This "
        "is how shapes absent from the language are set: a comb of tones over the "
        "whole band in one pass, a chirp, a sawtooth, a video pulse, your own formula, "
        "your own points."));
    m_byFormula->setChecked(p.signal.source == SignalSource::Formula);
    m_byFile->setChecked(p.signal.source == SignalSource::File);
    sl->addWidget(m_byFormula);
    sl->addWidget(m_byFile);
    sl->addStretch();
    head->addRow(tpl::tr("Откуда сигнал:", "Signal source:"), srcRow);
    box->addLayout(head);

    m_sourceStack = new QStackedWidget;
    box->addWidget(m_sourceStack);

    // --- страница «формулой» ---
    auto *fpage = new QWidget;
    auto *ff = new QFormLayout(fpage);
    ff->setContentsMargins(0, 6, 0, 0);
    m_shape = new QComboBox;
    m_shape->addItem(tpl::tr("Непрерывный сигнал", "Continuous signal"), int(SignalShape::Continuous));
    m_shape->addItem(tpl::tr("Плавный импульс", "Smooth pulse"), int(SignalShape::Smooth));
    m_shape->addItem(tpl::tr("Гауссов импульс", "Gaussian pulse"), int(SignalShape::Gaussian));
    m_shape->addItem(tpl::tr("Прямоугольный импульс", "Rectangular pulse"), int(SignalShape::Rectangular));
    m_shape->addItem(tpl::tr("Своя огибающая Amp(t, f)", "Own envelope Amp(t, f)"), int(SignalShape::Expression));
    m_shape->setCurrentIndex(m_shape->findData(int(p.signal.shape)));
    ff->addRow(tpl::tr("Форма сигнала:", "Signal shape:"), m_shape);
    m_ampExpr = new QLineEdit(p.signal.ampExpr);
    m_ampExpr->setObjectName(QStringLiteral("ampExpr"));
    m_ampExpr->setPlaceholderText(tpl::tr("например (1-exp(-(t/0.8)*(t/0.8)))", "e.g. (1-exp(-(t/0.8)*(t/0.8)))"));
    m_ampExpr->setToolTip(tpl::tr("Огибающая, на которую ядро умножает несущую: формула от t (нс) и f (ГГц). "
        "Уходит в задание как есть. Плавное включение: (1-exp(-(t/0.8)*(t/0.8))).",
        "The envelope the kernel multiplies the carrier by: a formula of t (ns) and f (GHz). "
        "It goes to the task as is. Smooth switch-on: (1-exp(-(t/0.8)*(t/0.8)))."));
    ff->addRow(QStringLiteral("Amp(t, f) ="), m_ampExpr);

    // Единиц напряжения в языке нет — амплитуда безразмерна. Врать про вольты нельзя.
    m_amp = spin(p.signal.amplitude, -1e6, 1e6, QString(), 4);
    ff->addRow(tpl::tr("Амплитуда (отн. ед.):", "Amplitude (rel. units):"), m_amp);
    m_phase = spin(p.signal.phase * 180.0 / M_PI, -360, 360, QStringLiteral(" °"), 1, 1.0);
    m_phase->setObjectName(QStringLiteral("signalPhase"));
    ff->addRow(tpl::tr("Фаза:", "Phase:"), m_phase);
    m_center = spin(shownCenter(p.signal), 0, 1e6, tpl::tr(" нс", " ns"));
    m_center->setObjectName(QStringLiteral("signalCenter"));
    ff->addRow(tpl::tr("Центр импульса:", "Pulse center:"), m_center);
    m_rowLabel.insert(m_center, ff->labelForField(m_center));
    m_duration = spin(shownDuration(p.signal), 0.001, 1e6, tpl::tr(" нс", " ns"));
    m_duration->setObjectName(QStringLiteral("signalDuration"));
    ff->addRow(tpl::tr("Длительность:", "Duration:"), m_duration);
    m_rowLabel.insert(m_duration, ff->labelForField(m_duration));
    m_sourceStack->addWidget(fpage);

    // --- страница «файлом» ---
    auto *wpage = new QWidget;
    auto *wl = new QVBoxLayout(wpage);
    wl->setContentsMargins(0, 6, 0, 0);
    m_gallery = new SignalGallery;
    m_gallery->setCurrent(w.kind);
    wl->addWidget(m_gallery);

    auto *wf = new QFormLayout;
    wf->setContentsMargins(0, 0, 0, 0);
    const auto row = [&](const QString &label, QWidget *field) {
        wf->addRow(label, field);
        m_rowLabel.insert(field, wf->labelForField(field));
    };

    m_wAmp = spin(w.amplitude, -1e6, 1e6, QString(), 4);
    wf->addRow(tpl::tr("Амплитуда (отн. ед.):", "Amplitude (rel. units):"), m_wAmp);
    m_wStart = spin(w.start, 0, 1e6, tpl::tr(" нс", " ns"));
    row(startLabel(w.kind), m_wStart);

    m_wDuration = spin(w.duration, 0.0001, 1e6, tpl::tr(" нс", " ns"));
    row(tpl::tr("Длительность посылки:", "Burst duration:"), m_wDuration);
    m_wF1 = spin(w.f1, 0.0001, 100000, tpl::tr(" ГГц", " GHz"), 4);
    row(tpl::tr("Нижняя частота:", "Lower frequency:"), m_wF1);
    m_wF2 = spin(w.f2, 0.0001, 100000, tpl::tr(" ГГц", " GHz"), 4);
    row(tpl::tr("Верхняя частота:", "Upper frequency:"), m_wF2);
    m_wTones = new tmcui::CountBox;
    m_wTones->setRange(2, kMaxTones);
    m_wTones->setValue(std::max(2, w.tones));
    row(tpl::tr("Тонов в гребёнке:", "Tones in the comb:"), m_wTones);
    m_wPeriods = new tmcui::CountBox;
    m_wPeriods->setRange(1, 100000);
    m_wPeriods->setValue(std::max(1, w.periods));
    row(tpl::tr("Периодов в посылке:", "Periods in the burst:"), m_wPeriods);
    m_wWidth = spin(shownWidth(w), 0.0001, 1e6, tpl::tr(" нс", " ns"), 4, 0.05);
    row(tpl::tr("Длительность tau:", "Duration tau:"), m_wWidth);
    m_wRise = spin(w.rise, 0.0, 1e6, tpl::tr(" нс", " ns"), 4, 0.01);
    row(tpl::tr("Фронт:", "Rise:"), m_wRise);
    m_wFall = spin(w.fall, 0.0, 1e6, tpl::tr(" нс", " ns"), 4, 0.01);
    row(tpl::tr("Спад:", "Fall:"), m_wFall);
    m_wExpr = new QLineEdit(w.expression);
    m_wExpr->setPlaceholderText(tpl::tr("например exp(-t*t)*sin(2*3.14159265*4*t)", "e.g. exp(-t*t)*sin(2*3.14159265*4*t)"));
    m_wExpr->setToolTip(tpl::tr("Переменная одна: t в наносекундах. Понимаются + - * / ^ и функции abs, exp, "
        "log, log10, sqrt, sin, cos, tan, asin, acos, atan, sinh, cosh, tanh (углы в "
        "радианах). Формулу считаем мы, в файл уходят числа.",
        "A single variable: t in nanoseconds. Supported: + - * / ^ and the functions "
        "abs, exp, log, log10, sqrt, sin, cos, tan, asin, acos, atan, sinh, cosh, tanh "
        "(angles in radians). The formula is evaluated by us; numbers go to the file."));
    row(tpl::tr("Формула a(t):", "Formula a(t):"), m_wExpr);

    auto *tableRow = new QWidget;
    auto *tl = new QHBoxLayout(tableRow);
    tl->setContentsMargins(0, 0, 0, 0);
    m_wTable = new QLabel;
    m_wLoad = new QPushButton(tpl::tr("Загрузить точки из файла…", "Load points from file…"));
    tl->addWidget(m_wTable, 1);
    tl->addWidget(m_wLoad);
    row(tpl::tr("Своя таблица:", "Custom table:"), tableRow);

    m_wFile = new QLineEdit(m_port.signal.file);
    m_wFile->setPlaceholderText(tpl::tr("пусто — имя даст программа", "empty — the program will give a name"));
    m_wFile->setToolTip(tpl::tr("Имя файла .sig без расширения и без точки: "
                                "расширение ядро дописывает само.",
                                "Name of the .sig file without extension and without a dot: the kernel appends "
                                "the extension itself."));
    wf->addRow(tpl::tr("Имя файла:", "File name:"), m_wFile);

    m_wFileInfo = new QLabel;
    m_wFileInfo->setProperty("mute", true);
    m_wFileInfo->setWordWrap(true);
    wf->addRow(QString(), m_wFileInfo);
    wl->addLayout(wf);
    m_sourceStack->addWidget(wpage);

    const auto touch = [this] { refresh(); };
    connect(m_active, &QRadioButton::toggled, this, touch);
    connect(m_mode, &QComboBox::currentIndexChanged, this, touch);
    connect(m_byFormula, &QRadioButton::toggled, this, touch);
    connect(m_shape, &QComboBox::currentIndexChanged, this, touch);
    connect(m_amp, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_ampExpr, &QLineEdit::textChanged, this, touch);
    connect(m_phase, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_center, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_duration, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_gallery, &SignalGallery::currentChanged, this, [this] {
        // Обычные 40 нс посылки для одного импульса длиннее всего расчёта: начинаем с 1 нс.
        if (m_gallery->current() == Waveform::Smooth && m_wDuration->value() >= m_project.timeMax)
            m_wDuration->setValue(std::min(1.0, m_project.timeMax / 2));
    });
    connect(m_gallery, &SignalGallery::currentChanged, this, touch);
    for (QDoubleSpinBox *s : {m_wAmp, m_wStart, m_wDuration, m_wF1, m_wF2, m_wWidth, m_wRise,
                              m_wFall})
        connect(s, &QDoubleSpinBox::valueChanged, this, touch);
    connect(m_wTones, &QSpinBox::valueChanged, this, touch);
    connect(m_wPeriods, &QSpinBox::valueChanged, this, touch);
    connect(m_wExpr, &QLineEdit::textChanged, this, touch);
    connect(m_wFile, &QLineEdit::textChanged, this, touch);
    connect(m_wLoad, &QPushButton::clicked, this, &PortDialog::loadTableFromFile);
}

void PortDialog::buildPreview(QWidget *parent)
{
    auto *prev = new QGroupBox(tpl::tr("Что придёт на вход", "What arrives at the port"), parent);
    parent->layout()->addWidget(prev);
    auto *pl = new QVBoxLayout(prev);
    m_preview = new SignalPreview;
    m_preview->setObjectName(QStringLiteral("signalPreview"));
    m_preview->setMinimumSize(360, 230);
    pl->addWidget(m_preview, 1);
    m_formula = new QLabel;
    m_formula->setProperty("mute", true);
    m_formula->setWordWrap(true);
    m_formula->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pl->addWidget(m_formula);
    m_hint = new QLabel;
    m_hint->setObjectName(QStringLiteral("signalHint"));
    m_hint->setWordWrap(true);
    pl->addWidget(m_hint);
}

void PortDialog::loadTableFromFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tpl::tr("Точки падающей волны", "Incident wave points"), QString(),
        tpl::tr("Файлы сигнала (*.sig *.txt *.csv *.dat);;Все файлы (*)", "Signal files (*.sig *.txt *.csv *.dat);;All files (*)"));
    if (path.isEmpty())
        return;
    QString text;
    QString err;
    if (!readTplFileText(path, &text, &err)) {
        QMessageBox::warning(this, tpl::tr("Не удалось прочитать", "Could not read"),
                             err.isEmpty() ? tpl::tr("Файл не открылся", "The file did not open") : err);
        return;
    }
    const QVector<QPointF> pts = parseSigPoints(text);
    if (pts.size() < 2) {
        QMessageBox::warning(this, tpl::tr("Точек не нашлось", "No points found"),
                             tpl::tr("В файле должно быть не меньше двух строк из двух "
                                     "чисел: время (нс) и значение. Строки с «!» и «#» "
                                     "считаются комментариями.",
                                     "The file must contain at least two lines of two numbers: time (ns) and value. "
                                     "Lines with «!» and «#» are treated as comments."));
        return;
    }
    m_points = pts;
    m_tableTones = parseSigTones(text);
    m_gallery->setCurrent(Waveform::Table);
    refresh();
    // Окно, а не строка в подсказке: имена файлов .s будут не те, что заданы.
    const QString cut = toneCutNotice(m_tableTones);
    if (!cut.isEmpty())
        QMessageBox::information(this, tpl::tr("Тонов больше %1", "More than %1 tones").arg(kMaxFreqs), cut);
}

void PortDialog::refresh()
{
    const bool active = m_active->isChecked();
    const bool byFile = m_byFile->isChecked();
    // Высоту задаёт показанная страница: под короткой не остаётся пустого места.
    for (int i = 0; i < m_sourceStack->count(); ++i)
        m_sourceStack->widget(i)->setSizePolicy(QSizePolicy::Preferred, i == (byFile ? 1 : 0) ? QSizePolicy::Preferred : QSizePolicy::Ignored);
    m_sourceStack->setCurrentIndex(byFile ? 1 : 0);
    m_sourceStack->setEnabled(active);
    // Тип волны — у любого входа: пассивный согласован со своей волной так же, как активный.
    m_mode->setEnabled(true);
    m_byFormula->setEnabled(active);
    m_byFile->setEnabled(active);

    const auto shape = SignalShape(m_shape->currentData().toInt());
    const bool pulse = shape == SignalShape::Gaussian || shape == SignalShape::Rectangular || shape == SignalShape::Smooth;
    const bool ownAmp = shape == SignalShape::Expression;
    m_ampExpr->setEnabled(ownAmp);
    m_amp->setEnabled(!ownAmp); // амплитуда — внутри формулы
    m_center->setEnabled(pulse);
    m_duration->setEnabled(pulse);
    // Число в поле — то, что видно на графике и в таблице TMCROS, поэтому подпись говорит, где оно измерено.
    if (auto *lab = qobject_cast<QLabel *>(m_rowLabel.value(m_center)))
        lab->setText(shape == SignalShape::Smooth ? tpl::tr("Задержка (начало):", "Delay (start):") : tpl::tr("Центр импульса:", "Pulse center:"));
    if (auto *lab = qobject_cast<QLabel *>(m_rowLabel.value(m_duration)))
        lab->setText(shape == SignalShape::Gaussian ? tpl::tr("Длительность на половине высоты:", "Duration at half height:")
                                                    : tpl::tr("Длительность (от начала до конца):", "Duration (start to end):"));

    // Показываем только те поля, которые у выбранной формы есть. Двенадцать строк
    // сразу — это способ спрятать нужную: у гребёнки нет ни фронта, ни периодов.
    const Waveform kind = m_gallery->current();
    const WaveFields f = waveFields(kind);
    const auto setRow = [&](QWidget *field, bool on) {
        field->setVisible(on);
        if (QWidget *lab = m_rowLabel.value(field))
            lab->setVisible(on);
    };
    setRow(m_wDuration, f.duration);
    setRow(m_wF1, f.band || f.carrier || f.rate);
    setRow(m_wF2, f.band);
    setRow(m_wTones, f.tones);
    setRow(m_wPeriods, f.periods);
    setRow(m_wWidth, f.width);
    setRow(m_wRise, f.edges);
    setRow(m_wFall, f.edges);
    setRow(m_wExpr, f.expression);
    // Кнопка и счётчик точек лежат в своём контейнере — его и прячем.
    setRow(m_wTable->parentWidget(), f.table);

    // Подпись у f1 меняется по смыслу: у гребёнки это граница полосы, у пилы —
    // частота повторения, у радиоимпульса — несущая. Одно слово «частота» на три
    // разных величины — способ запутать.
    if (auto *lab = qobject_cast<QLabel *>(m_rowLabel.value(m_wF1))) {
        lab->setText(f.band ? tpl::tr("Нижняя частота:", "Lower frequency:")
                            : (f.rate ? tpl::tr("Частота повторения:", "Repetition frequency:")
                                      : tpl::tr("Несущая:", "Carrier:")));
    }

    if (auto *lab = qobject_cast<QLabel *>(m_rowLabel.value(m_wStart)))
        lab->setText(startLabel(kind));
    if (auto *lab = qobject_cast<QLabel *>(m_rowLabel.value(m_wDuration)))
        lab->setText(durationLabel(kind));
    if (auto *lab = qobject_cast<QLabel *>(m_rowLabel.value(m_wWidth)))
        lab->setText(widthLabel(kind));

    const Port p = port();
    m_preview->setPort(p, m_project);
    QString tableText = m_points.size() >= 2
                            ? plural(int(m_points.size()), tpl::tr("точка", "point"),
                                     tpl::tr("точки", "points"), tpl::tr("точек", "points"))
                            : tpl::tr("точек нет", "no points");
    if (!m_tableTones.isEmpty()) {
        tableText += tpl::tr(", %1 в #FREQ", ", %1 in #FREQ")
                               .arg(plural(int(m_tableTones.size()), tpl::tr("тон", "tone"),
                                           tpl::tr("тона", "tones"), tpl::tr("тонов", "tones")));
    }
    m_wTable->setText(tableText);

    // Что именно уйдёт в файл задания — текстом, без догадок.
    if (!active) {
        m_formula->setText(tpl::tr("В файл: волна %1; Amp = 0; окно за концом счёта", "To file: wave %1; Amp = 0; window after the end of the run")
                               .arg(p.mode == PortMode::Plane ? QStringLiteral("MAGNETIC")
                                                              : QStringLiteral("METAL")));
    } else if (byFile) {
        const SigPlan plan = sigPlan(m_project, p);
        const TimeWindow win = portWindow(p, m_project.timeMax);
        m_formula->setText(
            tpl::tr("В файл задания: Amp = [%1];  окно %2...%3 нс", "To task file: Amp = [%1];  window %2...%3 ns")
                .arg(signalFileName(m_project, p))
                .arg(win.tMin, 0, 'g', 5)
                .arg(win.tMax, 0, 'g', 5));
        m_wFileInfo->setText(
            tpl::tr("Рядом с заданием ляжет %1.sig: %2, шаг %3 нс (вдвое мельче шага "
                    "ядра %4 нс). Пик сигнала %5.",
                    "%1.sig will be placed next to the task: %2, step %3 ns (half the kernel step "
                    "%4 ns). Signal peak %5.")
                .arg(signalFileName(m_project, p),
                     plural(plan.points, tpl::tr("точка", "point"), tpl::tr("точки", "points"),
                            tpl::tr("точек", "points")),
                     QString::number(plan.dt, 'g', 4), QString::number(plan.kernelDt, 'g', 4),
                     QString::number(wavePeak(p.signal.wave), 'g', 4)));
    } else {
        const TimeWindow win = portWindow(p, m_project.timeMax);
        m_formula->setText(tpl::tr("В файл: Amp = %1;  окно %2...%3 нс", "To file: Amp = %1;  window %2...%3 ns")
                               .arg(ampExpression(p.signal))
                               .arg(win.tMin, 0, 'g', 5)
                               .arg(win.tMax, 0, 'g', 5));
    }

    // Заполнение входа сдвигает отсечку: в среде волна идёт медленнее в sqrt(eps) раз.
    // Считать отсечку по вакууму, когда вход заполнен, значит соврать пользователю.
    const bool autoEps = m_epsAuto->isChecked();
    if (autoEps) {
        const QSignalBlocker block(m_eps);
        m_eps->setValue(portMediumEps(m_project, port()));
    }
    m_eps->setEnabled(!autoEps);
    const bool byFreq = !autoEps && !m_epsByFreq.isEmpty();
    if (byFreq) {
        const QSignalBlocker block(m_eps);
        m_eps->setValue(m_epsByFreq.first().y());
    }
    m_eps->setEnabled(!autoEps && !byFreq);
    m_epsTable->setEnabled(!autoEps);
    const double eps = std::max(m_eps->value(), 0.001);
    QString epsText =
        eps == 1.0
            ? tpl::tr("1 — вакуум: параметр в файл не пишется вовсе.", "1 — vacuum: the parameter is not written to the file at all.")
            : tpl::tr("В файл уйдёт добавка (eps-1) = %1. Заполнение входа "
                      "меняет его волновую проводимость, а значит и S-матрицу.",
                      "The file gets the increment (eps-1) = %1. Filling the port changes its wave "
                      "admittance, and hence the S-matrix.")
                  .arg(eps - 1.0, 0, 'g', 6);
    if (autoEps)
        epsText = tpl::tr("Взята из фигуры под входом. ", "Taken from the shape under the port. ") + epsText;
    if (byFreq)
        epsText = tpl::tr("%1. На каждом шаге в файл уйдёт своя добавка (eps-1).",
                          "%1. The file gets its own increment (eps-1) at each step.")
                      .arg(EpsTableDialog::summary(m_epsByFreq));
    m_epsHint->setText(epsText);

    // Отсечка — по апертуре этого порта: у произвольной геометрии «ширины волновода» нет.
    const double a = m_to->value() - m_from->value();
    if (a > 0.0) {
        const double fc10 = cutoffH10(a, eps);
        const double fc20 = cutoffH20(a, eps);
        QString text = tpl::tr("Апертура %1 мм: одномодовый диапазон %2...%3 ГГц "
                               "(H10 включается на %2, H20 — на %3).",
                               "Aperture %1 mm: single-mode band %2...%3 GHz (H10 turns on at %2, H20 at %3).")
                           .arg(a, 0, 'g', 5)
                           .arg(fc10, 0, 'f', 3)
                           .arg(fc20, 0, 'f', 3);
        if (PortMode(m_mode->currentData().toInt()) == PortMode::Plane)
            text = tpl::tr("Апертура %1 мм: у плоской волны нижней отсечки нет, высшие волны "
                           "появляются с %2 ГГц.",
                           "Aperture %1 mm: a plane wave has no lower cutoff, higher modes appear "
                           "from %2 GHz.")
                       .arg(a, 0, 'g', 5).arg(fc10, 0, 'f', 3);
        if (eps != 1.0)
            text += tpl::tr(" Отсечка посчитана с учётом заполнения eps = %1.", " The cutoff accounts for the filling eps = %1.").arg(eps);
        m_cutoff->setText(text);
    } else {
        m_cutoff->setText(tpl::tr("Апертура нулевая — порт не примут.", "Zero aperture — the port will be rejected."));
    }

    // Подсказка внизу. Говорим о том, что ядро отвергнет или посчитает не так, как
    // нарисовано, — а не о физическом смысле задачи.
    QString hint;
    bool warnColor = false;
    if (!active) {
        hint = tpl::tr("Пассивный порт глушится и окном, и нулевой амплитудой. Тип волны ему "
                       "нужен: он поглощает именно эту волну, от другой отражает.",
                       "A passive port is muted both by the window and by zero amplitude. It still "
                       "needs the wave type: it absorbs exactly that wave and reflects any other.");
    } else if (byFile) {
        QStringList parts;
        const double want = wantedFreq();
        if (want > 0.0) {
            parts << tpl::tr("Частоту задания стоит держать на %1 ГГц — по ней ядро "
                             "согласует порт. Программа поставит её сама.",
                             "Keep the task frequency at %1 GHz — the kernel matches the port at it. The "
                             "program will set it itself.")
                         .arg(want, 0, 'f', 4);
        }
        // Порт-мультиплексор ядра: устанавливается примерно за 24 периода шага частот, запас считает само ядро.
        const QVector<double> tones = waveTones(p.signal.wave);
        double step = 0.0;
        for (int i = 1; i < tones.size(); ++i)
            step = i == 1 ? tones.at(1) - tones.at(0) : std::min(step, tones.at(i) - tones.at(i - 1));
        if (step > 0.0) {
            const double need = 48.0 / step;
            const bool toEnd = waveSupport(p.signal.wave).tMax >= m_project.timeMax;
            parts << (toEnd && m_project.timeMax >= need
                          ? tpl::tr("Порт согласуется на каждом тоне (счёт длиннее %1 нс, тоны идут до его конца).",
                                    "The port is matched at every tone (the run is longer than %1 ns and the tones last to its end).").arg(need, 0, 'f', 0)
                          : tpl::tr("Чтобы порт согласовался на каждом тоне, а не только на FREQ, тоны должны идти до конца счёта, "
                                    "а счёт — быть не короче примерно %1 нс (сейчас %2 нс).",
                                    "For the port to be matched at every tone and not only at FREQ, the tones must last to the end of the "
                                    "run, and the run must be at least about %1 ns (now %2 ns).")
                                .arg(need, 0, 'f', 0).arg(m_project.timeMax, 0, 'g', 5));
        }
        const Band b = waveBand(p.signal.wave);
        if (b.known && a > 0.0 && p.mode == PortMode::H10) {
            if (b.hi > cutoffH20(a, eps)) {
                parts << tpl::tr("⚠ Полоса уходит выше отсечки H20: там в апертуре не "
                                 "одна мода, и матрица рассеяния по одной моде "
                                 "неверна.",
                                 "⚠ The band goes above the H20 cutoff: there is more than one mode in the "
                                 "aperture, and the single-mode scattering matrix is wrong.");
                warnColor = true;
            } else if (b.lo < cutoffH10(a, eps)) {
                parts << tpl::tr("⚠ Низ полосы ниже отсечки H10: эти частоты в вход не "
                                 "пойдут.",
                                 "⚠ The bottom of the band is below the H10 cutoff: these frequencies will not "
                                 "enter the port.");
                warnColor = true;
            }
        }
        const TimeWindow sup = waveSupport(p.signal.wave);
        if (sup.tMax > m_project.timeMax) {
            parts << tpl::tr("⚠ Сигнал длиннее счёта (%1 нс против %2 нс) — хвост "
                             "обрежется.",
                             "⚠ The signal is longer than the run (%1 ns vs %2 ns) — the tail will be cut "
                             "off.")
                         .arg(sup.tMax, 0, 'g', 4).arg(m_project.timeMax, 0, 'g', 4);
            warnColor = true;
        }
        if (parts.isEmpty())
            parts << tpl::tr("Файл напишет программа: править его руками не нужно.", "The program writes the file: no need to edit it by hand.");
        hint = parts.join(QLatin1Char(' '));
    } else if (shape == SignalShape::Rectangular) {
        hint = tpl::tr("⚠ Резкое окно обрубает несущую — спектр расползётся. "
                       "Для гладкого импульса возьмите гауссову форму.",
                       "⚠ A sharp window chops the carrier — the spectrum will spread. For a smooth "
                       "pulse take the Gaussian shape.");
        warnColor = true;
    } else if (shape == SignalShape::Expression) {
        hint = tpl::tr("Ядро умножит несущую на эту формулу. t — в нс, f — частота шага, ГГц; "
                       "окно — весь счёт.",
                       "The kernel multiplies the carrier by this formula. t is in ns, f is the step "
                       "frequency, GHz; the window is the whole run.");
    } else if (shape == SignalShape::Smooth) {
        const double from = p.signal.center - p.signal.duration / 2, to = p.signal.center + p.signal.duration / 2;
        hint = tpl::tr("Огибающая идёт от нуля в %1 нс до нуля в %2 нс, вершина %3 — в %4 нс. На половине высоты — %5 нс.",
                       "The envelope runs from zero at %1 ns to zero at %2 ns, its peak %3 is at %4 ns. At half height it is %5 ns.")
                   .arg(from, 0, 'g', 5).arg(to, 0, 'g', 5).arg(p.signal.amplitude, 0, 'g', 5).arg(p.signal.center, 0, 'g', 5)
                   .arg(p.signal.duration / 2, 0, 'g', 5);
        if (to > m_project.timeMax) {
            hint = tpl::tr("⚠ Импульс кончается в %1 нс, а счёт — в %2 нс: хвост обрежется.",
                           "⚠ The pulse ends at %1 ns but the run ends at %2 ns: its tail will be cut off.")
                       .arg(to, 0, 'g', 5).arg(m_project.timeMax, 0, 'g', 5);
            warnColor = true;
        }
    } else if (shape == SignalShape::Gaussian) {
        // Гаусс, начатый позже нуля: при t = 0 он уже не равен нулю, и фронт обрублен.
        const double x = p.signal.center / std::max(p.signal.duration, 1e-9), cut = std::exp(-x * x);
        if (cut > 0.01) {
            hint = tpl::tr("⚠ Начало импульса обрезано: при t = 0 огибающая уже %1 % от пика. Поставьте центр не раньше %2 нс.",
                           "⚠ The start of the pulse is cut off: at t = 0 the envelope is already %1 % of the peak. Put the center at %2 ns or later.")
                       .arg(100 * cut, 0, 'f', cut < 0.1 ? 1 : 0).arg(2.15 * p.signal.duration, 0, 'g', 3);
            warnColor = true;
        } else {
            hint = tpl::tr("Гауссов импульс симметричен: «Центр» только сдвигает его по времени, длительность задаётся на половине высоты. Разные фронт и "
                           "спад дают «Своя огибающая» и «Файлом сигнала».",
                           "A Gaussian pulse is symmetric: Center only shifts it in time, the duration is set at half height. For a different rise and "
                           "fall use Own envelope or By signal file.");
        }
    } else {
        hint = tpl::tr("Несущая идёт весь счёт. Амплитуда безразмерна: "
                       "единиц напряжения в языке задания нет.",
                       "The carrier runs the whole computation. The amplitude is dimensionless: the "
                       "task language has no voltage units.");
    }
    // Импульс в волноводе: что из него пройдёт. Кривая — на графике, здесь — числа.
    const GuideWave &guide = m_preview->guide();
    if (active && !byFile && a > 0.0 && (guide.below > 0.01 || guide.above > 0.01)) {
        const double fc = cutoffH10(a, eps);
        QStringList parts{hint};
        if (guide.below > 0.01)
            parts << tpl::tr("⚠ Ниже отсечки H10 (%1 ГГц) лежит %2 % энергии импульса: в волновод она не пройдёт.",
                             "⚠ %2 % of the pulse energy lies below the H10 cutoff (%1 GHz): it will not enter the waveguide.")
                         .arg(fc, 0, 'f', 3).arg(100 * guide.below, 0, 'f', guide.below < 0.1 ? 1 : 0);
        if (guide.above > 0.01)
            parts << tpl::tr("⚠ Выше отсечки H20 (%1 ГГц) лежит %2 % энергии: там в волноводе уже не одна волна.",
                             "⚠ %2 % of the energy lies above the H20 cutoff (%1 GHz): there is more than one wave in the waveguide there.")
                         .arg(2 * fc, 0, 'f', 3).arg(100 * guide.above, 0, 'f', guide.above < 0.1 ? 1 : 0);
        if (guide.valid())
            parts << tpl::tr("Форма импульса внутри — жёлтая кривая.", "The pulse shape inside is the yellow curve.");
        hint = parts.join(QLatin1Char(' '));
        warnColor = true;
    }
    m_hint->setText(hint);
    m_hint->setStyleSheet(warnColor ? QStringLiteral("color:#e3b341;")
                                    : QStringLiteral("color:#6c7d97;"));
}

double PortDialog::wantedFreq() const
{
    if (!m_active->isChecked() || !m_byFile->isChecked())
        return 0.0;
    return suggestedFreq(port().signal.wave);
}

Port PortDialog::port() const
{
    Port p = m_port;
    p.name = m_name->text();
    p.side = PortSide(m_side->currentData().toInt());
    p.from = takeSpin(m_from, m_port.from);
    p.to = takeSpin(m_to, m_port.to);
    p.active = m_active->isChecked();
    p.mode = PortMode(m_mode->currentData().toInt());
    // В режиме «по среде» поле показывает eps среды — её же держим и в p.eps, чтобы
    // график и подсказки, читающие p.eps, видели то, что уйдёт в файл.
    p.epsAuto = m_epsAuto->isChecked();
    p.epsTable = p.epsAuto ? QVector<QPointF>() : m_epsByFreq;
    p.eps = p.epsTable.isEmpty() ? takeSpin(m_eps, m_port.eps) : p.epsTable.first().y();

    p.signal.source = m_byFile->isChecked() ? SignalSource::File : SignalSource::Formula;
    p.signal.shape = SignalShape(m_shape->currentData().toInt());
    p.signal.ampExpr = m_ampExpr->text().trimmed();
    // Непоправленные поля оставляют прежние знаки: рассчитанные задержки точнее, чем видно в поле.
    p.signal.amplitude = takeSpin(m_amp, p.signal.amplitude);
    const double degrees = p.signal.phase * 180.0 / M_PI, shown = takeSpin(m_phase, degrees);
    if (shown != degrees)
        p.signal.phase = shown * M_PI / 180.0;
    // Поля показывают начало или ширину на половине высоты, модель хранит центр и tau.
    Signal was = m_port.signal;
    was.shape = p.signal.shape;
    const double length = takeSpin(m_duration, shownDuration(was)), at = takeSpin(m_center, shownCenter(was));
    if (length != shownDuration(was))
        p.signal.duration = p.signal.shape == SignalShape::Gaussian ? length / kHalfHeight : length;
    if (p.signal.shape == SignalShape::Smooth) {
        if (std::fabs(at + p.signal.duration / 2 - p.signal.center) > 1e-9)
            p.signal.center = at + p.signal.duration / 2;
    } else {
        p.signal.center = at;
    }

    Waveshape w;
    w.kind = m_gallery->current();
    w.amplitude = m_wAmp->value();
    w.start = m_wStart->value();
    w.duration = m_wDuration->value();
    w.f1 = m_wF1->value();
    w.f2 = m_wF2->value();
    w.tones = m_wTones->value();
    w.periods = m_wPeriods->value();
    w.width = widthFromField(m_wWidth, w.kind, m_port.signal.wave.width);
    w.rise = m_wRise->value();
    w.fall = m_wFall->value();
    w.expression = m_wExpr->text();
    w.points = m_points;
    w.tableTones = m_tableTones;
    p.signal.wave = w;
    p.signal.file = m_wFile->text().trimmed();
    return p;
}
