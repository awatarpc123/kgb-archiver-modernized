// win32_shim.h - the small part of the Win32 API that src/compress.cpp and src/kgb3.cpp use, implemented on top of
// POSIX, so that the archive engine (format v2 and v3) is the SAME source code on Windows and on Linux.
//
// Conventions of this layer (Linux build only):
//  * std::wstring holds UTF-32 (wchar_t is 4 bytes on Linux). Everything that goes to disk in UTF-16 is converted at the
//    format boundary (kgb3ToU16 / kgb3FromU16 in kgb3.cpp, kgbEntryToDisk / kgbEntryFromDisk in compress.cpp).
//  * Paths inside the engine are "Windows style": the separator is '\', an absolute path starts with '\'
//    (L"\home\user\x" is "/home/user/x"). The functions below convert to a native UTF-8 path with '/'.
//    File names that contain a backslash cannot be represented and are skipped when archiving (see FindNextFileW).
//  * Handles are pointers to KgbHandle (files, directory enumerations, threads, codec modules).
//  * The compression "DLLs" (paq0.dll ... kgbzstd.dll) are the codecs linked into the executable; LoadLibraryW /
//    GetProcAddress look them up in a table (linux/registry.cpp).
//  * Writing never follows symbolic links (O_NOFOLLOW) and GetFileAttributesW does not follow them either, so an
//    existing symbolic link inside the destination directory is never used to leave the destination.
//
// This file is only for the Linux build (it is not used by the Visual Studio projects).
#pragma once

#ifdef _WIN32
#error "win32_shim.h is for the POSIX build only"
#endif

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sched.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/time.h>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <algorithm>

//---------------------------------------------------------------------------------------------------------------
// types and constants
//---------------------------------------------------------------------------------------------------------------

#define __int64 long long
#define __cdecl
#define __stdcall
#define WINAPI
#define APIENTRY
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define INFINITE 0xFFFFFFFFu

typedef uint32_t DWORD;
typedef uint32_t ULONG;
typedef uint32_t UINT;
typedef int32_t LONG;
typedef int64_t LONGLONG;
typedef uint64_t ULONGLONG;
typedef uint16_t WORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef void *LPVOID;
typedef int64_t __time64_t;
typedef int32_t NTSTATUS;

struct KgbHandle;
typedef KgbHandle *HANDLE;
typedef void *HMODULE;
typedef void *FARPROC;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)

struct FILETIME{
	DWORD dwLowDateTime;
	DWORD dwHighDateTime;
};
typedef FILETIME *LPFILETIME;

struct LARGE_INTEGER{
	LONGLONG QuadPart;
};

//the in-memory file entry of the legacy (v2) code (src/compress.cpp). On disk it is KgbDiskFileEntry (560 bytes, UTF-16).
//srcIndex: index into kgbSourcePaths(), the file to read when an archive is written
struct _wfinddatai64_t{
	unsigned attrib;
	__time64_t time_create, time_access, time_write;
	long long size;
	wchar_t name[260];
	unsigned srcIndex;
};

#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_WRITE_ATTRIBUTES 0x100u
#define FILE_SHARE_READ 1u
#define FILE_SHARE_WRITE 2u
#define FILE_SHARE_DELETE 4u
#define CREATE_ALWAYS 2u
#define OPEN_EXISTING 3u
#define FILE_BEGIN 0
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000u
#define FILE_FLAG_BACKUP_SEMANTICS 0x02000000u

#define FILE_ATTRIBUTE_READONLY 0x1u
#define FILE_ATTRIBUTE_HIDDEN 0x2u
#define FILE_ATTRIBUTE_SYSTEM 0x4u
#define FILE_ATTRIBUTE_DIRECTORY 0x10u
#define FILE_ATTRIBUTE_ARCHIVE 0x20u
#define FILE_ATTRIBUTE_NORMAL 0x80u
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400u
#define FILE_ATTRIBUTE_NOT_CONTENT_INDEXED 0x2000u
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
//additional flags of this layer, set by FindNextFileW for entries that must not be archived
#define KGB_ATTR_BADNAME 0x40000000u	//the name is not valid UTF-8 or contains a backslash
#define KGB_ATTR_SPECIAL 0x20000000u	//not a regular file, directory or symbolic link (socket, device, fifo)

