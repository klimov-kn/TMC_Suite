// Окно «Z, Y, ABCD, невзаимность» — описание в networkwindow.h.
/// @file networkwindow.cpp
/// @brief Реализация `networkwindow.h`.
#include "networkwindow.h"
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

using tmcport::Complex;
using tmcport::Matrix;

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180;
/// Значение списка «второй вход»: тот же файл; номера файлов — с 0; допущения — `kAssumed + Fill`.
constexpr int kSameFile = -1, kAssumed = 1000;

QString text2(const char *ru, const char *en)
{
    return tmci18n::tr(ru, en);
}

double decibels(Complex v)
{
    return std::abs(v) > 0 ? 20 * std::log10(std::abs(v)) : std::isnan(std::abs(v)) ? qQNaN() : -INFINITY;
}

bool finite(Complex v)
{
    return std::isfinite(v.real()) && std::isfinite(v.imag());
}

/// Элемент матрицы файла; NaN — такого нет.
Complex element(const NetworkFile &f, size_t frequency, int row, int column)
{
    const size_t n = size_t(f.ports.size()), at = size_t(row) * n + size_t(column);
    return at < f.s[frequency].size() ? f.s[frequency][at] : Complex(qQNaN(), qQNaN());
}

} // namespace

NetworkWindow::NetworkWindow(const Source &source, const std::function<size_t()> &stamp, const NetworkSettings &settings,
                             const std::function<void(const NetworkSettings &)> &save, QWidget *parent)
    : CurveWindow(QStringLiteral("Z, Y, ABCD, non-reciprocity"), parent), m_source(source), m_settings(settings), m_save(save)
{
    setObjectName(QStringLiteral("networkWindow"));
    plot()->setSmallestSpanY(0);
    const auto box = [this](const char *name, const QStringList &items = {}) {
        QComboBox *b = new QComboBox(this);
        b->setObjectName(QLatin1String(name));
        b->addItems(items);
        return b;
    };
    const auto label = [this](const char *text) { return new QLabel(QString::fromLatin1(text), this); };
    m_view = box("view", {QStringLiteral("Impedance matrix Z"), QStringLiteral("Admittance matrix Y"), QStringLiteral("Transfer matrix ABCD"),
                          QStringLiteral("Non-reciprocity: S21 and S12")});
    m_view->setCurrentIndex(std::clamp(settings.view, 0, int(NETWORK_VIEW_DIFFERENCE)));
    m_file = box("file");
    m_first = box("first");
    m_second = box("second");
    m_part = box("part", {QStringLiteral("Re and Im"), QStringLiteral("Magnitude and phase")});
    m_part->setCurrentIndex(std::clamp(settings.part, 0, 1));
    m_element = box("element");
    controls()->addWidget(m_view);
    controls()->addWidget(m_fileLabel = label("File:"));
    controls()->addWidget(m_file, 1);
    controls()->addWidget(label("Port 1:"));
    controls()->addWidget(m_first);
    controls()->addWidget(label("Port 2:"));
    controls()->addWidget(m_second);
    controls()->addWidget(m_partLabel = label("Show:"));
    controls()->addWidget(m_element);
    controls()->addWidget(m_part);
    controls()->addStretch(1);

    QHBoxLayout *row = static_cast<QHBoxLayout *>(addControlsRow()->layout());
    m_column = box("column");
    m_column->setToolTip(QStringLiteral("S12 and S22 need a calculation with port 2 excited: in the same file or in another one"));
    m_z0 = new tmcui::NumberBox(this);
    m_z0->setObjectName(QStringLiteral("z0"));
    m_z0->setRange(0, 1e6);
    m_z0->setSpecialValueText(QStringLiteral("—"));
    m_z0->setValue(settings.z0);
    m_z0->setToolTip(QStringLiteral("Wave impedance of both ports, the same for all frequencies. 0 - not set: the values are relative to it"));
    m_xKernel = new QCheckBox(QStringLiteral("Calculated by PlanarRT_X"), this);
    m_xKernel->setObjectName(QStringLiteral("xKernel"));
    m_xKernel->setToolTip(QStringLiteral("PlanarRT_X writes the reflection of the field H: a metal wall gives +1. The box changes the sign, "
                                         "so that a short circuit is on the left as usual"));
    m_freq = new tmcui::NumberBox(this);
    m_freq->setObjectName(QStringLiteral("freq"));
    m_freq->setDecimals(6);
    m_freq->setRange(0, 1e6);
    for (QDoubleSpinBox *b : {m_z0, m_freq})
        b->setKeyboardTracking(false);
    row->addWidget(label("S12 and S22:"));
    row->addWidget(m_column, 1);
    row->addWidget(m_z0Label = label("Z0, ohm:"));
    row->addWidget(m_z0);
    row->addWidget(m_xKernel);
    row->addWidget(label("Table at f, GHz:"));
    row->addWidget(m_freq);
    row->addStretch(1);
    m_table = addTable(4);

    reload();
    connect(m_file, &QComboBox::currentIndexChanged, this, [this]() {
        m_columnChosen = m_freqChosen = false;
        fillPorts();
        fillSecond();
        rebuild(false);
    });
    for (QComboBox *b : {m_first, m_second})
        connect(b, &QComboBox::currentIndexChanged, this, [this]() {
            m_columnChosen = false;
            fillSecond();
            rebuild(false);
        });
    connect(m_column, &QComboBox::currentIndexChanged, this, [this]() {
        m_columnChosen = true;
        rebuild(false);
    });
    connect(m_view, &QComboBox::currentIndexChanged, this, &NetworkWindow::settingsChanged);
    connect(m_part, &QComboBox::currentIndexChanged, this, &NetworkWindow::settingsChanged);
    connect(m_z0, &QDoubleSpinBox::valueChanged, this, &NetworkWindow::settingsChanged);
    connect(m_element, &QComboBox::currentIndexChanged, this, [this]() { rebuild(false); });
    connect(m_xKernel, &QCheckBox::toggled, this, [this]() { rebuild(false); });
    connect(m_freq, &QDoubleSpinBox::valueChanged, this, [this]() {
        m_freqChosen = true;
        rebuild(true);
    });
    follow(stamp, [this]() { reload(); });
}

