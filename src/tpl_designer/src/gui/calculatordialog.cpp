/// @file calculatordialog.cpp
/// @brief Реализация справочного калькулятора среды и волновода (`CalculatorDialog`).
///
/// Часть интерфейса редактора заданий. Все величины считаются формулами `core/physics.h`.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-dialogs
#include "calculatordialog.h"
#include "numberinput.h"

#include "gridaccuracy.h"
#include "physics.h"
#include "plasmabandstrip.h"
#include "dtheme.h"

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include "lang.h"

namespace {

/// Формулы взяты из `core/physics.h` — там же ими пользуется валидатор.
/// Разъехавшиеся копии означали бы «калькулятор сказал одно, проверка другое».
/// Скорость света в единицах калькулятора: мм * ГГц (299.792458).
constexpr double kC = tpl::kLightSpeed;

/// @brief Создаёт поле ввода числа с пересчётом только по завершённому вводу.
/// @param[in] v       начальное значение.
/// @param[in] suffix  подпись единиц после числа (например, « ГГц»).
/// @param[in] lo      нижняя граница диапазона.
/// @param[in] hi      верхняя граница диапазона.
/// @param[in] dec     число знаков после запятой.
/// @return Новый `QDoubleSpinBox` без родителя (владельцем станет компоновка).
QDoubleSpinBox *num(double v, const QString &suffix, double lo, double hi, int dec = 4)
{
    auto *s = new tmcui::NumberBox;
    s->setRange(lo, hi);
    s->setDecimals(dec);
    s->setSuffix(suffix);
    s->setValue(v);
    s->setKeyboardTracking(false); // пересчёт по готовому числу, а не по каждой цифре
    return s;
}

} // namespace

