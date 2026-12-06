// dPasswd.cpp : password dialog (plain Win32 port of the former MFC dialog class)
//

#include "stdafx.h"
#include "stub.h"
#include "dPasswd.h"

static INT_PTR CALLBACK PasswdDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch(message){
		case WM_INITDIALOG:
			SetWindowLongPtrW(hDlg, DWLP_USER, lParam);
			SendDlgItemMessageW(hDlg, IDC_EDIT1, EM_LIMITTEXT, 256, 0);
			return TRUE;
		case WM_COMMAND:
			switch(LOWORD(wParam)){
				case IDC_BUTTON2: //OK
					GetDlgItemTextW(hDlg, IDC_EDIT1, (wchar_t*)GetWindowLongPtrW(hDlg, DWLP_USER), 257);
					EndDialog(hDlg, 1);
					return TRUE;
				case IDC_BUTTON1: //Cancel
				case IDCANCEL:
					EndDialog(hDlg, 0);
					return TRUE;
			}
			break;
	}
	return FALSE;
}

bool askPassword(HWND owner, wchar_t *out)
{
	out[0] = L'\0';
	return DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_DIALOG_PASSWD), owner, PasswdDlgProc, (LPARAM)out) == 1;
}
