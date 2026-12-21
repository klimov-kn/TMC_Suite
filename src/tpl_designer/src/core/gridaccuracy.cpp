/// @file gridaccuracy.cpp
/// @brief Реализация оценки точности сетки (`gridAccuracy`, `checkGridAccuracy`).
///
/// Описание — в gridaccuracy.h.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#grid-accuracy
#include "gridaccuracy.h"

#include "expr.h"
#include "lang.h"
#include "physics.h"
#include "sigfile.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tpl {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kC = 299.792458; ///< скорость света, мм/нс (= мм * ГГц)

/// @brief Возвращает имя фигуры для текста замечания.
/// @param[in] s  фигура.
/// @return «фигура N» или имя в кавычках.
QString shapeTitle(const Shape &s)
{
    return s.name.isEmpty() ? tpl::tr("фигура %1", "shape %1").arg(s.id)
                            : tpl::tr("«%1»", "'%1'").arg(s.name);
}

/// @brief Форматирует число для текста: три значащие цифры.
/// @param[in] v  число.
/// @return Строка без экспоненты для обычных величин.
QString num(double v)
{
    return QString::number(v, 'g', 3);
}

/// @brief Округляет шаг вниз до двух значащих цифр — подсказка не должна обещать лишнего.
/// @param[in] v  шаг, мм (> 0).
/// @return Шаг не больше `v`.
double floorNice(double v)
{
    if (!(v > 0.0))
        return 0.0;
    const double scale = std::pow(10.0, std::floor(std::log10(v)) - 1.0);
    return std::floor(v / scale) * scale;
}

/// @brief Частоты, на которых проверяется сетка: `FREQ` задания и край полосы сигнала.
struct Freqs {
    QVector<double> task;  ///< частоты шагов, ГГц
    double bandHi = 0.0;   ///< верхний край полосы сигналов из файла, ГГц; 0 — нет
    double bandLo = 0.0;   ///< нижний край полосы, ГГц
};

/// @brief Собирает частоты проверки.
/// @param[in] p  задание.
/// @return Частоты; `task` пуст, если в задании нет положительных частот.
Freqs freqsOf(const Project &p)
{
    Freqs f;
    for (double v : p.freqs) {
        if (v > 0.0)
            f.task << v;
    }
    const Band b = projectBand(p);
    if (b.known && b.hi > 0.0) {
        f.bandHi = b.hi;
        f.bandLo = std::max(0.0, b.lo);
    }
    return f;
}

/// @brief Заполняет точность среды с постоянной eps на худшей частоте.
/// @param[in] p       задание (шаг).
/// @param[in] fr      частоты проверки.
/// @param[in] who     имя среды.
/// @param[in] epsAt   eps на частоте (функция от f, ГГц).
/// @return Худший случай среди частот.
template <typename EpsAt>
MediumAccuracy worstOf(const Project &p, const Freqs &fr, const QString &who, EpsAt epsAt)
{
    MediumAccuracy m;
    m.who = who;
    double worst = -1.0;
    const auto consider = [&](double f, bool edge) {
        const double eps = std::max(1.0, epsAt(f));
        const double e = gridWavelengthError(p.delta, f, eps);
        const double bad = std::isnan(e) ? std::numeric_limits<double>::infinity() : e;
        // При равной ошибке частота шага важнее края полосы: о ней и говорим.
        if (bad > worst || (bad == worst && m.bandEdge && !edge)) {
            worst = bad;
            m.eps = eps;
            m.fGHz = f;
            m.error = e;
            m.cutoff = std::isnan(e);
            m.bandEdge = edge;
        }
    };
    for (double f : fr.task)
        consider(f, false);
    if (fr.bandHi > 0.0)
        consider(fr.bandHi, true);
    m.cells = kC / (m.fGHz * std::sqrt(m.eps) * p.delta);
    m.deltaOk = floorNice(deltaForWavelengthError(m.fGHz, m.eps, kGridErrorWarn));
    return m;
}

