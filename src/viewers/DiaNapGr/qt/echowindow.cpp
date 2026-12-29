// Окно «ЭПР объекта» — описание в echowindow.h.
/// @file echowindow.cpp
/// @brief Выбор файлов, полярная диаграмма и графики ЭПР, сводная таблица.
///
/// Часть модуля «Вьювер TMC_DN». Описание методов — в `echowindow.h`.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#echo
#include "echowindow.h"
#include "numberinput.h"

#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "curvewindow.h"
#include "i18n/tmci18n.h"
#include "lobetools.h"
#include "theme.h"

namespace {

/// Вид окна; числа хранятся в настройках.
enum View
{
    VIEW_POLAR = 0,       ///< Полярная диаграмма.
    VIEW_ANGLE = 1,       ///< График от угла.
    VIEW_FREQUENCY = 2    ///< График от частоты.
};

/// Радиус цели на диаграмме, доля внешней окружности.
constexpr double kShapeSize = 0.36;

/// @brief Округляет величину вверх для внешней окружности.
/// @param[in] value     наибольшее значение: дБ·м или метры
/// @param[in] decibels  true — децибелы
/// @return Децибелы — кратно 5; метры — 1, 1,5, 2, 3, 5 или 7, умноженное на степень десяти.
double roundRim(double value, bool decibels)
{
    if (decibels)
        return 5 * std::ceil(value / 5 - 1e-9);
    const double power = std::pow(10.0, std::floor(std::log10(value)));
    for (const double k : {1.0, 1.5, 2.0, 3.0, 5.0, 7.0})
        if (k * power >= value * (1 - 1e-9))
            return k * power;
    return 10 * power;
}

/// @brief Записывает угол.
/// @param[in] degrees  угол, градусы
/// @return Число не больше чем с двумя знаками после точки.
QString angleText(double degrees)
{
    return QString::number(std::round(degrees * 100) / 100 + 0.0);
}

/// @brief Число углов цели.
/// @param[in] t  цель
/// @return 0 — углов в именах файлов нет.
int angleCount(const EchoTarget &t)
{
    return int(std::count_if(t.angle.begin(), t.angle.end(), [](double a) { return !std::isnan(a); }));
}

} // namespace

QString EchoWindow::chooseFile(QWidget *parent, const QString &folder)
{
    return QFileDialog::getOpenFileName(parent, tmci18n::tr("Выберите любой файл .t расчёта ЭПР", "Choose any .t file of the RCS calculation"),
                                        folder, tmci18n::tr("Сигналы на входах (*.t)", "Port signals (*.t)"));
}

bool EchoWindow::addTo(EchoSeries &series, const QString &path, QWidget *parent)
{
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    EchoSeries::Result r = series.add(path);
    QGuiApplication::restoreOverrideCursor();
    if (r == EchoSeries::NeedsEmpty) {
        QMessageBox::information(parent, tmci18n::tr("ЭПР объекта", "Object RCS"),
            tmci18n::tr("Для ЭПР нужен расчёт той же области без объекта, его отражение вычитается. Рядом с файлом нет ни %1_ref.t, ни empty.t — "
               "укажите файл пустой сцены.",
               "RCS needs a calculation of the same domain without the object; its reflection is subtracted. There is neither %1_ref.t nor "
               "empty.t next to the file: choose the file of the empty scene.").arg(echoName(QFileInfo(path).completeBaseName()).target));
        const QString empty = QFileDialog::getOpenFileName(parent, tmci18n::tr("Файл пустой сцены", "Empty scene file"), QFileInfo(path).absolutePath(),
                                                           tmci18n::tr("Сигналы на входах (*.t)", "Port signals (*.t)"));
        if (empty.isEmpty())
            return false;
        r = series.add(path, empty);
    }
    if (r == EchoSeries::NotEcho)
        QMessageBox::warning(parent, tmci18n::tr("ЭПР объекта", "Object RCS"),
            tmci18n::tr("В файле нет сигналов входа, по которым считается ЭПР:\n%1", "The file has no port signals to calculate RCS from:\n%1")
                .arg(QDir::toNativeSeparators(path)));
    return r == EchoSeries::Added;
}

