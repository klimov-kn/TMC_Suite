// chartexport.h — запись рисунков графиков: PNG, JPG, BMP и векторные SVG, PDF.

/// @file chartexport.h
/// @brief Рисунок графика в файл. SVG и PDF — линии и текст без потери качества при увеличении, на белом фоне: для статей.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
#pragma once

#include <QImage>
#include <QSizeF>
#include <QString>

#include <functional>

QT_BEGIN_NAMESPACE
class QPaintDevice;
class QPainter;
class QWidget;
QT_END_NAMESPACE

class ChartWidget;

/// Рисунок, который можно построить на любом устройстве, а не только на экране.
struct VectorPicture
{
    /// Размер, точки экрана; пустой — векторного вида нет.
    QSizeF size;
    /// Рисует на устройстве; третий параметр — точек устройства в одной точке экрана.
    std::function<void(QPainter &, QPaintDevice *, double)> paint;
    /// Сколько раз рисовать: главный график подгоняется по подписям, измеренным в прошлый раз на том же устройстве.
    int passes = 1;
};

/// @brief Записывает рисунок в SVG или PDF — по расширению имени.
/// @param[in] file     путь с расширением `svg` или `pdf`
/// @param[in] picture  рисунок
/// @param[in] title    название в свойствах файла
/// @return false — файл не записан.
bool writeVector(const QString &file, const VectorPicture &picture, const QString &title);

/// @brief Спрашивает имя файла и записывает рисунок: PNG, JPG, BMP, а если есть векторный вид — SVG или PDF.
/// @param[in] window    окно, к которому относятся вопрос и сообщение об ошибке
/// @param[in] image     рисунок экрана
/// @param[in] document  путь, по которому предлагаются папка и имя; может быть пустым
/// @param[in] vector    векторный вид
/// @return Записанный файл; пусто — пользователь отказался или запись не удалась (сообщение показано).
QString saveImageAs(QWidget *window, const QImage &image, const QString &document, const VectorPicture &vector = {});

/// @brief Спрашивает имя и записывает рисунок графика дополнительного окна.
/// @param[in] chart  график; предлагаются папка и имя документа, открытого в программе, с добавкой — именем окна
/// @return Как у `saveImageAs`.
QString saveChart(ChartWidget *chart);

/// @brief Задаёт, откуда брать путь открытого документа для имён рисунков.
/// @param[in] path  возвращает путь; пусто — документа нет
void setChartDocument(std::function<QString()> path);
