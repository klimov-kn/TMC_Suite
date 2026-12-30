/// @file errorwindow.cpp
/// @brief Окно «Ошибка» ядра MFC.
#include "stdafx.h"
#include "errorwindow.h"

#include "errorhelp.h"
#include "taskreport.h"
#include "i18n/tmci18n.h"

using errorhelp::Kind;
using errorhelp::Place;
using tmci18n::tr;

namespace {

/// Ошибка или предупреждение из списка.
struct Problem {
	errorhelp::Message message;
	QString task;
	Place place;
	bool placed = false;    ///< место уже нашла проверка задания
};

QMutex g_lock;
QVector<Problem> g_problems;
int g_nStep = 0;            ///< считаемый шаг: в предупреждениях ядро его не пишет
bool g_bTask = false;       ///< список получен проверкой задания

enum { IDC_LIST = 1001, IDC_TEXT, IDC_COPY };

/// @brief Описание одной ошибки для окна и для буфера обмена.
QString describe(Problem &p)
{
	if (!p.placed) {
		p.place = errorhelp::locate(p.task, p.message);
		p.placed = true;
	}
	const errorhelp::Help help = errorhelp::explain(p.message, p.place);
	const QString nl("\r\n");
	QString s = tr("Сообщение ядра:", "Kernel message:") + nl + p.message.text + nl + nl
		+ tr("Что случилось:", "What happened:") + nl
		+ (help.known() ? help.meaning : tr("Для этого сообщения пояснения пока нет.", "There is no explanation for this message yet.")) + nl;
	if (!help.fix.isEmpty())
		s += nl + tr("Как исправить:", "How to fix it:") + nl + help.fix + nl;
	if (p.place.found()) {
		s += nl + tr("Место: %1, строка %2", "Place: %1, line %2").arg(QFileInfo(p.place.file).fileName()).arg(p.place.line) + nl;
		for (const errorhelp::SourceLine &l : p.place.context) {
			QString code = l.text;
			code.replace(QString("\t"), QString(" ")).remove(QString("\r"));
			const QString number = (l.number == p.place.line ? QString("> ") : QString("  ")) + QString::number(l.number) + QString("  ");
			s += number + code + nl;
			if (l.number == p.place.line && p.place.column >= 0)
				s += QString(std::wstring(size_t(number.size() + p.place.column), L' ') + std::wstring(size_t(qMax(1, p.place.length)), L'^')) + nl;
		}
		if (!p.place.note.isEmpty())
			s += p.place.note + nl;
		if (p.place.fromMacro)
			s += tr("Текст подставлен через #define.", "The text comes from a #define.") + nl;
	}
	return s;
}

/// @brief Строка списка: шаг, место, коротко что случилось.
QString brief(Problem &p)
{
	describe(p);
	const errorhelp::Help help = errorhelp::explain(p.message, p.place);
	QStringList where;
	if (p.message.step > 0)
		where << tr("шаг %1", "step %1").arg(p.message.step);
	if (p.place.found())
		where << tr("строка %1", "line %1").arg(p.place.line);
	return (p.message.kind == Kind::Warning ? tr("Предупреждение", "Warning") : tr("Ошибка", "Error"))
		+ (where.isEmpty() ? QString() : QString(" (") + where.join(QString(", ")) + QString(")")) + QString(": ")
		+ (help.known() ? help.meaning : p.message.text.simplified());
}

/// Данные открытого окна.
struct Window {
	QVector<Problem> list;
	HFONT font = nullptr;
};

void showSelected(HWND h, Window *w)
{
	const int n = int(::SendDlgItemMessageW(h, IDC_LIST, LB_GETCURSEL, 0, 0));
	if (n >= 0 && n < w->list.size())
		::SetDlgItemTextW(h, IDC_TEXT, describe(w->list[n]).w());
}

void copyText(HWND h)
{
	std::vector<wchar_t> text(size_t(::GetWindowTextLengthW(::GetDlgItem(h, IDC_TEXT))) + 1);
	::GetDlgItemTextW(h, IDC_TEXT, text.data(), int(text.size()));
	if (!::OpenClipboard(h))
		return;
	::EmptyClipboard();
	if (HGLOBAL g = ::GlobalAlloc(GMEM_MOVEABLE, text.size() * sizeof(wchar_t))) {
		if (void *to = ::GlobalLock(g)) {
			memcpy(to, text.data(), text.size() * sizeof(wchar_t));
			::GlobalUnlock(g);
		}
		if (!::SetClipboardData(CF_UNICODETEXT, g))
			::GlobalFree(g);
	}
	::CloseClipboard();
}

INT_PTR CALLBACK dialogProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
	Window *w = reinterpret_cast<Window *>(::GetWindowLongPtrW(h, DWLP_USER));
	if (msg == WM_INITDIALOG) {
		w = reinterpret_cast<Window *>(lp);
		::SetWindowLongPtrW(h, DWLP_USER, lp);
		const QString title = tr("Ошибки: %1", "Errors: %1").arg(w->list.size());
		// Прямо в DefWindowProcW: MFC этой сборки (MBCS) переводит заголовок в UTF-8 и обрезает его.
		::DefWindowProcW(h, WM_SETTEXT, 0, LPARAM((title + QString(" - ") + QFileInfo(w->list[0].task).fileName()).w()));
		HDC dc = ::GetDC(h);
		w->font = ::CreateFontW(-::MulDiv(10, ::GetDeviceCaps(dc, LOGPIXELSY), 72), 0, 0, 0, FW_NORMAL, 0, 0, 0,
			DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
		::ReleaseDC(h, dc);
		::SendDlgItemMessageW(h, IDC_TEXT, WM_SETFONT, WPARAM(w->font), TRUE);
		for (Problem &p : w->list)
			::SendDlgItemMessageW(h, IDC_LIST, LB_ADDSTRING, 0, LPARAM(brief(p).w()));
		::SendDlgItemMessageW(h, IDC_LIST, LB_SETHORIZONTALEXTENT, 1600, 0);
		::SendDlgItemMessageW(h, IDC_LIST, LB_SETCURSEL, 0, 0);
		showSelected(h, w);
		return TRUE;
	}
	if (msg == WM_COMMAND) {
		switch (LOWORD(wp)) {
		case IDC_LIST:
			if (HIWORD(wp) == LBN_SELCHANGE)
				showSelected(h, w);
			return TRUE;
		case IDC_COPY:
			copyText(h);
			return TRUE;
		case IDOK:
		case IDCANCEL:
			::EndDialog(h, 0);
			return TRUE;
		}
	}
	if (msg == WM_DESTROY && w && w->font)
		::DeleteObject(w->font);
	return FALSE;
}

/// Шаблон диалога в памяти: файлы ресурсов ядер H и X не нужны.
class Template
{
public:
	Template(int cx, int cy, int nItems)
	{
		const DLGTEMPLATE t = { DWORD(DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU), 0, WORD(nItems), 0, 0, short(cx), short(cy) };
		put(&t, sizeof t);
		word(0); word(0); word(0);          // меню, класс, заголовок
		word(9); text(L"Segoe UI");
	}
	void item(WORD cls, DWORD style, int x, int y, int cx, int cy, WORD id, const QString &s)
	{
		while (m.size() % 2) m.push_back(0);  // выравнивание на 4 байта
		const DLGITEMTEMPLATE t = { style | WS_CHILD | WS_VISIBLE, 0, short(x), short(y), short(cx), short(cy), id };
		put(&t, sizeof t);
		word(0xFFFF); word(cls); text(s.w()); word(0);
	}
	const DLGTEMPLATE *get() const { return reinterpret_cast<const DLGTEMPLATE *>(m.data()); }
private:
	void word(WORD w) { m.push_back(w); }
	void text(const wchar_t *s) { do m.push_back(WORD(*s)); while (*s++); }
	void put(const void *p, size_t n) { const WORD *w = static_cast<const WORD *>(p); m.insert(m.end(), w, w + n / 2); }
	std::vector<WORD> m;
};

} // namespace

