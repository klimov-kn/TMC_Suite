/// @file propertypanel.cpp
/// @brief Реализация панели свойств `PropertyPanel`.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-properties
#include "propertypanel.h"
#include "numberinput.h"

#include "profiledialog.h"
#include "physics.h"
#include "dtheme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>
#include "emitter.h"
#include "epstabledialog.h"
#include "lang.h"
#include "placement.h"
#include "signalpreview.h"
#include "spinkeep.h"

using namespace tpl;

namespace {

/// @brief Создаёт счётчик длины: -100000...100000 мм, три знака, суффикс « мм».
/// @return Новый счётчик без родителя.
QDoubleSpinBox *mmSpin()
{
    auto *s = new tmcui::NumberBox;
    s->setRange(-100000, 100000);
    s->setDecimals(3);
    s->setSuffix(tpl::tr(" мм", " mm"));
    return s;
}

/// @brief Создаёт счётчик угла: -720...720°, один знак, суффикс « °».
/// @return Новый счётчик без родителя.
QDoubleSpinBox *degSpin()
{
    auto *s = new tmcui::NumberBox;
    s->setRange(-720, 720);
    s->setDecimals(1);
    s->setSuffix(QStringLiteral(" °"));
    return s;
}

/// @brief Заполняет список материалов фигуры; данные пункта — `int(tpl::Material)`.
/// @param[in,out] c  список: металл, магнитная стенка, поглотитель, диэлектрик (заливка).
void fillMaterials(QComboBox *c)
{
    c->addItem(tpl::tr("Металл", "Metal"), int(Material::Metal));
    c->addItem(tpl::tr("Магнитная стенка", "Magnetic wall"), int(Material::Magnetic));
    c->addItem(tpl::tr("Поглотитель", "Absorber"), int(Material::Absorber));
    c->addItem(tpl::tr("Идеальный поглотитель (слой у края)", "Ideal absorber (layer at the edge)"), int(Material::AbsorberIdeal));
    c->addItem(tpl::tr("Диэлектрик (заливка)", "Dielectric (fill)"), int(Material::Dielectric));
}

/// @brief Возвращает название стороны прямоугольника для заголовка панели.
/// @param[in] e  номер стороны (`EdgeBottom`, `EdgeRight`, `EdgeTop`, `EdgeLeft`).
/// @return «нижняя сторона» и т. п.; пусто для неизвестного номера.
QString edgeTitle(int e)
{
    switch (e) {
    case EdgeBottom: return tpl::tr("нижняя сторона", "bottom side");
    case EdgeRight:  return tpl::tr("правая сторона", "right side");
    case EdgeTop:    return tpl::tr("верхняя сторона", "top side");
    case EdgeLeft:   return tpl::tr("левая сторона", "left side");
    }
    return {};
}

} // namespace

PropertyPanel::PropertyPanel(QWidget *parent)
    : QWidget(parent)
{
    build();
    showSelection({});
}

void PropertyPanel::placeButtons(int inRow)
{
    int i = 0;
    for (QPushButton *b : {m_full, m_merge, m_dup, m_del}) {
        m_buttons->addWidget(b, i / inRow, i % inRow);
        ++i;
    }
}