#define ERROR_FILE_NOT_FOUND ENOENT
#define ERROR_ALREADY_EXISTS EEXIST
#define ERROR_FILENAME_EXCED_RANGE ENAMETOOLONG

#define CP_UTF8 65001u
#define ALL_PROCESSOR_GROUPS 0xFFFF

//---------------------------------------------------------------------------------------------------------------
// last error, handles
//---------------------------------------------------------------------------------------------------------------

inline DWORD &kgbLastError(){ static thread_local DWORD e = 0; return e; }
inline DWORD GetLastError(){ return kgbLastError(); }
inline void SetLastError(DWORD e){ kgbLastError() = e; }
inline BOOL kgbFail(){ kgbLastError() = (DWORD)errno; return FALSE; }

struct KgbHandle{
	int kind;			//0 file, 1 thread, 2 directory enumeration, 3 codec module
	int fd;
	DIR *dir;
	std::string dirPath;
	std::thread th;
	int module;
	KgbHandle(){ kind = 0; fd = -1; dir = NULL; module = 0; }
};

//---------------------------------------------------------------------------------------------------------------
// UTF-8 / UTF-32 and paths
//---------------------------------------------------------------------------------------------------------------

//strict UTF-8 decoder (no overlong forms, no surrogates, nothing above U+10FFFF); false when the text is invalid
inline bool kgbU8ToW(const std::string &s, std::wstring &out){
	out.clear();
	out.reserve(s.size());
	size_t i = 0, n = s.size();
	while(i < n){
		unsigned char c = (unsigned char)s[i];
		uint32_t cp;
		int extra;
		if(c < 0x80){ cp = c; extra = 0; }
		else if(c >= 0xC2 && c <= 0xDF){ cp = c & 0x1F; extra = 1; }
		else if(c >= 0xE0 && c <= 0xEF){ cp = c & 0x0F; extra = 2; }
		else if(c >= 0xF0 && c <= 0xF4){ cp = c & 0x07; extra = 3; }
		else return false;
		for(int k = 1; k <= extra; k++){
			if(i + k >= n) return false;
			unsigned char d = (unsigned char)s[i + k];
			if((d & 0xC0) != 0x80) return false;
			cp = (cp << 6) | (d & 0x3F);
		}
		if((extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
			return false;
		out.push_back((wchar_t)cp);
		i += extra + 1;
	}
	return true;
}

inline std::string kgbWToU8(const std::wstring &w){
	std::string s;
	s.reserve(w.size());
	for(size_t i = 0; i < w.size(); i++){
		uint32_t c = (uint32_t)w[i];
		if(c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
			c = 0xFFFD;
		if(c < 0x80) s.push_back((char)c);
		else if(c < 0x800){ s.push_back((char)(0xC0 | (c >> 6))); s.push_back((char)(0x80 | (c & 0x3F))); }
		else if(c < 0x10000){ s.push_back((char)(0xE0 | (c >> 12))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
		else{ s.push_back((char)(0xF0 | (c >> 18))); s.push_back((char)(0x80 | ((c >> 12) & 0x3F))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
	}
	return s;
}

//engine path (backslashes) -> native path
inline std::string kgbNative(const std::wstring &p){
	std::wstring q = p;
	if(q.compare(0, 4, L"\\\\?\\") == 0)
		q.erase(0, 4);
	for(size_t i = 0; i < q.size(); i++)
		if(q[i] == L'\\')
			q[i] = L'/';
	return kgbWToU8(q);
}
inline std::string kgbNative(const wchar_t *p){ return kgbNative(std::wstring(p)); }

//native path -> engine path; false when it is not valid UTF-8
inline bool kgbFromNative(const std::string &n, std::wstring &out){
	if(!kgbU8ToW(n, out))
		return false;
	for(size_t i = 0; i < out.size(); i++)
		if(out[i] == L'/')
			out[i] = L'\\';
	return true;
}

inline int WideCharToMultiByte(UINT cp, DWORD, const wchar_t *w, int wlen, char *out, int outlen, const char *, BOOL *){
	(void)cp;	//only CP_UTF8 is used
	std::string s = kgbWToU8(std::wstring(w, (size_t)(wlen < 0 ? wcslen(w) : wlen)));
	if(outlen > 0){
		size_t n = s.size() < (size_t)outlen ? s.size() : (size_t)outlen;
		memcpy(out, s.data(), n);
	}
	return (int)s.size();
}

inline void SecureZeroMemory(void *p, size_t n){
	volatile unsigned char *v = (volatile unsigned char*)p;
	while(n--) *v++ = 0;
}

inline DWORD CharLowerBuffW(wchar_t *b, DWORD n){
	for(DWORD i = 0; i < n; i++)
		b[i] = (wchar_t)towlower((wint_t)b[i]);
	return n;
}

//---------------------------------------------------------------------------------------------------------------
// time stamps
//---------------------------------------------------------------------------------------------------------------

#define KGB_FILETIME_EPOCH 116444736000000000LL	//100 ns between 1601-01-01 and 1970-01-01

inline uint64_t kgbTimespecToFileTime(const timespec &ts){
	return (uint64_t)((int64_t)ts.tv_sec * 10000000LL + ts.tv_nsec / 100 + KGB_FILETIME_EPOCH);
}
inline timespec kgbFileTimeToTimespec(uint64_t ft){
	int64_t x = (int64_t)ft - KGB_FILETIME_EPOCH;
	int64_t sec = x / 10000000LL, rem = x % 10000000LL;
	if(rem < 0){ rem += 10000000LL; sec--; }
	timespec ts;
	ts.tv_sec = (time_t)sec;
	ts.tv_nsec = (long)(rem * 100);
	return ts;
}
inline uint64_t kgbFT(const FILETIME &f){ return ((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime; }
inline FILETIME kgbMakeFT(uint64_t t){ FILETIME f; f.dwLowDateTime = (DWORD)t; f.dwHighDateTime = (DWORD)(t >> 32); return f; }

//---------------------------------------------------------------------------------------------------------------
// files
//---------------------------------------------------------------------------------------------------------------

struct KgbStat{
	mode_t mode;
	uint64_t size;
	timespec atime, mtime, btime;
};

//follow = false: lstat (a symbolic link is reported as itself)
inline bool kgbStat(const std::string &path, bool follow, KgbStat &o){
	struct stat st;
	if((follow ? stat(path.c_str(), &st) : lstat(path.c_str(), &st)) != 0)
		return false;
	o.mode = st.st_mode;
	o.size = (uint64_t)st.st_size;
	o.atime = st.st_atim;
	o.mtime = st.st_mtim;
	o.btime = st.st_mtim;
#ifdef STATX_BTIME
	struct statx sx;
	if(statx(AT_FDCWD, path.c_str(), (follow ? 0 : AT_SYMLINK_NOFOLLOW), STATX_BTIME, &sx) == 0 && (sx.stx_mask & STATX_BTIME)){
		o.btime.tv_sec = sx.stx_btime.tv_sec;
		o.btime.tv_nsec = sx.stx_btime.tv_nsec;
	}
#endif
	return true;
}

inline DWORD kgbAttrFromMode(mode_t m){
	DWORD a = 0;
	if(S_ISDIR(m)) a |= FILE_ATTRIBUTE_DIRECTORY; else a |= FILE_ATTRIBUTE_ARCHIVE;
	if(S_ISLNK(m)) a |= FILE_ATTRIBUTE_REPARSE_POINT;
	if(!(m & S_IWUSR)) a |= FILE_ATTRIBUTE_READONLY;
	return a;
}

struct WIN32_FILE_ATTRIBUTE_DATA{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow;
};
enum GET_FILEEX_INFO_LEVELS{ GetFileExInfoStandard = 0 };

struct WIN32_FIND_DATAW{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow;
	wchar_t cFileName[300];
};
enum FINDEX_INFO_LEVELS{ FindExInfoStandard = 0, FindExInfoBasic = 1 };
enum FINDEX_SEARCH_OPS{ FindExSearchNameMatch = 0 };
#define FIND_FIRST_EX_LARGE_FETCH 2u

inline void kgbFillTimes(const KgbStat &st, DWORD &attr, FILETIME &c, FILETIME &a, FILETIME &w, DWORD &hi, DWORD &lo){
	attr = kgbAttrFromMode(st.mode);
	c = kgbMakeFT(kgbTimespecToFileTime(st.btime));
	a = kgbMakeFT(kgbTimespecToFileTime(st.atime));
	w = kgbMakeFT(kgbTimespecToFileTime(st.mtime));
	uint64_t sz = S_ISDIR(st.mode) ? 0 : st.size;
	hi = (DWORD)(sz >> 32);
	lo = (DWORD)sz;
}

//does not follow symbolic links
inline DWORD GetFileAttributesW(const wchar_t *path){
	KgbStat st;
	if(!kgbStat(kgbNative(path), false, st)){
		kgbFail();
		return INVALID_FILE_ATTRIBUTES;
	}
	return kgbAttrFromMode(st.mode);
}

//follows symbolic links (used for the items the user names on the command line)
inline BOOL GetFileAttributesExW(const wchar_t *path, GET_FILEEX_INFO_LEVELS, WIN32_FILE_ATTRIBUTE_DATA *d){
	KgbStat st;
	if(!kgbStat(kgbNative(path), true, st))
		return kgbFail();
	kgbFillTimes(st, d->dwFileAttributes, d->ftCreationTime, d->ftLastAccessTime, d->ftLastWriteTime, d->nFileSizeHigh, d->nFileSizeLow);
	return TRUE;
}

//only the read-only flag is meaningful; it is ignored for directories (Windows marks many folders read-only)
inline BOOL SetFileAttributesW(const wchar_t *path, DWORD attr){
	std::string p = kgbNative(path);
	KgbStat st;
	if(!kgbStat(p, false, st))
		return kgbFail();
	if(S_ISLNK(st.mode) || S_ISDIR(st.mode))
		return TRUE;
	mode_t m = st.mode & 07777;
	if(attr & FILE_ATTRIBUTE_READONLY) m &= ~(mode_t)0222; else m |= S_IWUSR;
	if(m != (st.mode & 07777) && chmod(p.c_str(), m) != 0)
		return kgbFail();
	return TRUE;
}

inline BOOL CreateDirectoryW(const wchar_t *path, void *){
	if(mkdir(kgbNative(path).c_str(), 0777) != 0)
		return kgbFail();
	return TRUE;
}

inline BOOL DeleteFileW(const wchar_t *path){
	if(unlink(kgbNative(path).c_str()) != 0)
		return kgbFail();
	return TRUE;
}

inline HANDLE CreateFileW(const wchar_t *path, DWORD access, DWORD, void *, DWORD disposition, DWORD flags, void *){
	std::string p = kgbNative(path);
	int fl = O_CLOEXEC;
	mode_t mode = 0666;
	if(disposition == CREATE_ALWAYS){
		bool rd = (access & GENERIC_READ) != 0;
		fl |= (rd ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC;
		if(!rd)
			fl |= O_NOFOLLOW;	//extracted files: never write through a symbolic link
	}else if(access & FILE_WRITE_ATTRIBUTES){
		fl |= O_RDONLY | O_NOFOLLOW;	//to set the time stamps of a file or directory
	}else{
		fl |= O_RDONLY;
		(void)flags;
	}
	int fd = open(p.c_str(), fl, mode);
	if(fd < 0){
		kgbFail();
		return INVALID_HANDLE_VALUE;
	}
	HANDLE h = new KgbHandle();
	h->kind = 0;
	h->fd = fd;
	return h;
}

inline BOOL ReadFile(HANDLE h, void *buf, DWORD n, DWORD *got, void *){
	for(;;){
		ssize_t r = read(h->fd, buf, n);
		if(r < 0){
			if(errno == EINTR) continue;
			return kgbFail();
		}
		*got = (DWORD)r;
		return TRUE;
	}
}

inline BOOL WriteFile(HANDLE h, const void *buf, DWORD n, DWORD *written, void *){
	for(;;){
		ssize_t r = write(h->fd, buf, n);
		if(r < 0){
			if(errno == EINTR) continue;
			return kgbFail();
		}
		*written = (DWORD)r;
		return TRUE;
	}
}

inline BOOL SetFilePointerEx(HANDLE h, LARGE_INTEGER pos, LARGE_INTEGER *newPos, DWORD method){
	(void)method;	//FILE_BEGIN only
	off_t r = lseek(h->fd, (off_t)pos.QuadPart, SEEK_SET);
	if(r < 0)
		return kgbFail();
	if(newPos) newPos->QuadPart = r;
	return TRUE;
}

inline BOOL GetFileSizeEx(HANDLE h, LARGE_INTEGER *size){
	struct stat st;
	if(fstat(h->fd, &st) != 0)
		return kgbFail();
	size->QuadPart = st.st_size;
	return TRUE;
}

inline BOOL FlushFileBuffers(HANDLE h){
	if(fsync(h->fd) != 0 && errno != EINVAL && errno != EROFS)
		return kgbFail();
	return TRUE;
}

//the creation time cannot be set on Linux
inline BOOL SetFileTime(HANDLE h, const FILETIME *, const FILETIME *a, const FILETIME *w){
	timespec ts[2];
	ts[0].tv_sec = 0; ts[0].tv_nsec = UTIME_OMIT;
	ts[1].tv_sec = 0; ts[1].tv_nsec = UTIME_OMIT;
	if(a && kgbFT(*a) != 0) ts[0] = kgbFileTimeToTimespec(kgbFT(*a));
	if(w && kgbFT(*w) != 0) ts[1] = kgbFileTimeToTimespec(kgbFT(*w));
	if(futimens(h->fd, ts) != 0)
		return kgbFail();
	return TRUE;
}

//---------------------------------------------------------------------------------------------------------------
// directory enumeration
//---------------------------------------------------------------------------------------------------------------

inline bool kgbFindFill(HANDLE h, WIN32_FIND_DATAW *fd){
	for(;;){
		struct dirent *de = readdir(h->dir);
		if(de == NULL)
			return false;
		memset(fd, 0, sizeof(*fd));
		std::string name = de->d_name;
		std::wstring w;
		bool bad = !kgbU8ToW(name, w) || name.find('\\') != std::string::npos || w.size() >= sizeof(fd->cFileName) / sizeof(wchar_t);
		if(bad){
			fd->dwFileAttributes = KGB_ATTR_BADNAME;
			//a printable form for the message
			std::wstring shown;
			for(size_t i = 0; i < name.size(); i++){
				unsigned char c = (unsigned char)name[i];
				shown.push_back(c < 0x80 && c >= 32 ? (wchar_t)c : L'?');
			}
			if(shown.size() >= sizeof(fd->cFileName) / sizeof(wchar_t))
				shown.resize(sizeof(fd->cFileName) / sizeof(wchar_t) - 1);
			wcsncpy(fd->cFileName, shown.c_str(), shown.size() + 1);
			return true;
		}
		wcsncpy(fd->cFileName, w.c_str(), w.size() + 1);
		if(name == "." || name == "..")
			return true;
		KgbStat st;
		if(!kgbStat(h->dirPath + "/" + name, false, st)){
			fd->dwFileAttributes = KGB_ATTR_SPECIAL;	//vanished or unreadable: the caller skips it
			return true;
		}
		kgbFillTimes(st, fd->dwFileAttributes, fd->ftCreationTime, fd->ftLastAccessTime, fd->ftLastWriteTime, fd->nFileSizeHigh, fd->nFileSizeLow);
		if(!S_ISREG(st.mode) && !S_ISDIR(st.mode) && !S_ISLNK(st.mode))
			fd->dwFileAttributes |= KGB_ATTR_SPECIAL;
		return true;
	}
}

//pattern: "<directory>\*"
inline HANDLE FindFirstFileExW(const wchar_t *pattern, FINDEX_INFO_LEVELS, void *data, FINDEX_SEARCH_OPS, void *, DWORD){
	std::wstring p = pattern;
	if(p.size() >= 2 && p.compare(p.size() - 2, 2, L"\\*") == 0)
		p.erase(p.size() - 2);
	std::string dir = p.empty() ? std::string("/") : kgbNative(p);
	DIR *d = opendir(dir.c_str());
	if(d == NULL){
		kgbFail();
		return INVALID_HANDLE_VALUE;
	}
	HANDLE h = new KgbHandle();
	h->kind = 2;
	h->dir = d;
	h->dirPath = dir;
	if(!kgbFindFill(h, (WIN32_FIND_DATAW*)data)){
		closedir(d);
		delete h;
		SetLastError(ENOENT);
		return INVALID_HANDLE_VALUE;
	}
	return h;
}

inline BOOL FindNextFileW(HANDLE h, WIN32_FIND_DATAW *fd){
	return kgbFindFill(h, fd) ? TRUE : FALSE;
}

inline BOOL FindClose(HANDLE h){
	if(h && h != INVALID_HANDLE_VALUE){
		if(h->dir) closedir(h->dir);
		delete h;
	}
	return TRUE;
}

//---------------------------------------------------------------------------------------------------------------
// paths
//---------------------------------------------------------------------------------------------------------------

inline std::wstring kgbCwd(){
	std::vector<char> b(4096);
	while(getcwd(&b[0], b.size()) == NULL){
		if(errno != ERANGE || b.size() > (1u << 20))
			return L"\\";
		b.resize(b.size() * 2);
	}
	std::wstring w;
	if(!kgbFromNative(&b[0], w))
		return L"\\";
	return w;
}

inline DWORD GetCurrentDirectoryW(DWORD n, wchar_t *buf){
	std::wstring w = kgbCwd();
	if(w.size() + 1 > n)
		return (DWORD)(w.size() + 1);
	memcpy(buf, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
	return (DWORD)w.size();
}

//absolute, normalised ("." and ".." removed lexically)
inline std::wstring kgbFullPath(const std::wstring &in){
	std::wstring p = in;
	if(p.compare(0, 4, L"\\\\?\\") == 0)
		p.erase(0, 4);
	std::wstring all = (!p.empty() && p[0] == L'\\') ? p : kgbCwd() + L"\\" + p;
	std::vector<std::wstring> comps;
	size_t start = 0;
	for(size_t i = 0; i <= all.size(); i++){
		if(i == all.size() || all[i] == L'\\'){
			std::wstring c = all.substr(start, i - start);
			start = i + 1;
			if(c.empty() || c == L".")
				continue;
			if(c == L".."){
				if(!comps.empty()) comps.pop_back();
				continue;
			}
			comps.push_back(c);
		}
	}
	std::wstring r;
	for(size_t i = 0; i < comps.size(); i++)
		r += L"\\" + comps[i];
	return r.empty() ? std::wstring(L"\\") : r;
}

inline DWORD GetFullPathNameW(const wchar_t *p, DWORD n, wchar_t *buf, wchar_t **){
	std::wstring r = kgbFullPath(p);
	if(buf == NULL || r.size() + 1 > n)
		return (DWORD)(r.size() + 1);
	memcpy(buf, r.c_str(), (r.size() + 1) * sizeof(wchar_t));
	return (DWORD)r.size();
}

inline DWORD GetTempPathW(DWORD n, wchar_t *buf){
	const char *t = getenv("TMPDIR");
	if(t == NULL || *t == 0) t = "/tmp";
	std::wstring w;
	if(!kgbFromNative(t, w)) w = L"\\tmp";
	if(w.empty() || w[w.size()-1] != L'\\') w += L"\\";
	if(w.size() + 1 > n) return (DWORD)(w.size() + 1);
	memcpy(buf, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
	return (DWORD)w.size();
}

inline UINT GetTempFileNameW(const wchar_t *dir, const wchar_t *, UINT, wchar_t *out){
	std::string t = kgbNative(dir);
	if(t.empty() || t[t.size()-1] != '/') t += "/";
	t += "kgbXXXXXX";
	std::vector<char> b(t.begin(), t.end());
	b.push_back(0);
	int fd = mkstemp(&b[0]);
	if(fd < 0){ kgbFail(); return 0; }
	close(fd);
	std::wstring w;
	if(!kgbFromNative(&b[0], w)) { unlink(&b[0]); return 0; }
	memcpy(out, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
	return 1;
}

//fopen with the engine path. The modes T and D of the Microsoft CRT (temporary, delete on close) are emulated.
//"wb" (the output of an extraction) never follows a symbolic link.
inline FILE *_wfopen(const wchar_t *path, const wchar_t *mode){
	std::string p = kgbNative(path), m;
	bool del = false;
	for(const wchar_t *q = mode; *q; q++){
		if(*q == L'T') continue;
		if(*q == L'D'){ del = true; continue; }
		m.push_back((char)*q);
	}
	FILE *f;
	if(m == "wb"){
		int fd = open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0666);
		if(fd < 0){ kgbFail(); return NULL; }
		f = fdopen(fd, "wb");
		if(f == NULL){ kgbFail(); close(fd); return NULL; }
		return f;
	}
	f = fopen(p.c_str(), m.c_str());
	if(f == NULL){ kgbFail(); return NULL; }
	if(del)
		unlink(p.c_str());
	return f;
}

#define _ftelli64(f) ((long long)ftello(f))
#define _fseeki64(f, o, w) fseeko((f), (off_t)(o), (w))

//---------------------------------------------------------------------------------------------------------------
// system information
//---------------------------------------------------------------------------------------------------------------

inline DWORD GetActiveProcessorCount(WORD){
	cpu_set_t set;
	CPU_ZERO(&set);
	if(sched_getaffinity(0, sizeof(set), &set) == 0){
		int c = CPU_COUNT(&set);
		if(c > 0) return (DWORD)c;
	}
	long n = sysconf(_SC_NPROCESSORS_ONLN);
	return n > 0 ? (DWORD)n : 1;
}

struct MEMORYSTATUSEX{
	DWORD dwLength;
	DWORD dwMemoryLoad;
	ULONGLONG ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual;
};

inline bool kgbReadU64(const char *file, unsigned long long &v){
	FILE *f = fopen(file, "r");
	if(!f) return false;
	char b[64] = {0};
	bool ok = fgets(b, sizeof(b), f) != NULL && b[0] >= '0' && b[0] <= '9';
	fclose(f);
	if(ok) v = strtoull(b, NULL, 10);
	return ok;
}

//available memory: MemAvailable of the system, limited by the memory cgroup of the process (containers)
inline BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX *m){
	memset(m, 0, sizeof(*m));
	m->dwLength = sizeof(*m);
	unsigned long long total = 0, avail = 0;
	FILE *f = fopen("/proc/meminfo", "r");
	if(f){
		char line[256];
		while(fgets(line, sizeof(line), f)){
			unsigned long long kb;
			if(sscanf(line, "MemTotal: %llu kB", &kb) == 1) total = kb * 1024;
			else if(sscanf(line, "MemAvailable: %llu kB", &kb) == 1) avail = kb * 1024;
		}
		fclose(f);
	}
	if(avail == 0){
		long pages = sysconf(_SC_AVPHYS_PAGES), ps = sysconf(_SC_PAGESIZE);
		if(pages > 0 && ps > 0) avail = (unsigned long long)pages * ps;
	}
	unsigned long long lim = 0, cur = 0;
	if(kgbReadU64("/sys/fs/cgroup/memory.max", lim) && kgbReadU64("/sys/fs/cgroup/memory.current", cur)){
		if(lim > cur && lim - cur < avail) avail = lim - cur;
	}else if(kgbReadU64("/sys/fs/cgroup/memory/memory.limit_in_bytes", lim) && kgbReadU64("/sys/fs/cgroup/memory/memory.usage_in_bytes", cur)){
		if(lim > cur && lim - cur < avail) avail = lim - cur;
	}
	m->ullTotalPhys = total;
	m->ullAvailPhys = avail;
	return avail != 0;
}

//---------------------------------------------------------------------------------------------------------------
// synchronisation and threads
//---------------------------------------------------------------------------------------------------------------

struct CRITICAL_SECTION{ std::mutex m; };
struct CONDITION_VARIABLE{ std::condition_variable cv; };

inline void InitializeCriticalSection(CRITICAL_SECTION *){}
inline void DeleteCriticalSection(CRITICAL_SECTION *){}
inline void EnterCriticalSection(CRITICAL_SECTION *c){ c->m.lock(); }
inline void LeaveCriticalSection(CRITICAL_SECTION *c){ c->m.unlock(); }
inline void InitializeConditionVariable(CONDITION_VARIABLE *){}
inline void WakeAllConditionVariable(CONDITION_VARIABLE *v){ v->cv.notify_all(); }
//the critical section must be owned by the caller; it is released while waiting
inline BOOL SleepConditionVariableCS(CONDITION_VARIABLE *v, CRITICAL_SECTION *c, DWORD ms){
	std::unique_lock<std::mutex> lk(c->m, std::adopt_lock);
	std::cv_status st = std::cv_status::no_timeout;
	if(ms == INFINITE) v->cv.wait(lk); else st = v->cv.wait_for(lk, std::chrono::milliseconds(ms));
	lk.release();
	return st == std::cv_status::no_timeout;
}

typedef unsigned (__stdcall *kgbThreadFn)(void *);

inline uintptr_t _beginthreadex(void *, unsigned, kgbThreadFn fn, void *arg, unsigned, unsigned *){
	HANDLE h = new KgbHandle();
	h->kind = 1;
	try{
		h->th = std::thread([fn, arg](){ fn(arg); });
	}catch(...){
		delete h;
		return 0;
	}
	return (uintptr_t)h;
}

inline DWORD WaitForSingleObject(HANDLE h, DWORD){
	if(h && h != INVALID_HANDLE_VALUE && h->kind == 1 && h->th.joinable())
		h->th.join();
	return 0;
}

inline BOOL CloseHandle(HANDLE h){
	if(h == NULL || h == INVALID_HANDLE_VALUE)
		return FALSE;
	if(h->kind == 0 && h->fd >= 0)
		close(h->fd);
	else if(h->kind == 1 && h->th.joinable())
		h->th.join();
	delete h;
	return TRUE;
}

//---------------------------------------------------------------------------------------------------------------
// the codecs ("DLLs" paq0.dll ... paq8.dll, kgbzstd.dll) are linked in: see registry.cpp
//---------------------------------------------------------------------------------------------------------------

//module numbers: 0..7 = paq0..paq7, 8 = paq8, 9 = kgbzstd; -1 unknown
int kgbCodecModule(const std::wstring &dllName);
void *kgbCodecSymbol(int module, const char *name);
void kgbCodecFinish(int module);

inline HMODULE LoadLibraryW(const wchar_t *path){
	std::wstring p = path;
	size_t sl = p.find_last_of(L"\\/");
	int m = kgbCodecModule(sl == std::wstring::npos ? p : p.substr(sl + 1));
	if(m < 0){
		SetLastError(ENOENT);
		return NULL;
	}
	return (HMODULE)(intptr_t)(m + 1);
}
inline FARPROC GetProcAddress(HMODULE h, const char *name){
	void *f = kgbCodecSymbol((int)(intptr_t)h - 1, name);
	if(f == NULL) SetLastError(ENOENT);
	return f;
}
//unloading a module flushes and resets a legacy compressor (what DLL_PROCESS_DETACH does on Windows)
inline BOOL FreeLibrary(HMODULE h){
	kgbCodecFinish((int)(intptr_t)h - 1);
	return TRUE;
}

inline std::wstring getHome(){ return std::wstring(); }

//names of the Win32 API as they are written in the sources (UNICODE build)
#define CreateDirectory CreateDirectoryW
#define SetFileAttributes SetFileAttributesW
#define CreateFile CreateFileW
#define DeleteFile DeleteFileW
#define GetTempPath GetTempPathW
#define GetTempFileName GetTempFileNameW
