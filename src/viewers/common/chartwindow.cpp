/// @file chartwindow.cpp
/// @brief Окно графиков 5.2 для MFC: рисование (GDI+), параметры, лупа, таблица, сохранение.
#include "stdafx.h"
#include "chartwindow.h"

#include "i18n/tmci18n.h"

#include <commctrl.h>
#include <commdlg.h>
#include <objidl.h>
#ifdef NOMINMAX                 // заголовкам GDI+ нужны min и max
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#endif
#include <gdiplus.h>

#include <cmath>
#include <memory>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")

namespace tmcchart {

using tmci18n::tr;
using Gdiplus::REAL;

COLORREF color(int i)
{
    static const COLORREF c[] = { RGB(42, 120, 214), RGB(235, 104, 52), RGB(27, 175, 122), RGB(201, 133, 0),
                                  RGB(213, 81, 129), RGB(0, 131, 0), RGB(74, 58, 167), RGB(227, 73, 72) };
    return c[size_t(i) % 8];
}

COLORREF onWhite(COLORREF c)
{
    double r = GetRValue(c), g = GetGValue(c), b = GetBValue(c);
    const double light = (0.3 * r + 0.59 * g + 0.11 * b) / 255;
    const double k = light > 0.6 ? 0.6 / light : 1;
    return RGB(BYTE(r * k), BYTE(g * k), BYTE(b * k));
}

QString number(double v, int digits)
{
    return std::isfinite(v) ? QString::number(v == 0 ? 0.0 : v, 'g', digits) : QString("-");
}

void range(Map &map, double depth)
{
    double top = -std::numeric_limits<double>::infinity();
    for (const float v : map.v)
        if (std::isfinite(v))
            top = qMax(top, double(v));
    map.hi = std::isfinite(top) ? std::ceil(top - 0.01) : 0;
    map.lo = map.hi - depth;
}

namespace {

enum { IDC_COPY = 100, IDC_PICTURE, IDC_DATA, IDC_TABLE, IDC_NOTE, IDC_OPTION = 200 };
const UINT_PTR kWatch = 1, kEdit = 2;

Gdiplus::Color gdi(COLORREF c, BYTE a = 255) { return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c)); }

/// @brief Шкала одного оттенка: мало — светлая, много — тёмная.
COLORREF scale(double t)
{
    static const int s[][3] = { { 240, 246, 253 }, { 158, 197, 244 }, { 57, 135, 229 }, { 24, 79, 149 }, { 9, 32, 66 } };
    t = qMax(0.0, qMin(1.0, t)) * 4;
    const int i = qMin(3, int(t));
    const double w = t - i;
    return RGB(BYTE(s[i][0] + w * (s[i + 1][0] - s[i][0])), BYTE(s[i][1] + w * (s[i + 1][1] - s[i][1])), BYTE(s[i][2] + w * (s[i + 1][2] - s[i][2])));
}

/// @brief Шаг делений 1, 2 или 5 на степень десяти.
double niceStep(double span, int count)
{
    const double raw = span / qMax(1, count), p = std::pow(10.0, std::floor(std::log10(raw)));
    for (const double k : { 1.0, 2.0, 5.0 })
        if (raw <= k * p * 1.0001)
            return k * p;
    return 10 * p;
}

struct Area { double x0 = 0, x1 = 1, y0 = 0, y1 = 1; };

class Window
{
public:
    Window(HWND owner, const Kind &kind, const QString &document, const std::function<size_t()> &stamp)
        : m_owner(owner), m_kind(kind), m_stamp(kind.stamp ? kind.stamp : stamp)
    {
        CWinApp *app = AfxGetApp();
        for (Option &o : m_kind.options)
            if (o.key)
                o.value = atof(app->GetProfileString("Charts", o.key, QString::number(o.value, 'g', 10).toUtf8().constData()));
        m_title = m_kind.title + QString(" - ") + document;
    }
    ~Window()
    {
        if (m_font) ::DeleteObject(m_font);
    }