/// @brief Наибольшая eps фигуры-диэлектрика на частоте: число, таблица или профиль.
/// @param[in] s  фигура.
/// @param[in] f  частота, ГГц.
/// @return eps; NaN — профиль из готового файла (значений в задании нет).
double shapeEpsAt(const Shape &s, double f)
{
    if (s.epsProfile.active()) {
        if (s.epsProfile.fromFile)
            return std::numeric_limits<double>::quiet_NaN();
        const ExprProgram prog = ExprProgram::compile(s.epsProfile.formula);
        if (!prog.valid())
            return std::numeric_limits<double>::quiet_NaN();
        double hi = -std::numeric_limits<double>::infinity();
        for (const QPointF &pt : epsSamplePoints(s)) {
            const auto v = prog.evalEps(pt.x(), pt.y());
            if (v && std::isfinite(*v))
                hi = std::max(hi, *v);
        }
        return std::isfinite(hi) ? hi : std::numeric_limits<double>::quiet_NaN();
    }
    return hasEpsTable(s) ? valueAtFreq(s.epsTable, s.eps, f) : s.eps;
}

/// @brief Точки плазмы с концентрацией и полем: (fp, fce) в контрольных точках фигуры.
/// @param[in] s  фигура с плазмой.
/// @return Пары частот, ГГц; пусто — концентрация только из файла или формула не считается.
QVector<QPointF> plasmaSamples(const Shape &s)
{
    const Plasma &pl = s.plasma;
    QVector<QPointF> out;
    if (!pl.hasN)
        return out;
    const bool nByFormula = !pl.nFormula.trimmed().isEmpty();
    const bool bByFormula = pl.hasB && !pl.bFormula.trimmed().isEmpty();
    if (!nByFormula && !bByFormula) {
        if (!pl.nFile.trimmed().isEmpty() || pl.n <= 0.0)
            return out;
        out << QPointF(plasmaFreqGHz(pl.n), pl.hasB ? cyclotronFreqGHz(pl.b) : 0.0);
        return out;
    }
    // Формулы плазмы считаются от своего анкера: точки фигуры даны от анкера eps.
    double xLo = 0, xHi = 0, yLo = 0, yHi = 0;
    s.bounds(&xLo, &xHi, &yLo, &yHi);
    const QPointF centre((xLo + xHi) / 2.0, (yLo + yHi) / 2.0);
    const QPointF anchor = (pl.customOrigin && s.kind != ShapeKind::Circle) ? pl.origin : centre;
    const QPointF shift = s.epsOrigin() - anchor;
    const ExprProgram nProg = ExprProgram::compile(pl.nFormula);
    const ExprProgram bProg = ExprProgram::compile(pl.bFormula);
    for (const QPointF &pt : epsSamplePoints(s)) {
        const QPointF q = pt + shift;
        double n = pl.n, b = pl.hasB ? pl.b : 0.0;
        if (nByFormula) {
            const auto v = nProg.valid() ? nProg.evalEps(q.x(), q.y()) : std::nullopt;
            if (!v || !std::isfinite(*v))
                continue;
            n = *v;
        } else if (!pl.nFile.trimmed().isEmpty()) {
            return {};
        }
        if (bByFormula) {
            const auto v = bProg.valid() ? bProg.evalEps(q.x(), q.y()) : std::nullopt;
            if (!v || !std::isfinite(*v))
                continue;
            b = *v;
        }
        if (n > 0.0)
            out << QPointF(plasmaFreqGHz(n), cyclotronFreqGHz(b));
    }
    return out;
}

