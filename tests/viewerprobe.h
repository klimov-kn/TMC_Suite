// Доступ проверок к окну вьювера: открыть файл, нажать пункт меню, прочитать построенный график.
//
// Классы видов взяты из Windows-версии, данные графика у них закрыты. Проверке нужны именно они
// (то, что нарисовано), поэтому заголовок вида подключается с открытым доступом — только здесь.
/// @file viewerprobe.h
/// @brief Общие средства проверок окон TMCGROUT, TMCROS и TMC_DN.
///
/// Часть проверок (`tests`). Подключается после преамбулы слоя MFC, один раз на программу проверки.
#pragma once

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

#include "curvewindow.h"
#include "mfcviewwidget.h"
#include "printsupport.h"
#include "tmc_mfc_doc.h"
#include "theme.h"

#define private public
#define protected public
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#undef private
#undef protected

#include "graphmarkers.h"
#include "mainwindow.h"
#include "resource.h"

namespace probe {

/// @brief Готовит программу проверки так же, как `main()` вьювера: имя настроек, своя папка настроек.
/// @param[in] settingsDir  временная папка вместо `%APPDATA%`
/// @param[in] program      имя программы (раздел настроек)
inline void setup(const QString &settingsDir, const char *program)
{
    qputenv("APPDATA", QDir::toNativeSeparators(settingsDir).toLocal8Bit());
    qputenv("XDG_CONFIG_HOME", settingsDir.toLocal8Bit());     // то же в Linux
    QApplication::setApplicationName(QString::fromLatin1(program));
    QApplication::setOrganizationName(QStringLiteral("TMC Suite"));
    CWinApp::SetAppName(program);
    theme::setProgram(QString::fromLatin1(program).toLower());
}

/// @brief Возвращает вид активного окна документа.
/// @param[in] w  главное окно
/// @return Вид; nullptr — окон документов нет.
inline CTMCGROUTView *activeView(MainWindow &w)
{
    QMdiArea *area = w.findChild<QMdiArea *>();
    QMdiSubWindow *sub = area ? area->activeSubWindow() : nullptr;
    MfcViewWidget *host = sub ? qobject_cast<MfcViewWidget *>(sub->widget()) : nullptr;
    return host ? static_cast<CTMCGROUTView *>(host->view()) : nullptr;
}

/// @brief Находит действие меню по имени объекта.
/// @param[in] w     главное окно
/// @param[in] name  имя объекта
/// @return Действие; nullptr — нет такого.
inline QAction *action(MainWindow &w, const char *name)
{
    return w.findChild<QAction *>(QString::fromLatin1(name));
}

/// @brief Меняет величину оси Y и перестраивает график, как окно «Область просмотра».
/// @param[in] v      вид
/// @param[in] yType  величина оси Y (`TMC_GR_TYPE_*`, `TMC_GROTS_TYPE_*`)
inline void setYType(CTMCGROUTView *v, int yType)
{
    v->tmcgrwin.nYType = yType;
    v->GetDocument()->grdoc.nYType = yType;
    v->tmcgrwin.sGrWin.nAFlagX = v->tmcgrwin.sGrWin.nAFlagY = TRUE;
    v->RedrawViewGr();
}

/// @brief Записывает построенные графики текстом: подписи оси, диапазоны, точки.
/// @param[in] v     вид
/// @param[in] step  шаг по точкам (для длинных сигналов)
/// @return Текст; числа — 9 значащих цифр.
inline QString dump(CTMCGROUTView *v, int step = 1)
{
    QString out;
    const TMC_GR_WINDOW &g = v->tmcgrwin;
    out += QStringLiteral("y=%1 x=%2 X %3 %4 Y %5 %6\n").arg(g.nYType).arg(g.nXType)
               .arg(g.sGrWin.Xmin, 0, 'g', 9).arg(g.sGrWin.Xmax, 0, 'g', 9)
               .arg(g.sGrWin.Ymin, 0, 'g', 9).arg(g.sGrWin.Ymax, 0, 'g', 9);
    for (int i = 0; i < g.nGraph; ++i) {
        out += QStringLiteral("graph %1 n=%2\n").arg(i).arg(g.psGraph[i].nPoint);
        for (int j = 0; j < g.psGraph[i].nPoint; j += step)
            out += QStringLiteral("%1 %2\n").arg(double(g.psGraph[i].pPoint[j].x), 0, 'g', 9)
                       .arg(double(g.psGraph[i].pPoint[j].y), 0, 'g', 9);
    }
    return out;
}

/// @brief Сверяет текст с эталоном `ref/<name>` (при `TMC_UPDATE_REF=1` — записывает его).
/// @param[in] name  имя файла эталона
/// @param[in] text  полученный текст
/// @return Пустая строка — совпало; иначе описание первого расхождения.
inline QString compareWithReference(const char *name, const QString &text)
{
    const QString path = QStringLiteral(TMC_TEST_REF "/") + QString::fromLatin1(name);
    QFile f(path);
    if (qEnvironmentVariableIntValue("TMC_UPDATE_REF") == 1) {
        if (!f.open(QIODevice::WriteOnly))
            return QStringLiteral("не записывается ") + path;
        f.write(text.toUtf8());
        return QString();
    }
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("нет эталона ") + path;
    const QStringList a = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
    const QStringList b = text.split(QLatin1Char('\n'));
    for (int i = 0; i < qMax(a.size(), b.size()); ++i)
        if (a.value(i) != b.value(i))
            return QStringLiteral("%1, строка %2: эталон «%3», получено «%4»")
                .arg(QString::fromLatin1(name)).arg(i + 1).arg(a.value(i), b.value(i));
    return QString();
}

/// @brief Задаёт размер главного окна и ждёт, пока график перерисуется.
/// @param[in] w       главное окно
/// @param[in] width   ширина, пиксели
/// @param[in] height  высота, пиксели
inline void resizeTo(MainWindow &w, int width, int height)
{
    w.resize(width, height);
    for (int i = 0; i < 5; ++i) {
        QTest::qWait(20);
        QApplication::processEvents();
    }
}

/// @brief Проверяет подгон графика под окно: размеры, выключение, двойной щелчок, печать.
/// @param[in] w  показанное главное окно с открытым документом
/// @return Пустая строка — всё верно; иначе описание ошибки.
inline QString checkAutoFit(MainWindow &w)
{
    CTMCGROUTView *v = activeView(w);
    MfcViewWidget *host = qobject_cast<MfcViewWidget *>(w.findChild<QMdiArea *>()->currentSubWindow()->widget());
    QAction *fit = action(w, "actionAutoFit");
    if (!fit || !fit->isChecked())
        return QStringLiteral("подгон по умолчанию выключен");
    int last = 0;
    for (const QSize size : {QSize(1700, 1000), QSize(1100, 700), QSize(800, 520)}) {
        resizeTo(w, size.width(), size.height());
        const QSize view = host->viewport()->size();
        const CSize need = v->FitSize();
        if (need.cx > view.width() || need.cy > view.height())
            return QStringLiteral("окно %1: рисунок %2 x %3 не помещается в %4 x %5").arg(size.width()).arg(need.cx).arg(need.cy).arg(view.width()).arg(view.height());
        if (host->horizontalScrollBar()->maximum() || host->verticalScrollBar()->maximum())
            return QStringLiteral("окно %1: лишняя полоса прокрутки").arg(size.width());
        if (last && v->tmcgrwin.sGrView.nXmax >= last)
            return QStringLiteral("окно уменьшено, а график нет");
        last = v->tmcgrwin.sGrView.nXmax;
        // Правый край картинки пуст: подпись не обрезана.
        const QImage img = host->viewport()->grab().toImage();
        for (int y = 0; y < img.height(); ++y)
            if (img.pixelColor(img.width() - 1, y) != img.pixelColor(img.width() - 1, 0))
                return QStringLiteral("окно %1: рисунок доходит до правого края").arg(size.width());
    }
    // Небольшое окно: между соседними числами оси X есть просвет.
    const CString format = v->csXAxiesFormat;
    v->csXAxiesFormat = "%.6lf";
    resizeTo(w, 620, 480);
    const QImage img = host->viewport()->grab().toImage();
    const double mm = host->logicalDpiX() / 2540.0;
    const int top = int(v->tmcgrwin.sGrView.nYmax * mm) + 3, right = int(v->tmcgrwin.sGrView.nXmax * mm);
    int blank = 0, run = 0;
    for (int x = int(v->tmcgrwin.sGrView.nXmin * mm) + 2; x < right; ++x) {
        bool ink = false;
        for (int y = top; y < qMin(top + 12, img.height()); ++y)
            ink = ink || img.pixelColor(x, y) != img.pixelColor(img.width() - 1, img.height() - 1);
        blank = ink ? 0 : blank + 1;
        run = blank >= 4 ? 0 : run + 1;
        if (run > 90)   // самое длинное число, «-180.000000», — 77 точек
            return QStringLiteral("числа оси X сливаются");
    }
    v->csXAxiesFormat = format;
    // Узкое окно: подписи не потеряны, до них можно прокрутить.
    resizeTo(w, 330, 300);
    const QSize view = host->viewport()->size();
    const CSize need = v->FitSize();
    if (view.width() + host->horizontalScrollBar()->maximum() < need.cx || view.height() + host->verticalScrollBar()->maximum() < need.cy)
        return QStringLiteral("узкое окно: до подписей не прокрутить");

    // Печать с развёрнутого окна помещается на лист, экран после неё не меняется.
    resizeTo(w, 1700, 1000);
    const int screen = v->tmcgrwin.sGrView.nXmax;
    QTemporaryDir dir;
    if (!tmcprint::printViewToPdf(v, dir.filePath(QStringLiteral("p.pdf"))))
        return QStringLiteral("печать не удалась");
    if (v->graphFit.Width(v->tmcgrwin.sGrView.nXmax) > 22000)
        return QStringLiteral("печать: рисунок шире листа: %1").arg(v->graphFit.Width(v->tmcgrwin.sGrView.nXmax));
    host->viewport()->repaint();
    if (v->tmcgrwin.sGrView.nXmax != screen)
        return QStringLiteral("после печати график на экране изменился");

    // Подгон выключен: размер меняется только двойным щелчком вне графика, как в 5.1.
    fit->setChecked(false);
    resizeTo(w, 900, 600);
    if (v->tmcgrwin.sGrView.nXmax != screen)
        return QStringLiteral("подгон выключен, а график изменился");
    v->OnViewResizectrlr();
    if (v->tmcgrwin.sGrView.nXmax >= screen)
        return QStringLiteral("двойной щелчок не подогнал график");
    fit->setChecked(true);
    resizeTo(w, 1100, 700);
    QTest::mouseDClick(host->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
    QTest::mouseRelease(host->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
    QApplication::processEvents();
    return v->FitSize().cx <= host->viewport()->width() ? QString() : QStringLiteral("после двойного щелчка рисунок не помещается");
}

/// @brief Возвращает виджет графика активного документа.
/// @param[in] w  главное окно с открытым документом
/// @return Виджет.
inline MfcViewWidget *activeHost(MainWindow &w)
{
    return qobject_cast<MfcViewWidget *>(w.findChild<QMdiArea *>()->currentSubWindow()->widget());
}

/// @brief Ведёт указатель с нажатой левой кнопкой: QTest::mouseMove двигает только курсор экрана.
/// @param[in] area  область рисования
/// @param[in] to    новая точка
inline void dragTo(QWidget *area, const QPoint &to)
{
    QMouseEvent e(QEvent::MouseMove, to, area->mapToGlobal(to), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(area, &e);
}

/// @brief Проверяет маркеры обычного графика действиями мышью и клавишами.
/// @param[in] w      показанное главное окно с открытым документом
/// @param[in] curve  номер видимой кривой, в которой не меньше 20 точек
/// @return Пустая строка — всё верно; иначе описание ошибки.
inline QString checkMarkers(MainWindow &w, int curve)
{
    CTMCGROUTView *v = activeView(w);
    MfcViewWidget *host = activeHost(w);
    GraphMarkers *m = host->findChild<GraphMarkers *>();
    if (!m)
        return QStringLiteral("маркеры не подключены");
    QWidget *area = host->viewport();
    const auto settle = [&]() {
        for (int i = 0; i < 3; ++i) {
            area->repaint();
            QTest::qWait(5);
        }
    };
    settle();
    const QImage clean = area->grab().toImage();
    const double xmin = v->tmcgrwin.sGrWin.Xmin, xmax = v->tmcgrwin.sGrWin.Xmax;
    // Положение точки кривой на экране при нынешнем размере графика.
    const auto place = [&](int i) {
        const MarkerGraph g = m->graph();
        const tmcmark::Curve *c = tmcmark::find(g.curves, curve);
        return QPoint(qRound(g.frame.px(c->x(i))), qRound(g.frame.py(c->y(i))));
    };
    const auto value = [&](int i) { return m->graph().curves[size_t(curve)].x(i); };
    const int n = v->tmcgrwin.psGraph[curve].nPoint;
    const double pixel = (xmax - xmin) / (m->graph().frame.right - m->graph().frame.left);

    // Ctrl + щелчок ставит маркер на кривую под указателем, отсчёт — на графике.
    // Точка — там, где другие кривые дальше 30 пикселей: щелчок относится к ближайшей кривой.
    int start = n * 2 / 5;
    const auto alone = [&](int i) {
        const MarkerGraph g = m->graph();
        for (const tmcmark::Curve &c : g.curves) {
            const int j = c.id == curve || !c.count ? -1 : tmcmark::nearestX(c, g.curves[size_t(curve)].x(i));
            if (j >= 0 && std::fabs(g.frame.py(c.y(j)) - g.frame.py(g.curves[size_t(curve)].y(i))) < 30)
                return false;
        }
        return true;
    };
    while (start < n - 1 && !alone(start))
        ++start;
    QTest::mousePress(area, Qt::LeftButton, Qt::ControlModifier, place(start));
    QTest::mouseRelease(area, Qt::LeftButton, Qt::ControlModifier, place(start));
    if (m->count() != 1)
        return QStringLiteral("Ctrl + щелчок не поставил маркер");
    MarkerReading r = m->readings(m->graph())[0];
    if (!r.valid || v->markers.list[0].curve != curve || std::fabs(r.x - value(start)) > 3 * pixel)
        return QStringLiteral("маркер не там: %1 вместо %2").arg(r.x).arg(value(start));
    settle();
    if (area->grab().toImage() == clean)
        return QStringLiteral("маркер не нарисован");
    if (v->FitSize().cx > area->width())
        return QStringLiteral("отсчёт не помещается в окно");

    // Перетаскивание ведёт маркер по кривой, масштаб не меняется; размер графика — тоже.
    const tmcmark::Frame now = m->graph().frame;
    const QPoint from(qRound(now.px(r.x)), qRound(now.py(r.y)));
    const int width = v->tmcgrwin.sGrView.nXmax;
    QTest::mousePress(area, Qt::LeftButton, Qt::NoModifier, from - QPoint(0, 5));
    dragTo(area, QPoint(place(n * 7 / 10).x(), 5));
    settle();
    QTest::mouseRelease(area, Qt::LeftButton, Qt::NoModifier, QPoint(place(n * 7 / 10).x(), 5));
    r = m->readings(m->graph())[0];
    if (m->count() != 1 || std::fabs(r.x - value(n * 7 / 10)) > 2 * pixel + std::fabs(value(1) - value(0)))
        return QStringLiteral("маркер не перетащен: %1 вместо %2").arg(r.x).arg(value(n * 7 / 10));
    if (v->tmcgrwin.sGrWin.Xmin != xmin || v->tmcgrwin.sGrWin.Xmax != xmax)
        return QStringLiteral("перетаскивание маркера изменило масштаб");
    if (std::abs(v->tmcgrwin.sGrView.nXmax - width) > width / 20)
        return QStringLiteral("при перетаскивании график меняет размер");

    // Стрелки с Ctrl — ровно одна точка; наибольшее значение на видимом участке.
    const double before = r.x;
    QTest::keyClick(host, Qt::Key_Right, Qt::ControlModifier);
    const double after = m->readings(m->graph())[0].x;
    QTest::keyClick(host, Qt::Key_Left, Qt::ControlModifier);
    if (!(after > before) || after - before > 1.01 * (value(1) - value(0)) || m->readings(m->graph())[0].x != before)
        return QStringLiteral("стрелка сдвинула маркер с %1 на %2").arg(before).arg(after);
    if (!m->addExtreme(curve, true))
        return QStringLiteral("наибольшее значение не найдено");
    double most = -1e300;
    for (int i = 0; i < n; ++i)
        most = std::max(most, double(v->tmcgrwin.psGraph[curve].pPoint[i].y));
    m->addExtreme(curve, true);   // второй маркер в ту же точку не ставится
    if (m->count() != 2 || m->readings(m->graph())[1].y != most)
        return QStringLiteral("маркер не в наибольшем значении");

    // Таблица следит за графиком.
    action(w, "actionMarkerTable")->trigger();
    action(w, "actionMarkerTable")->trigger();
    if (w.findChildren<MarkerWindow *>().size() != 1)
        return QStringLiteral("таблица маркеров открыта не один раз");
    QTableWidget *table = w.findChild<MarkerWindow *>()->findChild<QTableWidget *>();
    if (table->rowCount() != 2 || table->item(1, 2)->text() != numberText(most, 6) || table->currentRow() != 1)
        return QStringLiteral("таблица маркеров неверна");
    if (std::fabs(table->item(1, 3)->text().toDouble() - (m->readings(m->graph())[1].x - before)) > 1e-4 * (xmax - xmin))
        return QStringLiteral("неверна разность с первым маркером");
    if (table->item(0, 3)->text() != QStringLiteral("—"))
        return QStringLiteral("у первого маркера есть разность");
    table->setCurrentCell(0, 0);
    if (m->selected() != 0)
        return QStringLiteral("строка таблицы не выбирает маркер");
    v->OnViewZoomZoomxp();
    settle();
    if (tableAsText(table).count(QLatin1Char('\n')) != 3)
        return QStringLiteral("таблица изменилась от масштаба");
    v->OnViewResizewindow();
    settle();

    // Правый щелчок по маркеру и Delete убирают его, без маркеров рисунок прежний.
    const MarkerGraph g = m->graph();
    const QPoint second(qRound(g.frame.px(m->readings(g)[1].x)), qRound(g.frame.py(most)) - 5);
    QTest::mouseClick(area, Qt::RightButton, Qt::NoModifier, second);
    if (m->count() != 1 || m->readings(g)[0].x != before)
        return QStringLiteral("правый щелчок убрал не тот маркер");
    QTest::keyClick(host, Qt::Key_Delete);
    if (m->count() != 0 || table->rowCount() != 0)
        return QStringLiteral("Delete не убрал маркер");
    settle();
    if (area->grab().toImage() != clean)
        return QStringLiteral("без маркеров рисунок не прежний");

    // Без маркеров рамка мышью по-прежнему меняет масштаб.
    const int top = int(m->graph().frame.top);
    QTest::mousePress(area, Qt::LeftButton, Qt::NoModifier, QPoint(place(n / 4).x(), top + 20));
    dragTo(area, QPoint(place(n * 3 / 4).x(), top + 120));
    QTest::mouseRelease(area, Qt::LeftButton, Qt::NoModifier, QPoint(place(n * 3 / 4).x(), top + 120));
    if (!(v->tmcgrwin.sGrWin.Xmin > xmin && v->tmcgrwin.sGrWin.Xmax < xmax))
        return QStringLiteral("рамка не меняет масштаб");

    // Ctrl + нажатие вдали от кривых маркером не занято: рамка работает и там.
    v->OnViewZoomZoomxp();   // у частого сигнала просветы появляются при увеличении
    v->OnViewZoomZoomxp();
    settle();
    const MarkerGraph zoomed = m->graph();
    const auto empty = [&](const QPoint &p) {
        int point = -1;
        return tmcmark::pick(zoomed.curves, zoomed.frame, p.x(), p.y(), 25, &point) < 0;
    };
    const double left = v->tmcgrwin.sGrWin.Xmin;
    QPoint corner;
    for (int x = int(zoomed.frame.left) + 20; x < (zoomed.frame.left + zoomed.frame.right) / 2 && corner.isNull(); x += 10) {
        for (int y = int(zoomed.frame.top) + 10; y < zoomed.frame.bottom - 10 && corner.isNull(); y += 10) {
            if (empty(QPoint(x, y)))
                corner = QPoint(x, y);
        }
    }
    if (corner.isNull())
        return QStringLiteral("нет места без кривых");
    const QPoint opposite(int(zoomed.frame.right) - 20, int(zoomed.frame.top + zoomed.frame.bottom) / 2);
    QTest::mousePress(area, Qt::LeftButton, Qt::ControlModifier, corner);
    dragTo(area, opposite);
    QTest::mouseRelease(area, Qt::LeftButton, Qt::ControlModifier, opposite);
    const double start2 = zoomed.frame.xmin + (corner.x() - zoomed.frame.left) / (zoomed.frame.right - zoomed.frame.left) * (zoomed.frame.xmax - zoomed.frame.xmin);
    if (m->count() != 0 || !(v->tmcgrwin.sGrWin.Xmin > left)
        || std::fabs(v->tmcgrwin.sGrWin.Xmin - start2) > 0.02 * (zoomed.frame.xmax - zoomed.frame.xmin))
        return QStringLiteral("Ctrl + нажатие вдали от кривых пропало");
    v->OnViewResizewindow();
    delete w.findChild<MarkerWindow *>();
    return QString();
}

/// @brief Открывает окно «Параметры окна» правым щелчком внутри осей и выполняет в нём действия.
/// @param[in] w    показанное главное окно с открытым документом
/// @param[in] use  действия; после них окно закрывается отменой, если ещё открыто
/// @return true — окно открылось и построено с блоком графиков.
inline bool withViewport(MainWindow &w, const std::function<void(QDialog *)> &use)
{
    bool opened = false;
    QTimer::singleShot(100, &w, [&]() {
        QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!d)
            return;
        opened = d->findChild<QWidget *>(QStringLiteral("viewportPanel"));
        if (opened)
            use(d);
        if (d->isVisible())
            d->reject();
    });
    MfcViewWidget *host = activeHost(w);
    const tmcmark::Frame f = host->findChild<GraphMarkers *>()->graph().frame;
    QTest::mouseClick(host->viewport(), Qt::RightButton, Qt::NoModifier, QPoint(int(f.right) - 30, int(f.bottom) - 20));
    return opened;
}

/// @brief Проверяет список «График» окна «Параметры окна»: выбор в нём меняет величину оси Y.
/// @param[in] w     показанное главное окно с открытым документом
/// @param[in] radio имя переключателя этой величины
/// @return Величина оси Y после OK; -1 — строки нет или переключатель не нажался.
inline int chooseGraphKind(MainWindow &w, const char *radio)
{
    bool ok = false;
    withViewport(w, [&](QDialog *d) {
        QComboBox *list = d->findChild<QComboBox *>(QStringLiteral("graphKind"));
        const int row = list ? list->findData(QString::fromLatin1(radio)) : -1;
        if (row < 0)
            return;
        list->setCurrentIndex(row);
        emit list->activated(row);
        ok = d->findChild<QRadioButton *>(QString::fromLatin1(radio))->isChecked();
        // И обратно: нажатый переключатель меняет список.
        for (int i = 0; i < list->count(); ++i) {
            d->findChild<QRadioButton *>(list->itemData(i).toString())->click();
            ok = ok && list->currentIndex() == i;
        }
        d->findChild<QRadioButton *>(QString::fromLatin1(radio))->click();
        d->findChild<QAbstractButton *>(QStringLiteral("IDOK"))->click();
    });
    return ok ? activeView(w)->tmcgrwin.nYType : -1;
}

/// @brief Проверяет блок графиков в окне «Параметры окна».
/// @param[in] w       показанное главное окно с открытым документом
/// @param[in] charts  кнопки графиков: имя действия и имя объекта открываемого окна
/// @param[in] radio   переключатель величины оси Y, которая сейчас не выбрана
/// @param[in] file    имя картинки, которое должно предложить окно записи: имя документа и .png
/// @return Пустая строка — всё верно; иначе описание ошибки.
inline QString checkViewport(MainWindow &w, const QList<std::pair<const char *, const char *>> &charts, const char *radio, const QString &file)
{
    CTMCGROUTView *v = activeView(w);
    QStringList names{QStringLiteral("actionSaveImage"), QStringLiteral("actionCopyImage"), QStringLiteral("actionCopyData"),
                      QStringLiteral("actionMarkerTable"), QStringLiteral("actionClearMarkers")};
    for (const auto &c : charts)
        names << QString::fromLatin1(c.first);

    // В верхнем меню этих команд больше нет.
    for (QMenu *menu : w.menuBar()->findChildren<QMenu *>())
        for (QAction *a : menu->actions())
            if (names.contains(a->objectName()) || a->objectName() == QLatin1String("actionAutoFit")
                || a->objectName() == QLatin1String("actionLiveRefresh") || a->objectName().startsWith(QLatin1String("actionPhase")))
                return QStringLiteral("в меню осталась команда ") + a->objectName();

    // Все кнопки доступны и видны целиком, OK остаётся кнопкой по умолчанию.
    QString wrong;
    const int yType = v->tmcgrwin.nYType;
    const bool fit = action(w, "actionAutoFit")->isChecked();
    bool opened = withViewport(w, [&](QDialog *d) {
        for (const QString &name : names) {
            QPushButton *b = d->findChild<QPushButton *>(name);
            if (!b || !b->isVisible() || !b->isEnabled())
                wrong = QStringLiteral("кнопки нет или она недоступна: ") + name;
            else if (!d->rect().contains(QRect(b->mapTo(d, QPoint(0, 0)), b->size())) || b->width() < b->sizeHint().width())
                wrong = QStringLiteral("кнопка обрезана: %1, x %2, ширина %3 из %4; окно %5 x %6").arg(name).arg(b->mapTo(d, QPoint(0, 0)).x())
                            .arg(b->width()).arg(b->sizeHint().width()).arg(d->width()).arg(d->height());
        }
        if (d->findChild<QScrollArea *>()->verticalScrollBar()->maximum() || d->findChild<QScrollArea *>()->horizontalScrollBar()->maximum())
            wrong = QStringLiteral("прежние поля окна не помещаются");
        // Отмена ничего не меняет.
        d->findChild<QRadioButton *>(QString::fromLatin1(radio))->click();
        d->findChild<QCheckBox *>(QStringLiteral("actionAutoFit"))->setChecked(!fit);
        d->findChild<QAbstractButton *>(QStringLiteral("IDCANCEL"))->click();
    });
    if (!opened)
        return QStringLiteral("окно «Параметры окна» не открылось");
    if (!wrong.isEmpty())
        return wrong;
    if (v->tmcgrwin.nYType != yType || action(w, "actionAutoFit")->isChecked() != fit)
        return QStringLiteral("отмена изменила график");

    // Флажок применяется по OK.
    for (const bool on : {!fit, fit}) {
        withViewport(w, [&](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("actionAutoFit"))->setChecked(on);
            d->findChild<QAbstractButton *>(QStringLiteral("IDOK"))->click();
        });
        if (action(w, "actionAutoFit")->isChecked() != on)
            return QStringLiteral("флажок подгона не применён");
    }

    // «Копировать данные»: сначала применяется новая величина, копируется уже она.
    QGuiApplication::clipboard()->clear();
    withViewport(w, [&](QDialog *d) {
        d->findChild<QRadioButton *>(QString::fromLatin1(radio))->click();
        d->findChild<QPushButton *>(QStringLiteral("actionCopyData"))->click();
    });
    if (v->tmcgrwin.nYType == yType)
        return QStringLiteral("кнопка блока не применила поля окна");
    const MarkerGraph g = activeHost(w)->findChild<GraphMarkers *>()->graph();
    const QStringList lines = QGuiApplication::clipboard()->text().split(QLatin1Char('\n'));
    int curves = 0, rows = 0;
    for (const tmcmark::Curve &c : g.curves) {
        curves += c.count > 0;
        rows = std::max(rows, c.count);
    }
    if (lines.size() != rows + 2 || !lines[0].contains(g.yName) || !lines[0].startsWith(g.xName))
        return QStringLiteral("скопированы не те данные: строк %1, заголовок %2").arg(lines.size()).arg(lines[0]);
    const QStringList cells = lines[1 + rows / 2].split(QLatin1Char('\t'));
    if (cells.size() != 2 * curves || std::fabs(cells[0].toDouble() - g.curves[0].x(rows / 2)) > 1e-5 * std::fabs(g.curves[0].x(rows / 2)) + 1e-9)
        return QStringLiteral("неверная строка данных: ") + cells.join(QLatin1Char(' '));

    // Картинка — весь рисунок, как на экране.
    QGuiApplication::clipboard()->clear();
    withViewport(w, [&](QDialog *d) { d->findChild<QPushButton *>(QStringLiteral("actionCopyImage"))->click(); });
    QImage copied = QGuiApplication::clipboard()->image();
    activeHost(w)->viewport()->repaint();
    QImage screen = activeHost(w)->viewport()->grab().toImage();
    if (copied.size() != screen.size())
        return QStringLiteral("размер картинки %1 x %2").arg(copied.width()).arg(copied.height());
    if (copied.convertToFormat(QImage::Format_RGB32) != screen.convertToFormat(QImage::Format_RGB32))
        return QStringLiteral("картинка отличается от экрана");

    // Запись в файл.
    QTimer waiting;
    QObject::connect(&waiting, &QTimer::timeout, &w, [&]() {
        if (QFileDialog *f = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
            waiting.stop();
            f->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
        }
    });
    waiting.start(50);
    withViewport(w, [&](QDialog *d) { d->findChild<QPushButton *>(QStringLiteral("actionSaveImage"))->click(); });
    if (QImage(file).size() != copied.size())
        return QStringLiteral("файл картинки: %1 x %2 вместо %3 x %4").arg(QImage(file).width()).arg(QImage(file).height()).arg(copied.width()).arg(copied.height());

    // Кнопки графиков: окно «Параметры окна» закрыто, окно графика открыто и не мешает основному.
    for (const auto &c : charts) {
        withViewport(w, [&](QDialog *d) { d->findChild<QPushButton *>(QString::fromLatin1(c.first))->click(); });
        QDialog *chart = w.findChild<QDialog *>(QString::fromLatin1(c.second));
        if (!chart || !chart->isVisible() || chart->isModal() || QApplication::activeModalWidget())
            return QStringLiteral("не открылось окно ") + QString::fromLatin1(c.second);
        delete chart;
    }
    // Повторное обычное OK прошлую команду не повторяет.
    withViewport(w, [&](QDialog *d) { d->findChild<QAbstractButton *>(QStringLiteral("IDOK"))->click(); });
    return w.findChild<QDialog *>(QString::fromLatin1(charts.last().second)) ? QStringLiteral("команда выполнена повторно") : QString();
}

/// @brief Копирует файл из `tests/data` в рабочую папку (вьювер пишет рядом с файлом свой документ).
/// @param[in] dir   рабочая папка
/// @param[in] name  имя файла
/// @return Полный путь копии.
inline QString copyData(const QTemporaryDir &dir, const char *name)
{
    const QString to = dir.filePath(QString::fromLatin1(name));
    QFile::copy(QStringLiteral(TMC_TEST_DATA "/") + QString::fromLatin1(name), to);
    return to;
}

/// @brief Записывает текстовый файл.
/// @param[in] path  путь
/// @param[in] text  содержимое (ASCII)
inline void writeText(const QString &path, const QByteArray &text)
{
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(text);
}

} // namespace probe
