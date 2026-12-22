// Окна «Спектрограмма» и «Резонансы по звону» — описание в spectrogramwindow.h.
/// @file spectrogramwindow.cpp
/// @brief Картина «время — частота», шкала цвета и таблица резонансов.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `spectrogramwindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#spectrum
#include "spectrogramwindow.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "chartsettings.h"
#include "i18n/tmci18n.h"
#include "theme.h"

namespace {

/// Доля от максимума, до которой спектр показывается при автоматическом выборе верхней частоты.
constexpr double kVisible = 0.01;

/// Частот в кадре спектрограммы: столько строк у картины.
constexpr int kBins = 256;

/// Наибольшее число кадров: столько столбцов у картины.
constexpr int kFrames = 1500;

/// @brief Переводит амплитуду в децибелы.
/// @param[in] v  амплитуда
/// @return Децибелы относительно единицы.
double decibels(double v)
{
    return 20 * std::log10(v);
}

/// @brief Поле числа с особым текстом у нуля.
/// @param[in] parent    окно
/// @param[in] name      имя объекта
/// @param[in] lo        наименьшее
/// @param[in] hi        наибольшее
/// @param[in] decimals  знаков после запятой
/// @param[in] atZero    текст у нуля; пусто — число
/// @return Поле.
QDoubleSpinBox *spinBox(QWidget *parent, const char *name, double lo, double hi, int decimals, const QString &atZero)
{
    QDoubleSpinBox *b = new QDoubleSpinBox(parent);
    b->setObjectName(QLatin1String(name));
    b->setDecimals(decimals);
    b->setRange(lo, hi);
    b->setSpecialValueText(atZero);
    b->setMaximumWidth(130);
    b->setKeyboardTracking(false);   // недописанное число не пересчитывается
    return b;
}

/// @brief Выбор окна кадра.
/// @param[in] parent  окно
/// @param[in] index   выбранное (`tmcspec::Taper`)
/// @return Список.
QComboBox *taperBox(QWidget *parent, int index)
{
    QComboBox *b = new QComboBox(parent);
    b->setObjectName(QStringLiteral("taper"));
    b->addItems({tmci18n::tr("Без окна", "No window"), tmci18n::tr("Окно Ханна", "Hann window"),
                 tmci18n::tr("Окно Блэкмана", "Blackman window")});
    b->setCurrentIndex(std::clamp(index, 0, 2));
    return b;
}

/// @brief Заполняет список сигналов, сохраняя выбор.
/// @param[in,out] box     список
/// @param[in]     curves  сигналы
void fillCurves(QComboBox *box, const std::vector<SignalCurve> &curves)
{
    const QSignalBlocker quiet(box);
    const QVariant chosen = box->currentData();
    box->clear();
    for (const SignalCurve &c : curves)
        box->addItem(c.name, c.id);
    box->setCurrentIndex(curves.empty() ? -1 : std::max(0, box->findData(chosen)));
}

/// @brief Края участка из полей ввода: 0 — без ограничения; с запасом на округление поля.
/// @param[in] from  поле начала, нс
/// @param[in] to    поле конца, нс
/// @return Начало и конец, с.
std::pair<double, double> partEdges(const QDoubleSpinBox *from, const QDoubleSpinBox *to)
{
    return {from->value() > 0 ? from->value() * 1e-9 - 1e-13 : -INFINITY, to->value() > 0 ? to->value() * 1e-9 + 1e-13 : INFINITY};
}

/// @brief Ставит участок между маркерами 1 и 2.
/// @param[in] interval  маркеры
/// @param[in] from      поле начала
/// @param[in] to        поле конца
/// @return false — маркеров нет.
bool takeMarkers(const SpectrumWindow::Interval &interval, QDoubleSpinBox *from, QDoubleSpinBox *to)
{
    const std::pair<double, double> t = interval();
    if (!(t.first < t.second))
        return false;
    const QSignalBlocker quietFrom(from), quietTo(to);
    from->setValue(t.first * 1e9);
    to->setValue(t.second * 1e9);
    return true;
}

/// @brief Строка «Участок сигнала, нс: от … до … [Между маркерами] До f, ГГц: …».
/// @param[in] parent   окно
/// @param[in] layout   куда добавить
/// @param[in] from     поле начала
/// @param[in] to       поле конца
/// @param[in] limit    поле верхней частоты
/// @return Кнопка «Между маркерами 1 и 2».
QPushButton *partRow(QWidget *parent, QHBoxLayout *layout, QDoubleSpinBox *from, QDoubleSpinBox *to, QDoubleSpinBox *limit)
{
    QPushButton *markers = new QPushButton(QStringLiteral("Between markers 1 and 2"), parent);
    markers->setObjectName(QStringLiteral("betweenMarkers"));
    markers->setAutoDefault(false);
    markers->setToolTip(QStringLiteral("Markers are placed on the main graph: Ctrl + click on a curve"));
    layout->addWidget(new QLabel(QStringLiteral("Part of the signal, ns: from"), parent));
    layout->addWidget(from);
    layout->addWidget(new QLabel(QStringLiteral("to"), parent));
    layout->addWidget(to);
    layout->addWidget(markers);
    layout->addWidget(new QLabel(QStringLiteral("Up to f, GHz:"), parent));
    layout->addWidget(limit);
    layout->addStretch(1);
    return markers;
}

/// @brief Верхняя частота: из поля или по спектру участка, не выше половины частоты отсчётов.
/// @param[in] p      участок
/// @param[in] limit  поле, ГГц; 0 — по спектру
/// @return Частота, Гц; 0 — участок пуст или равен нулю.
double upperFrequency(const tmcspec::Part &p, const QDoubleSpinBox *limit)
{
    if (!(p.dt > 0))
        return 0;
    const double f = limit->value() > 0 ? limit->value() * 1e9 : 1.2 * tmcspec::usefulLimit(p, kVisible);
    return std::min(f, 0.5 / p.dt);
}

} // namespace

