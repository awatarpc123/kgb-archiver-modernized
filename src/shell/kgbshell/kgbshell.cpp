// kgbshell.dll - IExplorerCommand handler for the Windows 11 top level context menu.
//
// The DLL is NOT registered with regsvr32/DllRegisterServer. It is activated by the shell through the
// sparse package (see installer\sparse\AppxManifest.xml, <com:SurrogateServer>), therefore only
// DllGetClassObject and DllCanUnloadNow are exported.
//
// Command lines mirror the classic shell extension (src\shellext\CtxMenu.Cpp):
//   compress : "<dir>\KGB Archiver 2 .net.exe" -c "<folder of the selection>" "<temp file with the names>"
//   extract  : "<dir>\kgb2compressor.exe" -md "<archive>" "<destination folder>"
//
// Build with /DKGBSHELL_TESTHOOK to get a variant that, instead of starting processes, appends the command
// lines to the file named by the environment variable KGBSHELL_DRYRUN_LOG (used by src\shell\test only,
// never part of the shipped DLL).

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shobjidl_core.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <new>
#include <string>
#include <vector>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

using std::wstring;
using std::vector;

// {09C6ECBD-3953-4238-926D-952238B3424C}  (same value as in AppxManifest.xml)
static const CLSID CLSID_KgbExplorerCommand =
    { 0x09c6ecbd, 0x3953, 0x4238, { 0x92, 0x6d, 0x95, 0x22, 0x38, 0xb3, 0x42, 0x4c } };
// {12EA2C8E-4CB5-4606-AB42-0773018E9278}
static const GUID GUID_CmdCompress =
    { 0x12ea2c8e, 0x4cb5, 0x4606, { 0xab, 0x42, 0x07, 0x73, 0x01, 0x8e, 0x92, 0x78 } };
// {4338BCE5-F410-42F6-83CA-8AE6AF460701}
static const GUID GUID_CmdExtractHere =
    { 0x4338bce5, 0xf410, 0x42f6, { 0x83, 0xca, 0x8a, 0xe6, 0xaf, 0x46, 0x07, 0x01 } };
// {FC902075-C08B-4660-A741-F3DE54777C41}
static const GUID GUID_CmdExtractTo =
    { 0xfc902075, 0xc08b, 0x4660, { 0xa7, 0x41, 0xf3, 0xde, 0x54, 0x77, 0x7c, 0x41 } };

static const wchar_t kGuiExe[]        = L"KGB Archiver 2 .net.exe";
static const wchar_t kCompressorExe[] = L"kgb2compressor.exe";

static HMODULE g_hModule = nullptr;
static volatile LONG g_objects = 0;

// ---------------------------------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------------------------------

static wstring ModuleDir()   // with trailing backslash
{
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(g_hModule, buf, ARRAYSIZE(buf));
    if (n == 0 || n >= ARRAYSIZE(buf))
        return wstring();
    wstring s(buf, n);
    size_t p = s.find_last_of(L"\\/");
    return p == wstring::npos ? wstring() : s.substr(0, p + 1);
}

static bool IsPolish()
{
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_POLISH;
}

static wstring Tr(const wchar_t* en, const wchar_t* pl)
{
    return IsPolish() ? pl : en;
}

// Quotes one argument following the rules of CommandLineToArgvW / the C runtime.
static wstring QuoteArg(const wstring& a)
{
    wstring r = L"\"";
    size_t backslashes = 0;
    for (wchar_t c : a)
    {
        if (c == L'\\')
        {
            ++backslashes;
        }
        else if (c == L'"')
        {
            r.append(backslashes * 2 + 1, L'\\');
            r.push_back(L'"');
            backslashes = 0;
        }
        else
        {
            r.append(backslashes, L'\\');
            backslashes = 0;
            r.push_back(c);
        }
    }
    r.append(backslashes * 2, L'\\');   // backslashes in front of the closing quote must be doubled
    r.push_back(L'"');
    return r;
}

