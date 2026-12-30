// TmcPhaseView.h — вид фазы на графике TMCGROUT.
//
// Прежний график фазы показывает arg S в одном обороте (0 … -360°), а кривые-выражения —
// с разворотом. Здесь к нему добавлены другие виды той же фазы: приведённая к +-180°,
// непрерывная, групповая задержка и отклонение от линейной фазы. Вид «как раньше»
// оставляет точки графика нетронутыми.

/// @file TmcPhaseView.h
/// @brief Вид фазы на графике: +-180°, непрерывная, групповая задержка, отклонение от линейной.
///
/// Часть модуля «Вьювер TMCGROUT». Выбор общий для всех окон программы и хранится в её
/// настройках, а не в документе `.soc`: документы по-прежнему открываются прежними версиями.
/// @see https://www.tamic.ru/docs/code/tmcgrout.html#phase-view
#pragma once

#include <Tmcgrviw.h>

#include <vector>

/// @brief Вид фазы. Числа хранятся в настройках — менять нельзя.
enum TmcPhaseView
{
    /// Как раньше: точки графика не меняются.
    TMC_PHASE_LEGACY = 0,
    /// Приведённая к (-180°, 180°].
    TMC_PHASE_WRAPPED = 1,
    /// Непрерывная (развёрнутая с порогом в пол-оборота).
    TMC_PHASE_CONTINUOUS = 2,
    /// Групповая задержка, нс.
    TMC_PHASE_DELAY = 3,
    /// Отклонение от прямой, проведённой по видимым точкам.
    TMC_PHASE_DEVIATION = 4
};

/// Выбранный вид фазы (`TmcPhaseView`); меняет меню Config.
extern int g_nTmcPhaseView;

/// @brief Сообщает, заменяет ли выбранный вид точки графика.
/// @param[in] nYType  величина оси Y (`TMC_GR_TYPE_*`)
/// @param[in] nXType  единицы оси X (`TMC_GR_TYPE_F*`)
/// @return true — ось Y показывает фазу и вид отличается от прежнего. В единицах X пользователя
///         доступен только вид +-180°: переход через 2*pi там неизвестен, разворот запрещён.
bool TmcPhaseViewActive( int nYType, int nXType );

/// @brief Возвращает подпись оси Y с учётом вида фазы.
/// @param[in] pszLegacy  прежняя подпись
/// @param[in] nYType     величина оси Y
/// @param[in] nXType     единицы оси X
/// @return `pszLegacy`, если вид не действует; иначе подпись вида (постоянная строка).
const char *TmcPhaseViewName( const char *pszLegacy, int nYType, int nXType );

/// @brief Возвращает замечание для строки состояния.
/// @param[in] nYType  величина оси Y
/// @param[in] nXType  единицы оси X
/// @return Редкий шаг по частоте, запрет разворота в единицах пользователя или пустая строка.
const char *TmcPhaseViewNote( int nYType, int nXType );

/// @brief Заменяет ординаты показываемых графиков выбранным видом фазы и пересчитывает диапазон Y.
///
/// Вызывается после подготовки прежних точек. Исходные данные документа не меняются. Фаза
/// кривой-выражения берётся со стандартным разворотом каждого файла выражения. Точке без
/// фазы (S = 0) даётся ордината соседней точки.
/// @param[in]     doc    графики документа
/// @param[in,out] win    подготовленные графики вида
/// @param[out]    pdMin  наименьшая ордината видимых по X точек; FLT_MAX — точек нет
/// @param[out]    pdMax  наибольшая ордината; -FLT_MAX — точек нет
void TmcPhaseViewApply( const TMC_GR_DOC &doc, TMC_GR_WINDOW &win, double *pdMin, double *pdMax );

/// @brief Считает непрерывную фазу графика документа.
/// @param[in] g        график документа
/// @param[in] nPoint   число точек
/// @param[in] radians  true — радианы, false — градусы
/// @param[in] user     true — ось X в единицах пользователя: фаза кривой-выражения без разворота
/// @return Фаза по точкам; NaN — фаза не определена (S = 0 или элемент не рассчитан).
std::vector<double> TmcPhaseCurve( const TMC_GR_DOC1 &g, int nPoint, bool radians, bool user );