QRgb levelColor(double x)
{
    static const QColor stops[] = {QColor(0x00, 0x00, 0x04), QColor(0x42, 0x0a, 0x68), QColor(0x93, 0x26, 0x67),
                                   QColor(0xdd, 0x51, 0x3a), QColor(0xfc, 0xa5, 0x0a), QColor(0xfc, 0xff, 0xa4)};
    constexpr int last = int(sizeof(stops) / sizeof(stops[0])) - 1;
    x = std::clamp(x, 0.0, 1.0) * last;
    const int i = std::min(int(x), last - 1);
    const double w = x - i;
    const QColor &a = stops[i], &b = stops[i + 1];
    return qRgb(int(a.red() + w * (b.red() - a.red())), int(a.green() + w * (b.green() - a.green())),
                int(a.blue() + w * (b.blue() - a.blue())));
}

// --- картина ---

SpectrogramWidget::SpectrogramWidget(QWidget *parent)
    : MapWidget(parent)
{
    setObjectName(QStringLiteral("spectrogram"));
    setMinimumSize(360, 220);
    setSmooth(true);    // между кадрами — плавный переход, а не ступени
}

void SpectrogramWidget::setData(const tmcspec::Spectrogram &s, double depth)
{
    m_data = s;
    tmcsens::Grid g;
    double most = 0;
    if (s.frames > 0 && s.bins > 0) {
        g.nx = s.frames;
        g.ny = s.bins;
        g.x0 = s.t0 * 1e9;
        g.dx = s.hop * 1e9;
        g.dy = s.df * 1e-9;
        g.v.reserve(size_t(g.nx) * size_t(g.ny));
        for (int k = 0; k < s.bins; ++k)
            for (int i = 0; i < s.frames; ++i) {
                const double v = s.at(i, k);
                most = v > most ? v : most;
                g.v.push_back(float(decibels(v)));
            }
    }
    setAxisNames(tmci18n::tr("Время, нс", "Time, ns"), tmci18n::tr("Частота, ГГц", "Frequency, GHz"), tmci18n::tr("дБ", "dB"));
    MapWidget::setData(most > 0 ? g : tmcsens::Grid(), Scale::Levels, depth > 0 ? depth : 60, most > 0 ? decibels(most) : qQNaN());
}

// --- окно спектрограммы ---

