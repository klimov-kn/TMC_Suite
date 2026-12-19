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
#include <QDir>
#include <QFile>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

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

#include "mainwindow.h"
#include "resource.h"

namespace probe {

/// @brief Готовит программу проверки так же, как `main()` вьювера: имя настроек, своя папка настроек.
/// @param[in] settingsDir  временная папка вместо `%APPDATA%`
/// @param[in] program      имя программы (раздел настроек)
inline void setup(const QString &settingsDir, const char *program)
{
    qputenv("APPDATA", QDir::toNativeSeparators(settingsDir).toLocal8Bit());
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
    MfcViewWidget *host = qobject_cast<MfcViewWidget *>(w.findChild<QMdiArea *>()->activeSubWindow()->widget());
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
