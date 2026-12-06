// Test driver for kgbshell.dll: loads the DLL by path (NO registration), creates the command through
// DllGetClassObject and prints titles/states/command lines for several selections.
// Build the DLL with KgbTestHook=true so Invoke only logs the command lines (see kgbshell.vcxproj).
//   kgbshell_test.exe <path to kgbshell_test.dll>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shobjidl_core.h>
#include <shlobj.h>
#include <cstdio>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>

using namespace std;

static const CLSID CLSID_Kgb = { 0x09c6ecbd, 0x3953, 0x4238, { 0x92, 0x6d, 0x95, 0x22, 0x38, 0xb3, 0x42, 0x4c } };

typedef HRESULT (WINAPI *PFN_GCO)(REFCLSID, REFIID, LPVOID*);
typedef HRESULT (WINAPI *PFN_CUN)();

static void out(const wstring& s)
{
    // UTF-8 to stdout
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    string u(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &u[0], n, nullptr, nullptr);
    fwrite(u.data(), 1, u.size(), stdout);
}

static const wchar_t* StateName(EXPCMDSTATE s)
{
    if (s == ECS_ENABLED) return L"ECS_ENABLED";
    if (s == ECS_HIDDEN) return L"ECS_HIDDEN";
    if (s == ECS_DISABLED) return L"ECS_DISABLED";
    return L"other";
}

static void touch(const wstring& p, const char* data = "x")
{
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD w;
    WriteFile(h, data, (DWORD)strlen(data), &w, nullptr);
    CloseHandle(h);
}

static IShellItemArray* MakeArray(const vector<wstring>& paths)
{
    vector<PIDLIST_ABSOLUTE> pidls;
    for (auto& p : paths)
    {
        PIDLIST_ABSOLUTE pidl = nullptr;
        HRESULT hr = SHParseDisplayName(p.c_str(), nullptr, &pidl, 0, nullptr);
        if (FAILED(hr)) { out(L"SHParseDisplayName failed for " + p + L"\n"); exit(2); }
        pidls.push_back(pidl);
    }
    IShellItemArray* psia = nullptr;
    HRESULT hr = SHCreateShellItemArrayFromIDLists((UINT)pidls.size(), (PCIDLIST_ABSOLUTE_ARRAY)pidls.data(), &psia);
    for (auto p : pidls) CoTaskMemFree(p);
    if (FAILED(hr)) { out(L"SHCreateShellItemArrayFromIDLists failed\n"); exit(2); }
    return psia;
}