void PropertyPanel::fitWidth(int width)
{
    // Порог — четыре кнопки в ряд: в такой ширине помещаются и подписи слева от полей.
    int row = layout()->contentsMargins().left() + layout()->contentsMargins().right() + 3 * m_buttons->spacing();
    for (const QPushButton *b : {m_full, m_merge, m_dup, m_del})
        row += b->sizeHint().width();
    const bool narrow = width < row;
    if (narrow == m_narrow)
        return;
    m_narrow = narrow;
    m_form->setRowWrapPolicy(narrow ? QFormLayout::WrapAllRows : QFormLayout::WrapLongRows);
    m_form->setLabelAlignment((narrow ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter);
    placeButtons(narrow ? 2 : 4);
}

void PropertyPanel::build()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(10, 6, 14, 10);    // справа — полоса прокрутки
    root->setSpacing(6);

    m_title = new QLabel;
    m_title->setProperty("h2", true);
    m_title->setWordWrap(true);
    root->addWidget(m_title);

    m_kindHint = new QLabel;
    m_kindHint->setProperty("mute", true);
    m_kindHint->setWordWrap(true);
    root->addWidget(m_kindHint);

    m_form = new QFormLayout;
    m_form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    // Длинная подпись («Параметр Y (сеточный — для опытных)») уводит поле на строку ниже.
    // Без этого панель плазмы в X-моде просила почти тысячу пикселей и уезжала за край
    // окна — поля были не видны, а ползунка по горизонтали у неё нет (дефект 199).
    m_form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    root->addLayout(m_form);

    m_name = new QLineEdit;
    m_name->setObjectName(QStringLiteral("shapeName"));
    m_form->addRow(tpl::tr("Название:", "Name:"), m_name);

    m_material = new QComboBox;
    fillMaterials(m_material);
    m_form->addRow(tpl::tr("Материал:", "Material:"), m_material);

    // eps <= 0 — законный расчёт: запредельная среда. Справочник прямо показывает
    // eps = 0 (добавка -1) и eps = 0.25. Ограничение снизу здесь стояло зря.
    m_eps = new tmcui::NumberBox;
    m_eps->setRange(-10000, 10000);
    m_eps->setDecimals(4);
    auto *epsRow = new QWidget;
    auto *el = new QHBoxLayout(epsRow);
    el->setContentsMargins(0, 0, 0, 0);
    m_epsTable = new QPushButton(tpl::tr("По частотам…", "Per frequency…"));
    m_epsTable->setObjectName(QStringLiteral("epsPerFreq"));
    m_epsTable->setToolTip(tpl::tr("Своя eps на каждой частоте задания: среда с дисперсией, "
                                   "E-плоскостные волноводы.",
                                   "Its own eps at each frequency of the task: a dispersive medium, "
                                   "E-plane waveguides."));
    el->addWidget(m_eps, 1);
    el->addWidget(m_epsTable);
    m_form->addRow(tpl::tr("Проницаемость eps:", "Permittivity eps:"), epsRow);

    m_tanD = new tmcui::NumberBox;
    m_tanD->setObjectName(QStringLiteral("panelTanD"));
    m_tanD->setRange(0, 100);
    m_tanD->setDecimals(6);
    m_tanD->setSingleStep(0.001);
    m_tanD->setToolTip(tpl::tr("Тангенс угла потерь, ядро X. На каждой частоте задания программа запишет второй "
        "блок — проводимость σ = 2πf·ε0·eps·tg δ. 0 — потерь нет.",
        "Loss tangent, X kernel. At each task frequency the program writes a second block: "
        "conductivity σ = 2πf·ε0·eps·tan δ. 0 means no losses."));
    m_form->addRow(tpl::tr("Потери tg δ:", "Losses tan δ:"), m_tanD);

    m_epsHint = new QLabel;
    m_epsHint->setProperty("mute", true);
    m_epsHint->setWordWrap(true);
    m_form->addRow(QString(), m_epsHint);

    m_wallHint = new QLabel;
    m_wallHint->setObjectName(QStringLiteral("wallHint"));
    m_wallHint->setWordWrap(true);
    m_form->addRow(m_wallHint);
    m_wallFix = new QPushButton;
    m_wallFix->setObjectName(QStringLiteral("wallFix"));
    m_form->addRow(m_wallFix);

    // --- плазма: N, B и Y живут в ОДНОЙ фигуре ---
    //
    // Замагниченная плазма — это концентрация и подмагничивание в одной и той же
    // области. Пока величина была одна, её приходилось собирать из трёх фигур друг
    // на друге и помнить, что B действует лишь поверх N. Теперь три галочки, а на
    // сколько блоков это разложится в файле — забота эмиттера.
    //
    // Значения полями ввода, а не спинбоксами: концентрация меряется в 1e17, и
    // набирать её колёсиком мучение.
    m_plasmaN = new QCheckBox(tpl::tr("Концентрация N, м^-3", "Density N, m^-3"));
    m_plasmaNValue = new QLineEdit;
    auto *nRow = new QWidget;
    auto *nLay = new QHBoxLayout(nRow);
    nLay->setContentsMargins(0, 0, 0, 0);
    m_plasmaProfile = new QPushButton(tpl::tr("Профиль…", "Profile…"));
    m_plasmaProfile->setObjectName(QStringLiteral("panelProfile"));
    nLay->addWidget(m_plasmaNValue, 1);
    nLay->addWidget(m_plasmaProfile);
    m_form->addRow(m_plasmaN, nRow);

    // Величина из файла распределения: блоки FILE_N, FILE_B, FILE_Y. Файл пишет само
    // ядро блоком RECT_STAT_N [имя]... — в поле величины это `[имя]<число или формула>`.
    const auto fileRow = [this](QLineEdit **edit, QCheckBox *flag, const QString &what) {
        auto *row = new QWidget;
        auto *l = new QHBoxLayout(row);
        l->setContentsMargins(0, 0, 0, 0);
        *edit = new QLineEdit;
        (*edit)->setPlaceholderText(tpl::tr("пусто — берём значение выше", "empty — the value above is used"));
        (*edit)->setToolTip(tpl::tr("Файл распределения .eps рядом с заданием (имя без расширения). Его пишет само "
            "ядро, если в поле величины написать [имя] перед значением. Читает такие файлы "
            "ядро X от 26.10.2026; файл другой величины ядро отвергнет.",
            "Distribution file .eps next to the task (name without extension). The kernel "
            "writes it itself if you put [name] before the value in the quantity field. "
            "The X kernel of 26.10.2026 reads such files; a file of another quantity is "
            "rejected by the kernel."));
        auto *browse = new QPushButton(tpl::tr("Обзор...", "Browse..."));
        l->addWidget(*edit, 1);
        l->addWidget(browse);
        QLineEdit *target = *edit;
        connect(browse, &QPushButton::clicked, this, [this, target, flag, what] {
            const QString f = QFileDialog::getOpenFileName(
                this, what, QString(), tpl::tr("Распределения (*.eps);;Все файлы (*)", "Distributions (*.eps);;All files (*)"));
            if (f.isEmpty())
                return;
            // Ядро ищет файл рядом с заданием и само дописывает .eps — нужно только имя.
            target->setText(QFileInfo(f).completeBaseName());
            flag->setChecked(true);
            pushToProject();
        });
        return row;
    };

    m_plasmaNFileRow = fileRow(&m_plasmaNFile, m_plasmaN, tpl::tr("Концентрация N из файла", "Density N from file"));
    m_form->addRow(tpl::tr("N из файла:", "N from file:"), m_plasmaNFileRow);

    m_plasmaNu = new QCheckBox(tpl::tr("Столкновения ν, 1/с", "Collisions ν, 1/s"));
    m_plasmaNu->setObjectName(QStringLiteral("panelNu"));
    m_plasmaNu->setToolTip(tpl::tr("Частота столкновений электронов. Ядро считает плазму без столкновений, поэтому "
        "программа на каждой частоте задания запишет равносильные им N' и σ. Без поля B "
        "это точно на частоте FREQ, с полем B — приближённо.",
        "Electron collision frequency. The kernel treats plasma as collisionless, so at each task "
        "frequency the program writes the equivalent N' and σ. Without field B this is exact at "
        "FREQ, with field B it is approximate."));
    m_plasmaNuValue = new QLineEdit;
    tmcui::watchNumber(m_plasmaNuValue);
    m_plasmaNuValue->setObjectName(QStringLiteral("panelNuValue"));
    m_form->addRow(m_plasmaNu, m_plasmaNuValue);

    m_plasmaB = new QCheckBox(tpl::tr("Подмагничивание B, Тл", "Magnetization B, T"));
    m_plasmaBValue = new QLineEdit;
    m_form->addRow(m_plasmaB, m_plasmaBValue);
    m_plasmaBFileRow = fileRow(&m_plasmaBFile, m_plasmaB, tpl::tr("Подмагничивание B из файла", "Magnetization B from file"));
    m_form->addRow(tpl::tr("B из файла:", "B from file:"), m_plasmaBFileRow);
    m_plasmaBExact = new QCheckBox(tpl::tr("B ровно по плазме (без запаса)", "B exactly over the plasma (no margin)"));
    m_plasmaBExact->setToolTip(tpl::tr("Обычно блок B пишется на два шага шире плазмы: на границе блока ядро "
        "ополовинивает значение. Ровно по плазме — если краевой слой с полным B "
        "резонирует внутри полосы (об этом скажет проверка).",
        "Normally the B block is written two steps wider than the plasma: at the block "
        "boundary the kernel halves the value. Exactly over the plasma — if the edge "
        "layer with full B resonates inside the band (the check will tell you)."));
    m_form->addRow(QString(), m_plasmaBExact);

    m_plasmaS = new QCheckBox(tpl::tr("Потери: проводимость σ, См/м", "Losses: conductivity σ, S/m"));
    m_plasmaS->setToolTip(tpl::tr("Потери в физических единицах. Ядро само пересчитывает σ в сеточные потери через "
        "шаг сетки, поэтому затухание не зависит от DELTA (ядро X от 26.10.2026).",
        "Losses in physical units. The kernel itself converts σ into grid losses via "
        "the grid step, so the attenuation does not depend on DELTA (X kernel of "
        "26.10.2026)."));
    m_plasmaSValue = new QLineEdit;
    m_form->addRow(m_plasmaS, m_plasmaSValue);

    m_plasmaY = new QCheckBox(tpl::tr("Параметр Y (сеточный — для опытных)", "Parameter Y (grid quantity — for experts)"));
    m_plasmaY->setToolTip(tpl::tr("Y — сеточная величина: σ = Y·eps0/(2·dT), а dT зависит от шага сетки. То же Y на "
        "вдвое более мелкой сетке даёт вдвое большее затухание. Обычно потери задают "
        "проводимостью σ строкой выше.",
        "Y is a grid quantity: σ = Y·eps0/(2·dT), and dT depends on the grid step. The "
        "same Y on a twice finer grid gives twice the attenuation. Losses are normally "
        "set by the conductivity σ one line above."));
    m_plasmaYValue = new QLineEdit;
    m_form->addRow(m_plasmaY, m_plasmaYValue);
    m_plasmaYFileRow = fileRow(&m_plasmaYFile, m_plasmaY, tpl::tr("Параметр Y из файла", "Parameter Y from file"));
    m_form->addRow(tpl::tr("Y из файла:", "Y from file:"), m_plasmaYFileRow);

    m_plasmaHint = new QLabel;
    m_plasmaHint->setProperty("mute", true);
    m_plasmaHint->setWordWrap(true);
    m_form->addRow(QString(), m_plasmaHint);

    m_xMin = mmSpin();
    m_xMax = mmSpin();
    m_yMin = mmSpin();
    m_yMax = mmSpin();
    // Имена нужны служебным утилитам: автопроход по руководству правит те же поля,
    // что и человек, и ищет их по имени — порядок в разметке меняется от любой правки.
    m_xMin->setObjectName(QStringLiteral("shapeXMin"));
    m_xMax->setObjectName(QStringLiteral("shapeXMax"));
    m_yMin->setObjectName(QStringLiteral("shapeYMin"));
    m_yMax->setObjectName(QStringLiteral("shapeYMax"));
    m_form->addRow(tpl::tr("X от:", "X from:"), m_xMin);
    m_form->addRow(tpl::tr("X до:", "X to:"), m_xMax);
    m_form->addRow(tpl::tr("Y от:", "Y from:"), m_yMin);
    m_form->addRow(tpl::tr("Y до:", "Y to:"), m_yMax);

    m_cx = mmSpin();
    m_cy = mmSpin();
    m_rMin = mmSpin();
    m_rMax = mmSpin();
    m_fiMin = degSpin();
    m_fiMax = degSpin();
    m_form->addRow(tpl::tr("Центр X:", "Center X:"), m_cx);
    m_form->addRow(tpl::tr("Центр Y:", "Center Y:"), m_cy);
    m_form->addRow(tpl::tr("Радиус внутр.:", "Inner radius:"), m_rMin);
    m_form->addRow(tpl::tr("Радиус внеш.:", "Outer radius:"), m_rMax);
    m_form->addRow(tpl::tr("Угол от:", "Angle from:"), m_fiMin);
    m_form->addRow(tpl::tr("Угол до:", "Angle to:"), m_fiMax);

    m_points = new QLabel;
    m_points->setProperty("mute", true);
    m_points->setWordWrap(true);
    m_form->addRow(tpl::tr("Вершины:", "Vertices:"), m_points);

    m_edgePresent = new QCheckBox(tpl::tr("Сторона существует", "Side exists"));
    m_form->addRow(QString(), m_edgePresent);
    m_edgeCustom = new QCheckBox(tpl::tr("Свой материал у стороны", "Own material for the side"));
    m_form->addRow(QString(), m_edgeCustom);
    m_edgeMaterial = new QComboBox;
    m_edgeMaterial->addItem(tpl::tr("Металл", "Metal"), int(Material::Metal));
    m_edgeMaterial->addItem(tpl::tr("Магнитная стенка", "Magnetic wall"), int(Material::Magnetic));
    m_edgeMaterial->addItem(tpl::tr("Поглотитель", "Absorber"), int(Material::Absorber));
    m_form->addRow(tpl::tr("Материал стороны:", "Side material:"), m_edgeMaterial);

    // «Сторона» — это направление падающей волны, а не место установки: ядро выводит
    // его из того, в какой половине области лежит плоскость входа.
    m_portSide = new QComboBox;
    m_portSide->addItem(tpl::tr("Слева направо (вдоль X)", "Left to right (along X)"), int(PortSide::Left));
    m_portSide->addItem(tpl::tr("Справа налево (вдоль X)", "Right to left (along X)"), int(PortSide::Right));
    m_portSide->addItem(tpl::tr("Снизу вверх (вдоль Y)", "Bottom to top (along Y)"), int(PortSide::Bottom));
    m_portSide->addItem(tpl::tr("Сверху вниз (вдоль Y)", "Top to bottom (along Y)"), int(PortSide::Top));
    m_form->addRow(tpl::tr("Волна идёт:", "Wave travels:"), m_portSide);
    m_portPlane = mmSpin();
    m_form->addRow(tpl::tr("Плоскость входа:", "Port plane:"), m_portPlane);
    m_portFrom = mmSpin();
    m_portTo = mmSpin();
    m_form->addRow(tpl::tr("Апертура от:", "Aperture from:"), m_portFrom);
    m_form->addRow(tpl::tr("Апертура до:", "Aperture to:"), m_portTo);
    m_portActive = new QComboBox;
    m_portActive->addItem(tpl::tr("Активный — излучает", "Active — radiates"), 1);
    m_portActive->addItem(tpl::tr("Пассивный — только принимает", "Passive — receives only"), 0);
    m_form->addRow(tpl::tr("Роль:", "Role:"), m_portActive);
    m_portMode = new QComboBox;
    m_portMode->addItem(tpl::tr("Волна H10 (волноводная)", "H10 wave (waveguide)"), int(PortMode::H10));
    m_portMode->addItem(tpl::tr("Плоская волна", "Plane wave"), int(PortMode::Plane));
    m_form->addRow(tpl::tr("Тип волны:", "Wave type:"), m_portMode);
    m_portCutoff = new QLabel;
    m_portCutoff->setProperty("mute", true);
    m_portCutoff->setWordWrap(true);
    m_form->addRow(QString(), m_portCutoff);
    m_portSignal = new SignalPreview;
    m_portSignal->setObjectName(QStringLiteral("portSignal"));
    m_portSignal->setFixedHeight(180);
    m_portSignal->setCursor(Qt::PointingHandCursor);
    m_portSignal->setToolTip(tpl::tr("Сигнал входа. Щелчок открывает его настройку.", "The port signal. A click opens its settings."));
    m_form->insertRow(0, m_portSignal);     // первым: ниже его закрыла бы прокрутка
    connect(m_portSignal, &SignalPreview::clicked, this, [this] { m_full->click(); });

    const auto sensorSpin = [this](const char *name, QDoubleSpinBox *box, const QString &label) {
        box->setObjectName(QLatin1String(name));
        m_form->addRow(label, box);
        return box;
    };
    m_sensorX = sensorSpin("sensorX", mmSpin(), tpl::tr("X:", "X:"));
    m_sensorY = sensorSpin("sensorY", mmSpin(), tpl::tr("Y:", "Y:"));
    m_sensorX2 = sensorSpin("sensorX2", mmSpin(), tpl::tr("X конца:", "End X:"));
    m_sensorY2 = sensorSpin("sensorY2", mmSpin(), tpl::tr("Y конца:", "End Y:"));
    m_sensorR = sensorSpin("sensorR", mmSpin(), tpl::tr("Радиус:", "Radius:"));
    m_sensorFrom = sensorSpin("sensorFrom", degSpin(), tpl::tr("Угол от:", "Angle from:"));
    m_sensorTo = sensorSpin("sensorTo", degSpin(), tpl::tr("Угол до:", "Angle to:"));
    m_sensorStep = sensorSpin("sensorStep", degSpin(), tpl::tr("Шаг угла:", "Angle step:"));
    m_sensorStep->setRange(0.1, 360.0);
    m_sensorShow = new QWidget;
    auto *showRow = new QHBoxLayout(m_sensorShow);
    showRow->setContentsMargins(0, 0, 0, 0);
    m_sensorE = new QCheckBox(QStringLiteral("E"));
    m_sensorH = new QCheckBox(QStringLiteral("H"));
    m_sensorS = new QCheckBox(tpl::tr("S (Пойнтинг)", "S (Poynting)"));
    m_sensorE->setObjectName(QStringLiteral("sensorE"));
    m_sensorH->setObjectName(QStringLiteral("sensorH"));
    m_sensorS->setObjectName(QStringLiteral("sensorS"));
    for (QCheckBox *c : {m_sensorE, m_sensorH, m_sensorS})
        showRow->addWidget(c);
    showRow->addStretch();
    m_form->addRow(tpl::tr("Показывать:", "Show:"), m_sensorShow);
    m_sensorHint = new QLabel;
    m_sensorHint->setObjectName(QStringLiteral("sensorHint"));
    m_sensorHint->setWordWrap(true);
    m_form->addRow(m_sensorHint);

    auto *filletRow = new QWidget;
    auto *fl = new QHBoxLayout(filletRow);
    fl->setContentsMargins(0, 0, 0, 0);
    m_filletR = mmSpin();
    m_filletR->setRange(0.0, 100000);
    m_filletR->setValue(5.0);
    m_filletR->setMinimumWidth(90);     // просит место под сто метров; в узкой панели хватает и этого
    m_fillet = new QPushButton(tpl::tr("Скруглить", "Round off"));
    fl->addWidget(m_filletR, 1);
    fl->addWidget(m_fillet);
    m_form->addRow(tpl::tr("Радиус скругления:", "Rounding radius:"), filletRow);

    auto *buttons = new QWidget;
    m_buttons = new QGridLayout(buttons);
    m_buttons->setContentsMargins(0, 0, 0, 0);
    m_buttons->setSpacing(6);
    m_full = new QPushButton(tpl::tr("Все свойства...", "All properties..."));
    m_merge = new QPushButton(tpl::tr("Соединить", "Join"));
    m_merge->setObjectName(QStringLiteral("mergeShapes"));
    m_merge->setEnabled(false);
    m_dup = new QPushButton(tpl::tr("Дублировать", "Duplicate"));
    m_del = new QPushButton(tpl::tr("Удалить", "Delete"));
    placeButtons(4);
    root->addWidget(buttons);
    root->addStretch();

    // --- связи ---
    const auto push = [this] { pushToProject(); };
    connect(m_epsTable, &QPushButton::clicked, this, [this] {
        const Shape *s = shape();
        if (!s || !m_project)
            return;
        QVector<QPointF> table = s->epsTable;
        if (!EpsTableDialog::edit(this, s->name, m_project->freqs, s->eps, &table))
            return;
        emit aboutToEdit();
        Shape *target = shape(); // снимок для отмены мог переставить фигуры в памяти
        if (!target)
            return;
        target->epsTable = table;
        if (!table.isEmpty())
            target->eps = table.first().y();
        emit edited();
        syncFromProject();
    });
    connect(m_wallFix, &QPushButton::clicked, this, [this] {
        if (!shape() || !m_project)
            return;
        emit aboutToEdit();
        if (Shape *target = shape())
            thickenWall(*m_project, target);
        emit edited();
        syncFromProject();
    });
    // Текстовые поля — по окончании ввода: иначе на каждой букве проект переписывался
    // бы заново, а курсор в строке прыгал в конец.
    connect(m_name, &QLineEdit::editingFinished, this, push);
    connect(m_material, &QComboBox::currentIndexChanged, this, push);
    connect(m_eps, &QDoubleSpinBox::valueChanged, this, push);
    connect(m_tanD, &QDoubleSpinBox::valueChanged, this, push);
    connect(m_plasmaNuValue, &QLineEdit::editingFinished, this, push);
    connect(m_plasmaProfile, &QPushButton::clicked, this, [this] {
        const Shape *s = shape();
        const QString f = s ? ProfileDialog::ask(*s, m_project->freqs, this) : QString();
        if (f.isEmpty())
            return;
        m_plasmaNValue->setText(f);
        pushToProject();
    });
    for (auto *c : {m_plasmaN, m_plasmaNu, m_plasmaB, m_plasmaBExact, m_plasmaS, m_plasmaY})
        connect(c, &QCheckBox::toggled, this, push);
    for (auto *l : {m_plasmaNValue, m_plasmaNFile, m_plasmaBValue, m_plasmaBFile, m_plasmaSValue,
                    m_plasmaYValue, m_plasmaYFile})
        connect(l, &QLineEdit::editingFinished, this, push);
    for (auto *s : {m_xMin, m_xMax, m_yMin, m_yMax, m_cx, m_cy, m_rMin, m_rMax,
                    m_fiMin, m_fiMax, m_portPlane, m_portFrom, m_portTo, m_sensorX, m_sensorY, m_sensorX2, m_sensorY2,
                    m_sensorR, m_sensorFrom, m_sensorTo, m_sensorStep})
        connect(s, &QDoubleSpinBox::valueChanged, this, push);
    for (auto *c : {m_sensorE, m_sensorH, m_sensorS})
        connect(c, &QCheckBox::toggled, this, push);
    connect(m_edgePresent, &QCheckBox::toggled, this, push);
    connect(m_edgeCustom, &QCheckBox::toggled, this, push);
    connect(m_edgeMaterial, &QComboBox::currentIndexChanged, this, push);
    connect(m_portSide, &QComboBox::currentIndexChanged, this, push);
    connect(m_portActive, &QComboBox::currentIndexChanged, this, push);
    connect(m_portMode, &QComboBox::currentIndexChanged, this, push);

    connect(m_fillet, &QPushButton::clicked, this,
            [this] { emit filletRequested(m_filletR->value()); });
    connect(m_full, &QPushButton::clicked, this, [this] {
        if (!m_sel.isEmpty())
            emit fullPropertiesRequested(m_sel.id);
    });
    connect(m_merge, &QPushButton::clicked, this, &PropertyPanel::mergeRequested);
    connect(m_dup, &QPushButton::clicked, this, &PropertyPanel::duplicateRequested);
    connect(m_del, &QPushButton::clicked, this, &PropertyPanel::deleteRequested);
}

