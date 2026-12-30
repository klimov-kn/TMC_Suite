// markeraccess.h — маркеры на графике вьювера: чтение построенных кривых и рисование.

/// @file markeraccess.h
/// @brief Доступ маркеров к графику вида и рисование маркеров вместе с отсчётами.
///
/// Часть модуля «Общие средства вьюверов». Виды TMCGROUT, TMCROS и TMC_DN — разные классы с
/// одинаковыми полями, поэтому функции — шаблоны. Подключается после заголовка вида.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#markers
#pragma once

#include "curveerrors.h"
#include "programtext.h"
#include "curvelabel.h"
#include "markertools.h"

#include <algorithm>

/// @brief Доступ к закрытым данным графика; вид объявляет эту структуру другом.
struct TmcMarkerAccess
{
    /// @brief Строит и рисует график заново.
    template <class View>
    static void Redraw(View *v) { v->RedrawViewGr(); }

    /// @brief Возвращает построенные кривые вида.
    /// @tparam View  `CTMCGROUTView` любого вьювера
    /// @param[in] v  вид
    /// @return Кривые в порядке документа; у скрытых и непрочитанных `count` = 0. Указатели
    ///         действительны до следующего перестроения графика.
    template <class View>
    static std::vector<tmcmark::Curve> Curves(View *v)
    {
        std::vector<tmcmark::Curve> out;
        const auto &doc = v->GetDocument()->grdoc;
        const TMC_GR_WINDOW &win = v->tmcgrwin;
        for (int i = 0; i < doc.nGraph && i < win.nGraph && doc.psGraph != NULL && win.psGraph != NULL; i++) {
            const auto &g = doc.psGraph[i];
            tmcmark::Curve c;
            c.id = i;
            if (g.OutFlag && g.pFreq != NULL && win.psGraph[i].pPoint != NULL) {
                c.count = (std::max)(0, (std::min)(g.nPoint, win.psGraph[i].nPoint));
                c.param = g.pFreq;
                c.xy = &win.psGraph[i].pPoint[0].x;
            }
            out.push_back(c);
        }
        return out;
    }

    /// @brief Возвращает диапазоны осей и место графика на рисунке.
    /// @tparam View  `CTMCGROUTView` любого вьювера
    /// @param[in] v  вид
    /// @return Область; пиксели отсчитываются от угла рисунка, прокрутка не учтена.
    template <class View>
    static tmcmark::Frame Frame(View *v)
    {
        const TMC_GR_WINDOW &win = v->tmcgrwin;
        CClientDC dc(v);
        CPoint a(win.sGrView.nXmin, -win.sGrView.nYmin), b(win.sGrView.nXmax, -win.sGrView.nYmax);
        dc.LPtoDP(&a);
        dc.LPtoDP(&b);
        tmcmark::Frame f;
        f.xmin = win.sGrWin.Xmin;
        f.xmax = win.sGrWin.Xmax;
        f.ymin = win.sGrWin.Ymin;
        f.ymax = win.sGrWin.Ymax;
        f.left = a.x;
        f.top = a.y;
        f.right = b.x;
        f.bottom = b.y;
        return f;
    }

    /// @brief Заново пишет величину графика в строку состояния.
    /// @tparam View  `CTMCGROUTView` любого вьювера
    template <class View>
    static void RefreshStatus(View *v) { v->PutStatistics1(); }

    /// @brief Возвращает подпись оси X.
    /// @tparam View  `CTMCGROUTView` любого вьювера
    /// @param[in] v  вид
    /// @return Подпись с единицами, как на графике.
    template <class View>
    static const char *NameX(View *v)
    {
        int j = 0;
        for (int i = 0; v->gr_typX[i].nType != -1; i++)
            if (v->gr_typX[i].nType == v->tmcgrwin.nXType)
                j = i;
        return v->gr_typX[j].pszXname;
    }

    /// @brief Возвращает подпись оси Y.
    /// @tparam View  `CTMCGROUTView` любого вьювера
    /// @param[in] v  вид
    /// @return Подпись величины, как на графике.
    template <class View>
    static const char *NameY(View *v)
    {
        int j = 0;
        for (int i = 0; v->gr_typY[i].nType != -1; i++)
            if (v->gr_typY[i].nType == v->tmcgrwin.nYType)
                j = i;
        return v->gr_typY[j].pszYname;
    }

