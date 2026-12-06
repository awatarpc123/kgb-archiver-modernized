// stub.cpp : entry point of the self extracting stub (plain Win32 port of the former MFC application)
//

#include "stdafx.h"
#include "stub.h"
#include "stubDlg.h"

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
	// InitCommonControlsEx() is required to enable visual styles (comctl32 v6, see manifest in stdafx.h)
	INITCOMMONCONTROLSEX InitCtrls;
	InitCtrls.dwSize = sizeof(InitCtrls);
	InitCtrls.dwICC = ICC_WIN95_CLASSES;
	InitCommonControlsEx(&InitCtrls);

	// the new style folder browser (BIF_USENEWUI) needs COM on the UI thread
	OleInitialize(NULL);

	// the extracting thread waits until the user presses "Extract"
	::CreateThread(NULL, 0, &extract, NULL, 0, NULL);
	DialogBoxParamW(hInstance, MAKEINTRESOURCEW(IDD_STUB_DIALOG), NULL, StubDlgProc, 0);

	OleUninitialize();
	return 0;
}