void TmcClearErrors()
{
	QMutexLocker lock(&g_lock);
	g_problems.clear();
	g_nStep = 0;
	g_bTask = false;
}

bool TmcHasErrors()
{
	QMutexLocker lock(&g_lock);
	return !g_problems.isEmpty();
}

CString TmcNoteTrace(const CString &csTrace, const char *pszTask)
{
	const QString text = QString::fromLocal8Bit((LPCSTR)csTrace), task = QString::fromLocal8Bit(pszTask);
	const QString click = tr("Щёлкните здесь, чтобы увидеть, как исправить. ", "Click here to see how to fix it. ");
	if (text.startsWith(QString(kTaskErrorsMark))) {
		const QVector<errorhelp::Found> found = TmcTaskErrors();
		QMutexLocker lock(&g_lock);
		g_problems.clear();
		for (const errorhelp::Found &f : found)
			g_problems << Problem{ f.message, task, f.place, true };
		g_bTask = true;
		if (found.isEmpty())
			return CString();
		const QString s = found.size() > 1 ? tr("Ошибок в задании: %1", "Errors in the task: %1").arg(found.size()) : found.first().message.text;
		return CString((click + s).toLocal8Bit().constData());
	}

	static const QRegularExpression edge(QString("^(Start|Finish) step (\\d+)"));
	const QRegularExpressionMatch em = edge.match(text);
	QMutexLocker lock(&g_lock);
	if (em.hasMatch())
		g_nStep = em.captured(1) == QString("Start") ? em.captured(2).toInt() : 0;
	errorhelp::Message m = errorhelp::parse(text);
	if (m.kind == Kind::None)
		return csTrace;
	if (m.step == 0)
		m.step = g_nStep;
	const CString shown = CString((click + text).toLocal8Bit().constData());
	if (!g_problems.isEmpty() && m.text.startsWith(QString("Calculated ")) && m.text.contains(QString("skipped because")))
		return shown;                       // итог расчёта: сами ошибки уже в списке
	for (const Problem &p : g_problems) {
		const errorhelp::Message &old = p.message;
		if (g_bTask && m.kind == Kind::Error && m.step > 0 && m.step == old.step)
			return shown;                   // следствие ошибки задания
		if ((m.step == 0 || m.step == old.step) && (m.text.endsWith(old.text) || old.text.endsWith(m.text)))
			return shown;                   // одну ошибку ядро пишет несколько раз
	}
	g_problems << Problem{ m, task, Place(), false };
	return shown;
}