SpectrogramWindow::SpectrogramWindow(const SpectrumWindow::Source &source, const std::function<size_t()> &stamp,
                                     const SpectrumWindow::Interval &interval, const SpectrogramSettings &settings,
                                     const std::function<void(const SpectrogramSettings &)> &save, QWidget *parent)
    : QDialog(parent), m_source(source), m_interval(interval), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("spectrogramWindow"));
    setWindowTitle(tmci18n::tr("Спектрограмма", "Spectrogram"));
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
    setAttribute(Qt::WA_DeleteOnClose);
    resize(900, 600);

    QVBoxLayout *all = new QVBoxLayout(this);
    QHBoxLayout *top = new QHBoxLayout;
    m_curve = new QComboBox(this);
    m_curve->setObjectName(QStringLiteral("curve"));
    m_taper = taperBox(this, settings.taper);
    m_taper->setToolTip(tmci18n::tr("Окно кадра: без окна линия уже, но у неё сильные боковые лепестки",
                                    "Frame window: without one the line is narrower but has strong side lobes"));
    m_frame = spinBox(this, "frame", 0, 1e6, 4, tmci18n::tr("авто", "auto"));
    m_frame->setToolTip(tmci18n::tr("Длинный кадр — точнее частота, короткий — точнее время",
                                    "A long frame gives a sharper frequency, a short one a sharper time"));
    m_overlap = spinBox(this, "overlap", 0, 95, 0, QString());
    m_overlap->setValue(std::clamp(settings.overlap, 0.0, 95.0));
    m_depth = spinBox(this, "depth", 10, 150, 0, QString());
    m_depth->setValue(std::clamp(settings.depth, 10.0, 150.0));
    top->addWidget(new QLabel(tmci18n::tr("Сигнал:", "Signal:"), this));
    top->addWidget(m_curve, 1);
    top->addWidget(m_taper);
    top->addWidget(new QLabel(tmci18n::tr("Кадр, нс:", "Frame, ns:"), this));
    top->addWidget(m_frame);
    top->addWidget(new QLabel(tmci18n::tr("Перекрытие, %:", "Overlap, %:"), this));
    top->addWidget(m_overlap);
    top->addWidget(new QLabel(tmci18n::tr("Диапазон, дБ:", "Range, dB:"), this));
    top->addWidget(m_depth);
    all->addLayout(top);

    QHBoxLayout *part = new QHBoxLayout;
    m_from = spinBox(this, "from", 0, 1e9, 4, tmci18n::tr("начало", "start"));
    m_to = spinBox(this, "to", 0, 1e9, 4, tmci18n::tr("конец", "end"));
    m_limit = spinBox(this, "limit", 0, 1e6, 4, tmci18n::tr("авто", "auto"));
    QPushButton *markers = partRow(this, part, m_from, m_to, m_limit);
    all->addLayout(part);

    m_picture = new SpectrogramWidget(this);
    all->addWidget(m_picture, 1);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("note"));
    m_note->setWordWrap(true);
    all->addWidget(m_note);

    QHBoxLayout *bottom = new QHBoxLayout;
    QLabel *cursor = new QLabel(this);
    cursor->setObjectName(QStringLiteral("cursor"));
    bottom->addWidget(cursor, 1);
    bottom->addWidget(chartSettingsButton(this, [this]() { return QList<std::pair<QString, ChartWidget *>>{{QString(), m_picture}}; }));
    QPushButton *file = new QPushButton(QStringLiteral("Save image..."), this);
    QPushButton *image = new QPushButton(QStringLiteral("Copy image"), this);
    file->setObjectName(QStringLiteral("saveImageButton"));
    file->setToolTip(QStringLiteral("PNG, JPG, BMP or vector SVG and PDF for papers"));
    QPushButton *data = new QPushButton(QStringLiteral("Copy data"), this);
    QPushButton *close = new QPushButton(QStringLiteral("Close"), this);
    image->setObjectName(QStringLiteral("copyImage"));
    data->setObjectName(QStringLiteral("copyData"));
    for (QPushButton *b : {file, image, data, close}) {
        b->setAutoDefault(false);
        bottom->addWidget(b);
    }
    all->addLayout(bottom);

    connect(m_picture, &SpectrogramWidget::cursorMoved, cursor, [cursor](double t, double f, double db) {
        cursor->setText(std::isnan(t) ? QString()
                                      : tmci18n::tr("t = %1 нс;  f = %2 ГГц;  %3 дБ", "t = %1 ns;  f = %2 GHz;  %3 dB")
                                            .arg(t, 0, 'g', 6).arg(f, 0, 'g', 6).arg(db, 0, 'f', 1));
    });
    connect(file, &QPushButton::clicked, this, [this]() { saveChart(m_picture); });
    connect(image, &QPushButton::clicked, this, [this]() { QApplication::clipboard()->setPixmap(m_picture->grab()); });
    connect(data, &QPushButton::clicked, this, [this]() { QApplication::clipboard()->setText(m_picture->dataAsText()); });
    connect(close, &QPushButton::clicked, this, &QWidget::close);
    connect(markers, &QPushButton::clicked, this, [this]() {
        if (takeMarkers(m_interval, m_from, m_to))
            rebuild();
        else
            m_note->setText(tmci18n::tr("Поставьте на графике маркеры 1 и 2: Ctrl + щелчок по кривой.",
                                        "Place markers 1 and 2 on the graph: Ctrl + click on a curve."));
    });
    connect(m_curve, &QComboBox::currentIndexChanged, this, &SpectrogramWindow::rebuild);
    connect(m_taper, &QComboBox::currentIndexChanged, this, &SpectrogramWindow::settingsChanged);
    for (QDoubleSpinBox *b : {m_overlap, m_depth})
        connect(b, &QDoubleSpinBox::valueChanged, this, &SpectrogramWindow::settingsChanged);
    for (QDoubleSpinBox *b : {m_frame, m_from, m_to, m_limit})
        connect(b, &QDoubleSpinBox::valueChanged, this, &SpectrogramWindow::rebuild);
    reload();
    followData(this, stamp, [this]() { reload(); });
}