void NetworkWindow::settingsChanged()
{
    m_settings.view = m_view->currentIndex();
    m_settings.part = m_part->currentIndex();
    m_settings.z0 = m_z0->value();
    rebuild(false);
    if (m_save)
        m_save(m_settings);
}

bool NetworkWindow::hasColumn(const NetworkFile &f, int port)
{
    for (size_t i = 0; i < f.freq.size(); ++i)
        if (finite(element(f, i, port, port)))
            return true;
    return false;
}

void NetworkWindow::reload()
{
    const QString chosen = m_file->currentText();
    m_files = m_source();
    {
        const QSignalBlocker quiet(m_file);
        m_file->clear();
        for (const NetworkFile &f : m_files)
            m_file->addItem(f.name);
        m_file->setCurrentIndex(m_files.empty() ? -1 : std::max(0, m_file->findText(chosen)));
    }
    m_fileLabel->setVisible(m_files.size() > 1);
    m_file->setVisible(m_files.size() > 1);
    fillPorts();
    fillSecond();
    rebuild(true);
}

void NetworkWindow::fillPorts()
{
    const int k = m_file->currentIndex();
    const QStringList ports = k < 0 ? QStringList() : m_files[size_t(k)].ports;
    int fallback = 0;
    for (QComboBox *b : {m_first, m_second}) {
        const QSignalBlocker quiet(b);
        const QString chosen = b->currentText();
        b->clear();
        b->addItems(ports);
        const int at = b->findText(chosen);
        b->setCurrentIndex(at >= 0 && !chosen.isEmpty() ? at : std::min(fallback, int(ports.size()) - 1));
        ++fallback;
    }
}