void TmcShowErrors(CWnd *pParent)
{
	Window w;
	{
		QMutexLocker lock(&g_lock);
		w.list = g_problems;
	}
	if (w.list.isEmpty())
		return;
	Template t(420, 268, 4);
	t.item(0x0083, LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_BORDER | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP, 7, 7, 406, 66, IDC_LIST, QString());
	t.item(0x0081, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_BORDER | WS_VSCROLL | WS_TABSTOP, 7, 79, 406, 162, IDC_TEXT, QString());
	t.item(0x0080, BS_PUSHBUTTON | WS_TABSTOP, 7, 247, 70, 14, IDC_COPY, tr("Копировать", "Copy"));
	t.item(0x0080, BS_DEFPUSHBUTTON | WS_TABSTOP, 343, 247, 70, 14, IDOK, tr("Закрыть", "Close"));
	::DialogBoxIndirectParamW(AfxGetInstanceHandle(), t.get(), pParent->GetSafeHwnd(), dialogProc, LPARAM(&w));
}

BEGIN_MESSAGE_MAP(CTmcErrorBar, CStatusBar)
	ON_WM_LBUTTONUP()
	ON_WM_SETCURSOR()
END_MESSAGE_MAP()

bool CTmcErrorBar::OnError(CPoint point) const
{
	CRect r;
	GetItemRect(0, &r);
	return r.PtInRect(point) && TmcHasErrors();
}

void CTmcErrorBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	CStatusBar::OnLButtonUp(nFlags, point);
	if (OnError(point))
		TmcShowErrors(AfxGetMainWnd());
}

BOOL CTmcErrorBar::OnSetCursor(CWnd *pWnd, UINT nHitTest, UINT message)
{
	CPoint p;
	::GetCursorPos(&p);
	ScreenToClient(&p);
	if (!OnError(p))
		return CStatusBar::OnSetCursor(pWnd, nHitTest, message);
	::SetCursor(::LoadCursor(nullptr, IDC_HAND));
	return TRUE;
}