QString SpectrogramWindow::note() const
{
    return m_note->text();
}

void SpectrogramWindow::settingsChanged()
{
    m_settings.taper = m_taper->currentIndex();
    m_settings.overlap = m_overlap->value();
    m_settings.depth = m_depth->value();
    if (m_save)
        m_save(m_settings);
    rebuild();
}

void SpectrogramWindow::reload()
{
    m_curves = m_source();
    fillCurves(m_curve, m_curves);
    rebuild();
}

void SpectrogramWindow::rebuild()
{
    const int c = m_curve->currentIndex();
    if (c < 0 || size_t(c) >= m_curves.size()) {
        m_picture->setData({}, m_depth->value());
        m_note->setText(tmci18n::tr("Кривых с данными пока нет.", "There are no curves with data yet."));
        return;
    }
    const std::pair<double, double> edges = partEdges(m_from, m_to);
    const tmcspec::Part part = tmcspec::cut(m_curves[size_t(c)].t, m_curves[size_t(c)].u, edges.first, edges.second);
    const double fMax = upperFrequency(part, m_limit);
    if (!(part.duration() > 0) || !(fMax > 0)) {
        m_picture->setData({}, m_depth->value());
        m_note->setText(part.duration() > 0 ? tmci18n::tr("Сигнал на этом участке равен нулю.", "The signal is zero on this part.")
                                            : tmci18n::tr("На этом участке нет отсчётов сигнала.", "There are no signal samples on this part."));
        return;
    }
    const double frame = m_frame->value() > 0 ? std::min(m_frame->value() * 1e-9, part.duration()) : tmcspec::autoFrame(part);
    const tmcspec::Spectrogram s = tmcspec::spectrogram(part, tmcspec::Taper(m_taper->currentIndex()), frame,
                                                        m_overlap->value() / 100.0, fMax, kBins, kFrames);
    m_picture->setData(s, m_depth->value());
    QString note = tmci18n::tr("Кадр %1 нс (линия шириной около 1/кадр = %2 МГц), шаг кадров %3 нс, кадров %4. Цвет — уровень в дБ "
                               "относительно единичной амплитуды, от наибольшего %5 дБ вниз на %6 дБ. Резонанс — горизонтальная "
                               "полоса, которая гаснет; дисперсия — наклонная кривая.",
                               "Frame %1 ns (line about 1/frame = %2 MHz wide), frame step %3 ns, %4 frames. The colour is the level "
                               "in dB relative to unit amplitude, from the highest %5 dB down by %6 dB. A resonance is a horizontal "
                               "band that fades; dispersion is a slanted curve.")
                       .arg(numberText(s.window * 1e9, 4), numberText(1e-6 / s.window, 4), numberText(s.hop * 1e9, 4))
                       .arg(s.frames)
                       .arg(numberText(m_picture->top(), 4), numberText(m_depth->value(), 3));
    if (part.resampled)
        note += tmci18n::tr(" Шаг отсчётов непостоянен: значения взяты интерполяцией.", " The sampling step is not constant: the values are interpolated.");
    m_note->setText(note);
}

// --- резонансы по «звону» ---

