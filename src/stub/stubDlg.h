// stubDlg.h : header file of the main dialog (plain Win32)
//

#pragma once

#include "resource.h"

#define WM_KGB_CLOSE (WM_APP + 1)	// posted by the extracting thread when the dialog has to be closed

extern HWND g_hDlg;

INT_PTR CALLBACK StubDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
DWORD WINAPI extract(LPVOID lpParam);