/// @brief Худшая точность сетки в плазме: наибольшее n^2 X-моды по частотам и точкам.
/// @param[in] p   задание (шаг).
/// @param[in] fr  частоты проверки.
/// @param[in] s   фигура с плазмой.
/// @param[out] ok false — оценить нечем (концентрация из файла).
/// @return Худший случай; у полосы сигнала частоты перебираются по всей полосе.
MediumAccuracy plasmaWorst(const Project &p, const Freqs &fr, const Shape &s, bool *ok)
{
    const QVector<QPointF> pts = plasmaSamples(s);
    *ok = !pts.isEmpty();
    MediumAccuracy m;
    m.who = shapeTitle(s);
    m.plasma = true;
    if (!*ok)
        return m;

    QVector<QPair<double, bool>> freqs;
    for (double f : fr.task)
        freqs << qMakePair(f, false);
    if (fr.bandHi > 0.0) {
        // Резонанс узкий: полосу перебираем густо.
        const double lo = std::max(fr.bandLo, fr.bandHi * 1e-3);
        for (int i = 0; i <= 400; ++i)
            freqs << qMakePair(lo + (fr.bandHi - lo) * i / 400.0, true);
    }
    double worst = -1.0;
    for (const QPointF &fpc : pts) {
        for (const auto &fe : freqs) {
            const double n2 = xModeIndexSquared(fpc.x(), fpc.y(), fe.first);
            if (!(n2 > 1.0))
                continue; // волна длиннее вакуумной или не идёт — точность не хуже вакуума
            const double eps = std::isfinite(n2) ? n2 : 1e12;
            const double e = gridWavelengthError(p.delta, fe.first, eps);
            const double bad = std::isnan(e) ? std::numeric_limits<double>::infinity() : e;
            if (bad > worst) {
                worst = bad;
                m.eps = eps;
                m.fGHz = fe.first;
                m.error = e;
                m.cutoff = std::isnan(e);
                m.bandEdge = fe.second;
                m.fUH = std::hypot(fpc.x(), fpc.y());
            }
        }
    }
    if (worst < 0.0) {
        *ok = false;
        return m;
    }
    m.cells = kC / (m.fGHz * std::sqrt(m.eps) * p.delta);
    m.deltaOk = floorNice(deltaForWavelengthError(m.fGHz, m.eps, kGridErrorWarn));
    return m;
}

/// @brief Процент для текста: «0.86 %».
/// @param[in] e  ошибка (0.01 = 1 %).
/// @return Строка с двумя значащими цифрами.
QString percent(double e)
{
    return QString::number(100.0 * e, 'g', 2) + QStringLiteral(" %");
}

} // namespace

double gridWavelengthError(double deltaMm, double fGHz, double eps)
{
    if (!(deltaMm > 0.0) || !(fGHz > 0.0))
        return 0.0;
    eps = std::max(1.0, eps);
    const double a = std::sqrt(2.0) * kPi * deltaMm * fGHz / kC;
    const double arg = 2.0 * eps * std::cos(a) - 2.0 * eps + 1.0;
    if (!(arg >= -1.0 && arg <= 1.0))
        return std::numeric_limits<double>::quiet_NaN();
    if (a < 1e-9)
        return 0.0;
    return std::acos(arg) / (std::sqrt(2.0) * a * std::sqrt(eps)) - 1.0;
}

double deltaForWavelengthError(double fGHz, double eps, double maxError)
{
    if (!(fGHz > 0.0) || !(maxError > 0.0))
        return 0.0;
    eps = std::max(1.0, eps);
    // Ошибка растёт с шагом монотонно до отсечки сетки: делим пополам по числу шагов на
    // длину волны в среде, от 2 (за отсечкой) до 1e6.
    const double lambda = kC / (fGHz * std::sqrt(eps));
    double lo = 2.0, hi = 1e6;
    for (int i = 0; i < 100; ++i) {
        const double mid = std::sqrt(lo * hi);
        const double e = gridWavelengthError(lambda / mid, fGHz, eps);
        if (std::isnan(e) || e > maxError)
            lo = mid;
        else
            hi = mid;
    }
    return lambda / hi;
}

double xModeIndexSquared(double fpGHz, double fceGHz, double fGHz)
{
    if (!(fGHz > 0.0))
        return 1.0;
    const double x = (fpGHz / fGHz) * (fpGHz / fGHz);
    const double y = fceGHz / fGHz;
    if (fceGHz <= 0.0)
        return 1.0 - x;
    const double den = 1.0 - x - y * y;
    if (den == 0.0)
        return std::numeric_limits<double>::infinity();
    return 1.0 - x * (1.0 - x) / den;
}