void NetworkWindow::fillSecond()
{
    const QSignalBlocker quiet(m_column);
    const QVariant chosen = m_column->currentData();
    const QString chosenText = m_column->currentText();
    m_column->clear();
    const int k = m_file->currentIndex(), port = m_second->currentIndex();
    if (k < 0 || port < 0)
        return;
    const NetworkFile &f = m_files[size_t(k)];
    m_column->addItem(text2("Из этого же файла", "From the same file"), kSameFile);
    int best = hasColumn(f, port) ? kSameFile : kAssumed + tmcport::FILL_SYMMETRIC;
    for (int i = 0; i < int(m_files.size()); ++i) {
        if (i == k || m_files[size_t(i)].ports != f.ports || !hasColumn(m_files[size_t(i)], port))
            continue;
        m_column->addItem(text2("Из файла ", "From the file ") + m_files[size_t(i)].name, i);
        if (best >= kAssumed)
            best = i;
    }
    m_column->addItem(text2("Нет расчёта: считать S12 = S21, S22 = S11 (устройство взаимно и симметрично)",
                            "Not calculated: assume S12 = S21, S22 = S11 (reciprocal and symmetric device)"), kAssumed + tmcport::FILL_SYMMETRIC);
    m_column->addItem(text2("Нет расчёта: считать устройство взаимным и без потерь", "Not calculated: assume a reciprocal device without losses"),
                      kAssumed + tmcport::FILL_LOSSLESS);
    int now = m_columnChosen ? m_column->findData(chosen) : -1;
    if (now >= 0 && chosen.toInt() >= 0 && chosen.toInt() < kAssumed && m_column->itemText(now) != chosenText)
        now = -1;   // файлов стало другое число: под прежним номером — другой
    m_column->setCurrentIndex(now >= 0 ? now : m_column->findData(best));
}

std::vector<Matrix> NetworkWindow::matrices(const NetworkFile &f) const
{
    const int a = m_first->currentIndex(), b = m_second->currentIndex(), from = m_column->currentData().toInt();
    const NetworkFile &other = from >= 0 && from < int(m_files.size()) ? m_files[size_t(from)] : f;
    std::vector<Matrix> out;
    for (size_t i = 0; i < f.freq.size(); ++i) {
        Matrix m{{element(f, i, a, a), Complex(qQNaN(), qQNaN()), element(f, i, b, a), Complex(qQNaN(), qQNaN())}};
        if (from >= kAssumed) {
            m = tmcport::filled(m, tmcport::Fill(from - kAssumed));
        } else {
            // Частоты второго файла те же, но записаны не обязательно на тех же местах.
            for (size_t j = 0; j < other.freq.size(); ++j)
                if (std::fabs(other.freq[j] - f.freq[i]) <= 1e-6 * f.freq[i]) {
                    m.v[1] = element(other, j, a, b);
                    m.v[3] = element(other, j, b, b);
                    break;
                }
        }
        out.push_back(m_xKernel->isChecked() ? tmcport::fromMagnetic(m) : m);
    }
    return out;
}

