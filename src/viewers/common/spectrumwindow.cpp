// Окно «Спектр сигнала» — описание в spectrumwindow.h.
/// @file spectrumwindow.cpp
/// @brief Построение графика, таблицы и замечания окна спектра.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `spectrumwindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#spectrum
#include "spectrumwindow.h"
#include "numberinput.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTimer>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"

using tmcspec::Values;

namespace {

/// Доля от максимума, до которой спектр показывается при автоматическом выборе верхней частоты.
constexpr double kVisible = 0.01;

/// Глубина графика в децибелах: провалы глубже не растягивают ось.
constexpr double kDepthDb = 100;

/// Точек графика на одну линию спектра 1/T.
constexpr int kOversample = 8;

/// Наибольшее число частот.
constexpr int kMostPoints = 1 << 17;

/// @brief Переводит отношение амплитуд в децибелы.
/// @param[in] v  отношение
/// @return Децибелы; NaN — величина не определена.
double decibels(double v)
{
    return 20 * std::log10(v);
}

} // namespace

SpectrumWindow::SpectrumWindow(const Source &source, const std::function<size_t()> &stamp, const Interval &interval,
                               const SpectrumSettings &settings, const std::function<void(const SpectrumSettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Signal spectrum"), parent), m_source(source), m_interval(interval), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("spectrumWindow"));
    plot()->setSmallestSpanY(1e-9);
    const auto choice = [this](const char *name, const QStringList &items, int index) {
        QComboBox *b = new QComboBox(this);
        b->setObjectName(QLatin1String(name));
        b->addItems(items);
        b->setCurrentIndex(std::clamp(index, 0, int(items.size()) - 1));
        return b;
    };
    const auto spin = [this](const char *name, double lo, double hi, int decimals, const QString &atZero) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(decimals);
        b->setRange(lo, hi);
        b->setSpecialValueText(atZero);
        b->setMaximumWidth(130);             // иначе ширина берётся по наибольшему числу
        b->setKeyboardTracking(false);   // недописанное число не пересчитывается
        return b;
    };
    m_view = choice("view", {tmci18n::tr("Амплитуда", "Amplitude"), tmci18n::tr("Амплитуда, дБ", "Amplitude, dB"),
                             tmci18n::tr("Отношение спектров, дБ", "Spectrum ratio, dB"),
                             tmci18n::tr("Фаза от частоты, град", "Phase against frequency, deg")}, settings.view);
    m_referenceLabel = new QLabel(QStringLiteral("Divide by:"), this);
    m_reference = choice("reference", {}, 0);
    m_taper = choice("taper", {tmci18n::tr("Без окна", "No window"), tmci18n::tr("Окно Ханна", "Hann window"),
                               tmci18n::tr("Окно Блэкмана", "Blackman window")}, settings.taper);
    m_taper->setToolTip(QStringLiteral("A window suppresses the side lobes of a signal cut while it is still running and widens the line; "
                                       "a pulse that has died out does not need it"));
    m_levelLabel = new QLabel(this);
    m_level = spin("level", -120, -0.1, 1, QString());
    controls()->addWidget(m_view);
    controls()->addWidget(m_referenceLabel);
    controls()->addWidget(m_reference, 1);
    controls()->addWidget(m_taper);
    controls()->addWidget(m_levelLabel);
    controls()->addWidget(m_level);
    controls()->addStretch(1);

    QHBoxLayout *part = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_from = spin("from", 0, 1e9, 4, tmci18n::tr("начало", "start"));
    m_to = spin("to", 0, 1e9, 4, tmci18n::tr("конец", "end"));
    m_limit = spin("limit", 0, 1e6, 4, tmci18n::tr("авто", "auto"));
    QPushButton *markers = new QPushButton(QStringLiteral("Between markers 1 and 2"), this);
    markers->setObjectName(QStringLiteral("betweenMarkers"));
    markers->setAutoDefault(false);
    markers->setToolTip(QStringLiteral("Markers are placed on the main graph: Ctrl + click on a curve"));
    part->addWidget(new QLabel(QStringLiteral("Part of the signal, ns: from"), this));
    part->addWidget(m_from);
    part->addWidget(new QLabel(QStringLiteral("to"), this));
    part->addWidget(m_to);
    part->addWidget(markers);
    part->addWidget(new QLabel(QStringLiteral("Up to f, GHz:"), this));
    part->addWidget(m_limit);
    part->addStretch(1);
    m_table = addTable(4);

    reload();
    connect(m_view, &QComboBox::currentIndexChanged, this, &SpectrumWindow::settingsChanged);
    connect(m_taper, &QComboBox::currentIndexChanged, this, &SpectrumWindow::settingsChanged);
    connect(m_level, &QDoubleSpinBox::valueChanged, this, &SpectrumWindow::settingsChanged);
    connect(m_reference, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    for (QDoubleSpinBox *b : {m_from, m_to, m_limit})
        connect(b, &QDoubleSpinBox::valueChanged, this, [this]() { rebuild(false); });
    connect(markers, &QPushButton::clicked, this, &SpectrumWindow::takeMarkers);
    follow(stamp, [this]() { refreshLater(); });
}

void SpectrumWindow::refreshLater()
{
    if (m_pending)
        return;
    m_pending = true;
    // Спектр очень длинного сигнала считается заметное время: между обновлениями окно должно отвечать.
    QTimer::singleShot(int(std::min<qint64>(4 * m_spent, 10000)), this, [this]() {
        m_pending = false;
        reload();
    });
}

void SpectrumWindow::settingsChanged()
{
    const bool same = m_settings.view == m_view->currentIndex();
    if (same)
        (m_settings.view == SPECTRUM_VIEW_RATIO ? m_settings.threshold : m_settings.level) = m_level->value();
    m_settings.view = m_view->currentIndex();
    m_settings.taper = m_taper->currentIndex();
    rebuild(same);
    if (m_save)
        m_save(m_settings);
}

void SpectrumWindow::takeMarkers()
{
    const std::pair<double, double> t = m_interval();
    if (!(t.first < t.second)) {
        setNote(tmci18n::tr("Поставьте на графике маркеры 1 и 2: Ctrl + щелчок по кривой.",
                            "Place markers 1 and 2 on the graph: Ctrl + click on a curve."));
        return;
    }
    {
        const QSignalBlocker quietFrom(m_from), quietTo(m_to);
        m_from->setValue(t.first * 1e9);
        m_to->setValue(t.second * 1e9);
    }
    rebuild(false);
}

void SpectrumWindow::reload()
{
    m_curves = m_source();
    {
        const QSignalBlocker quiet(m_reference);
        const QVariant chosen = m_reference->currentData();
        m_reference->clear();
        for (const SignalCurve &c : m_curves)
            m_reference->addItem(c.name, c.id);
        m_reference->setCurrentIndex(m_curves.empty() ? -1 : std::max(0, m_reference->findData(chosen)));
    }
    rebuild(true);
}

void SpectrumWindow::showControls()
{
    const bool ratio = m_settings.view == SPECTRUM_VIEW_RATIO;
    m_referenceLabel->setVisible(ratio);
    m_reference->setVisible(ratio);
    m_levelLabel->setText(ratio ? tmci18n::tr("Порог, дБ:", "Threshold, dB:") : tmci18n::tr("Уровень полосы, дБ:", "Band level, dB:"));
    const QSignalBlocker quiet(m_level);
    m_level->setValue(ratio ? m_settings.threshold : m_settings.level);
}

void SpectrumWindow::rebuild(bool keepZoom)
{
    QElapsedTimer clock;
    clock.start();
    m_settings.view = m_view->currentIndex();
    showControls();
    const tmcspec::Taper taper = tmcspec::Taper(m_taper->currentIndex());
    // Края участка — с запасом на округление поля ввода.
    const double from = m_from->value() > 0 ? m_from->value() * 1e-9 - 1e-13 : -INFINITY;
    const double to = m_to->value() > 0 ? m_to->value() * 1e-9 + 1e-13 : INFINITY;
    std::vector<tmcspec::Part> parts;
    double longest = 0, limit = 0;
    bool resampled = false;
    for (const SignalCurve &c : m_curves) {
        parts.push_back(tmcspec::cut(c.t, c.u, from, to));
        longest = std::max(longest, parts.back().duration());
        resampled = resampled || parts.back().resampled;
        if (m_limit->value() <= 0)
            limit = std::max(limit, 1.2 * tmcspec::usefulLimit(parts.back(), kVisible));
    }
    if (m_limit->value() > 0)
        limit = m_limit->value() * 1e9;
    if (!(longest > 0) || !(limit > 0)) {
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(longest > 0 ? tmci18n::tr("Сигнал на этом участке равен нулю.", "The signal is zero on this part.")
                            : tmci18n::tr("На этом участке нет отсчётов сигнала.", "There are no signal samples on this part."));
        return;
    }

    const int count = int(std::clamp(std::ceil(limit * longest * kOversample), 64.0, double(kMostPoints - 1))) + 1;
    const double df = limit / (count - 1);
    Values freq;
    for (int k = 0; k < count; ++k)
        freq.push_back(k * df * 1e-9);
    std::vector<Values> amplitude, phases;
    const bool phase = m_settings.view == SPECTRUM_VIEW_PHASE;
    // Преобразование отсчитывает фазу от начала участка; здесь она приведена к t = 0.
    const auto degrees = [](const std::complex<double> &v, double f, double start) {
        return std::arg(v * std::polar(1.0, -2 * 3.14159265358979323846 * std::fmod(f * start, 1.0))) * 180 / 3.14159265358979323846;
    };
    double most = 0;
    for (size_t k = 0; k < parts.size(); ++k) {
        Values a, p;
        // Выше половины частоты отсчётов спектра нет: там повторяется его нижняя часть.
        const double edge = parts[k].dt > 0 ? 0.5 / parts[k].dt : 0;
        int i = 0;
        for (const std::complex<double> &v : tmcspec::transform(parts[k], taper, 0, df, count)) {
            if (phase)
                p.push_back(degrees(v, df * i, parts[k].start));
            a.push_back(df * i++ <= edge ? std::abs(v) : qQNaN());
            if (a.back() > most)
                most = a.back();
        }
        amplitude.push_back(a);
        phases.push_back(p);
    }

    QList<PlotSeries> series;
    QStringList head;
    QList<QStringList> rows;
    QString note = tmci18n::tr("Участок %1 нс, разрешение по частоте 1/T = %2 МГц.", "The part is %1 ns long, frequency resolution 1/T = %2 MHz.")
                       .arg(numberText(longest * 1e9, 5), numberText(1e-6 / longest, 4));
    const int r = m_reference->currentIndex();
    const bool ratio = m_settings.view == SPECTRUM_VIEW_RATIO;
    if (ratio) {
        head = QStringList{tmci18n::tr("Отношение", "Ratio"), tmci18n::tr("f, ГГц", "f, GHz"), tmci18n::tr("Модуль", "Modulus"), tmci18n::tr("дБ", "dB")};
        const tmcspec::Peak top = tmcspec::highest(amplitude[size_t(r)], 0, df, -3);
        for (size_t k = 0; k < parts.size(); ++k) {
            if (int(k) == r || amplitude[k].empty() || amplitude[size_t(r)].empty())
                continue;
            PlotSeries s;
            s.name = m_curves[k].name + QStringLiteral(" / ") + m_curves[size_t(r)].name;
            s.color = m_curves[k].color;
            s.x = freq;
            s.y = tmcspec::ratio(amplitude[k], amplitude[size_t(r)], std::pow(10.0, m_settings.threshold / 20));
            for (double &v : s.y)
                v = std::max(decibels(v), -kDepthDb);   // NaN остаётся разрывом
            QStringList row{s.name};
            if (std::isfinite(top.freq)) {
                const auto at = [&](size_t n) { return std::abs(tmcspec::transform(parts[n], taper, top.freq, df, 1).at(0)); };
                const double q = at(k) / at(size_t(r));
                row << numberText(top.freq * 1e-9, 6) << numberText(q, 5) << numberText(decibels(q), 5);
            }
            series << s;
            rows << row;
        }
        note += parts.size() < 2
                    ? tmci18n::tr(" Для сравнения нужны две кривые.", " Two curves are needed for a comparison.")
                    : tmci18n::tr(" Отношение показано там, где спектр «%1» выше порога; в таблице — на частоте его максимума.",
                                  " The ratio is shown where the spectrum of \"%1\" is above the threshold; the table gives it at the maximum of that spectrum.")
                          .arg(m_curves[size_t(r)].name);
    } else {
        head = QStringList{tmci18n::tr("Кривая", "Curve"), tmci18n::tr("f максимума, ГГц", "f of maximum, GHz"), tmci18n::tr("Амплитуда", "Amplitude"),
                           tmci18n::tr("дБ", "dB"), tmci18n::tr("Полоса от, ГГц", "Band from, GHz"), tmci18n::tr("до, ГГц", "to, GHz"),
                           tmci18n::tr("ширина, МГц", "width, MHz")};
        if (phase)
            head << tmci18n::tr("Фаза на f максимума, град", "Phase at f of maximum, deg");
        for (size_t k = 0; k < parts.size(); ++k) {
            PlotSeries s;
            s.name = m_curves[k].name;
            s.color = m_curves[k].color;
            s.y = amplitude[k];
            if (!s.y.empty())
                s.x = freq;
            if (m_settings.view == SPECTRUM_VIEW_DB)
                for (double &v : s.y)
                    v = std::max(decibels(v), decibels(most) - kDepthDb);
            const tmcspec::Peak top = tmcspec::highest(amplitude[k], 0, df, m_settings.level);
            if (phase) {
                // Там, где амплитуды почти нет, фаза случайна.
                s.y = phases[k];
                s.jump = 180;
                for (size_t i = 0; i < s.y.size(); ++i)
                    if (!(amplitude[k][i] > 0.01 * top.value))
                        s.y[i] = qQNaN();
            }
            series << s;
            rows << QStringList{s.name, numberText(top.freq * 1e-9, 6), numberText(top.value, 5), numberText(decibels(top.value), 5),
                                numberText(top.low * 1e-9, 6), numberText(top.high * 1e-9, 6), numberText((top.high - top.low) * 1e-6, 5)};
            if (phase)
                rows.back() << (std::isfinite(top.freq) ? numberText(degrees(tmcspec::transform(parts[k], taper, top.freq, df, 1).at(0), top.freq, parts[k].start), 5) : QString());
        }
        if (phase)
            note += tmci18n::tr(" Фаза отсчитана от t = 0: у cos(2πft) она равна 0. Показана там, где амплитуда больше 1 % наибольшей.",
                                " The phase is counted from t = 0: it is 0 for cos(2πft). It is shown where the amplitude exceeds 1 % of the peak.");
        else
            note += tmci18n::tr(" Установившаяся синусоида показана своей амплитудой; у импульса высота зависит от длины участка.",
                            " A steady sine wave is shown with its amplitude; the height of a pulse depends on the length of the part.");
    }
    if (resampled)
        note += tmci18n::tr(" Шаг отсчётов непостоянен: значения взяты интерполяцией.", " The sampling step is not constant: the values are interpolated.");
    plot()->setAxisNames(tmci18n::tr("Частота, ГГц", "Frequency, GHz"), m_view->currentText());
    plot()->setSeries(series, keepZoom);
    fillTable(m_table, head, rows);
    setNote(note);
    m_spent = clock.elapsed();
}
