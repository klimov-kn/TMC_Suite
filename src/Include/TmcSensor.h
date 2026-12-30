/// @file TmcSensor.h
/// @brief Датчики поля: строки `SENSOR`, `SENSOR_ARC`, `SENSOR_LINE` секции `#OUTPUT` и запись файлов `.sns`.
///
/// Часть библиотеки TMCIndan, общая для ядер H и X. Датчик только читает узлы сетки: схема расчёта не
/// меняется, файлы `.t` и `.s` с датчиком и без него совпадают.
/// - `SENSOR имя; x; y; [величины;]` — точка: U и накопленные разности соседей (из них — E, H, вектор Пойнтинга);
/// - `SENSOR_ARC имя; xc; yc; R; fi1; fi2; dfi; [величины;]` — точки на дуге, углы в градусах от оси X против
///   часовой стрелки: U каждой точки;
/// - `SENSOR_LINE имя; x1; y1; x2; y2; [величины;]` — поток мощности через отрезок (Вт на метр по z), положителен
///   вправо от направления «точка 1 — точка 2» (для отрезка снизу вверх — вдоль +X).
///
/// Координаты — в LONG_UNIT задания. «Величины» — слова через запятую (E,H,S,...): подсказка программе просмотра,
/// какие графики открыть; ядро их не разбирает, только переписывает в файл.
#ifndef TMC_SENSOR_H__
#define TMC_SENSOR_H__

#include <vector>
#include <TmcLibError.h>
#include <TmcSensorField.h>

#define CTMCRTH_SENSOROUT_ID      "SENSOR "			///< датчик-точка
#define CTMCRTH_SENSORARCOUT_ID   "SENSOR_ARC "		///< датчики по дуге
#define CTMCRTH_SENSORLINEOUT_ID  "SENSOR_LINE "	///< поток через отрезок

/// Датчик, прочитанный из задания.
struct CTmcSensorSpec
{
	enum Kind { POINT, ARC, LINE };
	Kind nKind;			///< вид датчика
	CString csName;		///< имя: латинские буквы, цифры, `_`, `-`
	CString csShow;		///< величины для программы просмотра, как в задании
	double dPar[6];		///< числа строки по порядку, в единицах задания
};

/// @brief Разбирает строку датчика секции `#OUTPUT`.
/// @param[in]     csCh   строка задания
/// @param[in,out] v      список датчиков шага
/// @param[in,out] cErr   ошибка разбора
/// @return TRUE — это строка датчика (разобрана или с ошибкой), FALSE — другое слово.
BOOL TmcReadSensor( const CString &csCh, std::vector<CTmcSensorSpec> &v, CTmcLibError &cErr );

/// @brief Удаляет файлы датчиков прошлого запуска этого же задания (датчик могли убрать из задания).
///
/// Удаляются только `<FILE>_<имя>.sns`, у которых имя в заголовке совпадает с именем в названии файла.
/// @param[in] csFileT  файл `.t` шага
void TmcDeleteSensorFiles( const CString &csFileT );

/// @brief Запись датчиков шага во время расчёта. Принадлежит `CTmcRTHRectNode`.
///
/// Порядок вызовов: `Prepare` (сетка известна) -> `Open` (среда узлов
/// окончательная) -> `Record` на каждом подтакте -> `Close`. После остановки и продолжения `Record` сам
/// открывает файлы на дозапись.
class CTmcSensorRecorder
{
public:
	CTmcSensorRecorder();
	~CTmcSensorRecorder();
	/// Закрывает файлы и забывает датчики.
	void Clear( void );
	/// @brief Находит узлы датчиков.
	/// @param[in] v               датчики шага
	/// @param[in] nX, nY          узлов по осям
	/// @param[in] dDelta          шаг сетки, м
	/// @param[in] dXmin, dYmin    угол области, м
	/// @param[in] dLong           LONG_UNIT, м
	/// @param[in,out] cErr        датчик вне области — ошибка
	/// @param[out] csWarn         часть точек дуги вне области — предупреждение
	void Prepare( const std::vector<CTmcSensorSpec> &v, int nX, int nY, double dDelta, double dXmin, double dYmin,
		double dLong, CTmcLibError &cErr, CString &csWarn );
	/// @brief Берёт среду узлов и создаёт файлы с заголовками.
	/// @param[in] prY       проводимости узлов
	/// @param[in] nStep     значений на узел: 2 — H-ядро, 6 — X-ядро
	/// @param[in] csFileT   файл `.t` шага (от него — имена файлов датчиков)
	/// @param[in] dT        подтакт, с
	/// @param[in] dFreq     FREQ, Гц
	/// @param[in] csLong, dLong, csTime, dTime   единицы задания
	/// @param[in,out] cErr   файл не создан
	/// @param[out] csWarn    датчик X-ядра в среде — предупреждение
	void Open( const _real *prY, int nStep, const CString &csFileT, double dT, double dFreq,
		const CString &csLong, double dLong, const CString &csTime, double dTime, CTmcLibError &cErr, CString &csWarn );
	/// @brief Пишет значения подтакта.
	/// @param[in] prU     напряжения узлов
	/// @param[in] nLayer  ячейка узла, записанная на этом подтакте
	/// @param[in] nT, dTCur   номер подтакта и его время, с
	void Record( const _ELEM_VAL_RTH *prU, int nLayer, int nT, double dTCur, CTmcLibError &cErr );
	/// Видеокарта: значения подтакта придут с карты позже, запомнить, что они ещё не записаны.
	void SetPending( int nLayer, int nT, double dTCur ) { nPLayer = nLayer; nPT = nT; dPT = dTCur; }
	/// Записывает отложенный подтакт (узлы датчиков уже скопированы с карты).
	void RecordPending( const _ELEM_VAL_RTH *prU, CTmcLibError &cErr );
	/// Узлы, которые датчики читают (для выборки с видеокарты и проверки блоков).
	const std::vector<TmcIdx> & GetNodes( void ) const { return vNodes; }
	/// Имя датчика, который читает узел; для сообщений.
	CString GetNameByNode( TmcIdx n ) const;
	/// @brief Список датчиков для файла топологии: виды, имена и места, метры. FieldView рисует по нему значки.
	/// @return Строки от `#SensorListBegin` до `#SensorListEnd` с предшествующим концом строки; без датчиков — пусто.
	///
	/// Пишется после всех сеток файла `.tt`: прежние программы читают файл до сеток и список не замечают.
	CString GetTopologyList( void ) const;
	/// Есть ли датчики.
	BOOL IsOn( void ) const { return !vS.empty(); }
	/// Закрывает файлы.
	void Close( void );

private:
	struct Point { TmcIdx n; double dX, dY, dFi, dW, dU, dSX, dSY; CTmcSensorMedium cM; CTmcSensorField cF; };
	struct Sensor { CTmcSensorSpec cS; CString csFile; FILE *fp; BOOL bStarted; double dNx, dNy; std::vector<Point> vP; };
	std::vector<Sensor> vS;
	std::vector<TmcIdx> vNodes;
	int nX1, nUStep;		// узлов по x; значений на узел
	double dDelta1;			// шаг сетки, м
	int nPLayer, nPT;		// отложенный подтакт; nPLayer < 0 — нет
	double dPT;
	time_t tFlush;			// время последнего сброса на диск
	CTmcSensorRecorder( const CTmcSensorRecorder & );				// не копируется: держит открытые файлы
	CTmcSensorRecorder & operator=( const CTmcSensorRecorder & );
};

#endif