CalculatorDialog::CalculatorDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tpl::tr("Калькулятор среды и волновода", "Medium and waveguide calculator"));
    setMinimumWidth(520);
    setSizeGripEnabled(true);

    auto *content = new QWidget;
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(0, 0, 0, 0);

    // ---------------------------------------------------------------- волновод
    auto *wg = new QGroupBox(tpl::tr("Волновод: одномодовый диапазон", "Waveguide: single-mode band"));
    auto *wf = new QFormLayout(wg);
    m_wgWidth = num(60.0, tpl::tr(" мм", " mm"), 0.001, 1e6, 3);
    m_wgEps = num(1.0, QString(), 0.0001, 1e4, 4);
    m_fc10 = num(0.0, tpl::tr(" ГГц", " GHz"), 0.0001, 1e6, 4);
    m_fc20 = num(0.0, tpl::tr(" ГГц", " GHz"), 0.0001, 1e6, 4);
    wf->addRow(tpl::tr("Ширина a:", "Width a:"), m_wgWidth);
    wf->addRow(tpl::tr("Заполнение eps:", "Filling eps:"), m_wgEps);
    wf->addRow(tpl::tr("Отсечка H10:", "H10 cutoff:"), m_fc10);
    wf->addRow(tpl::tr("Отсечка H20:", "H20 cutoff:"), m_fc20);
    m_wgHint = new QLabel;
    m_wgHint->setProperty("mute", true);
    m_wgHint->setWordWrap(true);
    wf->addRow(QString(), m_wgHint);
    root->addWidget(wg);

    // ------------------------------------------------------------- диэлектрик
    auto *di = new QGroupBox(tpl::tr("Диэлектрик", "Dielectric"));
    auto *df = new QFormLayout(di);
    m_eps = num(4.0, QString(), -1e4, 1e4, 4);
    m_freq = num(4.0, tpl::tr(" ГГц", " GHz"), 0.0001, 1e6, 4);
    df->addRow(tpl::tr("Проницаемость eps:", "Permittivity eps:"), m_eps);
    df->addRow(tpl::tr("На частоте:", "At frequency:"), m_freq);
    m_tanD = num(0.0, QString(), 0.0, 1e3, 6);
    m_tanD->setObjectName(QStringLiteral("calcTanD"));
    m_sigma = num(0.0, tpl::tr(" См/м", " S/m"), 0.0, 1e8, 6);
    m_sigma->setObjectName(QStringLiteral("calcSigma"));
    const QString lossTip = tpl::tr("В задание пишется σ. Она одинакова на всех частотах, поэтому tg δ на свипе "
                                    "убывает как 1/f: заданное значение верно только на этой частоте.",
                                    "The task stores σ. It is the same at all frequencies, so tan δ falls as 1/f over "
                                    "the sweep: the given value holds only at this frequency.");
    m_tanD->setToolTip(lossTip);
    m_sigma->setToolTip(lossTip);
    df->addRow(tpl::tr("Потери tg δ:", "Losses tan δ:"), m_tanD);
    df->addRow(tpl::tr("Проводимость σ:", "Conductivity σ:"), m_sigma);
    m_epsOut = new QLabel;
    m_epsOut->setWordWrap(true);
    m_epsOut->setTextInteractionFlags(Qt::TextSelectableByMouse);
    df->addRow(QString(), m_epsOut);
    root->addWidget(di);

    // ------------------------------------------------------------------ плазма
    auto *pl = new QGroupBox(tpl::tr("Плазма (X-мода)", "Plasma (X-mode)"));
    auto *pf = new QFormLayout(pl);
    m_n = new QLineEdit(QStringLiteral("3.1e+17"));
    tmcui::watchNumber(m_n);
    m_n->setToolTip(tpl::tr("N пишется в задание в м^-3, B — в теслах: единицы N_UNIT и B_UNIT ядро не пересчитывает.",
                            "N is written to the task in m^-3 and B in tesla: the kernel does not convert N_UNIT and "
                            "B_UNIT."));
    m_fp = num(0.0, tpl::tr(" ГГц", " GHz"), 0.0, 1e6, 4);
    m_b = num(0.071, tpl::tr(" Тл", " T"), 0.0, 1e4, 6);
    m_b->setObjectName(QStringLiteral("calcPlasmaB"));
    m_fce = num(0.0, tpl::tr(" ГГц", " GHz"), 0.0, 1e6, 4);
    pf->addRow(tpl::tr("Концентрация N, м^-3:", "Density N, m^-3:"), m_n);
    pf->addRow(tpl::tr("Плазменная частота:", "Plasma frequency:"), m_fp);
    pf->addRow(tpl::tr("Подмагничивание B:", "Magnetization B:"), m_b);
    pf->addRow(tpl::tr("Циклотронная частота:", "Cyclotron frequency:"), m_fce);
    m_nu = new QLineEdit(QStringLiteral("0"));
    tmcui::watchNumber(m_nu);
    m_nu->setObjectName(QStringLiteral("calcNu"));
    m_nu->setToolTip(tpl::tr("Частота столкновений электронов ν. Ядро считает плазму без столкновений: калькулятор "
                             "показывает, какими N и σ их заменить в задании.",
                             "Electron collision frequency ν. The kernel models collisionless plasma: the calculator "
                             "shows which N and σ replace the collisions in the task."));
    pf->addRow(tpl::tr("Столкновения ν, 1/с:", "Collisions ν, 1/s:"), m_nu);
    m_plasmaFreq = num(5.0, tpl::tr(" ГГц", " GHz"), 0.0001, 1e6, 4);
    m_plasmaFreq->setObjectName(QStringLiteral("calcPlasmaFreq"));
    pf->addRow(tpl::tr("Рабочая частота:", "Operating frequency:"), m_plasmaFreq);
    m_delta = num(1.0, tpl::tr(" мм", " mm"), 1e-6, 1e6, 4);
    m_delta->setObjectName(QStringLiteral("calcDelta"));
    pf->addRow(tpl::tr("Шаг сетки DELTA:", "Grid step DELTA:"), m_delta);
    m_bandLo = num(1.0, tpl::tr(" ГГц", " GHz"), 0.0, 1e6, 4);
    m_bandHi = num(10.0, tpl::tr(" ГГц", " GHz"), 0.0001, 1e6, 4);
    m_bandLo->setObjectName(QStringLiteral("calcBandLo"));
    m_bandHi->setObjectName(QStringLiteral("calcBandHi"));
    auto *band = new QHBoxLayout;
    band->addWidget(m_bandLo, 1);
    band->addWidget(new QLabel(QStringLiteral("…")));
    band->addWidget(m_bandHi, 1);
    pf->addRow(tpl::tr("Полоса частот:", "Frequency band:"), band);
    m_strip = new PlasmaBandStrip;
    pf->addRow(QString(), m_strip);
    m_plasmaOut = new QLabel;
    m_plasmaOut->setObjectName(QStringLiteral("calcPlasmaOut"));
    m_plasmaOut->setWordWrap(true);
    m_plasmaOut->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pf->addRow(m_plasmaOut);
    root->addWidget(pl);
    root->addStretch();

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->button(QDialogButtonBox::Close)->setText(tpl::tr("Закрыть", "Close"));
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *outer = new QVBoxLayout(this);
    outer->addWidget(scroll, 1);
    outer->addWidget(buttons);

    // --- связи: каждая пара двусторонняя ---
    connect(m_wgWidth, &QDoubleSpinBox::valueChanged, this, [this] { recalcWaveguide(true); });
    connect(m_wgEps, &QDoubleSpinBox::valueChanged, this, [this] { recalcWaveguide(true); });
    connect(m_fc10, &QDoubleSpinBox::valueChanged, this, [this] { recalcWaveguide(false); });
    connect(m_fc20, &QDoubleSpinBox::valueChanged, this, [this] { recalcWaveguide(false); });

    connect(m_eps, &QDoubleSpinBox::valueChanged, this, &CalculatorDialog::recalcDielectric);
    connect(m_freq, &QDoubleSpinBox::valueChanged, this, &CalculatorDialog::recalcDielectric);
    // Меняются eps или частота — tg d держим, а пересчитываем sigma: материал описывают через tg d.
    connect(m_eps, &QDoubleSpinBox::valueChanged, this, [this] { recalcLoss(true); });
    connect(m_freq, &QDoubleSpinBox::valueChanged, this, [this] { recalcLoss(true); });
    connect(m_tanD, &QDoubleSpinBox::valueChanged, this, [this] { recalcLoss(true); });
    connect(m_sigma, &QDoubleSpinBox::valueChanged, this, [this] { recalcLoss(false); });

    connect(m_n, &QLineEdit::editingFinished, this, [this] { recalcPlasma(true); });
    connect(m_b, &QDoubleSpinBox::valueChanged, this, [this] { recalcPlasma(true); });
    connect(m_fp, &QDoubleSpinBox::valueChanged, this, [this] { recalcPlasma(false); });
    connect(m_fce, &QDoubleSpinBox::valueChanged, this, [this] { recalcPlasma(false); });
    connect(m_nu, &QLineEdit::editingFinished, this, [this] { recalcPlasma(true); });
    for (auto *w : {m_plasmaFreq, m_delta, m_bandLo, m_bandHi})
        connect(w, &QDoubleSpinBox::valueChanged, this, [this] { recalcPlasma(true); });

    recalcWaveguide(true);
    recalcDielectric();
    recalcPlasma(true);
    dtheme::fitToScreen(this);
    fitContent();
}