ResonanceWindow::ResonanceWindow(const SpectrumWindow::Source &source, const std::function<size_t()> &stamp,
                                 const SpectrumWindow::Interval &interval, const RingSettings &settings,
                                 const std::function<void(const RingSettings &)> &save, QWidget *parent)
    : CurveWindow(tmci18n::tr("Резонансы по звону", "Resonances from ringing"), parent), m_source(source), m_interval(interval), m_save(save)
{
    setObjectName(QStringLiteral("resonanceWindow"));
    plot()->setSmallestSpanY(1e-9);
    m_curve = new QComboBox(this);
    m_curve->setObjectName(QStringLiteral("curve"));
    m_floor = spinBox(this, "floor", -120, -3, 0, QString());
    m_floor->setValue(std::clamp(settings.floor, -120.0, -3.0));
    m_floor->setToolTip(tmci18n::tr("Пики спектра ниже этого уровня от наибольшего не рассматриваются",
                                    "Spectrum peaks below this level from the highest are not considered"));
    m_most = new QSpinBox(this);
    m_most->setObjectName(QStringLiteral("most"));
    m_most->setRange(1, 50);
    m_most->setValue(std::clamp(settings.most, 1, 50));
    m_most->setKeyboardTracking(false);
    controls()->addWidget(new QLabel(tmci18n::tr("Сигнал:", "Signal:"), this));
    controls()->addWidget(m_curve, 1);
    controls()->addWidget(new QLabel(tmci18n::tr("Порог, дБ:", "Threshold, dB:"), this));
    controls()->addWidget(m_floor);
    controls()->addWidget(new QLabel(tmci18n::tr("Не больше:", "At most:"), this));
    controls()->addWidget(m_most);
    controls()->addStretch(1);

    QHBoxLayout *part = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_from = spinBox(this, "from", 0, 1e9, 4, tmci18n::tr("после максимума", "after maximum"));
    m_from->setMaximumWidth(190);   // особый текст длиннее числа
    m_to = spinBox(this, "to", 0, 1e9, 4, tmci18n::tr("конец", "end"));
    m_limit = spinBox(this, "limit", 0, 1e6, 4, tmci18n::tr("авто", "auto"));
    QPushButton *markers = partRow(this, part, m_from, m_to, m_limit);
    m_table = addTable(4);

    const auto saveNow = [this]() {
        if (m_save)
            m_save(RingSettings{m_floor->value(), m_most->value()});
        rebuild();
    };
    connect(m_floor, &QDoubleSpinBox::valueChanged, this, saveNow);
    connect(m_most, &QSpinBox::valueChanged, this, saveNow);
    connect(m_curve, &QComboBox::currentIndexChanged, this, &ResonanceWindow::rebuild);
    for (QDoubleSpinBox *b : {m_from, m_to, m_limit})
        connect(b, &QDoubleSpinBox::valueChanged, this, &ResonanceWindow::rebuild);
    connect(markers, &QPushButton::clicked, this, [this]() {
        if (takeMarkers(m_interval, m_from, m_to))
            rebuild();
        else
            setNote(tmci18n::tr("Поставьте на графике маркеры 1 и 2: Ctrl + щелчок по кривой.",
                                "Place markers 1 and 2 on the graph: Ctrl + click on a curve."));
    });
    reload();
    follow(stamp, [this]() { reload(); });
}

void ResonanceWindow::reload()
{
    m_curves = m_source();
    fillCurves(m_curve, m_curves);
    rebuild();
}

