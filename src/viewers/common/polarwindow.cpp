// Окно «Полярная диаграмма» — описание в polarwindow.h.
/// @file polarwindow.cpp
/// @brief Настройки, таблица лепестков и маркеры полярной диаграммы.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `polarwindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#polar
#include "polarwindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "curvewindow.h"
#include "i18n/tmci18n.h"
#include "lobetools.h"

namespace {

/// Точек сетки внутри луча, меньше которых ширина считается приблизительной.
constexpr int kEnoughPoints = 5;

/// @brief Переводит модуль в децибелы.
/// @param[in] v  модуль |F|
/// @return Уровень, дБ; у нуля — минус бесконечность.
double decibels(double v)
{
    return 20 * std::log10(std::fabs(v));
}

/// @brief Уровень для таблицы.
/// @param[in] db      уровень, дБ
/// @param[in] digits  значащих цифр
/// @return Число; у нуля диаграммы — минус бесконечность.
QString levelText(double db, int digits)
{
    return std::isinf(db) ? QStringLiteral("-∞") : numberText(db, digits);
}

/// @brief Угол для таблицы: знаков столько, сколько позволяет шаг сетки.
/// @param[in] degrees  угол, градусы
/// @param[in] f        диаграмма, по которой он найден
/// @return Число; последний знак не мельче сотой доли шага сетки.
QString angleText(double degrees, const PolarPattern &f)
{
    const double step = f.angle.size() > 1 ? std::fabs(f.angle[1] - f.angle[0]) : 1;
    const double shown = std::fabs(degrees) < 1e-9 ? 0 : degrees;
    return QString::number(shown, 'f', std::clamp(int(std::floor(-std::log10(std::max(step, 1e-9) / 100))), 0, 8));
}

} // namespace

PolarWindow::PolarWindow(const Source &source, const std::function<size_t()> &stamp, const PolarSettings &settings,
                         const std::function<void(const PolarSettings &)> &save, QWidget *parent)
    : RoundWindow(QStringLiteral("Polar pattern"), new PolarWidget, QStringLiteral("—"), parent), m_source(source),
      m_settings(settings), m_save(save), m_chart(findChild<PolarWidget *>())
{
    setObjectName(QStringLiteral("polarWindow"));
    m_scale = new QComboBox(this);
    m_scale->setObjectName(QStringLiteral("scale"));
    m_scale->addItems({tmci18n::tr("Линейный масштаб", "Linear scale"), tmci18n::tr("Масштаб в дБ", "Scale in dB")});
    m_scale->setCurrentIndex(settings.scale == 0 ? 0 : 1);
    m_range = new tmcui::NumberBox(this);
    m_range->setObjectName(QStringLiteral("range"));
    m_range->setDecimals(0);
    m_range->setRange(10, 200);
    m_range->setSingleStep(10);
    m_range->setValue(settings.range);
    m_range->setToolTip(QStringLiteral("Level at the centre of the chart, dB below the maximum"));
    m_level = new tmcui::NumberBox(this);
    m_level->setObjectName(QStringLiteral("level"));
    m_level->setDecimals(1);
    m_level->setRange(-60, -0.1);
    m_level->setValue(settings.level);
    m_level->setToolTip(QStringLiteral("The beam width is measured at this level; the dashed circle shows it"));
    m_up = new QComboBox(this);
    m_up->setObjectName(QStringLiteral("up"));
    m_up->addItems({tmci18n::tr("0° вверху", "0° at the top"), tmci18n::tr("Главный лепесток вверху", "Main lobe at the top"),
                    tmci18n::tr("0° справа", "0° on the right")});
    m_up->setCurrentIndex(std::clamp(settings.up, 0, 2));
    m_clockwise = new QCheckBox(tmci18n::tr("По часовой стрелке", "Clockwise"), this);
    m_clockwise->setObjectName(QStringLiteral("clockwise"));
    m_clockwise->setChecked(settings.clockwise);
    m_clockwise->setToolTip(tmci18n::tr("Углы растут по часовой стрелке. Без флажка — против, как поворот на чертеже задания",
                                        "Angles grow clockwise. Without it - counterclockwise, like a rotation on the task drawing"));
    controls()->addWidget(m_up);
    controls()->addWidget(m_clockwise);
    controls()->addWidget(m_scale);
    controls()->addWidget(new QLabel(QStringLiteral("Centre, dB below:"), this));
    controls()->addWidget(m_range);
    controls()->addWidget(new QLabel(QStringLiteral("Width at level, dB:"), this));
    controls()->addWidget(m_level);
    controls()->addWidget(m_marks = createLevelMarksBox(settings.marks, this));
    controls()->addStretch(1);
    m_lobes = createTable(4, this);
    m_lobes->setObjectName(QStringLiteral("lobes"));
    addTable(m_lobes);

    applySettings();
    reload();
    connect(m_scale, &QComboBox::currentIndexChanged, this, &PolarWindow::settingsChanged);
    connect(m_up, &QComboBox::currentIndexChanged, this, &PolarWindow::settingsChanged);
    connect(m_clockwise, &QCheckBox::toggled, this, &PolarWindow::settingsChanged);
    connect(m_range, &QDoubleSpinBox::valueChanged, this, &PolarWindow::settingsChanged);
    connect(m_marks, &QCheckBox::toggled, this, &PolarWindow::settingsChanged);
    connect(m_level, &QDoubleSpinBox::valueChanged, this, &PolarWindow::settingsChanged);
    connect(m_chart, &RoundWidget::cursorMoved, this, &PolarWindow::showCursor);
    followData(this, stamp, [this]() { reload(); });
}

