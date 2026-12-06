// stubDlg.cpp : main dialog of the self extracting stub (plain Win32 port of the former MFC dialog class).
// This file is shared by stub (STUBZIP not defined, KGB2 archives) and stubzip (STUBZIP defined, ZIP archives).

#include "stdafx.h"
#include "stub.h"
#include "stubDlg.h"
#include "../compress.cpp"
#include "dPasswd.h"

#ifdef STUBZIP
#include "../ziparchive/ziparchive/ziparchive.h"

#define ZIP_ERROR_BROKEN_ARCHIVE_OR_PASS -10
#define ZIP_ERROR_BROKEN_ARCHIVE KGB_ERROR_BROKEN_ARCHIVE
#endif

HWND g_hDlg = NULL;
static wstring archive_name; //full path of this exe, the archive is appended to it
static volatile bool semaphore = false;
static volatile bool statsStop = false;

#ifdef STUBZIP
DWORD WINAPI extractZIPArchive(LPVOID lpParam){
		compressInfo cmsi = *(compressInfo*)lpParam;
		compressStatus.init(cmsi);

		CZipArchive zip;
		CZipFileHeader header;
		_wfinddatai64_t fi;
		char tmpName[MAX_PATH];

		zip.Open(cmsi.archiveName.c_str(), CZipArchive::OpenMode::zipOpenReadOnly);
			for(int i=0;i<zip.GetCount(false);i++){
				if(zip[i]->IsDirectory())
					continue;
				compressStatus.uncompressed_all += zip[i]->m_uUncomprSize;
			}
		zip.Close();


		zip.Open(cmsi.archiveName.c_str(), CZipArchive::OpenMode::zipOpenReadOnly);

		if(cmsi.encryption.enabled){
			wchar_t pass[33] = {0};
			mbstowcs(pass, (char *)cmsi.encryption.pass, 32);

			zip.SetPassword(pass);
		}

		try{
			for(int i=0;i<zip.GetCount(false);i++){
				if(zip[i]->IsDirectory())
					continue;

				compressStatus.filename = zip[i]->GetFileName();
				compressStatus.uncompressed_cur = zip[i]->m_uUncomprSize;
				compressStatus.done_cur = 0;

				wcstombs(tmpName, zip[i]->GetFileName().c_str(), MAX_PATH);

				zip.ExtractFile(i, cmsi.destination.c_str());

				compressStatus.done_cur += zip[i]->m_uUncomprSize;
				compressStatus.done_all += zip[i]->m_uUncomprSize;
			}
		}catch(.../*Exception^*/){
			if(zip[0]->IsEncrypted()){
				zip.Close();
				return ZIP_ERROR_BROKEN_ARCHIVE_OR_PASS;
			}
			zip.Close();
			return ZIP_ERROR_BROKEN_ARCHIVE;
		}

		zip.Close();

		return 0;
	}
#endif


static void onInitDialog(HWND hDlg)
{
	g_hDlg = hDlg;

	HICON hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_STUB));
	SendMessageW(hDlg, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
	SendMessageW(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);

	//full path of this executable, the buffer grows until the path fits
	std::vector<wchar_t> path(MAX_PATH);
	for(;;){
		DWORD len = GetModuleFileNameW(NULL, &path[0], (DWORD)path.size());
		if(len == 0){
			MessageBoxW(hDlg, L"Initialization failed!", L"KGB Archiver 2", 0);
			return;
		}
		if(len < path.size()){
			archive_name.assign(&path[0], len);
			break;
		}
		path.resize(path.size() * 2);
	}

	//destination = the directory of the exe
	for(size_t i=archive_name.length()-1;i>=2;i--){
		if(archive_name[i] == L'/' || archive_name[i] == L'\\'){
			SetDlgItemTextW(hDlg, IDC_EDIT1, archive_name.substr(0, i).c_str());
			break;
		}
	}
}