void NetworkWindow::rebuild(bool keepZoom)
{
    const int k = m_file->currentIndex(), a = m_first->currentIndex(), b = m_second->currentIndex();
    const bool difference = m_settings.view == NETWORK_VIEW_DIFFERENCE;
    {
        const QStringList names = m_settings.view == NETWORK_VIEW_ABCD ? QStringList{"A", "B", "C", "D"}
                                  : m_settings.view == NETWORK_VIEW_Y  ? QStringList{"Y11", "Y12", "Y21", "Y22"}
                                                                       : QStringList{"Z11", "Z12", "Z21", "Z22"};
        const QSignalBlocker quiet(m_element);
        const int chosen = std::max(0, m_element->currentIndex());
        m_element->clear();
        m_element->addItem(text2("Все элементы", "All elements"));
        m_element->addItems(names);
        m_element->setCurrentIndex(chosen);
    }
    for (QWidget *w : std::initializer_list<QWidget *>{m_partLabel, m_part, m_element, m_z0Label, m_z0, m_xKernel})
        w->setVisible(!difference);
    const QString frequency = text2("Частота, ГГц", "Frequency, GHz");
    const auto nothing = [&](const QString &why) {
        plot()->setAxisNames(frequency, QString());
        plot()->setRightAxis(QString());
        plot()->setSeries({});
        fillTable(m_table, {}, {});
        setNote(why);
    };
    if (k < 0) {
        nothing(text2("В документе нет файла .s программ PlanarRT с данными.", "The document has no .s file of the PlanarRT programs with data."));
        return;
    }
    const NetworkFile &f = m_files[size_t(k)];
    if (f.ports.size() < 2 || a == b) {
        nothing(f.ports.size() < 2 ? text2("В файле один вход: матрицы определены для двух.", "The file has one port; the matrices need two.")
                                   : text2("Выберите два разных входа.", "Choose two different ports."));
        return;
    }
    if (!f.freq.empty()) {
        const QSignalBlocker quiet(m_freq);
        if (!m_freqChosen || m_freq->value() < f.freq.front() || m_freq->value() > f.freq.back())
            m_freq->setValue(f.freq[f.freq.size() / 2]);
        if (f.freq.size() > 1)
            m_freq->setSingleStep((f.freq.back() - f.freq.front()) / double(f.freq.size() - 1));
    }
    if (!hasColumn(f, a)) {
        nothing(text2("Вход 1 в этом файле не возбуждался: поменяйте входы местами.", "Port 1 was not excited in this file: swap the ports."));
        return;
    }
    const std::vector<Matrix> s = matrices(f);
    const int from = m_column->currentData().toInt();
    if (difference && from >= kAssumed) {
        nothing(text2("Невзаимность видна только по двум расчётам. Рассчитайте то же задание с возбуждённым входом 2 и добавьте его файл .s в "
                      "документ («Характеристики») — S12 возьмётся из него.",
                      "Non-reciprocity needs two calculations. Calculate the same task with port 2 excited and add its .s file to the document "
                      "(Characteristics); S12 will be taken from it."));
        return;
    }
    if (std::none_of(s.begin(), s.end(), [](const Matrix &m) { return finite(m.v[1]); })) {
        nothing(text2("S12 и S22 в выбранном файле не рассчитаны. Выберите другой источник в списке «S12 и S22».",
                      "S12 and S22 are not calculated in the chosen file. Choose another source in the S12 and S22 list."));
        return;
    }
    if (difference)
        showDifference(f, s, keepZoom);
    else
        showMatrix(f, s, keepZoom);

    QString text = note();
    if (from >= kAssumed)
        text = (from - kAssumed == tmcport::FILL_SYMMETRIC
                    ? text2("ДОПУЩЕНИЕ: S12 = S21 и S22 = S11, вход 2 не считался. Верно только для взаимного устройства, одинакового с обеих сторон.",
                            "ASSUMPTION: S12 = S21 and S22 = S11, port 2 was not calculated. True only for a reciprocal device that is the same from both sides.")
                    : text2("ДОПУЩЕНИЕ: S12 = S21, S22 найден из сохранения энергии, вход 2 не считался. Верно только без потерь и без излучения.",
                            "ASSUMPTION: S12 = S21, S22 follows from energy conservation, port 2 was not calculated. True only without losses and radiation."))
               + QLatin1Char(' ') + text;
    if (f.ports.size() > 2)
        text += text2(" Остальные входы считаются согласованными.", " The other ports are assumed matched.");
    setNote(text);
}

