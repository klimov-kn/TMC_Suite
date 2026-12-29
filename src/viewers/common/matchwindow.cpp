// Окно «Анализ согласования» — описание в matchwindow.h.
/// @file matchwindow.cpp
/// @brief Построение графиков и таблиц окна анализа согласования.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `matchwindow.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#match
#include "matchwindow.h"
#include "numberinput.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"
#include "phasetools.h"
#include "theme.h"

using tmcmatch::Complex;

namespace {

/// Нижний предел отражения с согласующей цепью, дБ: нуль на частоте согласования не растягивает ось.
constexpr double kFloorDb = -60;

/// Наименьший размах оси баланса, доля мощности: меньшие колебания — погрешность расчёта поля.
constexpr double kBalanceSpan = 0.02;

/// @brief Выбирает текст на языке интерфейса.
/// @param[in] ru  русский текст
/// @param[in] en  английский текст
/// @return Текст.
QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

/// @brief Переводит |S| в децибелы.
/// @param[in] s  элемент S
/// @return Децибелы; NaN — элемент не рассчитан.
double decibels(Complex s)
{
    if (!tmcphase::calculated(s.real(), s.imag()))
        return qQNaN();
    return 20 * std::log10(std::abs(s));
}

/// @brief Строит линию постоянного уровня во всю ширину графика.
/// @param[in] curve  кривая, к которой относится уровень
/// @param[in] level  уровень, дБ
/// @return Кривая из двух точек.
PlotSeries levelLine(const MatchCurve &curve, double level)
{
    const std::vector<double> &freq = curve.freq;
    PlotSeries s;
    s.name = numberText(level, 4) + text2(" дБ", " dB");
    s.color = distinctColor({curve.color});
    if (!freq.empty())
        s.x = {*std::min_element(freq.begin(), freq.end()), *std::max_element(freq.begin(), freq.end())};
    s.y = std::vector<double>(s.x.size(), level);
    return s;
}

} // namespace

