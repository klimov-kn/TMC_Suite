/// @file viewhook.h
/// @brief Мышь и клавиатура графика MFC: маркеры, пояснение ошибок кривых, меню графиков 5.2.
///
/// Виды TMCGROUT, TMCROS и TMC_DN — разные классы с одинаковыми полями, поэтому функции — шаблоны.
/// Сообщения окна перехватываются до вида: щелчок по маркеру или по подписи с ошибкой не выделяет область графика.
#pragma once

#include "axisnames.h"
#include "chartwindow.h"
#include "curvelabel.h"
#include "graphfit.h"
#include "markeraccess.h"

#include "i18n/tmci18n.h"

#include <afxmt.h>
#include <commctrl.h>

/// Номера команд меню графиков; в ресурсах программ этот диапазон свободен.
enum { ID_TMC_CHART = 0x9000, ID_TMC_CHART_LAST = 0x903F, ID_TMC_SET = 0x9040, ID_TMC_SET_LAST = 0x907F,
       ID_TMC_FIT = ID_TMC_SET, ID_TMC_LABEL0, ID_TMC_LABEL1, ID_TMC_LABEL2, ID_TMC_MARK_MAX, ID_TMC_MARK_MIN, ID_TMC_MARK_CLEAR, ID_TMC_OWN };

/// Что показывать в пояснении «искали в файле»; задаёт программа.
template <class View> QString TmcWanted(View *v, int curve);

/// @brief Обработка мыши и клавиш вида.
template <class View>
class TmcViewHook
{
public:
    /// @brief Подключает обработку к окну вида; вызывается из OnInitialUpdate.
    static void Install(View *v) { ::SetWindowSubclass(v->m_hWnd, Proc, 1, DWORD_PTR(v)); }

private:
    static QList<CurveFault> Faults(View *v)
    {
        QList<CurveFault> f = TmcMarkerAccess::Faults(v, [](const auto &) { return QString(); });
        for (CurveFault &x : f)
            x.fault.wanted = TmcWanted(v, x.fault.curve);
        return f;
    }
    static int FaultAt(View *v, CPoint p)
    {
        for (const CurveFault &f : Faults(v))
            if (f.row.contains(QPointF(p.x, p.y)))
                return f.fault.curve;
        return -1;
    }
    static int MarkerAt(View *v, CPoint p)
    {
        const auto curves = TmcMarkerAccess::Curves(v);
        const tmcmark::Frame f = TmcMarkerAccess::Frame(v);
        for (int k = int(v->markers.list.size()) - 1; k >= 0; --k) {
            const tmcmark::Curve *c = tmcmark::find(curves, v->markers.list[size_t(k)].curve);
            const int i = c ? tmcmark::nearestParam(*c, v->markers.list[size_t(k)].param) : -1;
            if (i < 0)
                continue;
            const double dx = p.x - f.px(c->x(i)), dy = p.y - f.py(c->y(i));
            if (dx >= -8 && dx <= 8 && dy >= -16 && dy <= 6)
                return k;
        }
        return -1;
    }
    static void Move(View *v, CPoint p)
    {
        const auto curves = TmcMarkerAccess::Curves(v);
        const tmcmark::Frame f = TmcMarkerAccess::Frame(v);
        tmcmark::Marker &m = v->markers.list[size_t(v->markers.nSelected)];
        const tmcmark::Curve *c = tmcmark::find(curves, m.curve);
        const int i = c ? tmcmark::nearestX(*c, qMax(f.xmin, qMin(f.xmax, f.toX(p.x)))) : -1;
        if (i >= 0 && c->param[i] != m.param) {
            m.param = c->param[i];
            v->Invalidate();
        }
    }
    static bool Add(View *v, CPoint p)
    {
        const auto curves = TmcMarkerAccess::Curves(v);
        const tmcmark::Frame f = TmcMarkerAccess::Frame(v);
        int point = -1;
        const int k = f.contains(p.x, p.y) ? tmcmark::pick(curves, f, p.x, p.y, 15, &point) : -1;
        if (k < 0)
            return false;
        v->markers.list.push_back({ curves[size_t(k)].id, curves[size_t(k)].param[point] });
        v->markers.nSelected = int(v->markers.list.size()) - 1;
        v->Invalidate();
        return true;
    }
    static void Remove(View *v, int k)
    {
        v->markers.list.erase(v->markers.list.begin() + k);
        if (v->markers.nSelected > k || v->markers.nSelected >= int(v->markers.list.size()))
            --v->markers.nSelected;
        v->Invalidate();
    }