static void onBrowse(HWND hDlg)
{
	BROWSEINFOW bInfo;
	ZeroMemory(&bInfo, sizeof(bInfo));
	bInfo.hwndOwner = hDlg;
	bInfo.lpszTitle = L"Please select destination";
	bInfo.ulFlags = BIF_USENEWUI | BIF_RETURNONLYFSDIRS;

	LPITEMIDLIST pidl;

	if((pidl = SHBrowseForFolderW(&bInfo)) != NULL){
		wchar_t buff[32768];
		if(SHGetPathFromIDListEx(pidl, buff, sizeof(buff)/sizeof(*buff), GPFIDL_DEFAULT))
			SetDlgItemTextW(hDlg, IDC_EDIT1, buff);
		CoTaskMemFree(pidl);
	}
}

static void onExtract(HWND hDlg)
{
	semaphore = true;

	EnableWindow(GetDlgItem(hDlg, IDC_EDIT1), FALSE);
	EnableWindow(GetDlgItem(hDlg, IDC_BUTTON1), FALSE);
	EnableWindow(GetDlgItem(hDlg, IDC_BUTTON3), FALSE);

	ShowWindow(GetDlgItem(hDlg, IDC_PROGRESS1), SW_SHOW);
}

INT_PTR CALLBACK StubDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch(message){
		case WM_INITDIALOG:
			onInitDialog(hDlg);
			return TRUE;
		case WM_KGB_CLOSE:
			EndDialog(hDlg, 0);
			return TRUE;
		case WM_COMMAND:
			switch(LOWORD(wParam)){
				case IDC_BUTTON1:
					onBrowse(hDlg);
					return TRUE;
				case IDC_BUTTON2: //Cancel
				case IDCANCEL:
					EndDialog(hDlg, 0);
					return TRUE;
				case IDC_BUTTON3:
					onExtract(hDlg);
					return TRUE;
				case IDOK: //Enter must not close the dialog
					return TRUE;
			}
			break;
	}
	return FALSE;
}

DWORD WINAPI stats(LPVOID lpParam){
	//the progress bar range is 0..1000 (permille), 32 bit PBM_SETRANGE32 would overflow on archives > 2GB
	SendDlgItemMessageW(g_hDlg, IDC_PROGRESS1, PBM_SETRANGE32, 0, 1000);
	while(!statsStop){
		unsigned __int64 all = (unsigned __int64)compressStatus.uncompressed_all;
		unsigned __int64 done = (unsigned __int64)compressStatus.done_all;
		int pos = (all == 0 ? 0 : (int)(done > all ? 1000 : done * 1000 / all));
		SendDlgItemMessageW(g_hDlg, IDC_PROGRESS1, PBM_SETPOS, pos, 0);
		Sleep(100);
	}
	return 0;
}

DWORD WINAPI extract(LPVOID lpParam){

	while(!semaphore)
		Sleep(100);

	compressInfo cmsi;
	HANDLE hThread;
	HANDLE hStats;
	DWORD exitCode;

	cmsi.archiveName = archive_name;
#ifndef STUBZIP
	if(readHeader(archive_name, &cmsi) != 0){
		MessageBoxW(0,L"Broken archive!", L"KGB Archiver 2",0);
		PostMessageW(g_hDlg, WM_KGB_CLOSE, 0, 0);
		return 0;
	}

	if(cmsi.encryption.enabled){
		wchar_t pass[257] = {0}; //format v3 takes the whole password, v2 only the first 32 bytes
		if(!askPassword(g_hDlg, pass)){
			PostMessageW(g_hDlg, WM_KGB_CLOSE, 0, 0);
			return 0;
		}
		cmsi.encryption.setPassword(pass);
	}
#else
	{
		CZipArchive zip;
		zip.Open(cmsi.archiveName.c_str(), CZipArchive::OpenMode::zipOpenReadOnly);

		if(cmsi.encryption.enabled=zip[0]->IsEncrypted()){
			wchar_t pass[33] = {0};
			if(!askPassword(g_hDlg, pass)){
				zip.Close();
				PostMessageW(g_hDlg, WM_KGB_CLOSE, 0, 0);
				return 0;
			}
			cmsi.encryption.setPassword(pass);
		}
		zip.Close();
	}
#endif

	{
		int len = GetWindowTextLengthW(GetDlgItem(g_hDlg, IDC_EDIT1));
		std::vector<wchar_t> tmp(len + 2);
		GetDlgItemTextW(g_hDlg, IDC_EDIT1, &tmp[0], len + 1);
		cmsi.destination = &tmp[0];
	}

	cmsi.destination = cmsi.destination + L'\\';
	if(cmsi.destination.length() >= 2){
		for(size_t j=(cmsi.destination[1] == L':'?3:0);j<cmsi.destination.length();j++){
			if(cmsi.destination[j] == L'\\' || cmsi.destination[j] == L'/'){
				if(j == 0)
					continue;
				wstring part = cmsi.destination.substr(0, j);
				if(!CreateDirectoryW(part.c_str(), NULL) && GetLastError() != ERROR_ALREADY_EXISTS){
					DWORD attr = GetFileAttributesW(part.c_str()); //e.g. a share root, which cannot be created but exists
					if(attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)){
						MessageBoxW(0,L"Cannot create directory to extract to!", L"KGB Archiver 2",0);
						return 0;
					}
				}
			}
		}
	}
	SetCurrentDirectoryW(cmsi.destination.c_str());