static wstring FileNamePart(const wstring& path)
{
    size_t p = path.find_last_of(L"\\/");
    return p == wstring::npos ? path : path.substr(p + 1);
}

static wstring ParentDir(const wstring& path)   // no trailing backslash, except for a drive root ("C:\")
{
    size_t p = path.find_last_of(L"\\/");
    if (p == wstring::npos)
        return wstring();
    if (p == 2 && path[1] == L':')
        return path.substr(0, 3);
    return path.substr(0, p);
}

static wstring StripExtension(const wstring& name)
{
    size_t p = name.find_last_of(L'.');
    return (p == wstring::npos || p == 0) ? name : name.substr(0, p);
}

static bool EndsWithNoCase(const wstring& s, const wchar_t* suffix)
{
    size_t n = wcslen(suffix);
    return s.size() >= n && _wcsicmp(s.c_str() + s.size() - n, suffix) == 0;
}

static bool HasArchiveExtension(const wstring& path)
{
    return EndsWithNoCase(path, L".kgb") || EndsWithNoCase(path, L".zip");
}

struct Item
{
    wstring path;
    bool isDir;
};

struct Selection
{
    vector<Item> items;

    bool Empty() const { return items.empty(); }
    bool SingleArchive() const { return items.size() == 1 && !items[0].isDir && HasArchiveExtension(items[0].path); }
    bool AllArchives() const
    {
        if (items.empty())
            return false;
        for (const Item& i : items)
            if (i.isDir || !HasArchiveExtension(i.path))
                return false;
        return true;
    }
};

static Selection ReadSelection(IShellItemArray* psia)
{
    Selection sel;
    if (!psia)
        return sel;
    DWORD count = 0;
    if (FAILED(psia->GetCount(&count)))
        return sel;
    for (DWORD i = 0; i < count; ++i)
    {
        IShellItem* psi = nullptr;
        if (FAILED(psia->GetItemAt(i, &psi)) || !psi)
            continue;
        PWSTR name = nullptr;
        if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &name)) && name)
        {
            DWORD attr = GetFileAttributesW(name);
            if (attr != INVALID_FILE_ATTRIBUTES)
            {
                Item it;
                it.path = name;
                it.isDir = (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
                sel.items.push_back(it);
            }
            CoTaskMemFree(name);
        }
        psi->Release();
    }
    return sel;
}

static wstring EscapeAmp(const wstring& s)
{
    wstring r;
    for (wchar_t c : s)
    {
        r.push_back(c);
        if (c == L'&')
            r.push_back(L'&');
    }
    return r;
}

// Name of the archive that "Compress to" proposes (the same rules as the classic menu).
static wstring ProposedArchiveBase(const Selection& sel)
{
    if (sel.items.size() == 1)
    {
        wstring n = FileNamePart(sel.items[0].path);
        return sel.items[0].isDir ? n : StripExtension(n);
    }
    wstring parent = ParentDir(sel.items[0].path);
    wstring n = FileNamePart(parent);
    return n.empty() ? wstring(L"archive") : n;   // "C:\" -> "archive"
}

static HRESULT AllocString(const wstring& s, LPWSTR* out)
{
    return SHStrDupW(s.c_str(), out);
}

// ---------------------------------------------------------------------------------------------------
// launching
// ---------------------------------------------------------------------------------------------------