    /// @brief Рисует маркеры на кривых и их отсчёты под подписями кривых; вызывается последним в `OnDraw`.
    ///
    /// Маркер — треугольник с номером, вершина стоит на точке кривой, у выбранного линии толще. Строка отсчёта: номер, X и Y;
    /// у второго и следующих ниже — разность с первым. На печати отсчёты тоже есть.
    /// @tparam View  `CTMCGROUTView` любого вьювера
    /// @param[in] v    вид
    /// @param[in] pDC  контекст рисования
    template <class View>
    static void Draw(View *v, CDC *pDC)
    {
        tmcmark::Set &set = v->markers;
        if (set.list.empty()) {
            set.nWidth = 0;
            return;
        }
        const std::vector<tmcmark::Curve> curves = Curves(v);
        const TMC_GR_WINDOW_D &win = v->tmcgrwin.sGrWin;
        const int nX = int(v->tmcgrwin.sGrView.nXmax * 1.10);
        int nY = -v->graphFit.Bottom() - 300;
        CString text;
        pDC->SetBkMode(TRANSPARENT);
        double x0 = 0, y0 = 0;
        bool bFirst = false;
        for (int k = 0; k < int(set.list.size()); k++) {
            const tmcmark::Curve *c = tmcmark::find(curves, set.list[size_t(k)].curve);
            const int i = c ? tmcmark::nearestParam(*c, set.list[size_t(k)].param) : -1;
            if (i < 0)
                continue;   // кривая скрыта, убрана или ещё не прочитана: маркер ждёт её
            const double x = c->x(i), y = c->y(i);
            if (x >= win.Xmin && x <= win.Xmax) {
                const int nPx = v->DoublXCordToLX(x), nPy = v->DoublYCordToLY(y);
                // Заливка фоном отделяет маркер от густых кривых.
                for (int s = 0; s < 340; s += 10)
                    pDC->FillSolidRect(nPx - s / 2, nPy + s, s, 12, pDC->GetBkColor());
                CPen pen(PS_SOLID, k == set.nSelected && !pDC->IsPrinting() ? 100 : 40, v->GetDocument()->scTextColor);
                CPen *pOld = pDC->SelectObject(&pen);
                pDC->MoveTo(nPx, nPy);
                pDC->LineTo(nPx - 170, nPy + 340);
                pDC->LineTo(nPx + 170, nPy + 340);
                pDC->LineTo(nPx, nPy);
                pDC->SelectObject(pOld);
                text.Format("%d", k + 1);
                pDC->SetBkMode(OPAQUE);
                v->VTextOut(pDC, nPx + 220, nPy + 640, text);
                pDC->SetBkMode(TRANSPARENT);
            }
            text.Format("%d: %.6lg; %.6lg", k + 1, x, y);
            Readout(v, pDC, nX, &nY, text);
            if (k == 0) {
                x0 = x;
                y0 = y;
                bFirst = true;
            } else if (bFirst) {
                text.Format("%d-1: %.6lg; %.6lg", k + 1, x - x0, y - y0);
                Readout(v, pDC, nX, &nY, text);
            }
        }
        // Ширина не убывает: иначе график менял бы размер, пока маркер ведут по кривой.
        v->graphFit.Legend(set.nWidth - int(v->tmcgrwin.sGrView.nXmax * 0.05), -nY);
    }

    /// @brief Находит ошибки в подписях и строки, где они нарисованы.
    /// @param[in] v        вид
    /// @param[in] wanted   описывает, что ищет кривая: порт, тип волны
    template <class View, class Wanted>
    static QList<CurveFault> Faults(View *v, Wanted wanted)
    {
        QList<CurveFault> out;
        const auto &doc = v->GetDocument()->grdoc;
        for (int i = 0; i < doc.nGraph && doc.psGraph != NULL; i++) {
            const auto &g = doc.psGraph[i];
            if (!g.OutFlag || !tmclabel::isError(g.szGrapPodp))
                continue;
            // Те же строки, что рисует OnDrawGraph3: шаг 700, текст — вниз от половины шага.
            const int nXmax = v->tmcgrwin.sGrView.nXmax;
            CPoint a(int(nXmax * 1.10), -int((i + 0.5) * 700)), b(int(nXmax * 1.15) + v->graphFit.nLegend, -int((i + 1.5) * 700));
            CClientDC dc(v);
            dc.LPtoDP(&a);
            dc.LPtoDP(&b);
            CurveFault f;
            f.fault.curve = i;
            f.fault.caption = tmcui::fromProgram(g.szGrapPodp);
            f.fault.file = QString::fromLocal8Bit(g.szFileName ? g.szFileName : "");
            f.fault.wanted = wanted(g);
            f.row = QRectF(QPointF(a.x, a.y), QPointF(b.x, b.y)).normalized();
            out << f;
        }
        return out;
    }

private:
    /// @brief Выводит строку отсчёта и переходит к следующей.
    /// @tparam View  `CTMCGROUTView` любого вьювера
    /// @param[in]     v     вид
    /// @param[in]     pDC   контекст рисования
    /// @param[in]     nX    левый край, 0.01 мм
    /// @param[in,out] pnY   верхний край, 0.01 мм
    /// @param[in]     text  строка
    template <class View>
    static void Readout(View *v, CDC *pDC, int nX, int *pnY, const CString &text)
    {
        v->VTextOut(pDC, nX, *pnY, text);
        v->markers.nWidth = (std::max)(v->markers.nWidth, v->nTextWidth);
        *pnY -= 500;
    }
};
