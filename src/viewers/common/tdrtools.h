// tdrtools.h — рефлектограмма: где по длине устройства возникают отражения.

/// @file tdrtools.h
/// @brief Отражение по расстоянию, окно по времени, коэффициент отражения с окном.
///
/// Часть модуля «Общие средства вьюверов» (без Qt). Коэффициент отражения G(f) = Uo/Up берётся в полосе, где
/// падающая волна достаточно сильна, и переводится в функцию расстояния: каждая частота проходит путь со своей
/// фазовой постоянной, поэтому дисперсия волновода отражения не размывает.
#pragma once

#include <complex>
#include <utility>
#include <vector>

/// @brief Рефлектометрия.
namespace tmctdr {

using Values = std::vector<double>;
using Complex = std::complex<double>;

/// Подводящая линия.
struct Line
{
    double width = 0;   ///< ширина волновода между стенками, м
    int mode = 0;       ///< номер волны: 0 — ТЕМ, 1 — H10 и т. д.
    double eps = 1;     ///< относительная диэлектрическая проницаемость заполнения

    /// Частота отсечки, Гц; 0 — её нет.
    double cutoff() const;
    /// Фазовая постоянная, рад/м; ниже отсечки — NaN.
    double beta(double f) const;
    /// Групповая скорость, м/с; ниже отсечки — NaN.
    double velocity(double f) const;
};

/// Окно по времени с плавными краями.
struct Gate
{
    double from = 0, to = 0;    ///< с; `to` не больше `from` — окна нет
    double edge = 0;            ///< длительность каждого края, с; края лежат снаружи участка
    bool on() const { return to > from; }
    /// Множитель сигнала, 0…1.
    double at(double t) const;
};

/// Отношение отклика к падающей волне по частоте.
struct Response
{
    double f0 = 0, df = 0;      ///< первая частота и шаг, Гц
    std::vector<Complex> value; ///< Uo/Up
    Values freq;                ///< частоты, Гц, если шаг неравномерный; пусто — `f0 + df * k`
    double at(size_t k) const { return freq.empty() ? f0 + df * double(k) : freq[k]; }
    double upper() const { return value.empty() ? f0 : at(value.size() - 1); }
};

/// @brief Отклик из готовых значений S11 на отдельных частотах.
/// @param[in] freq  частоты, Гц, в любом порядке
/// @param[in] s     S11, столько же; нечисла, повторы частот и частоты не выше отсечки пропускаются
/// @param[in] line  линия
/// @return Меньше трёх точек — непригоден: `profile` даст нули, `reach` — 0.
Response sampled(const Values &freq, const std::vector<Complex> &s, const Line &line);

/// @brief Наибольшее расстояние, определяемое однозначно, м: при шаге частоты Δf в линии ТЕМ это v/(passes·Δf).
///
/// Отражение с большего расстояния показывается ближе настоящего. В волноводе шаг фазовой постоянной неодинаков, берётся
/// наибольший.
double reach(const Response &r, const Line &line, int passes);

/// @brief Слабее этого от главного отражения — боковые выбросы преобразования, дБ.
inline constexpr double echoFloor(bool smooth) { return smooth ? -26 : -12; }

/// @brief Отношение спектров в полосе, где |Up| не слабее `levelDb` от своего максимума и волна распространяется.
/// @param[in] t        время, с, по возрастанию
/// @param[in] up       падающая волна
/// @param[in] uo       отклик
/// @param[in] line     линия
/// @param[in] gate     окно, накладывается на отклик
/// @param[in] levelDb  уровень полосы, дБ, отрицательный
/// @return Пустое — падающей волны в полосе нет.
Response response(const Values &t, const Values &up, const Values &uo, const Line &line, const Gate &gate, double levelDb);

/// @brief Отклик по расстоянию: одиночное отражение R на расстоянии z даёт в этой точке |R|.
/// @param[in] r       отклик по частоте
/// @param[in] line    линия
/// @param[in] z       расстояния, м
/// @param[in] passes  2 — отражение (туда и обратно), 1 — прошедшая волна
/// @param[in] smooth  true — спектр сглаживается окном Хэннинга: боковые выбросы −31 дБ вместо −13 дБ, пик вдвое шире
/// @return Модуль в каждой точке.
Values profile(const Response &r, const Line &line, const Values &z, int passes, bool smooth);

/// @brief Расстояние, на котором два отражения ещё видны порознь, м; 0 — полосы нет.
double resolution(const Response &r, const Line &line, int passes, bool smooth);

/// Отражение.
struct Echo
{
    double z = 0;       ///< м
    double level = 0;   ///< модуль
};
/// @brief Наибольшие максимумы не ближе `apart` друг к другу и не слабее `floorDb` от главного, по расстоянию.
std::vector<Echo> echoes(const Values &z, const Values &level, double floorDb, double apart, int most = 12);

/// @brief Окно вокруг первого отражения: от его начала до минимума огибающей перед следующим.
/// @param[in] t         время, с
/// @param[in] envelope  огибающая отклика
/// @param[in] floorDb   слабее этого от максимума — не отражение
/// @param[in] apart     длительность импульса, с: ближе — то же отражение
/// @param[in] after     раньше этого времени отклики не рассматриваются: ядро согласует порт на одной частоте, и у короткого
///                      импульса порт сам даёт отклик одновременно с падающей волной
/// @return Выключенное окно — отражений нет.
Gate firstEcho(const Values &t, const Values &envelope, double floorDb, double apart, double after = 0);

} // namespace tmctdr
