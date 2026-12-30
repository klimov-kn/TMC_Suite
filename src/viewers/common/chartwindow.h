/// @file chartwindow.h
/// @brief Окно графиков 5.2 для MFC: кривые, круговая диаграмма, полярный график, карта, таблица.
///
/// Окно одно на все виды графиков. Вьювер описывает вид (`Kind`): название, параметры и функцию, которая по
/// параметрам строит `Chart`. Расчёт — в общих с Qt6-версией файлах `*tools.cpp`. Когда данные документа
/// меняются, график перестраивается сам.
#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <limits>
#include <vector>

namespace tmcchart {

inline constexpr double kNone = std::numeric_limits<double>::quiet_NaN();

/// @brief Кривая или линия сетки.
struct Series
{
    QString name;               ///< пусто — в подписи не показывается
    COLORREF color = 0;
    std::vector<double> x, y;   ///< нечисло — разрыв линии
    std::vector<double> param;  ///< что показать у указателя вместо x (частота круговой диаграммы); пусто — x
    bool grid = false;          ///< тонкая серая линия сетки
    bool dashed = false;
    bool dots = false;          ///< точки без линии
};

/// Подпись внутри графика.
struct Label { double x = 0, y = 0; QString text; };

/// @brief Карта: значения на равномерной сетке, строками по x.
struct Map
{
    int nx = 0, ny = 0;
    double x0 = 0, dx = 1, y0 = 0, dy = 1;
    std::vector<float> v;
    double lo = 0, hi = 1;      ///< границы шкалы цвета
    QString name;               ///< величина и единица
};

/// @brief Готовый к рисованию график.
struct Chart
{
    QString xName, yName;
    bool round = false;         ///< равный масштаб осей, без чисел на осях
    bool equal = false;         ///< у осей с числами одна длина единицы по X и Y (карта поля)
    std::vector<Series> series;
    std::vector<Label> labels;
    Map map;
    double yLo = kNone, yHi = kNone;    ///< диапазон Y; нечисло — по данным
    QStringList header;
    QVector<QStringList> rows;
    QString note;               ///< пояснение под графиком; вместо графика, если строить нечего
};

/// @brief Параметр графика: список (если `items` не пуст) или число.
struct Option
{
    QString name;
    QStringList items;
    double value = 0;           ///< номер строки списка или число
    const char *key = nullptr;  ///< имя в настройках; nullptr — не запоминать
    int index() const { return items.isEmpty() ? 0 : qMax(0, qMin(items.size() - 1, int(value))); }
};
using Options = std::vector<Option>;

/// @brief Вид графика.
struct Kind
{
    int id = 0;                 ///< номер пункта меню от начала
    QString title;
    Options options;
    std::function<Chart(Options &)> build;  ///< может обновить списки параметров (кривые документа)
    std::function<size_t()> stamp;          ///< свой отпечаток данных; пусто — отпечаток документа
};

/// @brief Открывает окно графика.
/// @param[in] parent    главное окно программы
/// @param[in] owner     окно вида: с ним график закрывается
/// @param[in] kind      вид
/// @param[in] document  имя документа для заголовка
/// @param[in] stamp     отпечаток данных: изменился — график строится заново; 0 — данные сейчас недоступны
void show(CWnd *parent, HWND owner, const Kind &kind, const QString &document, const std::function<size_t()> &stamp);

/// @brief Спрашивает имя и сохраняет PNG из пикселей OpenGL (BGR, строки снизу вверх, выравнивание 4 байта).
/// @return `false` — файл не записан; отказ от выбора имени — `true`.
bool savePixels(HWND parent, std::vector<unsigned char> &bgr, int width, int height);

/// @brief Цвет кривой номер i, если у неё нет своего.
COLORREF color(int i);
/// @brief Цвет линии документа, читаемый на белом фоне.
COLORREF onWhite(COLORREF c);
/// @brief Число для таблицы и подписи.
QString number(double v, int digits = 5);
/// @brief Наибольший элемент карты в дБ, округлённый вверх, и нижняя граница шкалы.
void range(Map &map, double depth);

} // namespace tmcchart