void PolarWindow::applySettings()
{
    m_range->setEnabled(m_scale->currentIndex() == 1);
    m_chart->setScale(m_scale->currentIndex() == 1, m_range->value());
    m_chart->setLevel(m_level->value());
    m_chart->setMarks(m_marks->isChecked());
    orient();
}

void PolarWindow::orient()
{
    const int up = m_up->currentIndex();
    double top = 0;     // угол, который смотрит вверх
    if (up == 1)
        for (const tmclobe::Report &r : m_chart->lobes())
            if (!r.main.empty()) {
                top = r.main.front().angle;
                break;
            }
    const bool clockwise = m_clockwise->isChecked();
    m_chart->setOrientation(up == 2 ? 0 : 90 + (clockwise ? top : -top), clockwise);
}

void PolarWindow::settingsChanged()
{
    m_settings.scale = m_scale->currentIndex();
    m_settings.range = m_range->value();
    m_settings.level = m_level->value();
    m_settings.marks = m_marks->isChecked();
    m_settings.up = m_up->currentIndex();
    m_settings.clockwise = m_clockwise->isChecked();
    applySettings();
    fillLobes();
    if (m_save)
        m_save(m_settings);
}

void PolarWindow::reload()
{
    m_chart->setPatterns(m_source());
    orient();
    fillLobes();
    fillMarkers();
}