void PropertyPanel::setProject(Project *p)
{
    m_project = p;
    showSelection(m_sel);
}

Shape *PropertyPanel::shape()
{
    if (!m_project || m_sel.isEmpty() || m_sel.kind == Selection::PortBody || m_sel.kind == Selection::SensorBody)
        return nullptr;
    for (Shape &s : m_project->shapes) {
        if (s.id == m_sel.id)
            return &s;
    }
    return nullptr;
}

Sensor *PropertyPanel::sensor()
{
    if (m_project && m_sel.kind == Selection::SensorBody)
        for (Sensor &s : m_project->sensors)
            if (s.id == m_sel.id)
                return &s;
    return nullptr;
}

Port *PropertyPanel::port()
{
    if (!m_project || m_sel.kind != Selection::PortBody)
        return nullptr;
    for (Port &p : m_project->ports) {
        if (p.id == m_sel.id)
            return &p;
    }
    return nullptr;
}

void PropertyPanel::setMergeEnabled(bool on, const QString &why)
{
    m_merge->setEnabled(on);
    m_merge->setToolTip(why.isEmpty()
                            ? tpl::tr("Сшивает выделенные линии, дуги и контуры в "
                                      "одну фигуру. Набрать несколько — Ctrl+клик "
                                      "по холсту или в списке объектов.",
                                      "Stitches the selected lines, arcs and polygons into one shape. To pick "
                                      "several — Ctrl+click on the canvas or in the object list.")
                            : why);
}

