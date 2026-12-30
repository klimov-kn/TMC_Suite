/// @file errorwindow.h
/// @brief Окно «Ошибка» ядра MFC: список ошибок, что случилось, как исправить и место в задании.
///
/// Тексты пояснений и поиск места — общие с Qt6-версией (errorhelp, taskreport). Ошибка показывается в строке
/// состояния; щелчок по ней или пункт меню View -> Errors открывает окно.
#pragma once

#include <afxext.h>

/// @brief Забывает ошибки прошлого расчёта; вызывается перед проверкой задания.
void TmcClearErrors();
/// @brief Разбирает сообщение ядра и запоминает ошибку или предупреждение. Любой поток.
/// @param[in] csTrace  текст для строки состояния
/// @param[in] pszTask  путь к `.tpl`
/// @return Текст, который нужно показать.
CString TmcNoteTrace(const CString &csTrace, const char *pszTask);
/// @brief Есть ли ошибки или предупреждения.
bool TmcHasErrors();
/// @brief Показывает окно со списком. Поток интерфейса.
void TmcShowErrors(CWnd *pParent);

/// @brief Строка состояния, в которой сообщение об ошибке нажимается.
class CTmcErrorBar : public CStatusBar
{
protected:
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg BOOL OnSetCursor(CWnd *pWnd, UINT nHitTest, UINT message);
	DECLARE_MESSAGE_MAP()
private:
	bool OnError(CPoint point) const;
};