void PolarWindow::fillLobes()
{
    QStringList head = {tmci18n::tr("Кривая", "Curve"), tmci18n::tr("Главный лепесток, град", "Main lobe, deg"),
                        tmci18n::tr("Ширина, град", "Width, deg"), tmci18n::tr("Границы, град", "Limits, deg"),
                        tmci18n::tr("Боковой, дБ", "Side lobe, dB"), tmci18n::tr("Направление бокового, град", "Side lobe direction, deg")};
    QList<QStringList> rows;
    bool partial = false, several = false, uniform = false, coarse = false, cut = false, empty = false;
    for (int k = 0; k < m_chart->patterns().size(); ++k) {
        const PolarPattern &f = m_chart->patterns()[k];
        const tmclobe::Report &r = m_chart->lobes()[size_t(k)];
        QStringList row = {f.name};
        if (r.main.empty()) {
            uniform = uniform || r.uniform;
            empty = empty || !r.uniform;
            rows << row;
            continue;
        }
        partial = partial || !r.circle;
        several = several || r.main.size() > 1;
        QStringList at, width, limits;
        for (const tmclobe::Lobe &l : r.main) {
            at << angleText(l.angle, f);
            if (std::isnan(l.low) || std::isnan(l.high)) {
                width << numberText(l.low, 1);
                limits << numberText(l.low, 1);
                continue;
            }
            cut = cut || l.openLow || l.openHigh;
            coarse = coarse || (l.points < kEnoughPoints && !l.openLow && !l.openHigh);
            width << (l.openLow || l.openHigh ? QStringLiteral("> ") : QString()) + angleText(l.high - l.low, f);
            limits << (l.openLow ? QStringLiteral("< ") : QString()) + angleText(l.low, f) + QStringLiteral(" … ")
                          + (l.openHigh ? QStringLiteral("> ") : QString()) + angleText(l.high, f);
        }
        const QString comma = QStringLiteral("; ");
        row << at.join(comma) << width.join(comma) << limits.join(comma);
        if (r.hasSide)
            row << numberText(r.side.level, 4) << angleText(r.side.angle, f);
        rows << row;
    }
    ::fillTable(m_lobes, head, rows);

    QStringList note;
    if (rows.isEmpty())
        note << tmci18n::tr("Рассчитанных диаграмм нет.", "There are no calculated patterns.");
    else
        note << tmci18n::tr("Каждая кривая отнесена к своему максимуму. 0° — ось X задания.", "Each curve is normalized to its own maximum. 0° is the X axis of the task.")
             << (m_settings.marks ? tmci18n::tr("Точки на штриховом кольце — пересечения с уровнем, число рядом — ширина главного лепестка.",
                                                "The dots on the dashed ring are the crossings with the level, the number next to it is the main lobe width.")
                                  : QString())
             << tmci18n::tr("Щелчок по кривой ставит маркер.", "Click a curve to place a marker.");
    if (several)
        note << tmci18n::tr("Главных лепестков несколько: их уровни равны.", "There are several main lobes of equal level.");
    if (uniform)
        note << tmci18n::tr("Круговая диаграмма: направления и ширины нет.", "Omnidirectional pattern: it has no direction and no width.");
    if (empty)
        note << tmci18n::tr("У части кривых значений нет или они равны нулю.", "Some curves have no values or are equal to zero.");
    if (partial)
        note << tmci18n::tr("Диапазон углов меньше круга: лепестки вне его не учтены.",
                            "The angle range is less than a full circle: lobes outside it are not counted.");
    if (cut)
        note << tmci18n::tr("Луч обрезан краем диапазона: знаки < и >.", "The beam is cut by the edge of the range: the signs < and >.");
    if (coarse)
        note << tmci18n::tr("В луче меньше пяти точек сетки, ширина приблизительна: сузьте диапазон углов в окне «Область просмотра».",
                            "Fewer than five grid points in the beam, the width is approximate: narrow the angle range in the Viewport window.");
    note.removeAll(QString());
    setNote(note.join(QLatin1Char(' ')));
}

QStringList PolarWindow::headers() const
{
    return {QStringLiteral("Curve"), QStringLiteral("Angle, deg"), QStringLiteral("|F|"), QStringLiteral("Level, dB")};
}

QStringList PolarWindow::cells(const RoundCurve &curve, int i, int digits) const
{
    for (const PolarPattern &f : m_chart->patterns()) {
        if (f.id != curve.id)
            continue;
        // Последняя точка замкнутой кривой — повтор первой.
        const double v = f.value[size_t(i) < f.value.size() ? size_t(i) : 0];
        return {numberText(curve.param[size_t(i)], digits), numberText(v, digits), levelText(decibels(v), digits)};
    }
    return {};
}

void PolarWindow::showCursor(double re, double im)
{
    const double radius = std::hypot(re, im);
    if (radius > 1) {
        setCursorText(QStringLiteral("—"));
        return;
    }
    const double angle = m_chart->angleAt(RoundWidget::Complex(re, im));
    const double value = m_chart->valueOf(radius);
    setCursorText(tmci18n::tr("Угол", "Angle") + QStringLiteral(" = ") + QString::number(angle, 'f', 1) + QStringLiteral("°;  |F| = ")
                  + numberText(value, 4) + QStringLiteral(";  ") + levelText(decibels(value), 4) + tmci18n::tr(" дБ", " dB"));
}