void NetworkWindow::showMatrix(const NetworkFile &f, const std::vector<Matrix> &s, bool keepZoom)
{
    const int view = m_settings.view, only = m_element->currentIndex() - 1;
    const double z0 = m_settings.z0 > 0 ? m_settings.z0 : 1;
    const bool ohms = m_settings.z0 > 0, polar = m_settings.part == 1;
    const QString own = text2(" в долях сопротивления входа", " relative to that of the port");
    QString y;
    if (view == NETWORK_VIEW_Z)
        y = ohms ? text2("Z, Ом", "Z, ohm") : QStringLiteral("Z") + own;
    else if (view == NETWORK_VIEW_Y)
        y = ohms ? text2("Y, См", "Y, S") : text2("Y в долях проводимости входа", "Y relative to that of the port");
    else
        y = ohms ? text2("A, B [Ом], C [См], D", "A, B [ohm], C [S], D") : text2("A, B, C, D (B и C — в долях сопротивления и проводимости входа)",
                                                                              "A, B, C, D (B and C relative to the port impedance and admittance)");
    std::vector<Matrix> m;
    double gain = 0, unequal = 0;
    for (const Matrix &one : s) {
        m.push_back(view == NETWORK_VIEW_Z ? tmcport::impedance(one, z0) : view == NETWORK_VIEW_Y ? tmcport::admittance(one, z0) : tmcport::chain(one, z0));
        const double g = tmcport::largestGain(one);
        gain = std::isfinite(g) ? std::max(gain, g) : gain;
        if (finite(one.v[1]) && std::abs(one.v[2]) > 0)
            unequal = std::max(unequal, std::abs(one.v[1] / one.v[2] - 1.0));
    }
    plot()->setAxisNames(text2("Частота, ГГц", "Frequency, GHz"), y);
    plot()->setRightAxis(polar ? text2("Фаза, град", "Phase, deg") : QString(), polar ? -180 : 0, polar ? 180 : 0);
    QList<PlotSeries> list;
    size_t missing = 0;
    for (int e = 0; e < 4; ++e) {
        if (only >= 0 && e != only)
            continue;
        PlotSeries p, q;
        const QString name = m_element->itemText(e + 1);
        p.name = (polar ? QStringLiteral("|") : QStringLiteral("Re ")) + name + (polar ? QStringLiteral("|") : QString());
        q.name = (polar ? QStringLiteral("arg ") : QStringLiteral("Im ")) + name;
        p.color = q.color = seriesColor(e);
        if (only >= 0)
            q.color = seriesColor(e + 1);
        q.dash = true;
        q.right = polar;
        q.jump = polar ? 180 : 0;
        p.x = q.x = f.freq;
        for (const Matrix &one : m) {
            const Complex v = one.v[e];
            missing += e == std::max(0, only) && !finite(v);
            p.y.push_back(polar ? std::abs(v) : v.real());
            q.y.push_back(polar ? std::arg(v) / kDegree : v.imag());
        }
        list << p << q;
    }
    plot()->setSeries(list, keepZoom);

    // Таблица — точка сетки, ближайшая к введённой частоте.
    size_t at = 0;
    for (size_t i = 0; i < f.freq.size(); ++i)
        if (std::fabs(f.freq[i] - m_freq->value()) < std::fabs(f.freq[at] - m_freq->value()))
            at = i;
    QList<QStringList> rows;
    for (int e = 0; e < 4; ++e) {
        const Complex v = m[at].v[e];
        rows << QStringList{m_element->itemText(e + 1), numberText(v.real(), 6), numberText(v.imag(), 6), numberText(std::abs(v), 6),
                            numberText(std::arg(v) / kDegree, 5)};
    }
    fillTable(m_table, {text2("f = %1 ГГц", "f = %1 GHz").arg(numberText(f.freq[at], 7)), QStringLiteral("Re"), QStringLiteral("Im"),
                        text2("Модуль", "Magnitude"), text2("Фаза, град", "Phase, deg")}, rows);

    QStringList note;
    if (view == NETWORK_VIEW_ABCD) {
        const Complex det = m[at].v[0] * m[at].v[3] - m[at].v[1] * m[at].v[2];
        note << text2("AD − BC = %1 (у взаимного устройства 1).", "AD - BC = %1 (1 for a reciprocal device).")
                    .arg(numberText(det.real(), 5) + (std::fabs(det.imag()) < 5e-5 ? QString() : (det.imag() < 0 ? QStringLiteral(" - j") : QStringLiteral(" + j")) + numberText(std::fabs(det.imag()), 3)));
    }
    if (missing)
        note << text2("Пропущено частот: %1 — S не рассчитана или такой матрицы не существует.",
                      "Frequencies skipped: %1 - S is not calculated or such a matrix does not exist.").arg(missing);
    if (unequal > 0.01)
        note << text2("Устройство невзаимно: S12 отличается от S21.", "The device is non-reciprocal: S12 differs from S21.");
    if (gain > 1.02)
        note << text2("Мощность на выходе больше входной (до %1): проверьте расчёт, источник S12 и S22.",
                      "The output power exceeds the input power (up to %1): check the calculation and the source of S12 and S22.").arg(numberText(gain, 4));
    setNote(note.join(QLatin1Char(' ')));
}