static wstring ReadAll(const wstring& p)
{
    ifstream f(p, ios::binary);
    stringstream ss; ss << f.rdbuf();
    string u = ss.str();
    int n = MultiByteToWideChar(CP_UTF8, 0, u.data(), (int)u.size(), nullptr, 0);
    wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, u.data(), (int)u.size(), &w[0], n);
    return w;
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2) { out(L"usage: kgbshell_test <dll>\n"); return 1; }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    HMODULE hDll = LoadLibraryW(argv[1]);
    if (!hDll) { out(L"LoadLibrary failed\n"); return 1; }
    auto gco = (PFN_GCO)GetProcAddress(hDll, "DllGetClassObject");
    auto cun = (PFN_CUN)GetProcAddress(hDll, "DllCanUnloadNow");
    out(L"DllGetClassObject=" + wstring(gco ? L"found" : L"MISSING") + L", DllCanUnloadNow=" + (cun ? L"found" : L"MISSING") + L"\n");
    if (!gco || !cun) return 1;

    // wrong CLSID
    {
        CLSID bad = CLSID_NULL; IUnknown* u = nullptr;
        HRESULT hr = gco(bad, IID_IClassFactory, (void**)&u);
        wchar_t b[64]; swprintf(b, 64, L"wrong CLSID -> 0x%08lX (CLASS_E_CLASSNOTAVAILABLE=0x80040111)\n", (unsigned long)hr);
        out(b);
    }

    IClassFactory* cf = nullptr;
    HRESULT hr = gco(CLSID_Kgb, IID_IClassFactory, (void**)&cf);
    if (FAILED(hr)) { out(L"DllGetClassObject failed\n"); return 1; }
    IExplorerCommand* root = nullptr;
    hr = cf->CreateInstance(nullptr, IID_IExplorerCommand, (void**)&root);
    if (FAILED(hr)) { out(L"CreateInstance failed\n"); return 1; }

    // fixture: real temp files
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    wstring base = wstring(tmp) + L"kgbshell test dir " + to_wstring(GetCurrentProcessId());
    CreateDirectoryW(base.c_str(), nullptr);
    wstring f_txt = base + L"\\report v1.2.txt";
    wstring f_amp = base + L"\\Tom & Jerry.txt";
    wstring f_kgb = base + L"\\data set.kgb";
    wstring f_zip = base + L"\\other.zip";
    wstring d_pic = base + L"\\Pictures.2024";
    touch(f_txt); touch(f_amp); touch(f_kgb); touch(f_zip);
    CreateDirectoryW(d_pic.c_str(), nullptr);
    wstring logPath = base + L"\\dryrun.log";
    SetEnvironmentVariableW(L"KGBSHELL_DRYRUN_LOG", logPath.c_str());

    struct Case { const wchar_t* name; vector<wstring> sel; };
    vector<Case> cases = {
        { L"1 file (report v1.2.txt)", { f_txt } },
        { L"1 file with ampersand", { f_amp } },
        { L"1 directory (Pictures.2024)", { d_pic } },
        { L"2 files + 1 directory", { f_txt, f_amp, d_pic } },
        { L"1 .kgb archive", { f_kgb } },
        { L"1 .zip archive", { f_zip } },
        { L"2 archives (.kgb + .zip)", { f_kgb, f_zip } },
        { L"archive + normal file (mixed)", { f_kgb, f_txt } },
    };

    int rc = 0;
    for (auto& c : cases)
    {
        out(wstring(L"\n=== selection: ") + c.name + L"\n");
        IShellItemArray* psia = MakeArray(c.sel);

        LPWSTR s = nullptr; EXPCMDSTATE st; EXPCMDFLAGS fl;
        root->GetTitle(psia, &s); out(L"root title : " + wstring(s) + L"\n"); CoTaskMemFree(s);
        root->GetState(psia, FALSE, &st); out(wstring(L"root state : ") + StateName(st) + L"\n");
        root->GetFlags(&fl); out(wstring(L"root flags : ") + (fl & ECF_HASSUBCOMMANDS ? L"ECF_HASSUBCOMMANDS" : L"(no subcommands!)") + L"\n");
        if (SUCCEEDED(root->GetIcon(psia, &s))) { out(L"root icon  : " + wstring(s) + L"\n"); CoTaskMemFree(s); }

        IEnumExplorerCommand* en = nullptr;
        if (FAILED(root->EnumSubCommands(&en))) { out(L"EnumSubCommands failed\n"); rc = 1; continue; }
        IExplorerCommand* sub = nullptr; ULONG got = 0;
        int idx = 0;
        while (en->Next(1, &sub, &got) == S_OK && got == 1)
        {
            sub->GetTitle(psia, &s); wstring title = s; CoTaskMemFree(s);
            sub->GetState(psia, FALSE, &st);
            GUID g; sub->GetCanonicalName(&g);
            wchar_t line[1024];
            swprintf(line, 1024, L"  sub[%d] %-30ls %-12ls\n", idx++, (L"\"" + title + L"\"").c_str(), StateName(st));
            out(line);
            if (st == ECS_ENABLED)
            {
                DeleteFileW(logPath.c_str());
                HRESULT ih = sub->Invoke(psia, nullptr);
                if (FAILED(ih)) { out(L"    Invoke FAILED\n"); rc = 1; }
                wstring log = ReadAll(logPath);
                // indent
                wstring ind = L"    ";
                for (size_t i = 0; i < log.size(); ) { size_t e = log.find(L"\r\n", i); if (e == wstring::npos) e = log.size(); if (e > i) out(ind + log.substr(i, e - i) + L"\n"); i = e + 2; }
                // remove the temp list file the compress command created
                size_t p = log.find(L"LIST ");
                if (p != wstring::npos) { size_t e = log.find(L"\r\n", p); DeleteFileW(log.substr(p + 5, e - p - 5).c_str()); }
            }
            sub->Release();
        }
        en->Release();
        psia->Release();
    }

    // cleanup + unload check
    root->Release(); cf->Release();
    hr = cun();
    wchar_t b[96]; swprintf(b, 96, L"\nDllCanUnloadNow after releasing everything -> 0x%08lX (S_OK=0)\n", (unsigned long)hr); out(b);

    DeleteFileW(logPath.c_str()); DeleteFileW(f_txt.c_str()); DeleteFileW(f_amp.c_str());
    DeleteFileW(f_kgb.c_str()); DeleteFileW(f_zip.c_str()); RemoveDirectoryW(d_pic.c_str()); RemoveDirectoryW(base.c_str());
    FreeLibrary(hDll);
    return rc;
}