void CalculatorDialog::fitContent()
{
    ensurePolished();
    auto *scroll = findChild<QScrollArea *>();
    QWidget *content = scroll->widget();
    for (QGroupBox *g : content->findChildren<QGroupBox *>())
        g->layout()->activate();
    content->layout()->activate();
    const QRect avail = screen()->availableGeometry();
    const QSize extra(scroll->verticalScrollBar()->sizeHint().width() + 40, 100);    // поля окна, полоса и кнопка «Закрыть»
    const int w = std::min(std::max(width(), content->sizeHint().width() + extra.width()), int(avail.width() * 0.9));
    const int inside = w - extra.width();
    const int need = std::max({content->sizeHint().height(), content->minimumSizeHint().height(), content->heightForWidth(inside)});
    const int h = std::min(need + extra.height(), int(avail.height() * 0.92));
    resize(w, h);
    move(avail.center().x() - w / 2, std::max(avail.top(), avail.center().y() - h / 2 - 16));
}

void CalculatorDialog::recalcWaveguide(bool fromWidth)
{
    if (m_busy)
        return;
    m_busy = true;

    const double eps = std::max(1e-6, m_wgEps->value());
    const double n = std::sqrt(eps);

    if (fromWidth) {
        const double a = std::max(1e-9, m_wgWidth->value());
        m_fc10->setValue(kC / (2.0 * a * n));
        m_fc20->setValue(kC / (a * n));
    } else {
        // Обратный ход: по нужной отсечке H10 считаем ширину.
        const double f = std::max(1e-9, m_fc10->value());
        const double a = kC / (2.0 * f * n);
        m_wgWidth->setValue(a);
        m_fc20->setValue(kC / (a * n));
    }

    m_wgHint->setText(tpl::tr("Свип держать МЕЖДУ отсечками: ниже H10 волна не пойдёт, выше H20 вход "
        "многомодовый и S-матрица там смысла не имеет. Заполнение диэлектриком "
        "опускает обе отсечки в sqrt(eps) = %1 раз.",
        "Keep the sweep BETWEEN the cutoffs: below H10 the wave does not propagate, "
        "above H20 the port is multimode and the S-matrix makes no sense there. "
        "Dielectric filling lowers both cutoffs by a factor of sqrt(eps) = %1.").arg(n, 0, 'f', 3));
    m_busy = false;
}