    static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
    {
        View *v = reinterpret_cast<View *>(data);
        const CPoint p(short(LOWORD(l)), short(HIWORD(l)));
        static bool drag = false;
        static int fault = -1;
        switch (m) {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK: {
            const int k = MarkerAt(v, p);
            fault = k < 0 ? FaultAt(v, p) : -1;
            if (fault >= 0)
                return 0;
            if (k >= 0) {
                v->markers.nSelected = k;
                v->Invalidate();
            }
            if (k >= 0 || ((w & MK_CONTROL) && Add(v, p))) {
                drag = true;
                ::SetFocus(h);
                ::SetCapture(h);
                return 0;
            }
            break;
        }
        case WM_MOUSEMOVE:
            if (drag) {
                Move(v, p);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (drag) {
                drag = false;
                ::ReleaseCapture();
                return 0;
            }
            if (fault >= 0) {
                const int c = fault;
                fault = -1;
                if (FaultAt(v, p) == c)
                    TmcShowCurveFaults(v, Faults(v), c);
                return 0;
            }
            break;
        case WM_RBUTTONDOWN: {
            const int k = v->markers.list.empty() ? -1 : MarkerAt(v, p);
            if (k >= 0) {
                Remove(v, k);
                return 0;
            }
            break;
        }
        case WM_KEYDOWN:
            if (v->markers.nSelected >= 0 && w == VK_DELETE) {
                Remove(v, v->markers.nSelected);
                return 0;
            }
            if (v->markers.nSelected >= 0 && ::GetKeyState(VK_CONTROL) < 0 && (w == VK_LEFT || w == VK_RIGHT)) {
                const auto curves = TmcMarkerAccess::Curves(v);
                tmcmark::Marker &k = v->markers.list[size_t(v->markers.nSelected)];
                const tmcmark::Curve *c = tmcmark::find(curves, k.curve);
                const int i = c ? tmcmark::nearestParam(*c, k.param) : -1;
                if (i >= 0)
                    k.param = c->param[tmcmark::neighbour(*c, i, w == VK_RIGHT ? 1 : -1)];
                v->Invalidate();
                return 0;
            }
            break;
        case WM_SETCURSOR: {
            CPoint c;
            ::GetCursorPos(&c);
            ::ScreenToClient(h, &c);
            if (LOWORD(l) == HTCLIENT && FaultAt(v, c) >= 0) {
                ::SetCursor(::LoadCursor(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        }
        case WM_NCDESTROY:
            ::RemoveWindowSubclass(h, Proc, id);
            break;
        }
        return ::DefSubclassProc(h, m, w, l);
    }
};

/// @brief Общие настройки графиков: читаются при запуске программы.
inline void TmcLoadGraphSettings()
{
    CWinApp *app = AfxGetApp();
    g_nTmcAutoFit = app->GetProfileInt("Settings", "AutoFit", 1) ? 1 : 0;
    tmclabel::g_mode = app->GetProfileInt("Settings", "FileInLabel", tmclabel::SEVERAL);
    tmclabel::g_axisText = tmcAxisText;
    tmclabel::g_errorText = tmcErrorText;
}

/// @brief Пункт меню «Графики».
struct TmcMenuItem { UINT id; QString text; };      ///< id = 0 — разделитель

/// @brief Добавляет меню «Графики» в меню документа.
/// @param[in] hMenu  меню шаблона документа (`CMultiDocTemplate::m_hMenuShared`)
inline void TmcAddChartMenu(HMENU hMenu, const std::vector<TmcMenuItem> &items)
{
    using tmci18n::tr;
    HMENU m = ::CreatePopupMenu();
    const auto put = [m](UINT id, const QString &s) { ::AppendMenuW(m, id ? MF_STRING : MF_SEPARATOR, id, s.w()); };
    for (const TmcMenuItem &i : items)
        put(i.id, i.text);
    put(0, QString());
    put(ID_TMC_MARK_MAX, tr("Маркер в максимум первой кривой", "Marker at the maximum of the first curve"));
    put(ID_TMC_MARK_MIN, tr("Маркер в минимум первой кривой", "Marker at the minimum of the first curve"));
    put(ID_TMC_MARK_CLEAR, tr("Убрать все маркеры", "Remove all markers"));
    put(0, QString());
    put(ID_TMC_FIT, tr("Подгонять график под окно", "Fit the graph to the window"));
    put(ID_TMC_LABEL0, tr("Имя файла в подписи: когда файлов несколько", "File name in the label: when there are several files"));
    put(ID_TMC_LABEL1, tr("Имя файла в подписи: всегда", "File name in the label: always"));
    put(ID_TMC_LABEL2, tr("Имя файла в подписи: никогда", "File name in the label: never"));
    ::InsertMenuW(hMenu, UINT(qMax(0, ::GetMenuItemCount(hMenu) - 2)), MF_BYPOSITION | MF_POPUP, UINT_PTR(m), tr("&Графики", "C&harts").w());
}

/// @brief Выполняет общую команду меню; false — команда программы.
template <class View>
bool TmcSetCommand(View *v, UINT id)
{
    CWinApp *app = AfxGetApp();
    if (id == ID_TMC_FIT) {
        g_nTmcAutoFit = !g_nTmcAutoFit;
        app->WriteProfileInt("Settings", "AutoFit", g_nTmcAutoFit);
    } else if (id >= ID_TMC_LABEL0 && id <= ID_TMC_LABEL2) {
        tmclabel::g_mode = int(id - ID_TMC_LABEL0);
        app->WriteProfileInt("Settings", "FileInLabel", tmclabel::g_mode);
    } else if (id == ID_TMC_MARK_CLEAR) {
        v->markers.list.clear();
        v->markers.nSelected = -1;
    } else if (id == ID_TMC_MARK_MAX || id == ID_TMC_MARK_MIN) {
        const auto curves = TmcMarkerAccess::Curves(v);
        const tmcmark::Frame f = TmcMarkerAccess::Frame(v);
        for (const tmcmark::Curve &c : curves) {
            const int i = c.count ? tmcmark::extreme(c, f.xmin, f.xmax, id == ID_TMC_MARK_MAX) : -1;
            if (i < 0)
                continue;
            v->markers.list.push_back({ c.id, c.param[i] });
            v->markers.nSelected = int(v->markers.list.size()) - 1;
            break;
        }
    } else {
        return false;
    }
    v->Invalidate();
    return true;
}

/// @brief Отметки пунктов меню.
template <class View>
void TmcUpdateSet(View *v, CCmdUI *ui)
{
    ui->Enable(TRUE);
    if (ui->m_nID == ID_TMC_FIT)
        ui->SetCheck(g_nTmcAutoFit);
    if (ui->m_nID >= ID_TMC_LABEL0 && ui->m_nID <= ID_TMC_LABEL2)
        ui->SetRadio(int(ui->m_nID - ID_TMC_LABEL0) == tmclabel::g_mode);
    if (ui->m_nID == ID_TMC_MARK_CLEAR)
        ui->Enable(!v->markers.list.empty());
}
