/// @file TmcSensorField.h
/// @brief Датчик поля: формат файла `.sns` и пересчёт величин узла в поле — общие для ядер и программ просмотра.
///
/// Ядро во время расчёта пишет для узла датчика напряжение U и накопленные разности соседей
/// SX = сумма (U справа - U слева), SY = сумма (U сверху - U снизу). Поле по ним получает программа
/// просмотра (или само ядро — для потока через линию) классом `CTmcSensorField`.
///
/// Масштаб: E = g*U, g = `TmcSensorScale`. Узлы входа нормированы условием sum(r^2)*y*Delta^2 = 1, и напряжение
/// узла при той же падающей волне зависит от шага сетки; с множителем g падающая волна Up(t) несёт мощность Up^2 Вт
/// на метр по z, а поле от сетки не зависит. В файле — U без множителя (мощность линии — уже в Вт/м).
/// H-ядро (Ez, Hx, Hy): Ez = U; mu0*dHy/dt = dEz/dx, mu0*dHx/dt = -dEz/dy — формулы (2.7) пособия
/// К. Н. Климова «Численное электродинамическое моделирование неоднородной плазмы» (2025).
/// X-ядро (Hz, Ex, Ey): Hz = U/Z0; eps0*dEx/dt = dHz/dy, eps0*dEy/dt = -dHz/dx — (3.11) того же пособия для вакуума.
///
/// > ⚠️ Уточнить у автора (К. Н. Климов): X-ядро внутри диэлектрика и плазмы. Схема на границе сред сшивает разности
/// > узлов без множителя 1/eps, поэтому E по (3.12) в среде не сохраняет поток энергии (при eps = 4 он в 4 раза меньше
/// > прошедшего через порт). Здесь в среде берутся разности схемы: вектор Пойнтинга и поток верны (сходятся с портами),
/// > а E и H по отдельности в среде X-ядра — предварительные; программы об этом предупреждают.
///
/// Заголовок не зависит от MFC и Qt.
#ifndef TMC_SENSOR_FIELD_H__
#define TMC_SENSOR_FIELD_H__

/// Первая строка файла датчика.
#define TMC_SENSOR_FILE_ID   "TMC sensor data file, format 1"
/// Расширение файла датчика (имя файла: `<FILE>_<имя датчика>.sns`).
#define TMC_SENSOR_FILE_EXT  ".sns"
/// Волновое сопротивление вакуума, Ом.
#define TMC_SENSOR_Z0        376.730313
/// Порог |E| (Вт^0,5*Ом^0,5/м при Up порядка 1), с которого начинается запись.
#define TMC_SENSOR_THRESHOLD 1.e-6

#include <math.h>

/// @brief Множитель перевода напряжения узла в поле E.
/// @param[in] dDelta  шаг сетки, м
/// @return g = sqrt( sqrt(2)*Z0*Delta ): падающая волна Up несёт мощность Up^2 Вт/м.
inline double TmcSensorScale( double dDelta ) { return sqrt( 1.4142135623730951*TMC_SENSOR_Z0*dDelta ); }

/// Среда узла датчика (для сообщений и волнового сопротивления).
struct CTmcSensorMedium
{
	double dEps;	///< относительная диэлектрическая проницаемость (без плазмы)
	double dY;		///< сеточные потери Y = 2*dT*sigma/eps0 (X-ядро; в H-ядре 0)
	double dPlasma;	///< модуль отрицательного шлейфа узла: 0 — плазмы нет
	/// Вакуум.
	CTmcSensorMedium() : dEps( 1.0 ), dY( 0.0 ), dPlasma( 0.0 ) {}
	/// Узел в вакууме.
	bool IsVacuum() const { return ( fabs( dEps - 1. ) < 1e-9 )&&( dY == 0.0 )&&( dPlasma == 0.0 ); }
};

/// @brief Поле в узле датчика по последовательности U, SX, SY.
///
/// Поперечные компоненты определены между подтактами; значение на подтакте — среднее двух соседних, поэтому E, H и
/// поток энергии отнесены к одному моменту времени.
class CTmcSensorField
{
public:
	/// @param[in] bXKernel  true — X-ядро (узел хранит Hz), false — H-ядро (узел хранит Ez)
	/// @param[in] dCourant  c*dT/Delta
	/// @param[in] dScale    множитель `TmcSensorScale`
	CTmcSensorField( bool bXKernel = false, double dCourant = 0.0, double dScale = 1.0 )
		: bX( bXKernel ), dK( 0.5*dCourant*dScale ), dG( dScale ), bFirst( true ), dSX( 0 ), dSY( 0 ), dA( 0 ), dB( 0 ), dU( 0 ) {}

	/// @brief Принимает величины очередного подтакта.
	/// @param[in] dUn          напряжение узла
	/// @param[in] dSXn, dSYn   накопленные разности соседей на том же подтакте
	void Step( double dUn, double dSXn, double dSYn )
	{
		// первая запись: предыдущего значения нет, поле до неё ниже порога записи
		dA = dK*( bFirst ? dSXn : 0.5*( dSX + dSXn ) );
		dB = dK*( bFirst ? dSYn : 0.5*( dSY + dSYn ) );
		dSX = dSXn; dSY = dSYn; dU = dG*dUn;
		bFirst = false;
	}
	double Ex() const { return bX ? dB : 0.0; }						///< Ex, В/м при мощности входа Up^2 Вт/м
	double Ey() const { return bX ? -dA : 0.0; }					///< Ey, В/м
	double Ez() const { return bX ? 0.0 : dU; }						///< Ez, В/м
	double Hx() const { return bX ? 0.0 : -dB/TMC_SENSOR_Z0; }		///< Hx, А/м
	double Hy() const { return bX ? 0.0 : dA/TMC_SENSOR_Z0; }		///< Hy, А/м
	double Hz() const { return bX ? dU/TMC_SENSOR_Z0 : 0.0; }		///< Hz, А/м
	double Sx() const { return -dU*dA/TMC_SENSOR_Z0; }				///< вектор Пойнтинга, x, Вт/м^2 (в обоих ядрах)
	double Sy() const { return -dU*dB/TMC_SENSOR_Z0; }				///< вектор Пойнтинга, y, Вт/м^2

private:
	bool bX;			// X-ядро
	double dK;			// c*dT/(2*Delta) с масштабом
	double dG;			// масштаб
	bool bFirst;		// ещё не было ни одного подтакта
	double dSX, dSY;	// суммы прошлого подтакта
	double dA, dB;		// накопленные d/dx и d/dy на подтакте
	double dU;			// E узла (H-ядро) или Z0*Hz (X-ядро)
};

#endif