void CalculatorDialog::recalcDielectric()
{
    if (m_busy)
        return;
    m_busy = true;

    const double eps = m_eps->value();
    const double f = std::max(1e-9, m_freq->value());
    const double lambda0 = kC / f;

    QString s = tpl::tr("В файл задания уйдёт ДОБАВКА eps-1 = %1 — не сама eps.\n", "The task file gets the eps INCREMENT eps-1 = %1, not eps itself.\n")
                    .arg(eps - 1.0, 0, 'g', 6);
    s += tpl::tr("Длина волны в вакууме %1 мм.", "Free-space wavelength %1 mm.").arg(lambda0, 0, 'f', 3);
    if (eps > 0.0) {
        const double n = std::sqrt(eps);
        s += tpl::tr("\nПоказатель преломления %1, длина волны в среде %2 мм.", "\nRefractive index %1, wavelength in the medium %2 mm.")
                 .arg(n, 0, 'f', 4).arg(lambda0 / n, 0, 'f', 3);
    } else {
        s += tpl::tr("\neps <= 0: среда запредельная, волна в ней затухает, "
                     "а не распространяется. Это законный расчёт.",
                     "\neps <= 0: the medium is beyond cutoff, the wave decays in it instead of "
                     "propagating. This is a legitimate computation.");
    }
    m_epsOut->setText(s);
    m_epsOut->setStyleSheet(eps > 0.0 ? QStringLiteral("color:#9fb0c8;")
                                      : QStringLiteral("color:#e3b341;"));
    m_busy = false;
}

