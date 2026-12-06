#include <windows.h>
#include <string>

//no "using namespace std" here: the paqN sources that are compiled into the SFX stubs must not see it

// Returns the directory (with trailing backslash) of the module that contains this code.
// For the standalone tools/stubs that is the directory of the executable, for the
// C++/CLI apps it is the directory of the managed (IJW) assembly, which sits next to
// the apphost executable, the paqN.dll compressors and the language folders.
// Returns an empty string on failure.
inline std::wstring getHome(){
	HMODULE hModule = NULL;
	if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	                       (LPCWSTR)&getHome, &hModule))
		hModule = NULL; // fall back to the process executable

	std::wstring path;
	for(DWORD size = MAX_PATH;size <= 32768;size *= 2){
		path.resize(size);
		DWORD len = GetModuleFileNameW(hModule, &path[0], size);
		if(len == 0)
			return std::wstring();
		if(len < size){
			path.resize(len);
			break;
		}
		if(size >= 32768)
			return std::wstring();
	}

	std::wstring::size_type pos = path.find_last_of(L"\\/");
	if(pos == std::wstring::npos)
		return std::wstring();
	return path.substr(0, pos+1);
}
