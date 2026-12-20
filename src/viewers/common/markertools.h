// markertools.h — маркеры обычного графика: поиск точек кривых.

/// @file markertools.h
/// @brief Маркеры обычных графиков: ближайшая точка, выбор кривой указателем, наибольшее и наименьшее значение.
///
/// Часть модуля «Общие средства вьюверов» (без Qt и слоя MFC). Значения берутся из уже построенных
/// кривых: маркер показывает то, что нарисовано.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#markers
#pragma once

#include <cstddef>
#include <vector>

/// @brief Маркеры обычных графиков.
namespace tmcmark {

/// @brief Построенная кривая; данные принадлежат виду и действительны до следующего перестроения графика.
struct Curve
{
    /// Номер кривой в документе.
    int id = 0;
    /// Число точек; 0 — кривая скрыта или не прочитана.
    int count = 0;
    /// Аргумент точек в единицах СИ: время, с; частота, Гц; угол, радианы.
    const double *param = nullptr;
    /// Координаты точек в единицах осей: x0, y0, x1, y1, ...
    const double *xy = nullptr;

    /// @brief Абсцисса точки.
    /// @param[in] i  номер точки
    /// @return Значение оси X.
    double x(int i) const { return xy[2 * std::size_t(i)]; }
    /// @brief Ордината точки.
    /// @param[in] i  номер точки
    /// @return Значение оси Y.
    double y(int i) const { return xy[2 * std::size_t(i) + 1]; }
};

/// @brief Маркер. Хранит аргумент, а не номер точки: после нового расчёта с другим шагом он остаётся на своём месте.
struct Marker
{
    /// Номер кривой (`Curve::id`).
    int curve = 0;
    /// Аргумент точки (`Curve::param`).
    double param = 0;
};

/// @brief Маркеры одного графика.
struct Set
{
    /// Маркеры в порядке номеров.
    std::vector<Marker> list;
    /// Выбранный маркер, с 0; -1 — маркеров нет.
    int nSelected = -1;
    /// Наибольшая ширина строки отсчёта с тех пор, как поставлен первый маркер, 0.01 мм.
    int nWidth = 0;
};

/// @brief Область графика: диапазоны осей и место на экране.
struct Frame
{
    /// @name Диапазоны осей, единицы осей
    ///@{
    double xmin = 0, xmax = 1, ymin = 0, ymax = 1;
    ///@}
    /// @name Место на экране, пиксели; `top` меньше `bottom`
    ///@{
    double left = 0, top = 0, right = 1, bottom = 1;
    ///@}

    /// @brief Переводит абсциссу в пиксели.
    /// @param[in] x  значение оси X
    /// @return Пиксели от левого края рисунка.
    double px(double x) const { return left + (x - xmin) / (xmax - xmin) * (right - left); }
    /// @brief Переводит ординату в пиксели; за пределами оси кривая рисуется по краю области.
    /// @param[in] y  значение оси Y
    /// @return Пиксели от верхнего края рисунка.
    double py(double y) const;
    /// @brief Переводит пиксели в абсциссу.
    /// @param[in] p  пиксели от левого края рисунка
    /// @return Значение оси X.
    double toX(double p) const { return xmin + (p - left) / (right - left) * (xmax - xmin); }
    /// @brief Проверяет, попадает ли точка экрана в область графика.
    /// @param[in] p  пиксели по горизонтали
    /// @param[in] q  пиксели по вертикали
    /// @return true — точка внутри или на границе.
    bool contains(double p, double q) const { return p >= left && p <= right && q >= top && q <= bottom; }
};

/// @brief Находит кривую по номеру.
/// @param[in] curves  кривые
/// @param[in] id      номер (`Curve::id`)
/// @return Кривая; NULL — нет такой или у неё нет точек.
const Curve *find(const std::vector<Curve> &curves, int id);

/// @brief Находит точку с ближайшим аргументом.
/// @param[in] c      кривая
/// @param[in] param  аргумент, единицы СИ
/// @return Номер точки с конечным значением; -1 — таких нет.
int nearestParam(const Curve &c, double param);

/// @brief Находит точку с ближайшей абсциссой.
/// @param[in] c  кривая
/// @param[in] x  значение оси X
/// @return Номер точки с конечным значением; -1 — таких нет.
int nearestX(const Curve &c, double x);

/// @brief Находит кривую под указателем: расстояние берётся до линии, а не только до точек.
/// @param[in]  curves  кривые
/// @param[in]  frame   область графика
/// @param[in]  px      указатель по горизонтали, пиксели
/// @param[in]  py      указатель по вертикали, пиксели
/// @param[in]  reach   наибольшее расстояние, пиксели
/// @param[out] point   ближайшая к указателю по горизонтали точка найденного отрезка
/// @return Номер кривой в `curves`; -1 — рядом ничего нет.
int pick(const std::vector<Curve> &curves, const Frame &frame, double px, double py, double reach, int *point);

/// @brief Находит наибольшее или наименьшее значение на участке оси X.
/// @param[in] c        кривая
/// @param[in] x0       начало участка
/// @param[in] x1       конец участка
/// @param[in] maximum  true — наибольшее, false — наименьшее
/// @return Номер первой такой точки; -1 — на участке нет значений.
int extreme(const Curve &c, double x0, double x1, bool maximum);

/// @brief Находит соседнюю точку с конечным значением.
/// @param[in] c     кривая
/// @param[in] from  номер точки
/// @param[in] step  1 — следующая, -1 — предыдущая
/// @return Номер точки; `from` — дальше точек нет.
int neighbour(const Curve &c, int from, int step);

} // namespace tmcmark