void ResonanceWindow::rebuild()
{
    plot()->setAxisNames(tmci18n::tr("Частота, ГГц", "Frequency, GHz"), tmci18n::tr("Спектр участка, дБ", "Spectrum of the part, dB"));
    m_found.clear();
    const int c = m_curve->currentIndex();
    if (c < 0 || size_t(c) >= m_curves.size()) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(tmci18n::tr("Кривых с данными пока нет.", "There are no curves with data yet."));
        return;
    }
    const SignalCurve &curve = m_curves[size_t(c)];
    std::pair<double, double> edges = partEdges(m_from, m_to);
    const bool autoStart = m_from->value() <= 0;
    if (autoStart)
        edges.first = tmcspec::ringStart(curve.t, curve.u);
    const tmcspec::Part part = tmcspec::cut(curve.t, curve.u, edges.first, edges.second);
    const double fMax = upperFrequency(part, m_limit);
    if (!(part.duration() > 0) || !(fMax > 0)) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(part.duration() > 0 ? tmci18n::tr("Сигнал на этом участке равен нулю.", "The signal is zero on this part.")
                                    : tmci18n::tr("На этом участке нет отсчётов сигнала.", "There are no signal samples on this part."));
        return;
    }
    m_found = tmcspec::resonances(part, fMax, m_floor->value(), m_most->value());

    // Спектр участка тем же окном, что ищет пики.
    const double T = part.duration();
    const int count = int(std::clamp(std::ceil(fMax * T * 8), 64.0, double(1 << 17))) + 1;
    const double df = fMax / (count - 1);
    PlotSeries spec;
    spec.name = curve.name;
    spec.color = curve.color.isValid() ? curve.color : theme::accent();
    double most = 0;
    for (const std::complex<double> &v : tmcspec::transform(part, tmcspec::TAPER_BLACKMAN, 0, df, count))
        most = std::max(most, std::abs(v)), spec.y.push_back(std::abs(v));
    for (int k = 0; k < count; ++k) {
        spec.x.push_back(k * df * 1e-9);
        spec.y[size_t(k)] = std::max(decibels(spec.y[size_t(k)]), decibels(most) - 100);
    }
    PlotSeries marks;
    marks.name = tmci18n::tr("резонансы", "resonances");
    marks.color = theme::warn();
    marks.dots = true;   // отдельные точки: между ними NaN, чтобы не соединялись линией
    QList<QStringList> rows;
    int n = 0;
    for (const tmcspec::Resonance &r : m_found) {
        marks.x.push_back(r.freq * 1e-9);
        marks.y.push_back(decibels(r.level));
        marks.x.push_back(r.freq * 1e-9);
        marks.y.push_back(qQNaN());
        QString remark;
        if (r.steady)
            remark = tmci18n::tr("не затухает", "does not decay");
        else if (!std::isfinite(r.q) || r.decay <= 0)
            remark = tmci18n::tr("затухание не найдено", "no decay found");
        if (r.rough)
            remark += (remark.isEmpty() ? QString() : QStringLiteral("; "))
                      + tmci18n::tr("грубо: сосед близко, нужен участок не короче %1 нс", "rough: a neighbour is close, a part of at least %1 ns is needed")
                            .arg(numberText(r.needed * 1e9, 3));
        const bool decays = !r.steady && r.decay > 0 && std::isfinite(r.q);
        rows << QStringList{QString::number(++n), numberText(r.freq * 1e-9, 6),
                            r.steady ? QStringLiteral("∞") : decays ? numberText(r.q, 4) : QStringLiteral("—"),
                            decays ? numberText(r.decay * 1e-9, 4) : QStringLiteral("—"),
                            decays ? numberText(1e9 / r.decay, 4) : QStringLiteral("—"), numberText(decibels(r.level), 4),
                            numberText(r.fit, 3), remark};
    }
    plot()->setSeries({spec, marks});
    fillTable(m_table,
              {QStringLiteral("№"), tmci18n::tr("f, ГГц", "f, GHz"), QStringLiteral("Q"), tmci18n::tr("α, 1/нс", "α, 1/ns"),
               tmci18n::tr("1/α, нс", "1/α, ns"), tmci18n::tr("Уровень, дБ", "Level, dB"), tmci18n::tr("Подгонка R²", "Fit R²"),
               tmci18n::tr("Замечание", "Remark")},
              rows);
    QString note = tmci18n::tr("Участок %1…%2 нс%3. Частоты — пики спектра участка (окно Блэкмана) выше %4 дБ от наибольшего; "
                               "затухание — наклон логарифма амплитуды на частоте пика в скользящих кадрах: амплитуда спадает как "
                               "exp(−α·t), Q = π·f/α. R² близко к 1 — спад экспоненциальный.",
                               "Part %1…%2 ns%3. The frequencies are peaks of the spectrum of the part (Blackman window) above %4 dB "
                               "from the highest; the decay is the slope of the log amplitude at the peak frequency in sliding frames: "
                               "the amplitude falls as exp(−α·t), Q = π·f/α. R² close to 1 means an exponential decay.")
                       .arg(numberText(part.start * 1e9, 5), numberText((part.start + T) * 1e9, 5),
                            autoStart ? tmci18n::tr(" (от максимума сигнала; если импульс ещё не прошёл — задайте начало)",
                                                    " (from the signal maximum; if the pulse has not passed yet, set the start)")
                                      : QString(),
                            numberText(m_floor->value(), 3));
    if (m_found.empty())
        note += tmci18n::tr(" Резонансов не найдено.", " No resonances found.");
    setNote(note);
}