#ifndef STUBZIP
	hThread = CreateThread(NULL, 0, &extractArchive, &cmsi, 0, NULL);
#else
	hThread = CreateThread(NULL, 0, &extractZIPArchive, &cmsi, 0, NULL);
#endif
	hStats = CreateThread(NULL, 0, &stats, NULL, 0, NULL);

	WaitForSingleObject(hThread, INFINITE);
	statsStop = true;

	GetExitCodeThread(hThread, &exitCode);
	switch(exitCode){
		case 0: MessageBoxW(0,L"Decompression succeded!", L"KGB Archiver 2",0); break;
		case (DWORD)KGB_ERROR_WRONG_PASSWORD: MessageBoxW(0,L"Wrong password!", L"KGB Archiver 2",0); break;
#ifdef KGB_HAVE_V3
		case (DWORD)KGB_ERROR_AUTH_FAILED: MessageBoxW(0,L"The archive was modified or is damaged (authentication failed).", L"KGB Archiver 2",0); break;
		case (DWORD)KGB_ERROR_CHECKSUM: MessageBoxW(0,(std::wstring(L"Checksum error: the archive is damaged. ") + kgbDetail()).c_str(), L"KGB Archiver 2",0); break;
		case (DWORD)KGB_ERROR_NO_MEMORY: MessageBoxW(0,L"Not enough memory.", L"KGB Archiver 2",0); break;
		case (DWORD)KGB_ERROR_IO: MessageBoxW(0,(std::wstring(L"Read/write error. ") + kgbDetail()).c_str(), L"KGB Archiver 2",0); break;
		case (DWORD)KGB_ERROR_BAD_PATH: MessageBoxW(0,L"The archive contains an unsafe path.", L"KGB Archiver 2",0); break;
#endif
		case (DWORD)KGB_ERROR_BROKEN_ARCHIVE: MessageBoxW(0,L"Broken archive!", L"KGB Archiver 2",0); break;
		case (DWORD)KGB_ERROR_SFX_NOT_FOUND: MessageBoxW(0,L"SFX module not found!", L"KGB Archiver 2",0); break;
#ifdef STUBZIP
		case (DWORD)ZIP_ERROR_BROKEN_ARCHIVE_OR_PASS: MessageBoxW(0,L"Broken archive or wrong password!", L"KGB Archiver 2",0); break;
#endif
		case ERROR_ACCESS_DENIED: MessageBoxW(0,L"Access is denied!", L"KGB Archiver 2",0); break; //occurs sometimes on vista
		default:
			wchar_t err[1024];
			wsprintfW(err, L"Undefinied error code %d", exitCode);
			MessageBoxW(0,err, L"KGB Archiver 2",0);
			break;
	}
	PostMessageW(g_hDlg, WM_KGB_CLOSE, 0, 0);
	return 0;
}