void NetworkWindow::showDifference(const NetworkFile &f, const std::vector<Matrix> &s, bool keepZoom)
{
    plot()->setAxisNames(text2("Частота, ГГц", "Frequency, GHz"), text2("Модуль, дБ", "Magnitude, dB"));
    plot()->setRightAxis(text2("Разность фаз, град", "Phase difference, deg"), -180, 180);
    PlotSeries forward, back, gap, phase;
    forward.name = QStringLiteral("|S21|");
    back.name = QStringLiteral("|S12|");
    gap.name = QStringLiteral("|S21 - S12|");
    phase.name = QStringLiteral("arg S21 - arg S12");
    int i = 0;
    for (PlotSeries *p : {&forward, &back, &gap, &phase}) {
        p->color = seriesColor(i++);
        p->x = f.freq;
    }
    back.dash = phase.dash = phase.right = true;
    phase.jump = 180;
    double most = 0, level = 0, turn = 0, largest = 0;
    QList<QStringList> rows;
    size_t at = 0;
    for (size_t j = 0; j < s.size(); ++j) {
        const Complex a = s[j].v[2], b = s[j].v[1];
        forward.y.push_back(decibels(a));
        back.y.push_back(decibels(b));
        // Меньше −160 дБ — разность чисел с семью цифрами, а не невзаимность.
        gap.y.push_back(finite(a) && finite(b) ? std::max(-160.0, decibels(a - b)) : qQNaN());
        phase.y.push_back(finite(a) && finite(b) && std::abs(a) > 0 && std::abs(b) > 0 ? std::arg(a / b) / kDegree : qQNaN());
        if (std::fabs(f.freq[j] - m_freq->value()) < std::fabs(f.freq[at] - m_freq->value()))
            at = j;
        if (!std::isfinite(phase.y.back()))
            continue;
        most = std::max(most, std::abs(a - b));
        largest = std::max({largest, std::abs(a), std::abs(b)});
        level = std::max(level, std::fabs(forward.y.back() - back.y.back()));
        turn = std::max(turn, std::fabs(phase.y.back()));
    }
    plot()->setSeries({forward, back, gap, phase}, keepZoom);
    const Complex a = s[at].v[2], b = s[at].v[1];
    const std::pair<QString, Complex> shown[] = {{QStringLiteral("S21"), a}, {QStringLiteral("S12"), b}, {QStringLiteral("S21 - S12"), a - b}, {QStringLiteral("S21 / S12"), a / b}};
    for (const auto &[name, v] : shown)
        rows << QStringList{name, numberText(decibels(v), 5), numberText(std::abs(v), 5), numberText(std::arg(v) / kDegree, 5)};
    fillTable(m_table, {text2("f = %1 ГГц", "f = %1 GHz").arg(numberText(f.freq[at], 7)), text2("Модуль, дБ", "Magnitude, dB"), text2("Модуль", "Magnitude"),
                        text2("Фаза, град", "Phase, deg")}, rows);
    setNote(most < 1e-3 * largest
                ? text2("Устройство взаимно: S21 и S12 совпадают с точностью %1 от их величины.", "The device is reciprocal: S21 and S12 agree to %1 of their value.")
                      .arg(numberText(most / largest, 2))
                : text2("Наибольшая невзаимность: по модулю %1 дБ, по фазе %2°.", "Largest non-reciprocity: %1 dB in magnitude, %2 deg in phase.")
                      .arg(numberText(level, 4), numberText(turn, 4)));
}