MatchWindow::MatchWindow(const Source &source, const std::function<size_t()> &stamp, const MatchSettings &settings,
                         const std::function<void(const MatchSettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Matching analysis"), parent), m_source(source), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("matchWindow"));
    m_curve = new QComboBox(this);
    m_curve->setObjectName(QStringLiteral("curve"));
    m_view = new QComboBox(this);
    m_view->setObjectName(QStringLiteral("view"));
    m_view->addItems({text2("Резонансы и полоса", "Resonances and band"), text2("Re и Im S", "Re and Im S"),
                      text2("Сопротивление z(f)", "Impedance z(f)"), text2("Баланс мощности", "Power balance"),
                      text2("Согласующая цепь", "Matching network")});
    m_view->setCurrentIndex(std::clamp(settings.view, int(MATCH_VIEW_BAND), int(MATCH_VIEW_NETWORK)));
    const auto spin = [this](const char *name, double lo, double hi, int decimals, double value) {
        QDoubleSpinBox *b = new tmcui::NumberBox(this);
        b->setObjectName(QLatin1String(name));
        b->setDecimals(decimals);
        b->setRange(lo, hi);
        b->setValue(value);
        b->setKeyboardTracking(false);   // недописанное число не пересчитывается
        return b;
    };
    m_levelLabel = new QLabel(QStringLiteral("Level, dB:"), this);
    m_level = spin("level", -60, -0.1, 1, settings.levelReflection);
    m_xKernel = new QCheckBox(QStringLiteral("Calculated by PlanarRT_X"), this);
    m_xKernel->setObjectName(QStringLiteral("xKernel"));
    m_xKernel->setToolTip(QStringLiteral("PlanarRT_X writes the reflection of the field H: a metal wall gives +1. The box changes the sign, "
                                         "so that a short circuit is on the left as usual"));
    controls()->addWidget(m_curve, 1);
    controls()->addWidget(m_view);
    controls()->addWidget(m_levelLabel);
    controls()->addWidget(m_level);
    controls()->addWidget(m_marks = createLevelMarksBox(settings.marks, this));
    controls()->addWidget(m_xKernel);
    controls()->addStretch(1);

    m_lineRow = addControlsRow();
    QHBoxLayout *line = static_cast<QHBoxLayout *>(m_lineRow->layout());
    m_freq = spin("freq", 0, 1e6, 6, 0);
    m_width = spin("width", 0, 1e6, 3, settings.width);
    m_width->setSpecialValueText(text2("ТЕМ", "TEM"));
    m_width->setToolTip(QStringLiteral("Width of the feeding waveguide between metal walls (mode Hm0); 0 - TEM wave"));
    m_eps = spin("eps", 0.01, 1e4, 3, settings.eps);
    m_eps->setToolTip(QStringLiteral("Permittivity of the filling of the feeding line"));
    line->addWidget(new QLabel(QStringLiteral("Match at f, GHz:"), this));
    line->addWidget(m_freq);
    line->addWidget(new QLabel(QStringLiteral("Waveguide width, mm:"), this));
    line->addWidget(m_width);
    line->addWidget(new QLabel(QStringLiteral("Line eps:"), this));
    line->addWidget(m_eps);
    line->addStretch(1);
    m_table = addTable(4);

    reload();
    connect(m_curve, &QComboBox::currentIndexChanged, this, [this]() {
        rebuild(false);
    });
    connect(m_view, &QComboBox::currentIndexChanged, this, &MatchWindow::settingsChanged);
    connect(m_level, &QDoubleSpinBox::valueChanged, this, &MatchWindow::settingsChanged);
    connect(m_marks, &QCheckBox::toggled, this, &MatchWindow::settingsChanged);
    connect(m_width, &QDoubleSpinBox::valueChanged, this, &MatchWindow::settingsChanged);
    connect(m_eps, &QDoubleSpinBox::valueChanged, this, &MatchWindow::settingsChanged);
    connect(m_xKernel, &QCheckBox::toggled, this, [this]() { rebuild(false); });
    connect(m_freq, &QDoubleSpinBox::valueChanged, this, [this]() {
        m_freqChosen = true;
        rebuild(true);
    });
    connect(m_table, &QTableWidget::currentCellChanged, this, [this](int row, int, int last, int) {
        if (row != last && m_view->currentIndex() == MATCH_VIEW_NETWORK)
            rebuild(true);
    });
    follow(stamp, [this]() { reload(); });
}

void MatchWindow::settingsChanged()
{
    const bool same = m_settings.view == m_view->currentIndex();
    const int index = m_curve->currentIndex();
    if (same && index >= 0)
        (m_curves[size_t(index)].reflection ? m_settings.levelReflection : m_settings.levelTransmission) = m_level->value();
    m_settings.view = m_view->currentIndex();
    m_settings.width = m_width->value();
    m_settings.eps = m_eps->value();
    m_settings.marks = m_marks->isChecked();
    rebuild(same);
    if (m_save)
        m_save(m_settings);
}

void MatchWindow::reload()
{
    m_curves = m_source();
    const QVariant chosen = m_curve->currentData();
    {
        const QSignalBlocker quiet(m_curve);
        m_curve->clear();
        for (const MatchCurve &c : m_curves)
            m_curve->addItem(c.name, c.id);
        m_curve->setCurrentIndex(m_curves.empty() ? -1 : std::max(0, m_curve->findData(chosen)));
    }
    rebuild(true);
}

std::vector<Complex> MatchWindow::reflectionOf(const MatchCurve &c) const
{
    std::vector<Complex> out = c.s;
    for (Complex &g : out)
        g = tmcphase::calculated(g.real(), g.imag()) ? (m_xKernel->isChecked() ? -g : g) : Complex(qQNaN(), 0);
    return out;
}

void MatchWindow::showControls(const MatchCurve *curve)
{
    const int view = m_view->currentIndex();
    const bool level = view == MATCH_VIEW_BAND || view == MATCH_VIEW_NETWORK;
    m_levelLabel->setVisible(level);
    m_level->setVisible(level);
    m_marks->setVisible(level);
    m_xKernel->setVisible(view == MATCH_VIEW_Z || view == MATCH_VIEW_NETWORK);
    m_lineRow->setVisible(view == MATCH_VIEW_NETWORK);
    m_table->setVisible(level);
    findChild<QWidget *>(QStringLiteral("copyTable"))->setVisible(level);
    if (!curve)
        return;
    const QSignalBlocker quietLevel(m_level), quietFreq(m_freq);
    m_level->setValue(curve->reflection ? m_settings.levelReflection : m_settings.levelTransmission);
    if (!curve->freq.empty()) {
        // Введённая частота остаётся, пока она внутри диапазона кривой.
        const double a = curve->freq.front(), b = curve->freq.back(), f = m_freq->value();
        if (!m_freqChosen || f < std::min(a, b) || f > std::max(a, b))
            m_freq->setValue(curve->freq[curve->freq.size() / 2]);
    }
    if (curve->freq.size() > 1)
        m_freq->setSingleStep(std::fabs(curve->freq.back() - curve->freq.front()) / double(curve->freq.size() - 1));
}

void MatchWindow::rebuild(bool keepZoom)
{
    const int index = m_curve->currentIndex(), view = m_view->currentIndex();
    const MatchCurve *c = index < 0 ? nullptr : &m_curves[size_t(index)];
    showControls(c);
    plot()->setSmallestSpanY(view == MATCH_VIEW_BALANCE ? kBalanceSpan : 0);
    const QString frequency = text2("Частота, ГГц", "Frequency, GHz");
    if (!c || ((view == MATCH_VIEW_Z || view == MATCH_VIEW_NETWORK) && !c->reflection)) {
        plot()->setAxisNames(frequency, QString());
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(!c ? text2("Элементов S с данными нет. Кривые-выражения не анализируются.",
                           "There are no S elements with data. Expression curves are not analysed.")
                   : text2("Это не отражение: сопротивление определено только для S11, S22 и т. д.",
                           "This is not a reflection: the impedance is defined only for S11, S22, etc."));
        return;
    }
    switch (view) {
    case MATCH_VIEW_BAND:
        plot()->setAxisNames(frequency, text2("|S|, дБ", "|S|, dB"));
        showBand(*c, keepZoom);
        break;
    case MATCH_VIEW_REIM:
        plot()->setAxisNames(frequency, QStringLiteral("S"));
        showReIm(*c, keepZoom);
        break;
    case MATCH_VIEW_Z:
        plot()->setAxisNames(frequency, text2("Сопротивление в долях сопротивления входа", "Impedance relative to that of the port"));
        showImpedance(*c, keepZoom);
        break;
    case MATCH_VIEW_BALANCE:
        plot()->setAxisNames(frequency, text2("1 - сумма |S|², доля мощности", "1 - sum of |S|², fraction of power"));
        showBalance(*c, keepZoom);
        break;
    default:
        plot()->setAxisNames(frequency, text2("|S|, дБ", "|S|, dB"));
        showNetwork(*c, keepZoom);
    }
    const auto missing = std::count_if(c->s.begin(), c->s.end(), [](Complex s) { return !tmcphase::calculated(s.real(), s.imag()); });
    if (missing == std::ptrdiff_t(c->s.size()))
        setNote(text2("Элемент не рассчитан: вход не возбуждался.", "The element is not calculated: the port was not excited."));
    else if (missing)
        setNote(note() + QLatin1Char(' ')
                + text2("Пропущено точек, где S не рассчитан: %1.", "Points skipped because S is not calculated there: %1.").arg(missing));
}

void MatchWindow::showBand(const MatchCurve &c, bool keepZoom)
{
    const double level = m_level->value();
    PlotSeries s;
    s.name = c.name;
    s.color = c.color;
    s.x = c.freq;
    for (const Complex &v : c.s)
        s.y.push_back(decibels(v));
    plot()->setSeries(m_marks->isChecked() ? QList<PlotSeries>{s, levelLine(c, level)} : QList<PlotSeries>{s}, keepZoom);

    QStringList head = {text2("f0, ГГц", "f0, GHz"), text2("|S|, дБ", "|S|, dB")};
    if (c.reflection)
        head << text2("КСВ", "VSWR");
    head << text2("Полоса от, ГГц", "Band from, GHz") << text2("до, ГГц", "to, GHz") << text2("Ширина, МГц", "Width, MHz")
         << text2("Ширина, %", "Width, %") << QStringLiteral("Q");
    QList<QStringList> rows;
    bool open = false, few = false;
    for (const tmcmatch::Resonance &r : tmcmatch::resonances(c.freq, c.s, c.reflection, level)) {
        QStringList row = {numberText(r.f0, 7), numberText(20 * std::log10(r.magnitude), 4)};
        if (c.reflection)
            row << numberText(tmcsmith::vswr(r.magnitude), 4);
        const double width = r.high - r.low;
        if (std::isfinite(width)) {
            const QString more = r.openLow || r.openHigh ? QStringLiteral("> ") : QString();
            row << (r.openLow ? QStringLiteral("< ") : QString()) + numberText(r.low, 7)
                << (r.openHigh ? QStringLiteral("> ") : QString()) + numberText(r.high, 7)
                << more + numberText(1000 * width, 5) << more + numberText(200 * width / (r.high + r.low), 4);
        } else {
            for (int k = 0; k < 4; ++k)
                row << numberText(qQNaN(), 1);
        }
        row << numberText(r.q, 4);
        rows << row;
        open = open || r.openLow || r.openHigh;
        few = few || (std::isfinite(width) && !r.openLow && !r.openHigh && r.points < 5);
    }
    fillTable(m_table, head, rows);

    QStringList note;
    if (rows.isEmpty())
        note << text2("Резонансов нет, уровень полосы не достигнут.", "There are no resonances and the band level is not reached.");
    else if (c.reflection)
        note << text2("Полоса — где |S| не больше уровня. Q — нагруженная добротность по половине поглощённой мощности.",
                      "The band is where |S| does not exceed the level. Q is the loaded quality factor at half of the absorbed power.");
    else
        note << text2("Полоса — где |S| не меньше уровня. Q — нагруженная добротность по половине прошедшей мощности.",
                      "The band is where |S| is not below the level. Q is the loaded quality factor at half of the transmitted power.");
    if (open)
        note << text2("Полоса выходит за край графика: знаки < и >.", "The band goes beyond the edge of the graph: the signs < and >.");
    if (few)
        note << text2("В полосе меньше пяти точек: уменьшите шаг по частоте.", "Fewer than five points in the band: reduce the frequency step.");
    setNote(note.join(QLatin1Char(' ')));
}

void MatchWindow::showReIm(const MatchCurve &c, bool keepZoom)
{
    PlotSeries re, im;
    re.name = QStringLiteral("Re ") + c.name;
    im.name = QStringLiteral("Im ") + c.name;
    re.color = c.color;
    im.color = distinctColor({c.color});
    re.x = im.x = c.freq;
    for (const Complex &v : c.s) {
        const bool has = tmcphase::calculated(v.real(), v.imag());
        re.y.push_back(has ? v.real() : qQNaN());
        im.y.push_back(has ? v.imag() : qQNaN());
    }
    plot()->setSeries({re, im}, keepZoom);
    setNote(text2("Значения — как в файле .s.", "The values are as in the .s file."));
}

void MatchWindow::showImpedance(const MatchCurve &c, bool keepZoom)
{
    PlotSeries r, x;
    r.name = QStringLiteral("r ") + c.name;
    x.name = QStringLiteral("x ") + c.name;
    r.color = c.color;
    x.color = distinctColor({c.color});
    r.x = x.x = c.freq;
    for (const Complex &g : reflectionOf(c)) {
        const Complex z = tmcsmith::impedance(g);
        const bool has = std::isfinite(z.real()) && std::isfinite(z.imag());
        r.y.push_back(has ? z.real() : qQNaN());
        x.y.push_back(has ? z.imag() : qQNaN());
    }
    plot()->setSeries({r, x}, keepZoom);
    setNote(text2("z = r + jx в плоскости входа. Согласование: r = 1, x = 0.", "z = r + jx in the port plane. Matched: r = 1, x = 0."));
}

void MatchWindow::showBalance(const MatchCurve &c, bool keepZoom)
{
    PlotSeries s;
    s.name = text2("Возбуждён вход %1, мода %2", "Excited port %1, mode %2").arg(c.input).arg(c.mode);
    s.color = c.color;
    if (!c.power.empty())
        s.x = c.freq;
    double least = 0;
    for (const double p : c.power) {
        s.y.push_back(1 - p);
        if (1 - p < least)
            least = 1 - p;
    }
    plot()->setSeries({s}, keepZoom);
    if (c.power.empty()) {
        setNote(text2("Баланс считается только по файлам .s программ PlanarRT: в них записана вся матрица.",
                      "The balance is calculated only from .s files of the PlanarRT programs: they contain the whole matrix."));
        return;
    }
    QStringList note = {text2("Доля мощности, не вышедшая через входы: поглощение и излучение. Сложены все входы и моды файла.",
                              "The fraction of power that did not leave through the ports: absorption and radiation. All ports and modes "
                              "of the file are summed.")};
    if (least < -0.01)
        note << text2("Меньше нуля — вышло больше, чем вошло: погрешность расчёта или неустановившийся режим.",
                      "Below zero means more power left than entered: a calculation error or a steady state not reached.");
    setNote(note.join(QLatin1Char(' ')));
}

void MatchWindow::showNetwork(const MatchCurve &c, bool keepZoom)
{
    const std::vector<Complex> gamma = reflectionOf(c);
    int at = -1;   // рассчитанная точка, ближайшая к заданной частоте
    for (size_t i = 0; i < gamma.size(); ++i)
        if (std::isfinite(gamma[i].real())
            && (at < 0 || std::fabs(c.freq[i] - m_freq->value()) < std::fabs(c.freq[size_t(at)] - m_freq->value())))
            at = int(i);
    PlotSeries before;
    before.name = c.name;
    before.color = c.color;
    before.x = c.freq;
    for (const Complex &g : gamma)
        before.y.push_back(decibels(g));
    const double level = m_level->value();
    const PlotSeries limit = levelLine(c, level);
    QList<PlotSeries> series = {before};
    if (m_marks->isChecked())
        series << limit;
    const QStringList head = {text2("Цепь", "Network"), text2("До цепи, λ", "To network, λ"), text2("До цепи, мм", "To network, mm"),
                              text2("Параметр", "Parameter"), text2("Длина, λ", "Length, λ"), text2("Длина, мм", "Length, mm"),
                              text2("Полоса, МГц", "Band, MHz")};
    if (at < 0) {
        fillTable(m_table, head, {});
        plot()->setSeries(series, keepZoom);
        return;
    }

    const double f0 = c.freq[size_t(at)];
    const auto beta = [&](double ghz) { return tmcmatch::lineBeta(ghz * 1e9, m_width->value() * 1e-3, c.mode, m_eps->value()); };
    const double beta0 = beta(f0), wave = 2000 * 3.14159265358979323846 / beta0;   // длина волны в линии, мм
    QList<QStringList> rows;
    QList<PlotSeries> after;
    for (const tmcmatch::Solution &n : tmcmatch::solutions(gamma[size_t(at)])) {
        PlotSeries s;
        s.color = distinctColor({c.color, limit.color});
        s.x = c.freq;
        std::vector<Complex> g;
        for (size_t i = 0; i < gamma.size(); ++i) {
            Complex v = std::isfinite(beta0) ? tmcmatch::matched(gamma[i], n, beta(c.freq[i]) / beta0) : Complex(qQNaN(), 0);
            if (std::abs(v) < 1e-12)
                v = 1e-12;   // ноль означал бы нерассчитанную точку
            g.push_back(v);
            s.y.push_back(std::isnan(v.real()) ? qQNaN() : std::max(kFloorDb, decibels(v)));
        }
        QString band = numberText(qQNaN(), 1);
        for (const tmcmatch::Resonance &r : tmcmatch::resonances(c.freq, g, true, level))
            if (r.low <= f0 && f0 <= r.high)
                band = (r.openLow || r.openHigh ? QStringLiteral("> ") : QString()) + numberText(1000 * (r.high - r.low), 4);
        const bool transformer = n.kind == tmcmatch::NETWORK_TRANSFORMER;
        s.name = transformer ? text2("Трансформатор λ/4", "λ/4 transformer")
                 : n.kind == tmcmatch::NETWORK_STUB_SHORT ? text2("Шлейф КЗ параллельно", "Shorted shunt stub")
                                                          : text2("Шлейф ХХ параллельно", "Open shunt stub");
        rows << QStringList{s.name, numberText(n.line, 4), numberText(n.line * wave, 5),
                            (transformer ? QStringLiteral("Z/Z0 = ") : QStringLiteral("b = ")) + numberText(n.value, 4),
                            numberText(n.length, 4), numberText(n.length * wave, 5), band};
        after << s;
    }
    fillTable(m_table, head, rows);
    if (!rows.isEmpty()) {
        const int row = std::clamp(m_table->currentRow(), 0, int(rows.size()) - 1);
        const QSignalBlocker quiet(m_table);
        m_table->setCurrentCell(row, 0);
        series.insert(1, after[row]);
    }
    plot()->setSeries(series, keepZoom);

    const Complex z = tmcsmith::impedance(gamma[size_t(at)]);
    QStringList note = {text2("f = %1 ГГц: z = %2 %3 j%4.", "f = %1 GHz: z = %2 %3 j%4.")
                            .arg(numberText(f0, 7), numberText(z.real(), 4), z.imag() < 0 ? QStringLiteral("-") : QStringLiteral("+"),
                                 numberText(std::fabs(z.imag()), 4))};
    if (rows.isEmpty())
        note << (std::abs(gamma[size_t(at)]) < 1 ? text2("Вход уже согласован.", "The port is already matched.")
                                                 : text2("Мощность отражается полностью: цепь без потерь её не согласует.",
                                                         "All the power is reflected: a lossless network cannot match it."));
    else if (!std::isfinite(beta0))
        note << text2("Частота не выше критической для заданного волновода: длины в мм и кривая недоступны.",
                      "The frequency is not above the cutoff of this waveguide: lengths in mm and the curve are unavailable.");
    else
        note << text2("Длина волны в линии λ = %1 мм. Отрезок отсчитывается от входа к генератору; цепь без потерь; сопротивление шлейфа "
                      "равно сопротивлению линии. Строка таблицы выбирает кривую.",
                      "Wavelength in the line λ = %1 mm. The line runs from the port towards the generator; the network is lossless; the stub "
                      "has the impedance of the line. A table row selects the curve.").arg(numberText(wave, 5));
    if (m_xKernel->isChecked())
        note << text2("Знак S изменён.", "The sign of S is changed.");
    setNote(note.join(QLatin1Char(' ')));
}