void PropertyPanel::showSelection(const Selection &s)
{
    m_sel = s;
    syncFromProject();
}

void PropertyPanel::updateDerived()
{
    const Shape *s = shape();
    const Port *p = port();
    const bool isShape = (s != nullptr);
    const bool isEdge = isShape && m_sel.kind == Selection::ShapeEdge;
    const bool rect = isShape && s->kind == ShapeKind::Rectangle;
    const bool circle = isShape && s->kind == ShapeKind::Circle;
    const bool chain = isShape && (s->kind == ShapeKind::Polygon || s->kind == ShapeKind::Polyline);
    const bool plasma = isShape && s->plasma.any();
    const bool xMode = m_project && m_project->kernel == Kernel::X;
    const bool plasmaRows = isShape && !isEdge && xMode;

    const Sensor *q = sensor();
    const bool arc = q && q->kind == Sensor::Kind::Arc, line = q && q->kind == Sensor::Kind::Line;
    m_form->setRowVisible(m_sensorX, q != nullptr);
    m_form->setRowVisible(m_sensorY, q != nullptr);
    m_form->setRowVisible(m_sensorX2, line);
    m_form->setRowVisible(m_sensorY2, line);
    m_form->setRowVisible(m_sensorR, arc);
    m_form->setRowVisible(m_sensorFrom, arc);
    m_form->setRowVisible(m_sensorTo, arc);
    m_form->setRowVisible(m_sensorStep, arc);
    m_form->setRowVisible(m_sensorShow, q && !arc && !line);
    m_form->setRowVisible(m_sensorHint, q != nullptr);
    m_full->setVisible(!q);

    m_form->setRowVisible(m_name, isShape || p || q);
    m_form->setRowVisible(m_material, isShape && !isEdge);
    m_form->setRowVisible(m_eps->parentWidget(), isShape && !isEdge && !plasma
                                                     && s->material == Material::Dielectric);
    const bool byFreq = isShape && !s->epsTable.isEmpty();
    m_eps->setEnabled(!byFreq); // число на каждой частоте своё — правится таблицей
    m_epsTable->setEnabled(isShape && !s->hasEpsProfile());
    m_form->setRowVisible(m_tanD, plasmaRows && !plasma && s->material == Material::Dielectric && !s->hasEpsProfile());
    m_form->setRowVisible(m_epsHint, isShape && !isEdge);
    // Плазму показываем только в X-моде: H-ядро её не считает вовсе.
    m_form->setRowVisible(m_plasmaN, plasmaRows);
    // Величина из файла — только у прямоугольника: блок FILE_* берёт координаты
    // прямоугольника, файл хранит регулярную решётку.
    m_form->setRowVisible(m_plasmaNFileRow, plasmaRows && rect && m_plasmaN->isChecked());
    m_form->setRowVisible(m_plasmaNu, plasmaRows && m_plasmaN->isChecked());
    m_plasmaNu->setEnabled(m_plasmaNFile->text().isEmpty());
    m_plasmaNuValue->setEnabled(m_plasmaNu->isEnabled() && m_plasmaNu->isChecked());
    m_form->setRowVisible(m_plasmaB, plasmaRows);
    m_form->setRowVisible(m_plasmaBFileRow, plasmaRows && rect && m_plasmaB->isChecked());
    m_form->setRowVisible(m_plasmaBExact, plasmaRows && m_plasmaB->isChecked());
    m_form->setRowVisible(m_plasmaS, plasmaRows);
    m_form->setRowVisible(m_plasmaY, plasmaRows);
    m_form->setRowVisible(m_plasmaYFileRow, plasmaRows && rect && m_plasmaY->isChecked());
    m_form->setRowVisible(m_plasmaHint, plasmaRows);
    m_plasmaNValue->setEnabled(m_plasmaN->isChecked() && m_plasmaNFile->text().isEmpty());
    m_plasmaProfile->setEnabled(m_plasmaNValue->isEnabled());
    m_plasmaBValue->setEnabled(m_plasmaB->isChecked() && m_plasmaBFile->text().isEmpty());
    m_plasmaSValue->setEnabled(m_plasmaS->isChecked());
    m_plasmaYValue->setEnabled(m_plasmaY->isChecked() && m_plasmaYFile->text().isEmpty());

    m_form->setRowVisible(m_xMin, rect);
    m_form->setRowVisible(m_xMax, rect);
    m_form->setRowVisible(m_yMin, rect);
    m_form->setRowVisible(m_yMax, rect);

    m_form->setRowVisible(m_cx, circle);
    m_form->setRowVisible(m_cy, circle);
    m_form->setRowVisible(m_rMin, circle);
    m_form->setRowVisible(m_rMax, circle);
    m_form->setRowVisible(m_fiMin, circle);
    m_form->setRowVisible(m_fiMax, circle);

    m_form->setRowVisible(m_points, chain);

    m_form->setRowVisible(m_edgePresent, isEdge);
    m_form->setRowVisible(m_edgeCustom, isEdge);
    m_form->setRowVisible(m_edgeMaterial, isEdge && m_edgeCustom->isChecked());

    m_form->setRowVisible(m_portSide, p != nullptr);
    m_form->setRowVisible(m_portPlane, p != nullptr);
    m_form->setRowVisible(m_portFrom, p != nullptr);
    m_form->setRowVisible(m_portTo, p != nullptr);
    m_form->setRowVisible(m_portActive, p != nullptr);
    // Тип волны нужен и пассивному входу: он согласован со своей волной (H10 или плоской),
    // и плоский канал с пассивным входом H10 отражал бы там, где его нет (дефект 196).
    m_form->setRowVisible(m_portMode, p != nullptr);
    m_form->setRowVisible(m_portCutoff, p != nullptr);
    m_form->setRowVisible(m_portSignal, p && p->active);

    const bool canFillet = rect || (chain && m_sel.kind == Selection::ShapeVertex);
    m_form->setRowVisible(m_filletR->parentWidget(), canFillet);

    // ⚠️ «Соединить» здесь НЕ трогаем: его доступность зависит не от одиночного
    // выделения, а от набора, и решает её окно (setMergeEnabled).
    m_full->setEnabled(!m_sel.isEmpty());
    m_dup->setEnabled(!m_sel.isEmpty());
    m_del->setEnabled(!m_sel.isEmpty());

    // --- заголовок и подсказки ---
    if (s && isEdge) {
        m_title->setText(QStringLiteral("%1 — %2").arg(s->name, edgeTitle(m_sel.index)));
        m_kindHint->setText(tpl::tr("Стороны можно снимать и делать разными: программа тогда запишет "
            "прямоугольник отдельными блоками — одним RECT_STAT этого не выразить.",
            "Sides can be removed and made different: the program will then write the "
            "rectangle as separate blocks — a single RECT_STAT cannot express this."));
    } else if (s) {
        QString kind;
        switch (s->kind) {
        case ShapeKind::Rectangle: kind = tpl::tr("прямоугольник", "rectangle"); break;
        case ShapeKind::Circle:    kind = tpl::tr("круг / сектор", "circle / sector"); break;
        case ShapeKind::Polygon:   kind = tpl::tr("замкнутый контур", "closed polygon"); break;
        case ShapeKind::Polyline:  kind = tpl::tr("линия", "line"); break;
        }
        m_title->setText(QStringLiteral("%1 — %2").arg(s->name, kind));
        m_kindHint->setText(s->isContour() && s->material == Material::AbsorberIdeal
                                ? tpl::tr("Слой у края области: волна входит в него без отражения под любым углом и "
                                          "затухает. Толщина — 8 шагов сетки. Среда и стенки продолжаются сквозь слой "
                                          "до самого края.",
                                          "A layer at the domain edge: a wave enters it without reflection at any angle "
                                          "and decays. The thickness is 8 grid steps. The medium and the walls continue "
                                          "through the layer up to the edge.")
                                : s->isContour()
                                ? tpl::tr("Материал задаёт КОНТУР: ядро создаёт только "
                                          "периметр, внутрь поле не проходит.",
                                          "The material defines a CONTOUR: the kernel creates only the perimeter, the "
                                          "field does not penetrate inside.")
                                : tpl::tr("Заливка по площади: в файл уйдёт добавка "
                                          "eps-1, а не сама eps.",
                                          "Area fill: the file gets the eps increment eps-1, not eps itself."));
    } else if (p) {
        m_title->setText(tpl::tr("%1 — порт", "%1 — port").arg(p->name));
        m_kindHint->setText(tpl::tr("Плоскость входа может стоять где угодно внутри области — ядро берёт её "
            "координату буквально. Направление падающей волны оно выводит само: "
            "по той половине области, в которую попала плоскость. "
            "Пассивный порт только принимает.",
            "The port plane can stand anywhere inside the domain — the kernel takes its "
            "coordinate literally. It derives the direction of the incident wave itself: "
            "from the half of the domain the plane falls into. A passive port only "
            "receives."));
    } else if (q) {
        m_title->setText((arc ? tpl::tr("%1 — дуга датчиков", "%1 — sensor arc") : line ? tpl::tr("%1 — датчик-линия", "%1 — line sensor")
                                                                                         : tpl::tr("%1 — датчик поля", "%1 — field sensor"))
                             .arg(q->name));
        m_kindHint->setText(
            arc ? tpl::tr("Сигналы под разными углами: TMCROS покажет поверхность «угол — время», пик и энергию по углу. X и Y — центр дуги.",
                          "Signals at different angles: TMCROS shows the angle - time surface, peak and energy by angle. X and Y are the arc center.")
            : line ? tpl::tr("Мощность и энергия, прошедшие через отрезок. Стрелка на чертеже — положительное направление.",
                             "Power and energy through the segment. The arrow on the drawing is the positive direction.")
                   : tpl::tr("Ядро запишет сигнал в этой точке; TMCROS покажет E, H, вектор Пойнтинга, форму и спектр импульса. На поле датчик не влияет.",
                             "The kernel records the signal at this point; TMCROS shows E, H, the Poynting vector, pulse shape and spectrum. The "
                             "sensor does not affect the field."));
        QStringList lines;
        bool stop = false;
        for (const SensorIssue &i : sensorIssues(*m_project, *q)) {
            lines << QStringLiteral("⚠ ") + i.text;
            stop |= i.error;
        }
        if (lines.isEmpty())
            lines << tpl::tr("Файл: %1_%2.sns, точек: %3", "File: %1_%2.sns, points: %3")
                         .arg(m_project->output.signalFile, q->name).arg(line ? 1 : int(sensorPoints(*q).size()));
        m_sensorHint->setText(lines.join(QLatin1Char('\n')));
        m_sensorHint->setStyleSheet(stop ? QStringLiteral("color:#f47067;")
                                         : lines.first().startsWith(QStringLiteral("⚠")) ? QStringLiteral("color:#e3b341;") : QString());
    } else {
        m_title->setText(tpl::tr("Ничего не выбрано", "Nothing selected"));
        m_kindHint->setText(tpl::tr("Возьмите инструмент слева и рисуйте мышью. Или щёлкните по готовой фигуре, "
            "чтобы поправить её; по стороне прямоугольника — чтобы задать материал "
            "только этой стороне.",
            "Take a tool on the left and draw with the mouse. Or click an existing shape "
            "to adjust it; click a side of a rectangle to set the material for that side "
            "only."));
    }

    if (s && plasmaRows) {
        QString hint;
        if (!plasma) {
            hint = tpl::tr("Замагниченная плазма — это N и B в ОДНОЙ области: "
                           "отмечайте обе галочки у одной фигуры, рисовать её "
                           "дважды не нужно.",
                           "Magnetized plasma is N and B in ONE region: tick both check boxes on the same "
                           "shape, there is no need to draw it twice.");
        } else if (s->plasma.hasFormula()) {
            // У профиля одного значения нет — считать по нему частоты нечего.
            hint = tpl::tr("Величина задана формулой от координат: ядро посчитает её "
                           "в каждом узле, а редактор сохранит выражение как есть. "
                           "Частоты отсечки здесь не показать — у профиля они свои "
                           "в каждой точке.",
                           "The quantity is given by a formula of coordinates: the kernel evaluates it at "
                           "every node, and the editor keeps the expression as is. Cutoff frequencies "
                           "cannot be shown here — the profile has its own at each point.");
            if (s->plasma.customOrigin) {
                hint += tpl::tr("\nx и y в формуле отсчитываются от (%1; %2) мм.", "\nx and y in the formula are measured from (%1; %2) mm.")
                            .arg(s->plasma.origin.x()).arg(s->plasma.origin.y());
            }
        } else {
            const PlasmaBands pb = plasmaBands(s->plasma.hasN ? s->plasma.n : 0.0,
                                               s->plasma.hasB ? s->plasma.b : 0.0);
            hint = tpl::tr("f_p = %1 ГГц, f_ce = %2 ГГц. Отсечки X-моды: "
                           "f_L = %3, f_R = %4 ГГц.",
                           "f_p = %1 GHz, f_ce = %2 GHz. X-mode cutoffs: f_L = %3, f_R = %4 GHz.")
                       .arg(pb.fp, 0, 'f', 3).arg(pb.fce, 0, 'f', 3)
                       .arg(pb.fL, 0, 'f', 3).arg(pb.fR, 0, 'f', 3);
            if (!s->plasma.hasN) {
                hint += tpl::tr("\nБез концентрации N подмагничивание не подействует: "
                                "плазменная ветка расчёта включается только при N != 0.",
                                "\nWithout density N the magnetization has no effect: the plasma branch of the "
                                "computation turns on only when N != 0.");
            }
            if (s->plasma.hasB && !s->plasma.bExact) {
                hint += tpl::tr("\nB программа запишет прямоугольником на два шага шире "
                                "плазмы: на границе блока ядро ополовинивает значение, и "
                                "B ровно по плазме дало бы на её краю ложный резонанс.",
                                "\nThe program writes B as a rectangle two steps wider than the plasma: at the "
                                "block boundary the kernel halves the value, and B exactly over the plasma "
                                "would give a false resonance at its edge.");
            }
        }
        m_plasmaHint->setText(hint);
    }

    if (s && !isEdge) {
        if (plasma) {
            m_epsHint->setText(tpl::tr("Плазменный блок: материал не задаётся, "
                                       "область считается заливкой.",
                                       "Plasma block: no material is set, the region is treated as a fill."));
        } else if (s->material == Material::Dielectric) {
            m_epsHint->setText(
                hasEpsTable(*s)
                    ? tpl::tr("%1. В файл уйдёт своя добавка eps-1 на каждом шаге.",
                              "%1. The file gets its own increment eps-1 at each step.")
                          .arg(EpsTableDialog::summary(s->epsTable))
                    : tpl::tr("В файл уйдёт добавка eps-1 = %1.", "The file gets the eps increment eps-1 = %1.")
                          .arg(s->eps - 1.0, 0, 'g', 4));
        } else {
            m_epsHint->setText(tpl::tr("Металл, магнитная стенка и поглотитель "
                                       "рисуются контуром.",
                                       "Metal, magnetic wall and absorber are drawn as a contour."));
        }
    }

    // Тонкая стенка — предупреждаем здесь, пока её рисуют, а не на странице проверки.
    bool alongX = true;
    const WallThickness wall = isShape && !isEdge && m_project
                                   ? wallThickness(*m_project, *s, &alongX)
                                   : WallThickness::Ok;
    m_form->setRowVisible(m_wallHint, wall != WallThickness::Ok);
    m_form->setRowVisible(m_wallFix, wall != WallThickness::Ok);
    if (wall != WallThickness::Ok) {
        const double d = m_project->delta;
        const double size = alongX ? s->xMax - s->xMin : s->yMax - s->yMin;
        const bool stop = wall == WallThickness::Rejected;
        m_wallHint->setText(
            stop ? tpl::tr("⚠ Стенка слишком тонкая: %1 мм по %2 при шаге сетки %3 мм. Ядро "
                           "остановит расчёт.",
                           "⚠ The wall is too thin: %1 mm along %2 at a grid step of %3 mm. The "
                           "kernel will stop the run.")
                       .arg(size, 0, 'g', 5).arg(alongX ? "X" : "Y").arg(d, 0, 'g', 5)
                 : tpl::tr("⚠ Стенка тоньше двух шагов сетки (%1 мм по %2 при шаге %3 мм): волна "
                           "протекает сквозь неё сильнее.",
                           "⚠ The wall is thinner than two grid steps (%1 mm along %2 at a step of "
                           "%3 mm): more of the wave leaks through it.")
                       .arg(size, 0, 'g', 5).arg(alongX ? "X" : "Y").arg(d, 0, 'g', 5));
        m_wallHint->setStyleSheet(stop ? QStringLiteral("color:#f47067;")
                                       : QStringLiteral("color:#e3b341;"));
        m_wallFix->setText(tpl::tr("Сделать толщину %1 мм (2·DELTA)", "Make it %1 mm thick (2·DELTA)")
                               .arg(kWallCells * d, 0, 'g', 5));
    }

    if (s && chain)
        m_points->setText(tpl::tr("%1 — тяните мышью, Del убирает выделенную", "%1 — drag with the mouse, Del removes the selected one")
                              .arg(s->points.size()));

    if (p) {
        if (p->active)
            m_portSignal->setPort(*p, *m_project);
        const double a = p->to - p->from;
        if (a > 0.0 && p->mode == PortMode::Plane) {
            m_portCutoff->setText(tpl::tr("Апертура %1 мм. У плоской волны нижней отсечки нет; "
                                          "высшие волны появляются с %2 ГГц (вакуум).",
                                          "Aperture %1 mm. A plane wave has no lower cutoff; higher "
                                          "modes appear from %2 GHz (vacuum).")
                                      .arg(a, 0, 'g', 5)
                                      .arg(299.792458 / (2.0 * a), 0, 'f', 3));
        } else if (a > 0.0) {
            m_portCutoff->setText(tpl::tr("Апертура %1 мм: одномодовый диапазон "
                                          "%2...%3 ГГц.",
                                          "Aperture %1 mm: single-mode band %2...%3 GHz.")
                                      .arg(a, 0, 'g', 5)
                                      .arg(299.792458 / (2.0 * a), 0, 'f', 3)
                                      .arg(299.792458 / a, 0, 'f', 3));
        } else {
            m_portCutoff->setText(tpl::tr("Апертура нулевая — порт не примут.", "Zero aperture — the port will be rejected."));
        }
    }
}