QVector<MediumAccuracy> gridAccuracy(const Project &p)
{
    QVector<MediumAccuracy> out;
    if (!(p.delta > 0.0) || p.box.width() <= 0.0 || p.box.height() <= 0.0)
        return out;
    const Freqs fr = freqsOf(p);
    if (fr.task.isEmpty() && !(fr.bandHi > 0.0))
        return out;

    out << worstOf(p, fr, tpl::tr("вакуум", "vacuum"), [](double) { return 1.0; });

    for (const Shape &s : p.shapes) {
        const bool plasma = s.plasma.hasN
                            && (s.plasma.n != 0.0 || !s.plasma.nFormula.trimmed().isEmpty()
                                || !s.plasma.nFile.trimmed().isEmpty());
        if (plasma) {
            if (p.kernel != Kernel::X)
                continue; // в ядре H плазмы нет: это ошибка самой проверки задания
            bool ok = false;
            const MediumAccuracy m = plasmaWorst(p, fr, s, &ok);
            if (ok)
                out << m;
            continue;
        }
        if (s.material != Material::Dielectric)
            continue;
        // Профиль из готового файла (значений в задании нет) и среда не плотнее вакуума
        // (точность не хуже вакуумной) отдельной строкой не идут.
        double densest = std::numeric_limits<double>::quiet_NaN();
        QVector<double> all = fr.task;
        if (fr.bandHi > 0.0)
            all << fr.bandHi;
        for (double f : all) {
            const double e = shapeEpsAt(s, f);
            if (!std::isnan(e))
                densest = std::isnan(densest) ? e : std::max(densest, e);
        }
        if (std::isnan(densest) || densest <= 1.0)
            continue;
        out << worstOf(p, fr, shapeTitle(s), [&s](double f) {
            const double e = shapeEpsAt(s, f);
            return std::isnan(e) ? 1.0 : e;
        });
    }

    for (const Port &q : p.ports) {
        const double eps = portEps(p, q);
        if (!(eps > 1.0))
            continue;
        const QString who = q.name.isEmpty() ? tpl::tr("вход %1", "port %1").arg(q.id)
                                             : tpl::tr("вход «%1»", "port '%1'").arg(q.name);
        out << worstOf(p, fr, who, [eps](double) { return eps; });
    }

    // Одинаковые среды (несколько фигур с одной eps) называть по одному разу незачем,
    // но и сливать нельзя — пользователь ищет фигуру по имени. Порядок: худшие вперёд.
    std::stable_sort(out.begin(), out.end(), [](const MediumAccuracy &a, const MediumAccuracy &b) {
        const double ea = a.cutoff ? 1e300 : a.error, eb = b.cutoff ? 1e300 : b.error;
        return ea > eb;
    });
    return out;
}