#ifdef KGBSHELL_TESTHOOK
static void DryRunLog(const wstring& text)
{
    wchar_t logPath[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"KGBSHELL_DRYRUN_LOG", logPath, ARRAYSIZE(logPath));
    if (n == 0 || n >= ARRAYSIZE(logPath))
        return;
    HANDLE h = CreateFileW(logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    int len = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    std::string utf8(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &utf8[0], len, nullptr, nullptr);
    DWORD written = 0;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
}
#endif

static HRESULT Launch(const wstring& exePath, const wstring& args, const wstring& extraLog = wstring())
{
    wstring cmdLine = QuoteArg(exePath) + L" " + args;

#ifdef KGBSHELL_TESTHOOK
    DryRunLog(L"CMD " + cmdLine + L"\r\n" + extraLog);
    return S_OK;
#else
    (void)extraLog;
    if (GetFileAttributesW(exePath.c_str()) == INVALID_FILE_ATTRIBUTES)
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    vector<wchar_t> buf(cmdLine.begin(), cmdLine.end());
    buf.push_back(L'\0');
    if (!CreateProcessW(exePath.c_str(), buf.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return HRESULT_FROM_WIN32(GetLastError());
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return S_OK;
#endif
}

// Writes the list of names (one per line, UTF-8 with BOM - the GUI reads it with StreamReader) and returns its path.
static bool WriteNameList(const Selection& sel, wstring& listPath, wstring& content)
{
    wchar_t tmpDir[MAX_PATH], tmpFile[MAX_PATH];
    if (!GetTempPathW(ARRAYSIZE(tmpDir), tmpDir) || !GetTempFileNameW(tmpDir, L"kgb", 0, tmpFile))
        return false;

    content.clear();
    for (const Item& it : sel.items)
        content += FileNamePart(it.path) + L"\r\n";

    int len = WideCharToMultiByte(CP_UTF8, 0, content.c_str(), (int)content.size(), nullptr, 0, nullptr, nullptr);
    std::string utf8("\xEF\xBB\xBF");
    size_t bom = utf8.size();
    utf8.resize(bom + len);
    WideCharToMultiByte(CP_UTF8, 0, content.c_str(), (int)content.size(), &utf8[bom], len, nullptr, nullptr);

    HANDLE h = CreateFileW(tmpFile, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
    if (!ok)
    {
        DeleteFileW(tmpFile);
        return false;
    }
    listPath = tmpFile;
    return true;
}

enum Kind { KIND_COMPRESS, KIND_EXTRACT_HERE, KIND_EXTRACT_TO };

static HRESULT RunCommand(Kind kind, const Selection& sel)
{
    if (sel.Empty())
        return E_INVALIDARG;
    wstring dir = ModuleDir();
    if (dir.empty())
        return E_FAIL;

    if (kind == KIND_COMPRESS)
    {
        wstring listPath, content;
        if (!WriteNameList(sel, listPath, content))
            return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
        wstring args = L"-c " + QuoteArg(ParentDir(sel.items[0].path)) + L" " + QuoteArg(listPath);
        HRESULT hr = Launch(dir + kGuiExe, args, L"LIST " + listPath + L"\r\n" + content);
        if (FAILED(hr))
            DeleteFileW(listPath.c_str());
        return hr;
    }

    // extraction: one kgb2compressor process per archive
    if (!sel.AllArchives())
        return E_INVALIDARG;
    HRESULT result = S_OK;
    for (const Item& it : sel.items)
    {
        wstring parent = ParentDir(it.path);
        wstring dest = parent;
        if (kind == KIND_EXTRACT_TO)
        {
            if (!dest.empty() && dest.back() != L'\\')
                dest += L'\\';
            dest += StripExtension(FileNamePart(it.path));
        }
        wstring args = L"-md " + QuoteArg(it.path) + L" " + QuoteArg(dest);
        HRESULT hr = Launch(dir + kCompressorExe, args);
        if (FAILED(hr))
            result = hr;
    }
    return result;
}

// ---------------------------------------------------------------------------------------------------
// COM objects
// ---------------------------------------------------------------------------------------------------

template <class T>
class ObjBase : public T
{
public:
    ObjBase() : m_ref(1) { InterlockedIncrement(&g_objects); }
    virtual ~ObjBase() { InterlockedDecrement(&g_objects); }
    IFACEMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_ref); }
    IFACEMETHODIMP_(ULONG) Release() override
    {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0)
            delete this;
        return r;
    }
private:
    LONG m_ref;
};

static wstring IconSpec()
{
    wstring dir = ModuleDir();
    return dir.empty() ? wstring() : dir + kGuiExe + L",0";
}

// One of the three entries of the submenu.
class SubCommand : public ObjBase<IExplorerCommand>
{
public:
    explicit SubCommand(Kind kind) : m_kind(kind) {}

    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IExplorerCommand)
        {
            *ppv = static_cast<IExplorerCommand*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    IFACEMETHODIMP GetTitle(IShellItemArray* psia, LPWSTR* ppszName) override
    {
        Selection sel = ReadSelection(psia);
        wstring t;
        switch (m_kind)
        {
        case KIND_COMPRESS:
        {
            wstring base = sel.Empty() ? wstring(L"archive") : EscapeAmp(ProposedArchiveBase(sel));
            t = Tr(L"Compress to ", L"Kompresuj do ") + base + L".kgb";
            break;
        }
        case KIND_EXTRACT_HERE:
            t = Tr(L"Extract here", L"Rozpakuj tutaj");
            break;
        case KIND_EXTRACT_TO:
        {
            if (sel.items.size() > 1)
                t = Tr(L"Extract to separate folders", L"Rozpakuj do osobnych folderów");
            else
                t = Tr(L"Extract to ", L"Rozpakuj do ") +
                    (sel.Empty() ? wstring(L"archive") : EscapeAmp(StripExtension(FileNamePart(sel.items[0].path)))) + L"\\";
            break;
        }
        }
        return AllocString(t, ppszName);
    }

    IFACEMETHODIMP GetIcon(IShellItemArray*, LPWSTR* ppszIcon) override
    {
        *ppszIcon = nullptr;
        return E_NOTIMPL;
    }
    IFACEMETHODIMP GetToolTip(IShellItemArray*, LPWSTR* ppszInfotip) override
    {
        *ppszInfotip = nullptr;
        return E_NOTIMPL;
    }
    IFACEMETHODIMP GetCanonicalName(GUID* pguid) override
    {
        switch (m_kind)
        {
        case KIND_COMPRESS:     *pguid = GUID_CmdCompress; break;
        case KIND_EXTRACT_HERE: *pguid = GUID_CmdExtractHere; break;
        default:                *pguid = GUID_CmdExtractTo; break;
        }
        return S_OK;
    }

    IFACEMETHODIMP GetState(IShellItemArray* psia, BOOL, EXPCMDSTATE* pState) override
    {
        Selection sel = ReadSelection(psia);
        bool show;
        if (sel.Empty())
            show = false;
        else if (m_kind == KIND_COMPRESS)
            show = !sel.SingleArchive();     // same rule as the classic menu: an archive alone is only extracted
        else
            show = sel.AllArchives();
        *pState = show ? ECS_ENABLED : ECS_HIDDEN;
        return S_OK;
    }

    IFACEMETHODIMP Invoke(IShellItemArray* psia, IBindCtx*) override
    {
        return RunCommand(m_kind, ReadSelection(psia));
    }

    IFACEMETHODIMP GetFlags(EXPCMDFLAGS* pFlags) override
    {
        *pFlags = ECF_DEFAULT;
        return S_OK;
    }
    IFACEMETHODIMP EnumSubCommands(IEnumExplorerCommand** ppEnum) override
    {
        *ppEnum = nullptr;
        return E_NOTIMPL;
    }

private:
    Kind m_kind;
};

class SubCommandEnum : public ObjBase<IEnumExplorerCommand>
{
public:
    SubCommandEnum() : m_pos(0) {}

    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IEnumExplorerCommand)
        {
            *ppv = static_cast<IEnumExplorerCommand*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    IFACEMETHODIMP Next(ULONG celt, IExplorerCommand** rgelt, ULONG* pceltFetched) override
    {
        ULONG fetched = 0;
        while (fetched < celt && m_pos < 3)
        {
            SubCommand* c = new (std::nothrow) SubCommand((Kind)m_pos);
            if (!c)
                break;
            rgelt[fetched++] = c;
            ++m_pos;
        }
        if (pceltFetched)
            *pceltFetched = fetched;
        return fetched == celt ? S_OK : S_FALSE;
    }
    IFACEMETHODIMP Skip(ULONG celt) override
    {
        m_pos += celt;
        if (m_pos > 3)
        {
            m_pos = 3;
            return S_FALSE;
        }
        return S_OK;
    }
    IFACEMETHODIMP Reset() override
    {
        m_pos = 0;
        return S_OK;
    }
    IFACEMETHODIMP Clone(IEnumExplorerCommand** ppenum) override
    {
        SubCommandEnum* e = new (std::nothrow) SubCommandEnum();
        if (!e)
            return E_OUTOFMEMORY;
        e->m_pos = m_pos;
        *ppenum = e;
        return S_OK;
    }

private:
    ULONG m_pos;
};

// The top level entry "KGB Archiver 2" with the flyout.
class RootCommand : public ObjBase<IExplorerCommand>
{
public:
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IExplorerCommand)
        {
            *ppv = static_cast<IExplorerCommand*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    IFACEMETHODIMP GetTitle(IShellItemArray*, LPWSTR* ppszName) override
    {
        return AllocString(L"KGB Archiver 2", ppszName);
    }
    IFACEMETHODIMP GetIcon(IShellItemArray*, LPWSTR* ppszIcon) override
    {
        wstring s = IconSpec();
        if (s.empty())
        {
            *ppszIcon = nullptr;
            return E_NOTIMPL;
        }
        return AllocString(s, ppszIcon);
    }
    IFACEMETHODIMP GetToolTip(IShellItemArray*, LPWSTR* ppszInfotip) override
    {
        *ppszInfotip = nullptr;
        return E_NOTIMPL;
    }
    IFACEMETHODIMP GetCanonicalName(GUID* pguid) override
    {
        *pguid = CLSID_KgbExplorerCommand;
        return S_OK;
    }
    IFACEMETHODIMP GetState(IShellItemArray* psia, BOOL, EXPCMDSTATE* pState) override
    {
        Selection sel = ReadSelection(psia);
        *pState = sel.Empty() ? ECS_HIDDEN : ECS_ENABLED;
        return S_OK;
    }
    IFACEMETHODIMP Invoke(IShellItemArray*, IBindCtx*) override
    {
        return S_OK;   // a flyout: the shell never invokes it
    }
    IFACEMETHODIMP GetFlags(EXPCMDFLAGS* pFlags) override
    {
        *pFlags = ECF_HASSUBCOMMANDS;
        return S_OK;
    }
    IFACEMETHODIMP EnumSubCommands(IEnumExplorerCommand** ppEnum) override
    {
        *ppEnum = new (std::nothrow) SubCommandEnum();
        return *ppEnum ? S_OK : E_OUTOFMEMORY;
    }
};

class ClassFactory : public ObjBase<IClassFactory>
{
public:
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IClassFactory)
        {
            *ppv = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    IFACEMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) override
    {
        *ppv = nullptr;
        if (outer)
            return CLASS_E_NOAGGREGATION;
        RootCommand* c = new (std::nothrow) RootCommand();
        if (!c)
            return E_OUTOFMEMORY;
        HRESULT hr = c->QueryInterface(riid, ppv);
        c->Release();
        return hr;
    }
    IFACEMETHODIMP LockServer(BOOL lock) override
    {
        if (lock)
            InterlockedIncrement(&g_objects);
        else
            InterlockedDecrement(&g_objects);
        return S_OK;
    }
};

// ---------------------------------------------------------------------------------------------------
// DLL entry points
// ---------------------------------------------------------------------------------------------------

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_hModule = hModule;
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv)
{
    *ppv = nullptr;
    if (!IsEqualCLSID(rclsid, CLSID_KgbExplorerCommand))
        return CLASS_E_CLASSNOTAVAILABLE;
    ClassFactory* f = new (std::nothrow) ClassFactory();
    if (!f)
        return E_OUTOFMEMORY;
    HRESULT hr = f->QueryInterface(riid, ppv);
    f->Release();
    return hr;
}

STDAPI DllCanUnloadNow()
{
    return g_objects == 0 ? S_OK : S_FALSE;
}
