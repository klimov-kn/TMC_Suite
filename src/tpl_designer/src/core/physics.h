/// @file physics.h
/// @brief Справочные формулы среды и волновода: плазменная и циклотронная частоты,
///        полосы непрозрачности X-моды, отсечки H10/H20.
///
/// Часть ядра TPL Designer (только заголовок). Используется валидатором, калькулятором
/// среды и подсказками интерфейса. Единицы: размеры — мм, частоты — ГГц, N — м^-3, B — Тл.
/// @see https://www.tamic.ru/docs/theory/plasma.html#plasma-frequency
#pragma once

#include <cmath>
#include <complex>

/// Формулы среды и волновода — одни и те же для валидатора и для калькулятора в GUI.
///
/// Живут в ядре, а не в диалоге, потому что валидатор обязан предупреждать теми же
/// числами, которые пользователь видит в калькуляторе. Разъехавшиеся формулы — это
/// «программа сказала одно, а посчиталось другое», то есть ровно та ошибка, ради
/// которой проект и затевался.
///
/// Заголовок сделан header-only намеренно: `src/core/CMakeLists.txt` перечисляет
/// исходники поимённо, и новый .cpp потребовал бы его править.
namespace tpl {

/// Скорость света в мм*ГГц: даёт частоту в ГГц, когда размер задан в мм.
/// ⚠️ Легко ошибиться на 1000x, взяв км/с.
constexpr double kLightSpeed = 299.792458;

/// f_p [Гц] = 8.9788 * sqrt(N), N в м^-3 (СИ).
/// Проверка: N = 3.1e17 -> 5.0 ГГц — ровно та плазма, на которой считаются ЛР2.
constexpr double kPlasmaK = 8.9788;

/// f_ce [Гц] = 2.79925e10 * B, B в Тесла. Проверка: B = 0.071 Тл -> 1.99 ГГц.
constexpr double kCyclotronK = 2.79925e10;

/// Плазменная частота, ГГц, по концентрации в м^-3.
/// @brief Вычисляет плазменную частоту fp = 8.9788 * sqrt(N).
/// @param[in] n  концентрация электронов N, м^-3.
/// @return fp, ГГц; 0 при `n <= 0`.
/// @see https://www.tamic.ru/docs/theory/plasma.html#plasma-frequency
inline double plasmaFreqGHz(double n)
{
    return n > 0.0 ? kPlasmaK * std::sqrt(n) / 1e9 : 0.0;
}

/// Обратный ход: какая концентрация даёт заданную плазменную частоту.
/// @brief Вычисляет концентрацию N = (fp / 8.9788)^2 по плазменной частоте.
/// @param[in] fGHz  плазменная частота fp, ГГц.
/// @return N, м^-3; 0 при `fGHz <= 0`.
inline double concentrationForFreqGHz(double fGHz)
{
    const double fp = fGHz * 1e9;
    return fp > 0.0 ? std::pow(fp / kPlasmaK, 2.0) : 0.0;
}

/// Циклотронная частота, ГГц, по индукции в Тесла.
/// @brief Вычисляет циклотронную частоту fce = 2.79925e10 * |B|.
/// @param[in] b  индукция подмагничивающего поля B, Тл (знак не важен).
/// @return fce, ГГц.
/// @see https://www.tamic.ru/docs/theory/plasma.html#cyclotron
inline double cyclotronFreqGHz(double b)
{
    return kCyclotronK * std::fabs(b) / 1e9;
}

/// Обратный ход: какое поле даёт заданную циклотронную частоту.
/// @brief Вычисляет индукцию B = fce / 2.79925e10 по циклотронной частоте.
/// @param[in] fGHz  циклотронная частота fce, ГГц.
/// @return B, Тл.
inline double fieldForFreqGHz(double fGHz)
{
    return fGHz * 1e9 / kCyclotronK;
}

/// Характерные частоты замагниченной плазмы, ГГц.
///
/// X-мода (E перпендикулярно B) НЕ распространяется в двух полосах:
///   f < f_L                и                f_UH < f < f_R.
/// Без подмагничивания (B = 0) все три частоты вырождаются в f_p, и остаётся
/// единственная отсечка f < f_p — привычный случай изотропной плазмы.
/// @brief Характерные частоты холодной подмагниченной плазмы (все в ГГц).
/// @see https://www.tamic.ru/docs/theory/plasma.html#cutoffs
struct PlasmaBands {
    double fp = 0.0;  ///< плазменная
    double fce = 0.0; ///< циклотронная
    double fL = 0.0;  ///< нижняя отсечка (левая)
    double fR = 0.0;  ///< верхняя отсечка (правая)
    double fUH = 0.0; ///< верхний гибридный резонанс
};

/// @brief Вычисляет характерные частоты плазмы по N и B.
///
/// fL,R = sqrt(fce^2/4 + fp^2) -+ fce/2;  fUH = sqrt(fp^2 + fce^2).
/// @param[in] n  концентрация электронов, м^-3.
/// @param[in] b  индукция поля, Тл.
/// @return Набор частот fp, fce, fL, fR, fUH, ГГц.
/// @see https://www.tamic.ru/docs/theory/plasma.html#cutoffs
inline PlasmaBands plasmaBands(double n, double b)
{
    PlasmaBands r;
    r.fp = plasmaFreqGHz(n);
    r.fce = cyclotronFreqGHz(b);
    const double root = std::sqrt(r.fce * r.fce / 4.0 + r.fp * r.fp);
    r.fL = root - r.fce / 2.0;
    r.fR = root + r.fce / 2.0;
    r.fUH = std::sqrt(r.fp * r.fp + r.fce * r.fce);
    return r;
}

/// Непрозрачна ли плазма для X-моды на этой частоте.
/// @brief Проверяет, попадает ли частота в полосу непрозрачности X-моды (f < fL или fUH < f < fR).
/// @param[in] pb    характерные частоты плазмы (`plasmaBands`).
/// @param[in] fGHz  частота, ГГц.
/// @return true — волна не распространяется; false — прозрачно (в том числе при fp = 0).
inline bool isPlasmaOpaque(const PlasmaBands &pb, double fGHz)
{
    if (pb.fp <= 0.0)
        return false; // плазмы нет — прозрачно всегда
    if (fGHz < pb.fL)
        return true;
    return fGHz > pb.fUH && fGHz < pb.fR;
}

/// Отсечка волны H10 в волноводе шириной a (мм), ГГц. Ниже неё волна не пойдёт.
/// @brief Вычисляет критическую частоту H10: fc = c / (2 * a * sqrt(eps)).
/// @param[in] aMm  ширина волновода (апертура входа), мм.
/// @param[in] eps  относительная проницаемость заполнения (не добавка); `<= 0` заменяется на 1e-6.
/// @return fc10, ГГц.
/// @see https://www.tamic.ru/docs/theory/ports.html#modes
inline double cutoffH10(double aMm, double eps = 1.0)
{
    const double nRefr = std::sqrt(eps > 0.0 ? eps : 1e-6);
    return kLightSpeed / (2.0 * aMm * nRefr);
}

/// Отсечка H20: выше неё вход многомодовый и S-матрица смысла не имеет.
/// @brief Вычисляет критическую частоту H20 (вдвое выше H10).
/// @param[in] aMm  ширина волновода, мм.
/// @param[in] eps  относительная проницаемость заполнения.
/// @return fc20, ГГц.
inline double cutoffH20(double aMm, double eps = 1.0)
{
    return 2.0 * cutoffH10(aMm, eps);
}

/// Электрическая постоянная, Ф/м.
constexpr double kEps0 = 8.8541878128e-12;

/// 2*pi.
constexpr double kTwoPi = 6.283185307179586;

/// Квадрат показателя преломления X-волны холодной плазмы СО столкновениями.
///
/// n^2 = 1 - X (U - X) / (U (U - X) - Y^2), X = (fp/f)^2, Y = fce/f, U = 1 - jZ, Z = nu/(2 pi f)
/// (формула Эпплтона — Хартри для волны поперёк B с E поперёк B). Временной множитель exp(+j w t):
/// у поглощающей среды мнимая часть отрицательная. Без поля B это модель Друде: 1 - X/U.
/// @brief Вычисляет комплексное n^2 X-волны с частотой столкновений.
/// @param[in] fpGHz   плазменная частота, ГГц.
/// @param[in] fceGHz  циклотронная частота, ГГц.
/// @param[in] nu      частота столкновений электронов, 1/с.
/// @param[in] fGHz    частота волны, ГГц (> 0).
/// @return n^2; бесконечность — ровно верхний гибридный резонанс без столкновений.
/// @see https://www.tamic.ru/docs/theory/plasma.html#cutoffs
inline std::complex<double> xModeEpsilon(double fpGHz, double fceGHz, double nu, double fGHz)
{
    using C = std::complex<double>;
    if (!(fGHz > 0.0) || !(fpGHz > 0.0))
        return C(1.0, 0.0);
    const double x = (fpGHz / fGHz) * (fpGHz / fGHz);
    const double y = fceGHz / fGHz;
    const C u(1.0, -nu / (kTwoPi * fGHz * 1e9));
    if (y == 0.0)
        return 1.0 - x / u;
    const C den = u * (u - x) - y * y;
    if (std::abs(den) == 0.0)
        return C(HUGE_VAL, 0.0);
    return 1.0 - x * (u - x) / den;
}

/// Чем заменить столкновения в задании: ядро X считает плазму без столкновений, а потери
/// вводит проводимостью sigma (блоки `*_STAT_S`), одинаковой на всех частотах.
/// @brief Концентрация и проводимость, равносильные плазме со столкновениями на одной частоте.
struct CollisionLoss {
    double n = 0.0;     ///< концентрация для блока `*_STAT_N`, м^-3
    double sigma = 0.0; ///< проводимость для блока `*_STAT_S`, См/м
};

/// @brief Пересчитывает частоту столкновений в N и sigma для задания (модель Друде).
///
/// eps = 1 - wp^2/(w^2 + nu^2) - j (nu/w) wp^2/(w^2 + nu^2), поэтому
/// N' = N w^2/(w^2 + nu^2), sigma = eps0 wp^2 nu/(w^2 + nu^2).
/// ⚠️ Точно без поля B и только на частоте `fGHz`: у ядра sigma и N' от частоты не зависят.
/// С полем B — приближение: столкновения входят в тензор плазмы, а не добавляются к нему.
/// @param[in] n     концентрация электронов, м^-3.
/// @param[in] nu    частота столкновений, 1/с.
/// @param[in] fGHz  рабочая частота, ГГц (> 0).
/// @return N' и sigma; при `nu <= 0` или `n <= 0` — исходная N и нулевая sigma.
inline CollisionLoss collisionLoss(double n, double nu, double fGHz)
{
    CollisionLoss r;
    r.n = n;
    if (!(nu > 0.0) || !(n > 0.0) || !(fGHz > 0.0))
        return r;
    const double w = kTwoPi * fGHz * 1e9;
    const double wp = kTwoPi * plasmaFreqGHz(n) * 1e9;
    const double d = w * w + nu * nu;
    r.n = n * w * w / d;
    r.sigma = kEps0 * wp * wp * nu / d;
    return r;
}

/// @brief Обратный пересчёт: частота столкновений по N и sigma задания на частоте `fGHz`.
///
/// Из формул `collisionLoss`: nu/w = sigma w / (eps0 wp'^2), где wp' — по N' задания.
/// @param[in] nTask  концентрация из задания N', м^-3.
/// @param[in] sigma  проводимость из задания, См/м.
/// @param[in] fGHz   рабочая частота, ГГц.
/// @return nu, 1/с; 0 — потерь или плазмы нет.
inline double collisionFreq(double nTask, double sigma, double fGHz)
{
    if (!(nTask > 0.0) || !(sigma > 0.0) || !(fGHz > 0.0))
        return 0.0;
    const double w = kTwoPi * fGHz * 1e9;
    const double wp = kTwoPi * plasmaFreqGHz(nTask) * 1e9;
    return sigma * w * w / (kEps0 * wp * wp);
}

/// @brief Тангенс угла потерь диэлектрика по проводимости: tg d = sigma / (w eps0 eps).
/// @param[in] sigma  проводимость, См/м.
/// @param[in] eps    относительная проницаемость (> 0).
/// @param[in] fGHz   частота, ГГц (> 0).
/// @return tg d; 0 при неверных аргументах.
inline double lossTangent(double sigma, double eps, double fGHz)
{
    return eps > 0.0 && fGHz > 0.0 ? sigma / (kTwoPi * fGHz * 1e9 * kEps0 * eps) : 0.0;
}

/// @brief Проводимость, дающая заданный tg d на частоте `fGHz`: sigma = w eps0 eps tg d.
///
/// ⚠️ У ядра sigma постоянна по частоте, поэтому tg d на свипе убывает как 1/f.
/// @param[in] tanD  тангенс угла потерь.
/// @param[in] eps   относительная проницаемость (> 0).
/// @param[in] fGHz  частота, ГГц.
/// @return sigma, См/м.
inline double sigmaForLossTangent(double tanD, double eps, double fGHz)
{
    return eps > 0.0 && fGHz > 0.0 ? tanD * kTwoPi * fGHz * 1e9 * kEps0 * eps : 0.0;
}

/// @brief Затухание плоской волны в среде: 8.686 * k0 * |Im n|.
/// @param[in] eps   комплексная проницаемость (Im <= 0).
/// @param[in] fGHz  частота, ГГц.
/// @return Затухание, дБ/мм.
inline double attenuationDbPerMm(std::complex<double> eps, double fGHz)
{
    return 8.685889638 * kTwoPi * fGHz / kLightSpeed * std::fabs(std::sqrt(eps).imag());
}

} // namespace tpl