EchoWindow::EchoWindow(const EchoSeries &series, const EchoSettings &settings, const std::function<void(const EchoSettings &)> &save, QWidget *parent)
    : RoundWindow(tmci18n::tr("ЭПР объекта", "Object RCS"), new PolarWidget, QStringLiteral("—"), parent), m_series(series),
      m_settings(settings), m_save(save), m_chart(findChild<PolarWidget *>())
{
    setObjectName(QStringLiteral("echoWindow"));
    m_view = new QComboBox(this);
    m_view->setObjectName(QStringLiteral("view"));
    m_view->addItems({tmci18n::tr("Полярная диаграмма", "Polar chart"), tmci18n::tr("График от угла", "Plot versus angle"),
                      tmci18n::tr("График от частоты", "Plot versus frequency")});
    m_view->setCurrentIndex(std::clamp(settings.view, 0, 2));
    m_unit = new QComboBox(this);
    m_unit->setObjectName(QStringLiteral("unit"));
    m_unit->addItems({tmci18n::tr("дБ·м", "dB·m"), tmci18n::tr("метры", "metres")});
    m_unit->setCurrentIndex(settings.unit == 1 ? 1 : 0);
    m_rangeBox = new QWidget(this);
    QHBoxLayout *range = new QHBoxLayout(m_rangeBox);
    range->setContentsMargins(0, 0, 0, 0);
    m_range = new tmcui::NumberBox(m_rangeBox);
    m_range->setObjectName(QStringLiteral("range"));
    m_range->setDecimals(0);
    m_range->setRange(10, 200);
    m_range->setSingleStep(10);
    m_range->setValue(settings.range);
    range->addWidget(new QLabel(QStringLiteral("Centre, dB below:"), m_rangeBox));
    range->addWidget(m_range);
    QPushButton *add = new QPushButton(tmci18n::tr("Добавить цель…", "Add target…"), this);
    QPushButton *empty = new QPushButton(tmci18n::tr("Пустая сцена…", "Empty scene…"), this);
    add->setObjectName(QStringLiteral("addTarget"));
    empty->setObjectName(QStringLiteral("chooseEmpty"));
    add->setToolTip(tmci18n::tr("Другой объект на том же графике: любой файл .t его расчёта", "Another object on the same chart: any .t file of its calculation"));
    empty->setToolTip(tmci18n::tr("Файл расчёта без объекта для последней добавленной цели", "The calculation without the object for the last added target"));
    for (QPushButton *b : {add, empty})
        b->setAutoDefault(false);
    controls()->addWidget(m_view);
    controls()->addWidget(m_unit);
    controls()->addWidget(m_rangeBox);
    m_shapeBox = new QWidget(this);
    QHBoxLayout *shapes = new QHBoxLayout(m_shapeBox);
    shapes->setContentsMargins(0, 0, 0, 0);
    m_shape = new QComboBox(m_shapeBox);
    m_shape->setObjectName(QStringLiteral("geometry"));
    shapes->addWidget(new QLabel(tmci18n::tr("Геометрия:", "Geometry:"), m_shapeBox));
    shapes->addWidget(m_shape);
    controls()->addWidget(m_shapeBox);
    controls()->addStretch(1);
    controls()->addWidget(add);
    controls()->addWidget(empty);

    m_bandRow = addControlsRow();
    m_from = new tmcui::NumberBox(m_bandRow);
    m_to = new tmcui::NumberBox(m_bandRow);
    m_from->setObjectName(QStringLiteral("from"));
    m_to->setObjectName(QStringLiteral("to"));
    QHBoxLayout *band = static_cast<QHBoxLayout *>(m_bandRow->layout());
    band->addWidget(new QLabel(tmci18n::tr("Среднее по частотам, ГГц: от", "Mean over frequencies, GHz: from"), m_bandRow));
    band->addWidget(m_from);
    band->addWidget(new QLabel(tmci18n::tr("до", "to"), m_bandRow));
    band->addWidget(m_to);
    band->addStretch(1);
    for (QDoubleSpinBox *box : {m_from, m_to}) {
        box->setDecimals(4);
        box->setToolTip(tmci18n::tr("Одинаковые числа — ЭПР на одной частоте", "Equal numbers give RCS at a single frequency"));
    }

    m_angleRow = addControlsRow();
    m_angle = new QComboBox(m_angleRow);
    m_angle->setObjectName(QStringLiteral("angle"));
    QHBoxLayout *angle = static_cast<QHBoxLayout *>(m_angleRow->layout());
    angle->addWidget(new QLabel(tmci18n::tr("Угол, град:", "Angle, deg:"), m_angleRow));
    angle->addWidget(m_angle);
    angle->addStretch(1);

    m_plot = new PlotWidget(this);
    m_plot->setSmallestSpanY(1e-3);
    addPlot(m_plot);
    m_summary = createTable(3, this);
    m_summary->setObjectName(QStringLiteral("summary"));
    addTable(m_summary);
    setDocument([this]() {
        const EchoTarget &t = targets().constFirst();
        return QDir(t.folder).filePath(t.name + QStringLiteral("_rcs"));
    });

    resize(900, 940);   // сводная таблица видна целиком
    updateChoices();
    rebuild(false);
    connect(m_view, &QComboBox::currentIndexChanged, this, &EchoWindow::settingsChanged);
    connect(m_unit, &QComboBox::currentIndexChanged, this, &EchoWindow::settingsChanged);
    connect(m_range, &QDoubleSpinBox::valueChanged, this, &EchoWindow::settingsChanged);
    connect(m_shape, &QComboBox::currentIndexChanged, this, &EchoWindow::settingsChanged);
    connect(m_angle, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    for (QDoubleSpinBox *box : {m_from, m_to}) {
        connect(box, &QDoubleSpinBox::valueChanged, this, [this]() {
            m_bandChosen = true;
            rebuild(false);
        });
    }
    connect(add, &QPushButton::clicked, this, &EchoWindow::addTarget);
    connect(empty, &QPushButton::clicked, this, &EchoWindow::chooseEmpty);
    connect(m_chart, &RoundWidget::cursorMoved, this, &EchoWindow::showCursor);
    connect(m_plot, &PlotWidget::cursorMoved, this, [this](double x, double y) {
        setCursorText((m_view->currentIndex() == VIEW_ANGLE ? tmci18n::tr("Угол", "Angle") + QStringLiteral(" = %1°;  ") : QStringLiteral("f = %1 GHz;  ")).arg(x, 0, 'g', 5)
                      + tmci18n::tr("ЭПР", "RCS") + QStringLiteral(" = %1 ").arg(y, 0, 'g', 4) + unitText());
    });
    followData(this, [this]() { return m_series.stamp(); }, [this]() { reload(); });
}

double EchoWindow::shownValue(double sigma) const
{
    return m_unit->currentIndex() == 0 ? tmcecho::decibels(sigma) : sigma;
}

QString EchoWindow::valueText(double sigma, int digits) const
{
    return numberText(shownValue(sigma), digits);
}

QString EchoWindow::unitText() const
{
    return m_unit->currentIndex() == 0 ? tmci18n::tr("дБ·м", "dB·m") : tmci18n::tr("м", "m");
}

void EchoWindow::addTarget()
{
    const QString path = chooseFile(this, targets().constLast().folder);
    if (path.isEmpty() || !addTo(m_series, path, this))
        return;
    updateChoices();
    rebuild(false);
}

void EchoWindow::chooseEmpty()
{
    const EchoTarget t = targets().constLast();
    const QString path = QFileDialog::getOpenFileName(this, tmci18n::tr("Файл пустой сцены", "Empty scene file"), t.emptyFolder,
                                                      tmci18n::tr("Сигналы на входах (*.t)", "Port signals (*.t)"));
    if (path.isEmpty())
        return;
    if (!m_series.setEmpty(targets().size() - 1, path)) {
        QMessageBox::warning(this, windowTitle(), tmci18n::tr("В файле нет сигналов входа, по которым считается ЭПР:\n%1",
                                                     "The file has no port signals to calculate RCS from:\n%1").arg(QDir::toNativeSeparators(path)));
        return;
    }
    updateChoices();
    rebuild(false);
}

void EchoWindow::reload()
{
    m_series.refresh();
    updateChoices();
    rebuild(true);
}

const EchoShape *EchoWindow::shape() const
{
    const int index = m_shape->currentData().toInt();
    return m_shape->currentIndex() > 0 && index < m_shapes.size() ? &m_shapes[index].shape : nullptr;
}

void EchoWindow::updateShapes()
{
    QList<Shape> now;
    for (const EchoTarget &t : targets()) {
        // Пока направление поворота неизвестно, каждый новый угол может его дать; дальше задания не перечитываются.
        const QString key = QStringList{t.folder, t.name, t.emptyFolder, t.emptyFile}.join(QLatin1Char('|'));
        const QString full = key + QLatin1Char('|') + QString::number(t.angle.size());
        const auto old = std::find_if(m_shapes.begin(), m_shapes.end(), [&](const Shape &s) {
            return s.key == full || (s.shape.turnKnown && s.key.startsWith(key + QLatin1Char('|')));
        });
        now << (old != m_shapes.end() ? *old : Shape{full, readEchoShape(t)});
    }
    m_shapes = now;

    const QSignalBlocker quiet(m_shape);
    const QString chosen = m_shape->currentText();
    const bool started = m_shape->count() > 1;
    m_shape->clear();
    m_shape->addItem(tmci18n::tr("не показывать", "hide"), -1);
    for (int i = 0; i < m_shapes.size(); ++i)
        if (m_shapes[i].shape.valid())
            m_shape->addItem(targets()[i].name, i);
    const int same = started ? m_shape->findText(chosen) : -1;
    m_shape->setCurrentIndex(same >= 0 ? same : m_settings.geometry && m_shape->count() > 1 ? 1 : 0);
    m_shape->setEnabled(m_shape->count() > 1);
    m_shape->setToolTip(m_shape->isEnabled()
        ? tmci18n::tr("Цель в центре диаграммы. Кривая отложена в ту сторону, с которой волна падает на цель",
                      "The target at the centre of the chart. The curve is drawn on the side the wave comes from")
        : tmci18n::tr("Рядом с файлами .t и папкой выше нет задания .tpl с этой целью", "There is no .tpl task with this target next to the .t files or one folder up"));
}

void EchoWindow::updateChoices()
{
    updateShapes();
    int angles = 0;
    double low = 0, high = 0;   // расчётные частоты импульса
    QSet<double> freqs;
    QMap<double, int> all;   // углы всех целей
    for (const EchoTarget &t : targets()) {
        angles = std::max(angles, angleCount(t));
        low = low > 0 && t.low > 0 ? std::min(low, t.low) : std::max(low, t.low);
        high = std::max(high, t.high);
        for (const double f : t.freq)
            freqs.insert(f);
        for (const double a : t.angle)
            if (!std::isnan(a))
                all.insert(a, 0);
    }
    // Виды, для которых данных нет, недоступны; выбор пользователя при этом помнится в настройках.
    const bool byAngle = angles > 1, byFrequency = freqs.size() > 1 || !byAngle;
    const QSignalBlocker quietView(m_view), quietFrom(m_from), quietTo(m_to), quietAngle(m_angle);
    QStandardItemModel *items = static_cast<QStandardItemModel *>(m_view->model());
    items->item(VIEW_POLAR)->setEnabled(byAngle);
    items->item(VIEW_ANGLE)->setEnabled(byAngle);
    items->item(VIEW_FREQUENCY)->setEnabled(byFrequency);
    const int wanted = std::clamp(m_settings.view, 0, 2);
    m_view->setCurrentIndex(!byAngle ? int(VIEW_FREQUENCY) : wanted == VIEW_FREQUENCY && !byFrequency ? int(VIEW_POLAR) : wanted);

    if (!freqs.isEmpty()) {
        const auto [lo, hi] = std::minmax_element(freqs.begin(), freqs.end());
        const double from = *lo, to = *hi, step = freqs.size() > 1 ? (to - from) / double(freqs.size() - 1) : 0.1;
        const double chosenFrom = m_from->value(), chosenTo = m_to->value();
        for (QDoubleSpinBox *box : {m_from, m_to}) {
            box->setRange(from, to);
            box->setSingleStep(step);
        }
        // Число вне диапазона счётчик сам сдвигает к границе.
        m_from->setValue(m_bandChosen ? chosenFrom : low > 0 ? low : from);
        m_to->setValue(m_bandChosen ? chosenTo : high > 0 ? high : to);
    }

    const QVariant chosen = m_angle->currentData();
    m_angle->clear();
    m_angle->addItem(tmci18n::tr("среднее по углам", "mean over angles"), qQNaN());
    for (auto it = all.cbegin(); it != all.cend(); ++it)
        m_angle->addItem(angleText(it.key()), it.key());
    for (int i = 1; i < m_angle->count(); ++i)
        if (chosen.isValid() && m_angle->itemData(i).toDouble() == chosen.toDouble())
            m_angle->setCurrentIndex(i);
}

QList<EchoWindow::Curve> EchoWindow::curves(bool byAngle) const
{
    QList<Curve> out;
    QList<QColor> used;
    const double from = std::min(m_from->value(), m_to->value()), to = std::max(m_from->value(), m_to->value());
    const double chosen = m_angle->currentData().toDouble();
    for (const EchoTarget &t : targets()) {
        Curve c;
        c.name = t.name;
        c.color = used.isEmpty() ? theme::accent() : distinctColor(used);
        used << c.color;
        if (byAngle) {
            for (size_t i = 0; i < t.angle.size() && angleCount(t); ++i) {
                if (std::isnan(t.angle[i]))
                    continue;   // файл без угла среди повёрнутых
                c.x.push_back(t.angle[i]);
                // Половина шага счётчика: частота в нём округлена до 0,0001 ГГц.
                c.sigma.push_back(tmcecho::mean(t.freq, t.sigma[i], from - 5e-5, to + 5e-5));
            }
        } else {
            for (size_t k = 0; k < t.freq.size(); ++k) {
                tmcecho::Values one, at;
                for (size_t i = 0; i < t.angle.size(); ++i) {
                    if (!std::isnan(chosen) && !std::isnan(t.angle[i]) && t.angle[i] != chosen)
                        continue;
                    one.push_back(t.sigma[i][k]);
                    at.push_back(0);
                }
                c.x.push_back(t.freq[k]);
                c.sigma.push_back(tmcecho::mean(at, one, 0, 0));
            }
        }
        out << c;
    }
    return out;
}

void EchoWindow::rebuild(bool keepZoom)
{
    const int view = m_view->currentIndex();
    const bool byAngle = view != VIEW_FREQUENCY, decibels = m_unit->currentIndex() == 0;
    m_bandRow->setVisible(byAngle && m_from->minimum() < m_from->maximum());
    m_angleRow->setVisible(!byAngle && m_angle->count() > 2);
    m_rangeBox->setVisible(view == VIEW_POLAR && decibels);
    m_shapeBox->setVisible(view == VIEW_POLAR);
    showPlot(view != VIEW_POLAR);
    m_curves = curves(byAngle);

    double top = 0;
    for (const Curve &c : m_curves)
        for (const double v : c.sigma)
            top = std::max(top, std::isfinite(v) ? v : 0);
    if (view == VIEW_POLAR) {
        m_rim = roundRim(top > 0 ? shownValue(top) : 1, decibels);
        QList<PolarPattern> patterns;
        for (int k = 0; k < m_curves.size(); ++k) {
            const Curve &c = m_curves[k];
            PolarPattern f{k, c.name, c.color, c.x, {}};
            for (const double v : c.sigma)
                f.value.push_back(decibels ? std::pow(10.0, (shownValue(v) - m_rim) / 20) : v / m_rim);
            patterns << f;
        }
        m_chart->setRim(m_rim);
        m_chart->setScale(decibels, m_range->value());
        const EchoShape *s = shape();
        m_chart->setOrientation(s ? s->facing : 0, s && s->turn > 0);   // цель повернулась влево — волна приходит справа
        if (s)
            m_chart->setBackdrop([picture = *s](QPainter &p, const QPointF &centre, double radius, bool paper) {
                picture.paint(p, centre, kShapeSize * radius, paper);
            });
        else
            m_chart->setBackdrop({});
        m_chart->setPatterns(patterns);
        fillMarkers();
    } else {
        QList<PlotSeries> series;
        for (const Curve &c : m_curves) {
            PlotSeries s;
            s.name = c.name;
            s.color = c.color;
            s.x = c.x;
            for (const double v : c.sigma)
                s.y.push_back(std::isfinite(shownValue(v)) ? shownValue(v) : qQNaN());
            s.dots = c.x.size() < 40;
            series << s;
        }
        m_plot->setAxisNames(byAngle ? tmci18n::tr("Угол, град", "Angle, deg") : tmci18n::tr("Частота, ГГц", "Frequency, GHz"),
                             tmci18n::tr("Погонная ЭПР, ", "RCS per unit length, ") + unitText());
        m_plot->setSeries(series, keepZoom);
    }
    fillSummary(m_curves, byAngle);
    fillNote(byAngle);
}

void EchoWindow::fillSummary(const QList<Curve> &curves, bool byAngle)
{
    const QString unit = QStringLiteral(", ") + unitText();
    QStringList head = {tmci18n::tr("Цель", "Target"), tmci18n::tr("Наибольшая", "Maximum") + unit,
                        byAngle ? tmci18n::tr("Угол, град", "Angle, deg") : tmci18n::tr("Частота, ГГц", "Frequency, GHz")};
    if (byAngle)
        head << tmci18n::tr("Ширина по −3 дБ, град", "Width at −3 dB, deg");
    head << tmci18n::tr("Средняя", "Mean") + unit << tmci18n::tr("Наименьшая", "Minimum") + unit;
    QList<QStringList> rows;
    for (const Curve &c : curves) {
        QStringList row = {c.name};
        std::vector<double> x, amplitude;
        size_t most = 0, least = 0;
        tmcecho::Values sigma;
        for (size_t i = 0; i < c.x.size(); ++i) {
            if (!std::isfinite(c.sigma[i]))
                continue;
            x.push_back(c.x[i]);
            sigma.push_back(c.sigma[i]);
            amplitude.push_back(std::sqrt(c.sigma[i]));   // лепестки ищутся по амплитуде: 20 lg её — децибелы ЭПР
            most = sigma.back() > sigma[most] ? sigma.size() - 1 : most;
            least = sigma.back() < sigma[least] ? sigma.size() - 1 : least;
        }
        if (sigma.empty()) {
            rows << row;
            continue;
        }
        row << valueText(sigma[most], 4) << (byAngle ? angleText(x[most]) : numberText(x[most], 5));
        if (byAngle) {
            const tmclobe::Report r = tmclobe::analyse(x, amplitude);
            QString width = QStringLiteral("—");
            for (const tmclobe::Lobe &l : r.main)
                if (l.low - 1e-6 <= x[most] && x[most] <= l.high + 1e-6)   // у края диапазона видна только часть лепестка
                    width = (l.openLow || l.openHigh ? QStringLiteral("> ") : QString()) + angleText(l.high - l.low);
            row << width;
        }
        row << valueText(tmcecho::mean(x, sigma, x.front(), x.back()), 4) << valueText(sigma[least], 4);
        rows << row;
    }
    fillTable(m_summary, head, rows);
}

void EchoWindow::fillNote(bool byAngle)
{
    QStringList note, scenes;
    int unfinished = 0, unusable = 0, plain = 0;
    bool tone = false, any = false;
    for (const EchoTarget &t : targets()) {
        const QString scene = t.emptyName + QStringLiteral(".t");
        if (!scenes.contains(scene))
            scenes << scene;
        unfinished += t.unfinished;
        unusable += t.unusable;
        tone = tone || t.singleTone;
        any = any || !t.sigma.empty();
        plain += angleCount(t) == 0;
    }
    if (any)
        note << tmci18n::tr("Погонная (двумерная) ЭПР назад, к источнику. Вычтена пустая сцена: %1.",
                   "Backscattering RCS per unit length (two-dimensional). The empty scene is subtracted: %1.").arg(scenes.join(QStringLiteral(", ")));
    else
        note << tmci18n::tr("Готовых расчётов пока нет.", "There are no finished calculations yet.");
    const EchoShape *s = m_view->currentIndex() == VIEW_POLAR ? shape() : nullptr;
    if (s && any) {
        note << tmci18n::tr("Объект нарисован как в задании при угле 0; кривая — ЭПР с той стороны, откуда приходит волна.",
                   "The object is drawn as in the task at angle 0; the curve shows the RCS from the side the wave comes from.");
        for (int i = 0; i < m_shapes.size(); ++i) {
            const EchoShape &o = m_shapes[i].shape;
            if (o.valid() && o.turnKnown && s->turnKnown && (o.turn != s->turn || o.facing != s->facing))
                note << tmci18n::tr("Цель %1 повёрнута в задании иначе: к рисунку её кривая не относится.",
                           "The target %1 is rotated differently in its task: its curve does not match the picture.").arg(targets()[i].name);
        }
    } else if (byAngle && any) {
        note << tmci18n::tr("Угол — поворот объекта в задании.", "The angle is the rotation of the object in the task.");
    }
    if (byAngle && plain)
        note << tmci18n::tr("Целей без углов: %1 — они видны на графике от частоты.", "Targets without angles: %1; see the plot versus frequency.").arg(plain);
    if (tone)
        note << tmci18n::tr("Расчёт на одной частоте: если вход узкий и сбоку от него поглотитель, погрешность — несколько децибел.",
                   "Single-frequency calculation: with a narrow port and absorber beside it the error is several decibels.");
    if (unfinished)
        note << tmci18n::tr("Не показано файлов: %1 — запись не той же длины, что у пустой сцены (расчёт идёт или время другое).",
                   "Files not shown: %1; the record length differs from the empty scene (still running, or another time).").arg(unfinished);
    if (unusable)
        note << tmci18n::tr("Не подошло файлов: %1 — другой вход или нет пустой сцены на этой частоте.",
                   "Unsuitable files: %1; another port or no empty scene at this frequency.").arg(unusable);
    setNote(note.join(QLatin1Char(' ')));
}

void EchoWindow::settingsChanged()
{
    m_settings.view = m_view->currentIndex();
    m_settings.unit = m_unit->currentIndex();
    m_settings.range = m_range->value();
    if (m_shape->isEnabled())
        m_settings.geometry = m_shape->currentIndex() > 0;
    rebuild(false);
    if (m_save)
        m_save(m_settings);
}

void EchoWindow::showCursor(double re, double im)
{
    const double radius = std::hypot(re, im);
    if (radius > 1) {
        setCursorText(QStringLiteral("—"));
        return;
    }
    const double angle = m_chart->angleAt({re, im});
    const double value = m_unit->currentIndex() == 0 ? m_rim - (1 - radius) * m_range->value() : radius * m_rim;
    setCursorText(tmci18n::tr("Угол", "Angle") + QStringLiteral(" = ") + QString::number(angle, 'f', 1) + QStringLiteral("°;  ") + tmci18n::tr("ЭПР", "RCS")
                  + QStringLiteral(" = ") + numberText(value, 4) + QLatin1Char(' ') + unitText());
}

QStringList EchoWindow::headers() const
{
    return {tmci18n::tr("Цель", "Target"), tmci18n::tr("Угол, град", "Angle, deg"), tmci18n::tr("ЭПР, м", "RCS, m"), tmci18n::tr("ЭПР, дБ·м", "RCS, dB·m")};
}

QStringList EchoWindow::cells(const RoundCurve &curve, int i, int digits) const
{
    if (curve.id < 0 || curve.id >= m_curves.size() || m_curves[curve.id].sigma.empty())
        return {};
    // Последняя точка замкнутой кривой — повтор первой.
    const std::vector<double> &sigma = m_curves[curve.id].sigma;
    const double v = sigma[size_t(i) < sigma.size() ? size_t(i) : 0];
    return {numberText(curve.param[size_t(i)], digits), numberText(v, digits), numberText(tmcecho::decibels(v), digits)};
}