void CalculatorDialog::recalcPlasma(bool fromValues)
{
    double N = 0, nuText = 0;
    if (m_busy || (fromValues && !tmcui::readNumber(m_n->text(), &N)) || !tmcui::readNumber(m_nu->text(), &nuText))
        return;     // число ещё не дописано
    m_busy = true;

    double B = m_b->value();

    if (fromValues) {
        m_fp->setValue(tpl::plasmaFreqGHz(N));
        m_fce->setValue(tpl::cyclotronFreqGHz(B));
    } else {
        // Обратный ход: «хочу отсечку 5 ГГц — какая нужна концентрация».
        N = tpl::concentrationForFreqGHz(m_fp->value());
        m_n->setText(QString::number(N, 'g', 4));
        B = tpl::fieldForFreqGHz(m_fce->value());
        m_b->setValue(B);
    }

    // Полосы считаем ровно тем же кодом, что и валидатор задания.
    const tpl::PlasmaBands pb = tpl::plasmaBands(N, B);
    const double nu = std::max(0.0, nuText);
    const double f = m_plasmaFreq->value();
    const double delta = m_delta->value();
    m_strip->setData(pb, std::min(m_bandLo->value(), m_bandHi->value()),
                     std::max(m_bandLo->value(), m_bandHi->value()), f);

    QStringList out;
    out << (B > 0.0
        ? tpl::tr("Отсечки X-волны: f_L = %1 ГГц, f_R = %2 ГГц; верхний гибридный резонанс %3 ГГц.\n"
                  "Волна НЕ пройдёт при f < %1 и при %3 < f < %2.",
                  "X-wave cutoffs: f_L = %1 GHz, f_R = %2 GHz; upper hybrid resonance %3 GHz.\n"
                  "The wave does NOT propagate for f < %1 and for %3 < f < %2.")
              .arg(pb.fL, 0, 'f', 4).arg(pb.fR, 0, 'f', 4).arg(pb.fUH, 0, 'f', 4)
        : tpl::tr("Без поля B отсечка одна: волна НЕ пройдёт при f < f_p = %1 ГГц.",
                  "Without the field B there is one cutoff: the wave does NOT propagate for f < f_p = %1 GHz.")
              .arg(pb.fp, 0, 'f', 4));

    bool warn = false;
    const std::complex<double> eps = tpl::xModeEpsilon(pb.fp, pb.fce, nu, f);
    if (!std::isfinite(eps.real())) {
        warn = true;
        out << tpl::tr("На %1 ГГц — ровно резонанс: eps бесконечна, никакая сетка такую волну не опишет.",
                       "At %1 GHz it is exactly the resonance: eps is infinite, no grid can describe such a wave.")
                   .arg(f, 0, 'g', 6);
    } else {
        const std::complex<double> n = std::sqrt(eps);
        // Малую мнимую часть (без столкновений — ноль) не показываем: это просто число.
        QString e = QString::number(eps.real(), 'f', 4);
        if (std::fabs(eps.imag()) >= 5e-5)
            e += QStringLiteral(" − j%1").arg(std::fabs(eps.imag()), 0, 'f', 4);
        out << tpl::tr("На %1 ГГц: eps X-волны = %2.", "At %1 GHz: X-wave eps = %2.").arg(f, 0, 'g', 6).arg(e);
        const double loss = tpl::attenuationDbPerMm(eps, f);
        if (eps.real() > 0.0) {
            const double lambda = kC / (f * std::fabs(n.real()));
            const double cells = lambda / delta;
            const double err = tpl::gridWavelengthError(delta, f, eps.real());
            warn = std::isnan(err) || err > tpl::kGridErrorWarn;
            out << tpl::tr("Длина волны в плазме %1 мм (в вакууме %2 мм), шагов сетки на неё — %3%4",
                           "Wavelength in the plasma %1 mm (%2 mm in vacuum), grid steps per wavelength: %3%4")
                       .arg(lambda, 0, 'f', 2).arg(kC / f, 0, 'f', 2).arg(cells, 0, 'f', 1)
                       .arg(warn ? tpl::tr(": МАЛО, нужен шаг не больше %1 мм.",
                                           ": TOO FEW, the step must not exceed %1 mm.")
                                       .arg(tpl::deltaForWavelengthError(f, eps.real(), tpl::kGridErrorWarn), 0, 'g', 2)
                                 : QStringLiteral("."));
        } else {
            out << tpl::tr("Волна в плазме не распространяется, а затухает.",
                           "The wave does not propagate in the plasma, it decays.");
        }
        if (loss > 1e-6)
            out << tpl::tr("Затухание %1 дБ на 1 мм.", "Attenuation %1 dB per 1 mm.").arg(loss, 0, 'g', 3);
    }

    if (nu > 0.0 && N > 0.0) {
        const tpl::CollisionLoss c = tpl::collisionLoss(N, nu, f);
        out << tpl::tr("Столкновения в задании: N = %1 м^-3 и σ = %2 См/м (вместо ν = %3 1/с).",
                       "Collisions in the task: N = %1 m^-3 and σ = %2 S/m (instead of ν = %3 1/s).")
                   .arg(c.n, 0, 'g', 5).arg(c.sigma, 0, 'g', 4).arg(nu, 0, 'g', 4);
        out << (B > 0.0
            ? tpl::tr("С полем B такая замена приближённая, без него — точная, но только на %1 ГГц: σ ядра "
                      "от частоты не зависит.",
                      "With the field B this substitution is approximate; without it, it is exact, but only at "
                      "%1 GHz: σ of the kernel does not depend on frequency.").arg(f, 0, 'g', 6)
            : tpl::tr("Замена точная только на %1 ГГц: σ ядра от частоты не зависит.",
                      "The substitution is exact only at %1 GHz: σ of the kernel does not depend on frequency.")
                  .arg(f, 0, 'g', 6));
    }
    m_plasmaOut->setText(out.join(QLatin1Char('\n')));
    m_plasmaOut->setStyleSheet(warn ? QStringLiteral("color:#e3b341;") : QString());
    m_busy = false;
}

void CalculatorDialog::recalcLoss(bool fromTan)
{
    if (m_busy)
        return;
    m_busy = true;
    const double eps = m_eps->value(), f = m_freq->value();
    if (fromTan)
        m_sigma->setValue(tpl::sigmaForLossTangent(m_tanD->value(), eps, f));
    else
        m_tanD->setValue(tpl::lossTangent(m_sigma->value(), eps, f));
    m_busy = false;
}

void CalculatorDialog::setTask(double deltaMm, const QVector<double> &freqs)
{
    m_busy = true;
    if (deltaMm > 0.0)
        m_delta->setValue(deltaMm);
    if (!freqs.isEmpty()) {
        const auto [lo, hi] = std::minmax_element(freqs.cbegin(), freqs.cend());
        const double mid = (*lo + *hi) / 2.0;
        // Одна частота — полоса вокруг неё, иначе показывать было бы нечего.
        m_bandLo->setValue(*hi > *lo ? *lo : mid * 0.5);
        m_bandHi->setValue(*hi > *lo ? *hi : mid * 1.5);
        m_plasmaFreq->setValue(mid);
        m_freq->setValue(mid);
    }
    m_busy = false;
    recalcDielectric();
    recalcLoss(true);
    recalcPlasma(true);
    fitContent();
}