void checkGridAccuracy(const Project &p, Diagnostics *d)
{
    // Одинаковые среды (слои градиента, вход в той же среде) — одним замечанием с
    // перечнем имён: четыре одинаковых абзаца человек читать не станет.
    QVector<MediumAccuracy> groups;
    for (const MediumAccuracy &m : gridAccuracy(p)) {
        bool merged = false;
        for (MediumAccuracy &g : groups) {
            if (!g.plasma && !m.plasma && g.cutoff == m.cutoff && g.bandEdge == m.bandEdge
                && std::fabs(g.eps - m.eps) <= 1e-9 * g.eps && g.fGHz == m.fGHz) {
                g.who += QStringLiteral(", ") + m.who;
                merged = true;
                break;
            }
        }
        if (!merged)
            groups << m;
    }
    for (const MediumAccuracy &m : groups) {
        const QString epsText = m.plasma ? tpl::tr("n = %1", "n = %1").arg(num(std::sqrt(m.eps)))
                                         : tpl::tr("eps %1", "eps %1").arg(num(m.eps));
        const QString where = m.bandEdge
                                  ? tpl::tr("на краю полосы сигнала %1 ГГц",
                                            "at the signal band edge %1 GHz").arg(num(m.fGHz))
                                  : tpl::tr("на %1 ГГц", "at %1 GHz").arg(num(m.fGHz));
        const QString cure = m.deltaOk > 0.0
                                 ? tpl::tr(" Для ошибки не больше 1 % шаг сетки нужен не больше "
                                           "%1 мм (сейчас %2 мм).",
                                           " For an error of at most 1 % the grid step must be at "
                                           "most %1 mm (now %2 mm).")
                                       .arg(num(m.deltaOk), num(p.delta))
                                 : QString();
        if (m.plasma) {
            if (!(m.cutoff || m.error > kGridErrorWarn))
                continue;
            const QString near = m.fUH > 0.0
                                     ? tpl::tr(" (верхнегибридный резонанс %1 ГГц)",
                                               " (upper hybrid resonance %1 GHz)").arg(num(m.fUH))
                                     : QString();
            const QString state = m.cutoff
                                      ? tpl::tr("волна там по сетке не идёт", "the wave does not propagate on the grid there")
                                      : tpl::tr("ошибка длины волны %1", "the wavelength error is %1").arg(percent(m.error));
            d->warnings << tpl::tr("плазма %1 %2%3: показатель преломления X-моды %4 — длина "
                                   "волны в n раз короче вакуумной, на неё приходится %5 шага "
                                   "сетки, %6. У резонанса это физика, а не ошибка задания, но "
                                   "сетка его не разрешит: числа около этой частоты стоит "
                                   "проверить на вдвое меньшем шаге.%7",
                                   "plasma %1 %2%3: the X-mode refractive index is %4 - the "
                                   "wavelength is n times shorter than in vacuum, it spans %5 grid "
                                   "steps, %6. Near the resonance this is physics, not a task error, "
                                   "but the grid will not resolve it: check the numbers near this "
                                   "frequency with half the step.%7")
                               .arg(m.who, where, near, epsText, num(m.cells), state, cure);
            continue;
        }
        if (m.cutoff) {
            const QString text = tpl::tr("%1 (%2) %3: волна по сетке не распространяется — на "
                                         "длину волны в среде приходится %4 шага, а нужно больше "
                                         "трёх. Ядро посчитает, но не то, что нарисовано.%5",
                                         "%1 (%2) %3: the wave does not propagate on the grid - the "
                                         "wavelength in the medium spans %4 steps, more than three "
                                         "are needed. The kernel will compute, but not what is "
                                         "drawn.%5")
                                     .arg(m.who, epsText, where, num(m.cells), cure);
            // Край полосы импульса — уровень -20 дБ: энергии там мало, это предупреждение.
            if (m.bandEdge)
                d->warnings << text;
            else
                d->errors << text;
            continue;
        }
        if (m.error > kGridErrorWarn) {
            d->warnings << tpl::tr("сетка грубая: %1 (%2) %3 — %4 шага на длину волны в среде, "
                                   "ошибка сеточной длины волны %5; на столько же сдвинутся фазы "
                                   "и резонансы. Для вакуума это число ядро показывает строкой "
                                   "«Точность» в окне «Статистика».%6",
                                   "coarse grid: %1 (%2) %3 - %4 steps per wavelength in the "
                                   "medium, the grid wavelength error is %5; phases and resonances "
                                   "shift by as much. For vacuum the kernel shows this number as "
                                   "\"Accuracy\" in the Statistics window.%6")
                                .arg(m.who, epsText, where, num(m.cells), percent(m.error), cure);
        }
    }
}

QString gridAccuracySummary(const Project &p)
{
    const QVector<MediumAccuracy> list = gridAccuracy(p);
    if (list.isEmpty())
        return {};
    QStringList parts;
    for (int i = 0; i < list.size() && i < 3; ++i) {
        const MediumAccuracy &m = list.at(i);
        const QString value = m.cutoff ? tpl::tr("волна не идёт", "no wave") : percent(m.error);
        parts << tpl::tr("%1 — %2 на %3 ГГц (%4 шага на волну)",
                         "%1 - %2 at %3 GHz (%4 steps per wave)")
                     .arg(m.who, value, num(m.fGHz), num(m.cells));
    }
    if (list.size() > 3)
        parts << tpl::tr("ещё сред: %1", "more media: %1").arg(list.size() - 3);
    return tpl::tr("Точность сетки (ошибка длины волны, худшие среды): %1",
                   "Grid accuracy (wavelength error, worst media): %1")
        .arg(parts.join(QStringLiteral("; ")));
}

} // namespace tpl