void PropertyPanel::syncFromProject()
{
    // Правка идёт из этой же панели — значения в полях уже верные, переписывать их
    // нельзя: собьётся набираемое число.
    if (m_pushing) {
        updateDerived();
        return;
    }

    m_loading = true;
    const Shape *s = shape();
    const Port *p = port();

    if (s) {
        m_name->setText(s->name);
        m_material->setCurrentIndex(m_material->findData(int(s->material)));
        m_eps->setValue(s->eps);
        m_plasmaN->setChecked(s->plasma.hasN);
        m_plasmaNValue->setText(plasmaFieldText(s->plasma.nFormula, s->plasma.n));
        m_plasmaNFile->setText(s->plasma.nFile);
        m_tanD->setValue(s->tanD);
        m_plasmaNu->setChecked(s->plasma.hasNu);
        m_plasmaNuValue->setText(QString::number(s->plasma.nu, 'g', 6));
        m_plasmaB->setChecked(s->plasma.hasB);
        m_plasmaBValue->setText(plasmaFieldText(s->plasma.bFormula, s->plasma.b));
        m_plasmaBFile->setText(s->plasma.bFile);
        m_plasmaBExact->setChecked(s->plasma.bExact);
        m_plasmaS->setChecked(s->plasma.hasS);
        m_plasmaSValue->setText(plasmaFieldText(s->plasma.sFormula, s->plasma.s));
        m_plasmaY->setChecked(s->plasma.hasY);
        m_plasmaYValue->setText(plasmaFieldText(s->plasma.yFormula, s->plasma.y));
        m_plasmaYFile->setText(s->plasma.yFile);
        m_xMin->setValue(s->xMin);
        m_xMax->setValue(s->xMax);
        m_yMin->setValue(s->yMin);
        m_yMax->setValue(s->yMax);
        m_cx->setValue(s->center.x());
        m_cy->setValue(s->center.y());
        m_rMin->setValue(s->rMin);
        m_rMax->setValue(s->rMax);
        m_fiMin->setValue(s->fiMin * 180.0 / M_PI);
        m_fiMax->setValue(s->fiMax * 180.0 / M_PI);

        if (m_sel.kind == Selection::ShapeEdge && m_sel.index >= 0 && m_sel.index < 4) {
            const EdgeSpec &e = s->edges[size_t(m_sel.index)];
            m_edgePresent->setChecked(e.present);
            m_edgeCustom->setChecked(e.custom);
            m_edgeMaterial->setCurrentIndex(m_edgeMaterial->findData(int(e.custom ? e.material
                                                                                  : s->material)));
        }
    } else if (p) {
        m_name->setText(p->name);
        m_portSide->setCurrentIndex(m_portSide->findData(int(p->side)));
        m_portPlane->setValue(portPlane(*p, m_project->box));
        m_portFrom->setValue(p->from);
        m_portTo->setValue(p->to);
        m_portActive->setCurrentIndex(p->active ? 0 : 1);
        m_portMode->setCurrentIndex(m_portMode->findData(int(p->mode)));
    } else if (const Sensor *q = sensor()) {
        m_name->setText(q->name);
        m_sensorX->setValue(q->a.x());
        m_sensorY->setValue(q->a.y());
        m_sensorX2->setValue(q->b.x());
        m_sensorY2->setValue(q->b.y());
        m_sensorR->setValue(q->r);
        m_sensorFrom->setValue(q->fiMin);
        m_sensorTo->setValue(q->fiMax);
        m_sensorStep->setValue(q->fiStep);
        m_sensorE->setChecked(q->showE);
        m_sensorH->setChecked(q->showH);
        m_sensorS->setChecked(q->showS);
    }

    updateDerived();
    m_loading = false;
}