    void create(HWND parent)
    {
        static const ATOM cls = [] {
            WNDCLASSEXW c = { sizeof c };
            c.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
            c.lpfnWndProc = proc;
            c.hInstance = AfxGetInstanceHandle();
            c.hCursor = ::LoadCursor(nullptr, IDC_CROSS);
            c.hbrBackground = HBRUSH(COLOR_BTNFACE + 1);
            c.lpszClassName = L"TmcChartWindow";
            return ::RegisterClassExW(&c);
        }();
        ::CreateWindowExW(0, LPCWSTR(ULONG_PTR(cls)), m_title.w(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                          scaled(980), scaled(700), parent, nullptr, AfxGetInstanceHandle(), this);
        ::ShowWindow(m_h, SW_SHOW);
    }

private:
    HWND m_h = nullptr, m_owner, m_table = nullptr, m_note = nullptr;
    Kind m_kind;
    QString m_title;
    std::function<size_t()> m_stamp;
    size_t m_seen = 0;
    Chart m_chart;
    HFONT m_font = nullptr;
    std::vector<HWND> m_edits, m_names;
    std::vector<QStringList> m_items;
    RECT m_rc = {};             ///< место графика в окне
    Gdiplus::RectF m_plot;      ///< область осей
    Area m_full, m_view;
    bool m_zoomed = false, m_drag = false, m_busy = false;
    POINT m_from = {}, m_at = { -1, -1 };
    std::unique_ptr<Gdiplus::Bitmap> m_mapPicture;

    static int scaled(int v) { static const int dpi = [] { HDC d = ::GetDC(nullptr); const int r = ::GetDeviceCaps(d, LOGPIXELSY); ::ReleaseDC(nullptr, d); return r; }(); return ::MulDiv(v, dpi, 96); }

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
    {
        Window *self = reinterpret_cast<Window *>(::GetWindowLongPtrW(h, GWLP_USERDATA));
        if (m == WM_NCCREATE) {
            self = static_cast<Window *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
            self->m_h = h;
            ::SetWindowLongPtrW(h, GWLP_USERDATA, LONG_PTR(self));
        }
        if (m == WM_NCDESTROY) {
            ::SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            delete self;
            return ::DefWindowProcW(h, m, w, l);
        }
        return self ? self->message(m, w, l) : ::DefWindowProcW(h, m, w, l);
    }

    HWND child(const wchar_t *cls, const QString &text, DWORD style, int id, DWORD ex = 0)
    {
        HWND c = ::CreateWindowExW(ex, cls, text.w(), WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, m_h, HMENU(INT_PTR(id)), AfxGetInstanceHandle(), nullptr);
        ::SendMessageW(c, WM_SETFONT, WPARAM(m_font), 0);
        return c;
    }

    void build()
    {
        m_font = ::CreateFontW(-scaled(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        m_kind.build(m_kind.options);       // списки кривых заполняются здесь
        for (size_t i = 0; i < m_kind.options.size(); ++i) {
            const Option &o = m_kind.options[i];
            m_names.push_back(child(L"STATIC", o.name, SS_LEFT, 0));
            const bool list = !o.items.isEmpty();
            m_edits.push_back(list ? child(L"COMBOBOX", QString(), CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, IDC_OPTION + int(i))
                                   : child(L"EDIT", number(o.value, 8), ES_AUTOHSCROLL | WS_TABSTOP, IDC_OPTION + int(i), WS_EX_CLIENTEDGE));
        }
        m_items.resize(m_edits.size());
        child(L"BUTTON", tr("Копировать", "Copy"), WS_TABSTOP, IDC_COPY);
        child(L"BUTTON", tr("Рисунок...", "Picture..."), WS_TABSTOP, IDC_PICTURE);
        child(L"BUTTON", tr("Данные...", "Data..."), WS_TABSTOP, IDC_DATA);
        m_table = child(WC_LISTVIEWW, QString(), LVS_REPORT | LVS_NOSORTHEADER | WS_TABSTOP, IDC_TABLE, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(m_table, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        m_note = child(L"STATIC", QString(), SS_LEFT | SS_NOPREFIX, IDC_NOTE);
        refresh(true);
        ::SetTimer(m_h, kWatch, 1000, nullptr);
    }

    /// Списки параметров -> в выпадающие списки.
    void fillLists()
    {
        for (size_t i = 0; i < m_edits.size(); ++i) {
            const Option &o = m_kind.options[i];
            if (o.items.isEmpty())
                continue;
            if (!(m_items[i] == o.items)) {
                m_items[i] = o.items;
                ::SendMessageW(m_edits[i], CB_RESETCONTENT, 0, 0);
                for (const QString &s : o.items)
                    ::SendMessageW(m_edits[i], CB_ADDSTRING, 0, LPARAM(s.w()));
            }
            ::SendMessageW(m_edits[i], CB_SETCURSEL, WPARAM(o.index()), 0);
        }
    }

    void refresh(bool force)
    {
        if (m_owner && !::IsWindow(m_owner)) {
            ::DestroyWindow(m_h);
            return;
        }
        const size_t now = m_stamp();
        if (!now || (!force && now == m_seen))
            return;
        m_seen = now;
        m_busy = true;
        m_chart = m_kind.build(m_kind.options);
        fillLists();
        fillTable();
        ::SetWindowTextW(m_note, m_chart.note.w());
        m_mapPicture.reset();
        fit();
        layout();
        m_busy = false;
        ::InvalidateRect(m_h, nullptr, FALSE);
    }

    void fillTable()
    {
        ListView_DeleteAllItems(m_table);
        while (ListView_DeleteColumn(m_table, 0)) {}
        for (int c = 0; c < m_chart.header.size(); ++c) {
            LVCOLUMNW col = { LVCF_TEXT | LVCF_WIDTH };
            col.pszText = const_cast<wchar_t *>(m_chart.header[c].w());
            col.cx = scaled(c ? 110 : 190);
            ::SendMessageW(m_table, LVM_INSERTCOLUMNW, WPARAM(c), LPARAM(&col));
        }
        for (int r = 0; r < m_chart.rows.size(); ++r)
            for (int c = 0; c < m_chart.rows[r].size() && c < m_chart.header.size(); ++c) {
                LVITEMW it = { LVIF_TEXT };
                it.iItem = r;
                it.iSubItem = c;
                it.pszText = const_cast<wchar_t *>(m_chart.rows[r][c].w());
                ::SendMessageW(m_table, c ? LVM_SETITEMW : LVM_INSERTITEMW, 0, LPARAM(&it));
            }
    }

    /// Диапазон осей по данным.
    void fit()
    {
        Area a = { INFINITY, -INFINITY, INFINITY, -INFINITY };
        const Map &m = m_chart.map;
        if (m.nx > 1 && m.ny > 1)
            a = { m.x0, m.x0 + m.dx * (m.nx - 1), m.y0, m.y0 + m.dy * (m.ny - 1) };
        for (const Series &s : m_chart.series)
            for (size_t i = 0; i < s.x.size(); ++i)
                if (std::isfinite(s.x[i]) && std::isfinite(s.y[i])) {
                    a.x0 = qMin(a.x0, s.x[i]);
                    a.x1 = qMax(a.x1, s.x[i]);
                    a.y0 = qMin(a.y0, s.y[i]);
                    a.y1 = qMax(a.y1, s.y[i]);
                }
        if (!(a.x1 >= a.x0))
            a = Area();
        if (a.x1 == a.x0) { a.x0 -= 0.5; a.x1 += 0.5; }
        if (m_chart.round) {
            const double r = qMax(qMax(-a.x0, a.x1), qMax(-a.y0, a.y1)) * 1.08;
            a = { -r, r, -r, r };
        } else if (m.nx < 2) {
            const double d = a.y1 > a.y0 ? (a.y1 - a.y0) * 0.05 : qMax(1e-12, std::fabs(a.y0) * 0.1 + (a.y0 == 0 ? 1 : 0));
            a.y0 -= d;
            a.y1 += d;
            if (std::isfinite(m_chart.yLo)) a.y0 = m_chart.yLo;
            if (std::isfinite(m_chart.yHi)) a.y1 = m_chart.yHi;
        }
        m_full = a;
        if (!m_zoomed)
            m_view = a;
    }

    void layout()
    {
        RECT rc;
        ::GetClientRect(m_h, &rc);
        const int g = scaled(8), row = scaled(24);
        int x = g, y = g;
        HDC dc = ::GetDC(m_h);
        HGDIOBJ old = ::SelectObject(dc, m_font);
        for (size_t i = 0; i < m_edits.size(); ++i) {
            const Option &o = m_kind.options[i];
            SIZE s = {};
            ::GetTextExtentPoint32W(dc, o.name.w(), o.name.size(), &s);
            int width = scaled(64);
            for (const QString &t : o.items) {
                SIZE z = {};
                ::GetTextExtentPoint32W(dc, t.w(), t.size(), &z);
                width = qMax(width, qMin(scaled(330), int(z.cx) + scaled(34)));
            }
            if (x > g && x + s.cx + width + g > rc.right) { x = g; y += row + g / 2; }
            ::MoveWindow(m_names[i], x, y + scaled(4), s.cx + 2, row - scaled(4), TRUE);
            x += s.cx + scaled(6);
            ::MoveWindow(m_edits[i], x, y, width, o.items.isEmpty() ? row - scaled(1) : scaled(320), TRUE);
            x += width + scaled(12);
        }
        const int bw = scaled(92);
        if (x > g && x + 3 * (bw + g) > rc.right) { x = g; y += row + g / 2; }
        for (int id : { IDC_COPY, IDC_PICTURE, IDC_DATA }) {
            ::MoveWindow(::GetDlgItem(m_h, id), x, y, bw, row, TRUE);
            x += bw + g / 2;
        }
        y += row + g;
        RECT t = { 0, 0, rc.right - 2 * g, 0 };
        if (!m_chart.note.isEmpty())
            ::DrawTextW(dc, m_chart.note.w(), -1, &t, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        ::SelectObject(dc, old);
        ::ReleaseDC(m_h, dc);
        const int noteH = m_chart.note.isEmpty() ? 0 : int(t.bottom) + scaled(4);
        const int tableH = m_chart.rows.isEmpty() ? 0 : qMin(int(rc.bottom - y) / 3, scaled(28) + scaled(20) * m_chart.rows.size() + scaled(8));
        ::MoveWindow(m_note, g, rc.bottom - noteH, rc.right - 2 * g, noteH, TRUE);
        ::MoveWindow(m_table, g, rc.bottom - noteH - tableH - (tableH ? g : 0), rc.right - 2 * g, tableH, TRUE);
        ::ShowWindow(m_table, tableH ? SW_SHOW : SW_HIDE);
        m_rc = { g, y, qMax(LONG(g + 10), rc.right - g), qMax(LONG(y + 10), rc.bottom - noteH - tableH - (tableH ? 2 * g : g)) };
    }

    // --- рисование ---------------------------------------------------------------------------

    REAL px(double x) const { return REAL(m_plot.X + (x - m_view.x0) / (m_view.x1 - m_view.x0) * m_plot.Width); }
    REAL py(double y) const { return REAL(m_plot.Y + (m_view.y1 - y) / (m_view.y1 - m_view.y0) * m_plot.Height); }

    void draw(Gdiplus::Graphics &g, Gdiplus::RectF all, bool screen)
    {
        using namespace Gdiplus;
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        SolidBrush back(Color(255, 255, 255)), ink(Color(11, 11, 11)), dim(Color(82, 81, 78));
        g.FillRectangle(&back, all);
        FontFamily family(L"Segoe UI");
        Font font(&family, REAL(scaled(12)), FontStyleRegular, UnitPixel);
        const REAL h = font.GetHeight(&g), pad = REAL(scaled(8));
        const auto text = [&](const QString &s, REAL x, REAL y, const Brush *b) { g.DrawString(s.w(), -1, &font, PointF(x, y), StringFormat::GenericTypographic(), b); };
        const auto width = [&](const QString &s) { RectF r; g.MeasureString(s.w(), -1, &font, PointF(0, 0), StringFormat::GenericTypographic(), &r); return r.Width; };

        // Подписи кривых — столбцом справа.
        std::vector<const Series *> legend;
        REAL right = 0;
        for (const Series &s : m_chart.series)
            if (!s.name.isEmpty()) {
                legend.push_back(&s);
                right = (std::max)(right, width(s.name));
            }
        const bool map = m_chart.map.nx > 1;
        right = legend.empty() ? 0 : (std::min)(right + REAL(scaled(30)), all.Width * 0.4f);
        const REAL bar = map ? REAL(scaled(86)) : 0;

        const Area v = m_view;
        const double sy = niceStep(v.y1 - v.y0, (std::max)(2, int(all.Height / scaled(48))));
        std::vector<double> ty;
        for (double y = std::ceil(v.y0 / sy) * sy; y <= v.y1 + sy * 1e-9 && ty.size() < 100; y += sy)
            ty.push_back(std::fabs(y) < sy * 1e-9 ? 0 : y);
        REAL left = 0;
        if (!m_chart.round)
            for (double y : ty)
                left = (std::max)(left, width(number(y)));
        m_plot = RectF(all.X + pad + left + (m_chart.round ? 0 : pad), all.Y + pad + h * 1.5f, 0, 0);
        m_plot.Width = (std::max)(20.f, all.GetRight() - pad - right - bar - m_plot.X);
        m_plot.Height = (std::max)(20.f, all.GetBottom() - (m_chart.round ? pad : 2.8f * h) - m_plot.Y);
        if (m_chart.round) {
            const REAL side = (std::min)(m_plot.Width, m_plot.Height);
            m_plot.X += (m_plot.Width - side) / 2;
            m_plot.Y += (m_plot.Height - side) / 2;
            m_plot.Width = m_plot.Height = side;
        }
        if (m_chart.equal && v.x1 > v.x0 && v.y1 > v.y0) {
            const REAL one = REAL((std::min)(m_plot.Width / (v.x1 - v.x0), m_plot.Height / (v.y1 - v.y0)));
            m_plot.Width = (std::max)(20.f, one * REAL(v.x1 - v.x0));
            m_plot.Height = (std::max)(20.f, one * REAL(v.y1 - v.y0));
        }
        if (m_chart.series.empty() && !map)
            return;

        if (map)
            drawMap(g, all, bar, right, text, &dim, h);
        Pen grid(Color(225, 224, 217), 1), axis(Color(195, 194, 183), 1);
        if (!m_chart.round) {
            const double sx = niceStep(v.x1 - v.x0, (std::max)(2, int(m_plot.Width / scaled(90))));
            for (double x = std::ceil(v.x0 / sx) * sx; x <= v.x1 + sx * 1e-9; x += sx) {
                if (std::fabs(x) < sx * 1e-9) x = 0;
                if (!map) g.DrawLine(&grid, px(x), m_plot.Y, px(x), m_plot.GetBottom());
                const QString s = number(x);
                text(s, px(x) - width(s) / 2, m_plot.GetBottom() + REAL(scaled(3)), &dim);
            }
            for (double y : ty) {
                if (!map) g.DrawLine(&grid, m_plot.X, py(y), m_plot.GetRight(), py(y));
                const QString s = number(y);
                text(s, m_plot.X - REAL(scaled(5)) - width(s), py(y) - h / 2, &dim);
            }
            g.DrawRectangle(&axis, m_plot);
            text(m_chart.xName, m_plot.X + (m_plot.Width - width(m_chart.xName)) / 2, m_plot.GetBottom() + REAL(scaled(5)) + h, &ink);
            text(m_chart.yName, all.X + pad, all.Y + REAL(scaled(3)), &ink);
        }

        g.SetClip(RectF(m_plot.X - 1, m_plot.Y - 1, m_plot.Width + 2, m_plot.Height + 2));
        for (const Series &s : m_chart.series) {
            Pen pen(s.grid ? Color(205, 204, 196) : gdi(s.color), s.grid ? 1.f : REAL(scaled(2)));
            pen.SetLineJoin(LineJoinRound);
            if (s.dashed) pen.SetDashStyle(DashStyleDash);
            SolidBrush dot(gdi(s.color));
            std::vector<PointF> part;
            const auto flush = [&] { if (part.size() > 1) g.DrawLines(&pen, part.data(), INT(part.size())); part.clear(); };
            for (size_t i = 0; i < s.x.size(); ++i) {
                if (!std::isfinite(s.x[i]) || !std::isfinite(s.y[i])) { flush(); continue; }
                // Далёкие точки прижимаются: GDI+ не рисует координаты больше миллиарда.
                const PointF p((std::max)(-30000.f, (std::min)(30000.f, px(s.x[i]))), (std::max)(-30000.f, (std::min)(30000.f, py(s.y[i]))));
                if (s.dots) { const REAL r = REAL(scaled(100)) * (s.x.size() > 200 ? 0.015f : 0.04f); g.FillEllipse(&dot, p.X - r, p.Y - r, 2 * r, 2 * r); }
                else part.push_back(p);
            }
            flush();
        }
        g.ResetClip();
        for (const Label &l : m_chart.labels) if (m_plot.Contains(px(l.x), py(l.y)) || m_chart.round)
            text(l.text, px(l.x) + REAL(scaled(3)), py(l.y) - h, &dim);
        g.ResetClip();

        REAL ly = m_plot.Y;
        if (m_chart.round) ly = all.Y + pad;
        const REAL lx = all.GetRight() - pad - right + REAL(scaled(6));
        for (const Series *s : legend) {
            if (ly + h > all.GetBottom()) break;
            Pen pen(gdi(s->color), REAL(scaled(2)));
            if (s->dashed) pen.SetDashStyle(DashStyleDash);
            g.DrawLine(&pen, lx, ly + h / 2, lx + REAL(scaled(16)), ly + h / 2);
            const RectF box(lx + REAL(scaled(21)), ly, right - REAL(scaled(24)), h * 1.2f);
            StringFormat f(StringFormat::GenericTypographic());
            f.SetTrimming(StringTrimmingEllipsisCharacter);
            f.SetFormatFlags(StringFormatFlagsNoWrap);
            g.DrawString(s->name.w(), -1, &font, box, &f, &ink);
            ly += h * 1.35f;
        }

        if (screen)
            drawPointer(g, all, text, width, h);
    }

    template <class Text>
    void drawMap(Gdiplus::Graphics &g, Gdiplus::RectF all, REAL bar, REAL right, Text text, const Gdiplus::Brush *dim, REAL h)
    {
        using namespace Gdiplus;
        const Map &m = m_chart.map;
        if (!m_mapPicture) {
            m_mapPicture = std::make_unique<Bitmap>(m.nx, m.ny, PixelFormat32bppARGB);
            BitmapData d;
            Rect r(0, 0, m.nx, m.ny);
            if (m_mapPicture->LockBits(&r, ImageLockModeWrite, PixelFormat32bppARGB, &d) == Ok) {
                for (int j = 0; j < m.ny; ++j) {
                    ARGB *line = reinterpret_cast<ARGB *>(static_cast<BYTE *>(d.Scan0) + d.Stride * (m.ny - 1 - j));
                    for (int i = 0; i < m.nx; ++i) {
                        const float v = m.v[size_t(j) * size_t(m.nx) + size_t(i)];
                        line[i] = std::isfinite(v) ? gdi(scale((v - m.lo) / (m.hi - m.lo))).GetValue() : 0;
                    }
                }
                m_mapPicture->UnlockBits(&d);
            }
        }
        g.SetClip(m_plot);
        g.SetInterpolationMode(InterpolationModeNearestNeighbor);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        const REAL x0 = px(m.x0 - m.dx / 2), x1 = px(m.x0 + m.dx * (m.nx - 0.5)), y1 = py(m.y0 - m.dy / 2), y0 = py(m.y0 + m.dy * (m.ny - 0.5));
        g.DrawImage(m_mapPicture.get(), RectF(x0, y0, x1 - x0, y1 - y0), 0, 0, REAL(m.nx), REAL(m.ny), UnitPixel);
        g.SetPixelOffsetMode(PixelOffsetModeDefault);
        g.ResetClip();
        const REAL bx = all.GetRight() - right - bar + REAL(scaled(10)), bw = REAL(scaled(14)), step = m_plot.Height / 100;
        for (int i = 0; i < 100; ++i) {
            SolidBrush b(gdi(scale(1 - (i + 0.5) / 100)));
            g.FillRectangle(&b, bx, m_plot.Y + step * i, bw, step + 1);
        }
        for (int i = 0; i <= 4; ++i)
            text(number(m.hi - (m.hi - m.lo) * i / 4, 4), bx + bw + REAL(scaled(5)), m_plot.Y + m_plot.Height * i / 4 - (i == 4 ? h : i ? h / 2 : 0), dim);
        text(m.name, bx - REAL(scaled(10)), all.Y + REAL(scaled(3)), dim);
    }

    template <class Text, class Width>
    void drawPointer(Gdiplus::Graphics &g, Gdiplus::RectF all, Text text, Width width, REAL h)
    {
        using namespace Gdiplus;
        const REAL mx = REAL(m_at.x), my = REAL(m_at.y);
        if (m_drag) {
            SolidBrush b(Color(40, 42, 120, 214));
            Pen p(Color(42, 120, 214), 1);
            const RectF r((std::min)(mx, REAL(m_from.x)), (std::min)(my, REAL(m_from.y)), std::fabs(mx - m_from.x), std::fabs(my - m_from.y));
            g.FillRectangle(&b, r);
            g.DrawRectangle(&p, r);
            return;
        }
        if (!m_plot.Contains(mx, my))
            return;
        QString s;
        const Map &m = m_chart.map;
        if (m.nx > 1) {
            const double x = m_view.x0 + (mx - m_plot.X) / m_plot.Width * (m_view.x1 - m_view.x0), y = m_view.y1 - (my - m_plot.Y) / m_plot.Height * (m_view.y1 - m_view.y0);
            const int i = int(std::lround((x - m.x0) / m.dx)), j = int(std::lround((y - m.y0) / m.dy));
            if (i < 0 || j < 0 || i >= m.nx || j >= m.ny)
                return;
            s = m_chart.xName + QString(" ") + number(x) + QString("; ") + m_chart.yName + QString(" ") + number(y) + QString("; ") + m.name + QString(" ")
                + number(m.v[size_t(j) * size_t(m.nx) + size_t(i)], 4);
        } else {
            const Series *closest = nullptr;
            size_t at = 0;
            double best = scaled(40) * double(scaled(40));
            for (const Series &c : m_chart.series) {
                if (c.grid || c.name.isEmpty())
                    continue;
                for (size_t i = 0; i < c.x.size(); ++i) {
                    if (!std::isfinite(c.x[i]) || !std::isfinite(c.y[i]))
                        continue;
                    const double dx = px(c.x[i]) - mx, dy = py(c.y[i]) - my, d = dx * dx + dy * dy;
                    if (d < best) { best = d; closest = &c; at = i; }
                }
            }
            if (!closest)
                return;
            const REAL r = REAL(scaled(5));
            Pen ring(Color(255, 255, 255), REAL(scaled(2)));
            SolidBrush dot(gdi(closest->color));
            g.FillEllipse(&dot, px(closest->x[at]) - r, py(closest->y[at]) - r, 2 * r, 2 * r);
            g.DrawEllipse(&ring, px(closest->x[at]) - r, py(closest->y[at]) - r, 2 * r, 2 * r);
            s = closest->name + QString(":  ");
            s += m_chart.xName + QString(" ") + number(closest->param.empty() ? closest->x[at] : closest->param[at], 6) + QString("; ");
            s += m_chart.round && !closest->param.empty() ? tr("модуль ", "magnitude ") + number(std::hypot(closest->x[at], closest->y[at])) : m_chart.yName + QString(" ") + number(closest->y[at]);
        }
        const REAL w = width(s) + REAL(scaled(12)), x = (std::max)(all.X, (std::min)(mx + REAL(scaled(14)), all.GetRight() - w)), y = (std::max)(all.Y, my - h - REAL(scaled(16)));
        SolidBrush b(Color(240, 255, 255, 255)), ink(Color(11, 11, 11));
        Pen p(Color(195, 194, 183), 1);
        g.FillRectangle(&b, x, y, w, h + REAL(scaled(6)));
        g.DrawRectangle(&p, x, y, w, h + REAL(scaled(6)));
        text(s, x + REAL(scaled(6)), y + REAL(scaled(3)), &ink);
    }

    void paint()
    {
        PAINTSTRUCT ps;
        HDC dc = ::BeginPaint(m_h, &ps);
        const int w = m_rc.right - m_rc.left, h = m_rc.bottom - m_rc.top;
        HDC mem = ::CreateCompatibleDC(dc);
        HBITMAP bmp = ::CreateCompatibleBitmap(dc, m_rc.right, m_rc.bottom);
        HGDIOBJ old = ::SelectObject(mem, bmp);
        {
            Gdiplus::Graphics g(mem);
            draw(g, Gdiplus::RectF(REAL(m_rc.left), REAL(m_rc.top), REAL(w), REAL(h)), true);
        }
        ::BitBlt(dc, m_rc.left, m_rc.top, w, h, mem, m_rc.left, m_rc.top, SRCCOPY);
        ::SelectObject(mem, old);
        ::DeleteObject(bmp);
        ::DeleteDC(mem);
        ::ExcludeClipRect(dc, m_rc.left, m_rc.top, m_rc.right, m_rc.bottom);
        ::FillRect(dc, &ps.rcPaint, HBRUSH(COLOR_BTNFACE + 1));
        ::EndPaint(m_h, &ps);
    }

    std::unique_ptr<Gdiplus::Bitmap> picture()
    {
        const int w = m_rc.right - m_rc.left, h = m_rc.bottom - m_rc.top;
        auto b = std::make_unique<Gdiplus::Bitmap>(w, h, PixelFormat24bppRGB);
        Gdiplus::Graphics g(b.get());
        draw(g, Gdiplus::RectF(0, 0, REAL(w), REAL(h)), false);
        return b;
    }

    // --- команды -----------------------------------------------------------------------------

    void copyPicture()
    {
        HBITMAP h = nullptr;
        if (picture()->GetHBITMAP(Gdiplus::Color(255, 255, 255), &h) != Gdiplus::Ok || !::OpenClipboard(m_h))
            return;
        ::EmptyClipboard();
        HBITMAP copy = HBITMAP(::CopyImage(h, IMAGE_BITMAP, 0, 0, LR_COPYRETURNORG));
        if (!::SetClipboardData(CF_BITMAP, copy))
            ::DeleteObject(copy);
        ::CloseClipboard();
        ::InvalidateRect(m_h, nullptr, FALSE);
    }

    QString askFile(const wchar_t *filter, const wchar_t *ext) { return saveName(m_h, filter, ext); }
public:
    static QString saveName(HWND parent, const wchar_t *filter, const wchar_t *ext)
    {
        wchar_t name[2048] = L"";
        OPENFILENAMEW o = { sizeof o };
        o.hwndOwner = parent;
        o.lpstrFilter = filter;
        o.lpstrFile = name;
        o.nMaxFile = 2048;
        o.lpstrDefExt = ext;
        o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
        return ::GetSaveFileNameW(&o) ? QString(std::wstring(name)) : QString();
    }

private:
    void failed(const QString &file) { ::MessageBoxW(m_h, (tr("Не удалось записать файл:\n", "Cannot write the file:\n") + file).w(), m_title.w(), MB_OK | MB_ICONWARNING); }

    void savePicture()
    {
        const QString file = askFile(L"PNG (*.png)\0*.png\0", L"png");
        if (file.isEmpty())
            return;
        CLSID png;
        ::CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
        if (picture()->Save(file.w(), &png, nullptr) != Gdiplus::Ok)
            failed(file);
        ::InvalidateRect(m_h, nullptr, FALSE);
    }

    void saveData()
    {
        const QString file = askFile(L"CSV (*.csv)\0*.csv\0", L"csv");
        if (file.isEmpty())
            return;
        std::string s = "\xEF\xBB\xBF";
        const auto cell = [](const QString &t) { QString q = t; q.replace(QString("\""), QString("\"\"")); return "\"" + q.toStdString() + "\""; };
        const auto num = [](double v) { return std::isfinite(v) ? QString::number(v, 'g', 12).toStdString() : std::string(); };
        const Map &m = m_chart.map;
        if (m.nx > 1) {
            s += cell(m_chart.yName + QString(" \\ ") + m_chart.xName);
            for (int i = 0; i < m.nx; ++i) s += "," + num(m.x0 + m.dx * i);
            s += "\r\n";
            for (int j = 0; j < m.ny; ++j) {
                s += num(m.y0 + m.dy * j);
                for (int i = 0; i < m.nx; ++i) s += "," + num(m.v[size_t(j) * size_t(m.nx) + size_t(i)]);
                s += "\r\n";
            }
        }
        for (const Series &c : m_chart.series) {
            if (c.grid || c.name.isEmpty())
                continue;
            s += cell(c.name) + "\r\n" + (c.param.empty() ? "" : cell(m_chart.xName) + ",") + cell(c.param.empty() ? m_chart.xName : QString("x")) + ","
                 + cell(c.param.empty() ? m_chart.yName : QString("y")) + "\r\n";
            for (size_t i = 0; i < c.x.size(); ++i)
                s += (c.param.empty() ? "" : num(c.param[i]) + ",") + num(c.x[i]) + "," + num(c.y[i]) + "\r\n";
        }
        if (!m_chart.rows.isEmpty()) {
            for (int c = 0; c < m_chart.header.size(); ++c) s += (c ? "," : "") + cell(m_chart.header[c]);
            s += "\r\n";
            for (const QStringList &r : m_chart.rows) {
                for (int c = 0; c < r.size(); ++c) s += (c ? "," : "") + cell(r[c]);
                s += "\r\n";
            }
        }
        QFile f(file);
        if (!f.open(QIODevice::WriteOnly) || f.write(QByteArray(s)) != qint64(s.size()) || !f.flush())
            failed(file);
    }

    void option(int i, bool list)
    {
        Option &o = m_kind.options[size_t(i)];
        if (list) {
            o.value = double(::SendMessageW(m_edits[size_t(i)], CB_GETCURSEL, 0, 0));
        } else {
            wchar_t s[64] = L"";
            ::GetWindowTextW(m_edits[size_t(i)], s, 64);
            bool ok = false;
            QString t{ std::wstring(s) };
            const double v = t.replace(QString(","), QString(".")).toDouble(&ok);
            if (!ok)
                return;             // число ещё не дописано
            o.value = v;
        }
        if (o.key)
            AfxGetApp()->WriteProfileString("Charts", o.key, QString::number(o.value, 'g', 10).toUtf8().constData());
        if (list)
            m_zoomed = false;
        refresh(true);
    }

    void wheel(POINT p, int delta)
    {
        ::ScreenToClient(m_h, &p);
        if (!m_plot.Contains(REAL(p.x), REAL(p.y)))
            return;
        const double k = delta > 0 ? 0.8 : 1.25;
        const double x = m_view.x0 + (p.x - m_plot.X) / m_plot.Width * (m_view.x1 - m_view.x0), y = m_view.y1 - (p.y - m_plot.Y) / m_plot.Height * (m_view.y1 - m_view.y0);
        m_view = { x + (m_view.x0 - x) * k, x + (m_view.x1 - x) * k, y + (m_view.y0 - y) * k, y + (m_view.y1 - y) * k };
        m_zoomed = true;
        redraw();
    }

    void redraw() { ::InvalidateRect(m_h, &m_rc, FALSE); }

    void drop()
    {
        m_drag = false;
        ::ReleaseCapture();
        if (qAbs(m_at.x - m_from.x) > 6 && qAbs(m_at.y - m_from.y) > 6) {
            const auto x = [&](int p) { return m_view.x0 + (p - m_plot.X) / m_plot.Width * (m_view.x1 - m_view.x0); };
            const auto y = [&](int p) { return m_view.y1 - (p - m_plot.Y) / m_plot.Height * (m_view.y1 - m_view.y0); };
            Area a = { x(qMin(m_at.x, m_from.x)), x(qMax(m_at.x, m_from.x)), y(qMax(m_at.y, m_from.y)), y(qMin(m_at.y, m_from.y)) };
            if (m_chart.round) {        // масштаб осей остаётся равным
                const double r = qMax(a.x1 - a.x0, a.y1 - a.y0) / 2, cx = (a.x0 + a.x1) / 2, cy = (a.y0 + a.y1) / 2;
                a = { cx - r, cx + r, cy - r, cy + r };
            }
            m_view = a;
            m_zoomed = true;
        }
        redraw();
    }

    LRESULT message(UINT m, WPARAM w, LPARAM l)
    {
        const POINT p = { short(LOWORD(l)), short(HIWORD(l)) };
        switch (m) {
        case WM_CREATE:
            build();
            return 0;
        case WM_SIZE:
            if (m_note) { layout(); ::InvalidateRect(m_h, nullptr, FALSE); }
            return 0;
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO *>(l)->ptMinTrackSize = { scaled(520), scaled(420) };
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paint();
            return 0;
        case WM_CTLCOLORSTATIC:
            ::SetBkColor(HDC(w), ::GetSysColor(COLOR_BTNFACE));
            return LRESULT(::GetSysColorBrush(COLOR_BTNFACE));
        case WM_TIMER:
            if (w == kEdit) {
                ::KillTimer(m_h, kEdit);
                for (size_t i = 0; i < m_edits.size(); ++i)
                    if (m_kind.options[i].items.isEmpty())
                        option(int(i), false);
            } else {
                refresh(false);
            }
            return 0;
        case WM_COMMAND: {
            const int id = LOWORD(w), what = HIWORD(w);
            if (id >= IDC_OPTION && !m_busy) {
                if (what == CBN_SELCHANGE && !m_kind.options[size_t(id - IDC_OPTION)].items.isEmpty())
                    option(id - IDC_OPTION, true);
                else if (what == EN_CHANGE && m_note)
                    ::SetTimer(m_h, kEdit, 500, nullptr);
            }
            if (id == IDC_COPY) copyPicture();
            if (id == IDC_PICTURE) savePicture();
            if (id == IDC_DATA) saveData();
            return 0;
        }
        case WM_MOUSEWHEEL:
            wheel(p, short(HIWORD(w)));
            return 0;
        case WM_LBUTTONDOWN:
            ::SetFocus(m_h);
            if (m_plot.Contains(REAL(p.x), REAL(p.y))) { m_drag = true; m_from = m_at = p; ::SetCapture(m_h); }
            return 0;
        case WM_MOUSEMOVE:
            m_at = p;
            redraw();
            return 0;
        case WM_LBUTTONUP:
            if (m_drag) { m_at = p; drop(); }
            return 0;
        case WM_LBUTTONDBLCLK:
            m_zoomed = false;
            m_view = m_full;
            redraw();
            return 0;
        case WM_KEYDOWN:
            if (w == VK_ESCAPE) { ::DestroyWindow(m_h); return 0; }
            break;
        case WM_DESTROY:
            ::KillTimer(m_h, kWatch);
            return 0;
        }
        return ::DefWindowProcW(m_h, m, w, l);
    }
};

} // namespace

/// Однократный запуск GDI+ и списков.
static void start()
{
    static const ULONG_PTR gdiplus = [] {
        ULONG_PTR t = 0;
        Gdiplus::GdiplusStartupInput in;
        Gdiplus::GdiplusStartup(&t, &in, nullptr);
        INITCOMMONCONTROLSEX c = { sizeof c, ICC_LISTVIEW_CLASSES };
        ::InitCommonControlsEx(&c);
        return t;
    }();
    (void)gdiplus;
}

void show(CWnd *parent, HWND owner, const Kind &kind, const QString &document, const std::function<size_t()> &stamp)
{
    start();
    (new Window(owner, kind, document, stamp))->create(parent->GetSafeHwnd());
}

bool savePixels(HWND parent, std::vector<unsigned char> &bgr, int width, int height)
{
    start();
    const QString file = Window::saveName(parent, L"PNG (*.png)\0*.png\0", L"png");
    if (file.isEmpty())
        return true;
    const int stride = (3 * width + 3) / 4 * 4;
    // У OpenGL первая строка — нижняя: шаг строк отрицательный.
    Gdiplus::Bitmap b(width, height, -stride, PixelFormat24bppRGB, bgr.data() + size_t(stride) * size_t(height - 1));
    CLSID png;
    ::CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    return b.Save(file.w(), &png, nullptr) == Gdiplus::Ok;
}

} // namespace tmcchart