void PropertyPanel::pushToProject()
{
    if (m_loading || m_pushing || !m_project)
        return;

    m_pushing = true;
    emit aboutToEdit();

    if (Shape *s = shape()) {
        if (m_sel.kind == Selection::ShapeEdge && m_sel.index >= 0 && m_sel.index < 4) {
            EdgeSpec &e = s->edges[size_t(m_sel.index)];
            e.present = m_edgePresent->isChecked();
            e.custom = m_edgeCustom->isChecked();
            e.material = Material(m_edgeMaterial->currentData().toInt());
        } else {
            s->name = m_name->text();
            const auto mat = Material(m_material->currentData().toInt());
            // Открытая ломаная с заливкой невозможна: выражение eps ядро всегда
            // трактует как замкнутую область. Молча замыкаем, а не ругаемся.
            if (s->kind == ShapeKind::Polyline && mat == Material::Dielectric)
                s->kind = ShapeKind::Polygon;
            s->material = mat;
            s->eps = takeSpin(m_eps, s->eps);
            s->plasma.hasN = m_plasmaN->isChecked();
            // В поле может стоять и число, и выражение от координат: ядро принимает
            // на этом месте и то и другое.
            setPlasmaField(m_plasmaNValue->text(), &s->plasma.n, &s->plasma.nFormula);
            // Файл имеет смысл только у прямоугольника: FILE_* берёт его координаты.
            const bool rectShape = (s->kind == ShapeKind::Rectangle);
            s->plasma.nFile = rectShape ? m_plasmaNFile->text().trimmed() : QString();
            s->tanD = takeSpin(m_tanD, s->tanD);
            s->plasma.hasNu = m_plasmaNu->isChecked();
            tmcui::readNumber(m_plasmaNuValue->text(), &s->plasma.nu);
            s->plasma.hasB = m_plasmaB->isChecked();
            setPlasmaField(m_plasmaBValue->text(), &s->plasma.b, &s->plasma.bFormula);
            s->plasma.bFile = rectShape ? m_plasmaBFile->text().trimmed() : QString();
            s->plasma.bExact = m_plasmaBExact->isChecked();
            s->plasma.hasS = m_plasmaS->isChecked();
            setPlasmaField(m_plasmaSValue->text(), &s->plasma.s, &s->plasma.sFormula);
            s->plasma.hasY = m_plasmaY->isChecked();
            setPlasmaField(m_plasmaYValue->text(), &s->plasma.y, &s->plasma.yFormula);
            s->plasma.yFile = rectShape ? m_plasmaYFile->text().trimmed() : QString();
            s->xMin = takeSpin(m_xMin, s->xMin);
            s->xMax = takeSpin(m_xMax, s->xMax);
            s->yMin = takeSpin(m_yMin, s->yMin);
            s->yMax = takeSpin(m_yMax, s->yMax);
            s->center = QPointF(takeSpin(m_cx, s->center.x()), takeSpin(m_cy, s->center.y()));
            s->rMin = takeSpin(m_rMin, s->rMin);
            s->rMax = takeSpin(m_rMax, s->rMax);
            s->fiMin = takeSpin(m_fiMin, s->fiMin * 180.0 / M_PI) * M_PI / 180.0;
            s->fiMax = takeSpin(m_fiMax, s->fiMax * 180.0 / M_PI) * M_PI / 180.0;
        }
    } else if (Port *p = port()) {
        p->name = m_name->text();
        const auto side = PortSide(m_portSide->currentData().toInt());
        const bool alongY = portAlongY(side);
        // Смена оси разворачивает апертуру: держим вход там же, где он был.
        if (alongY != portAlongY(p->side)) {
            const double mid = (p->from + p->to) / 2.0;
            const double width = p->to - p->from;
            const double oldPlane = portPlane(*p, m_project->box);
            p->from = oldPlane - width / 2.0;
            p->to = oldPlane + width / 2.0;
            p->plane = mid;
        } else {
            p->plane = takeSpin(m_portPlane, portPlane(*p, m_project->box));
            p->from = takeSpin(m_portFrom, p->from);
            p->to = takeSpin(m_portTo, p->to);
        }
        // Направление ядро выводит по половине области — держим их в согласии,
        // иначе оно молча развернёт падающую волну.
        p->side = directionForPlane(alongY, *p->plane, m_project->box);
        p->active = (m_portActive->currentData().toInt() == 1);
        p->mode = PortMode(m_portMode->currentData().toInt());
    } else if (Sensor *q = sensor()) {
        q->name = m_name->text().trimmed();
        q->a = QPointF(takeSpin(m_sensorX, q->a.x()), takeSpin(m_sensorY, q->a.y()));
        q->b = QPointF(takeSpin(m_sensorX2, q->b.x()), takeSpin(m_sensorY2, q->b.y()));
        q->r = takeSpin(m_sensorR, q->r);
        q->fiMin = takeSpin(m_sensorFrom, q->fiMin);
        q->fiMax = takeSpin(m_sensorTo, q->fiMax);
        q->fiStep = takeSpin(m_sensorStep, q->fiStep);
        q->showE = m_sensorE->isChecked();
        q->showH = m_sensorH->isChecked();
        q->showS = m_sensorS->isChecked();
    }

    emit edited();
    m_pushing = false;
    updateDerived();
}
