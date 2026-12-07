#pragma once

//The SFX stubs compile one paqN source into the stub. It has to come before any C++ standard header: paq5/paq6 rename
//the std::hash of the headers they include (#define hash ___hash) and would clash with a std::hash declared earlier.
#ifdef SFX
	#ifdef SFX_0
		#include "../paq0/paq0.cpp"
	#endif
	#ifdef SFX_1
		#include "../paq1/paq1.cpp"
	#endif
	#ifdef SFX_2
		#include "../paq2/paq2.cpp"
	#endif
	#ifdef SFX_3
		#include "../paq3/paq3.cpp"
	#endif
	#ifdef SFX_4
		#include "../paq4/paq4.cpp"
	#endif
	#ifdef SFX_5
		#include "../paq5/paq5.cpp"
	#endif
	#ifdef SFX_6
		#include "../paq6/paq6.cpp"
	#endif
	#ifdef SFX_7
		#include "../paq7/paq7.cpp"
	#endif
#endif /*KGB_SFX*/

#include <vector>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <malloc.h>
#else
#include "../linux/win32_shim.h"
#endif
#include <stdio.h>
#include <math.h>
#include <algorithm>
#include <time.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string>
#ifdef _WIN32
#include "home.cpp"
#endif
#include "aes/AES.h"
#include "kgb3.h"


//the paqN sources above must not see "using namespace std" (their own hash() would clash with std::hash)
using namespace std;

#if defined(SFX) && (defined(STUBZIP) || defined(SFX_8) || defined(SFX_9))
//the self extracting ZIP stub has no paq compressor compiled in (it never extracts KGB archives), but compress.cpp
//still refers to the embedded decompressor. The stubs of the algorithms 8 and 9 contain only the block API (format v3).
static void kgbdecompress(FILE *, char *, unsigned __int64){}
static void setMode(char){}
#endif


#define ARCHIVE_VERSION 2

#define ALGO_NO_COMPRESS 0
#define ALGO_PAQ1 1
#define ALGO_PAQ2 2
#define ALGO_PAQ3 3
#define ALGO_PAQ4 4
#define ALGO_PAQ5 5
#define ALGO_PAQ6 6
#define ALGO_PAQ7 7
#define ALGO_PAQ8 8 //PAQ8L, archive format v3 only (paq8.dll)
#define ALGO_ZSTD 9 //Zstandard, archive format v3 only (kgbzstd.dll)

#define READ_BUFF_SIZE 8192
#define WRITE_BUFF_SIZE 8192 //should be >= READ_BUFF_SIZE

#define AES_BLOCK_SIZE 16 //bytes
#define AES_BLOCK_SIZE_POWER 4//power of 2

#define KGB_ERROR_BROKEN_ARCHIVE -1
#define KGB_ERROR_WRONG_PASSWORD -2
#define KGB_ERROR_SFX_NOT_FOUND -3

#define CHECKSUM_MOD 9223372036854780000ULL /*DO NOT CHANGE IT, NEVER*/

/*
 * ON-DISK ARCHIVE FORMAT (version 2) - must stay byte-compatible with the original 2008 x86 build.
 *
 *   wchar_t[4]  "KGB2" (UTF-16LE, 8 bytes)
 *   uint8_t     encryption enabled
 *   int8_t      algorithm
 *   int8_t      algorithm mode
 *   uint32_t    number of files
 *   for each file:
 *       uint32_t  size of the entry that follows (always 560)
 *       KgbDiskFileEntry (560 bytes, identical to the 64-bit-time _wfinddatai64_t of the x86 build)
 *       uint64_t  checksum of the file
 *   [uint64_t   checksum of the encrypted stream - only when encryption is enabled]
 *   compressed data
 *
 * Nothing in this block may depend on the pointer size of the build (no size_t, long, bool, ...).
 */
#pragma pack(push, 8)
struct KgbDiskFileEntry{
	uint32_t attrib;
	uint32_t reserved;	//alignment padding of the original struct, written as 0
	int64_t  time_create;
	int64_t  time_access;
	int64_t  time_write;
	int64_t  size;
	kgb_u16  name[260];	//0-terminated, rest zeroed, UTF-16LE (kgb_u16 is wchar_t on Windows, char16_t on Linux)
};
#pragma pack(pop)

static_assert(sizeof(kgb_u16) == 2, "on-disk format needs 16-bit characters");
static_assert(sizeof(KgbDiskFileEntry) == 560, "on-disk file entry must be 560 bytes");
static_assert(offsetof(KgbDiskFileEntry, time_create) == 8, "on-disk file entry layout");
static_assert(offsetof(KgbDiskFileEntry, size) == 32, "on-disk file entry layout");
static_assert(offsetof(KgbDiskFileEntry, name) == 40, "on-disk file entry layout");
#ifdef _WIN32
static_assert(sizeof(_wfinddatai64_t) == sizeof(KgbDiskFileEntry), "unexpected _wfinddatai64_t layout");
static_assert(sizeof(((_wfinddatai64_t*)0)->time_create) == 8, "64-bit time_t expected");
static_assert(sizeof(((_wfinddatai64_t*)0)->size) == 8, "64-bit file size expected");
#endif

#define KGB_DISK_ENTRY_SIZE ((uint32_t)sizeof(KgbDiskFileEntry))
#define KGB_MAX_NAME_CHARS 259 /*name field is 260 wchar_t including terminator*/

inline void kgbEntryToDisk(const _wfinddatai64_t &f, KgbDiskFileEntry &d){
	memset(&d, 0, sizeof(d));
	d.attrib = (uint32_t)f.attrib;
	d.time_create = (int64_t)f.time_create;
	d.time_access = (int64_t)f.time_access;
	d.time_write = (int64_t)f.time_write;
	d.size = (int64_t)f.size;
#ifdef _WIN32
	for(int i=0;i<KGB_MAX_NAME_CHARS && f.name[i] != L'\0';i++)
		d.name[i] = f.name[i];
#else
	//UTF-32 -> UTF-16; a name that does not fit is cut at a character boundary
	int n = 0;
	for(int i=0;f.name[i] != L'\0';i++){
		uint32_t c = (uint32_t)f.name[i];
		int need = c >= 0x10000 ? 2 : 1;
		if(n + need > KGB_MAX_NAME_CHARS)
			break;
		if(need == 2){
			c -= 0x10000;
			d.name[n++] = (kgb_u16)(0xD800 + (c >> 10));
			d.name[n++] = (kgb_u16)(0xDC00 + (c & 0x3FF));
		}else
			d.name[n++] = (kgb_u16)c;
	}
#endif
}

inline void kgbEntryFromDisk(const KgbDiskFileEntry &d, _wfinddatai64_t &f){
	memset(&f, 0, sizeof(f));
	f.attrib = (unsigned)d.attrib;
	f.time_create = (__time64_t)d.time_create;
	f.time_access = (__time64_t)d.time_access;
	f.time_write = (__time64_t)d.time_write;
	f.size = (__int64)d.size;
#ifdef _WIN32
	for(int i=0;i<KGB_MAX_NAME_CHARS && d.name[i] != L'\0';i++)
		f.name[i] = d.name[i];
	f.name[KGB_MAX_NAME_CHARS] = L'\0';
#else
	int n = 0;
	for(int i=0;i<KGB_MAX_NAME_CHARS && d.name[i] != 0;i++){
		uint32_t c = d.name[i];
		if(c >= 0xD800 && c <= 0xDBFF && i + 1 < KGB_MAX_NAME_CHARS && d.name[i+1] >= 0xDC00 && d.name[i+1] <= 0xDFFF){
			c = 0x10000 + ((c - 0xD800) << 10) + (d.name[i+1] - 0xDC00);
			i++;
		}
		f.name[n++] = (wchar_t)c;
	}
	f.name[n] = L'\0';
#endif
}

 void UnixTimeToFileTime(__time64_t t, LPFILETIME pft)
   {
     // Note that LONGLONG is a 64-bit value
     LONGLONG ll;

     ll = /*Int32x32To64(t, 10000000)*/t*10000000 + 116444736000000000;
     pft->dwLowDateTime = (DWORD)ll;
     pft->dwHighDateTime = ll >> 32;
   }

 struct ENCRYPTION{
	 bool enabled;
	 unsigned char pass[32];	//format v1/v2: the first 32 bytes of the password in the ANSI code page (the original behaviour)
	 std::wstring passwordW;	//format v3: the whole password, any length, Unicode
	 unsigned __int64 checksum;

	 ENCRYPTION(){enabled=false;checksum=0;}
	 ENCRYPTION(bool e){enabled=e;checksum=0;}
	 
	 void setPassword(wchar_t *p){
		setPasswordW(std::wstring(p));
	 }
	 void setPasswordW(const std::wstring &p){
		memset(pass, 0, sizeof(pass));
#ifdef _WIN32
		wcstombs((char *)pass, p.c_str(), sizeof(pass));
#else
		//the original used the ANSI code page of Windows; here UTF-8 (identical for ASCII passwords),
		//whole characters only, at most 32 bytes
		std::string u = kgbWToU8(p);
		size_t n = 0;
		while(n < u.size()){
			size_t len = 1;
			unsigned char c = (unsigned char)u[n];
			if(c >= 0xF0) len = 4; else if(c >= 0xE0) len = 3; else if(c >= 0xC0) len = 2;
			if(n + len > sizeof(pass))
				break;
			n += len;
		}
		memcpy(pass, u.data(), n);
#endif
		passwordW = p;
	 }
	 //~ENCRYPTION(){int s=0;for(int i=0;i<32;i++)s+=pass[i];printf("checksum:%d\n", s);}
 };

struct compressInfo{
	vector <_wfinddatai64_t> files;
	vector <unsigned __int64> checksums;
	wstring archiveName;
	char algorithm;
	char algoMode;
	ENCRYPTION encryption;
	bool sfx;
	int version;
	wstring destination;
	__int64 offset;
	vector <wstring> files2decompress;

	//format v3 (KGB3)
	int threads;		//worker threads, 0 = automatic
	int blockMiB;		//uncompressed block size in MiB, 0 = default of the algorithm
	bool compat;		//algorithm 7: write the legacy v2 format (single threaded, readable by the original program)
	vector <Kgb3Source> sources;		//what to archive (v3): relative names, directories included
	vector <wstring> skippedPaths;		//items that could not be archived (v3)
	Kgb3Info v3;						//header, block index and file table of an opened v3 archive

	void init3(){threads = 0; blockMiB = 0; compat = false; offset = 0; version = ARCHIVE_VERSION;}
	//true when createArchive writes the KGB3 format
	bool wantV3() const {return algorithm >= ALGO_PAQ8 || (algorithm == ALGO_PAQ7 && !compat);}

	compressInfo(){algorithm = ALGO_PAQ6; algoMode = 3;sfx=0; init3();}
	compressInfo(wstring arch){ archiveName = arch; algorithm = ALGO_PAQ6; algoMode = 3;sfx=0; init3();}
	compressInfo(wstring arch, char algo){archiveName = arch; algorithm = algo; algoMode = 3;sfx=0; init3();}

	~compressInfo(){ files.clear(); checksums.clear(); files2decompress.clear(); }

#ifdef _WIN32
	int insertFile(wstring filename){
		struct _wfinddatai64_t c_file;
		intptr_t hFile;

		if((hFile = _wfindfirsti64(filename.c_str(), &c_file)) == -1L){
			return GetLastError();
		}else{
			files.push_back(c_file);
			_findclose(hFile);
		}

		return 0;
	}

	//returns 0 or the last error (ERROR_FILENAME_EXCED_RANGE if some path did not fit in the 259 characters
	//the archive format allows for a file name - such files are skipped)
	int insertDir(wstring dir){
		vector<wstring>dirs;
		struct _wfinddatai64_t c_file;
		intptr_t hFile;
		wstring tmp;
		int result = 0;

		/*if(SetCurrentDirectory(dir.c_str()) == 0)
			return GetLastError();*/

		dirs.push_back(dir);

		for(size_t i=0;i<dirs.size();i++){
			tmp = dirs[i] + L"\\*.*";

			if((hFile = _wfindfirsti64(tmp.c_str(), &c_file)) == -1L){
				continue;//return GetLastError();
			}else{
				
				do{
					if(/*(c_file.name[0] == L'.' && c_file.name[1] == L'.') || */c_file.name[0] == L'.'/* && c_file.name[1] != L'.'*/)
						continue;
					tmp = dirs[i] + L"\\" + c_file.name;
					if(tmp.length() > KGB_MAX_NAME_CHARS){
						result = ERROR_FILENAME_EXCED_RANGE;
						continue;
					}
					wcscpy_s(c_file.name, sizeof(c_file.name)/sizeof(*c_file.name), tmp.c_str());

					if(c_file.attrib & _A_SUBDIR){
						dirs.push_back(c_file.name);
					}else{
						files.push_back(c_file);
					}

				}while(_wfindnexti64(hFile, &c_file) == 0);

				_findclose(hFile);
			}
		}
		return result;
	}
#endif //_WIN32
};

struct _compressStatus{
	wstring filename;
	unsigned __int64 uncompressed_all;
	unsigned __int64 uncompressed_cur;
	unsigned __int64 compressed_all;
	//unsigned __int64 compressed_cur;
	unsigned __int64 done_all;
	unsigned __int64 done_cur;
	unsigned __int64 encrypted;
	time_t startTime;
	unsigned threads;		//format v3: worker threads in use (0 = not known yet)
	unsigned blockMiB;		//format v3: block size
	unsigned skipped;		//format v3: files that could not be read and were left out
	_compressStatus(){
		threads = 0;
		blockMiB = 0;
		skipped = 0;
		filename = L"";
		uncompressed_all = 1;//prevent from dividing by 0
		uncompressed_cur = 1;
		compressed_all = 0;
		//compressed_cur = 0;
		done_all = 0;
		done_cur = 0;
		encrypted = 0;}
	void init(compressInfo cmsi){
		_compressStatus();
		uncompressed_all = 0;
		for(int i=0;i<cmsi.files.size();i++){
			uncompressed_all += cmsi.files[i].size;
		}
		startTime = time(NULL);
	}
} compressStatus;

//_compressStatus compressStatus;

//the file to read when a legacy (v2) archive is written: on Windows the name stored in the archive is also the path
//(relative to the current directory); on Linux the entry carries an index into the table of the real paths
#ifdef _WIN32
#define KGB_SRC_PATH(f) ((const wchar_t*)(f).name)
#else
inline std::vector<std::wstring>& kgbSourcePaths(){ static std::vector<std::wstring> v; return v; }
#define KGB_SRC_PATH(f) (kgbSourcePaths()[(f).srcIndex].c_str())
#endif

//#ifndef SFX
typedef void (*compressDLL)(FILE *, char *, unsigned __int64); 
typedef void (*setModeDLL)(char);
typedef void (*decompressDLL)(FILE *, char *, unsigned __int64);
//#endif

string getline(FILE* f=stdin) {
  int c;
  string result="";
  while ((c=getc(f))!=EOF && (c>=32 || c=='\t'))
    result+=char(c);
  if (c=='\r')
    (void) getc(f);
  return result;
}

#ifdef KGB_HAVE_V3
inline DWORD createArchive3(compressInfo &ci);
inline DWORD kgb3Extract(compressInfo &ci, bool testOnly);
inline int kgb3OpenInfo(const std::wstring &filename, uint64_t base, compressInfo *ci, bool *notV3);
#endif

#ifndef SFX

//stable InsertionSort
void sortFiles(vector<unsigned __int64>&key, vector<_wfinddatai64_t>&file, vector<unsigned __int64>&checksum, vector<unsigned __int64>&data){
	_wfinddatai64_t tFile;
	unsigned __int64 tKey, tData, tChecksum;
	int l=0,p,s;

	for(int i=1;i<key.size();++i){
		l = 0;
		p = i;
		while(l <= p){
			s = (l+p)/2;
			if(key[i] < key[s]){
				p = s-1;
			}else{
				l = s+1;
			}
		}
		tFile = file[i];
		tKey = key[i];
		tData = data[i];
		tChecksum = checksum[i];
		for(int j=i;j>s;--j){
			file[j] = file[j-1];
			key[j] = key[j-1];
			data[j] = data[j-1];
			checksum[j] = checksum[j-1];
		}
		file[s] = tFile;
		key[s] = tKey;
		data[s] = tData;
		checksum[s] = tChecksum;
	}

}

int MakeChecksumsAndSort(compressInfo &cmsi){
	vector <unsigned __int64> average;
	vector <unsigned __int64> sigma;

	unsigned __int64 _average = 0;
	unsigned __int64 _sigma = 0;

	unsigned __int64 __average = 0;
	unsigned __int64 __sigma = 0;

	FILE *f;

	unsigned char buffer[READ_BUFF_SIZE];
	int len;
	int cycles;

	unsigned __int64 checksum;

	for(__int64 i=0;i<cmsi.files.size();i++){
		//System::Windows::Forms::MessageBox::Show(gcnew System::String(cmsi.files[i].name));
		f = _wfopen(KGB_SRC_PATH(cmsi.files[i]), L"rb");
		if(!f)
			return GetLastError();
		
		__average = __sigma = 0;
		checksum = 0;
		for(cycles=1;/*!feof(f)*/len = fread(buffer, sizeof(*buffer), READ_BUFF_SIZE, f);cycles++){
			
			/*if(len == 0)
				break;*/

			_average = _sigma = 0;
			for(int j=0;j<len;j++){
				_average += buffer[j];
				//checksum = (checksum + buffer[j])%CHECKSUM_MOD;
			}
			checksum = (checksum + _average)%CHECKSUM_MOD;
			_average /= len;
			for(int j=0;j<len;j++){
				_sigma += (_average-buffer[j])*(_average-buffer[j]);
			}
			_sigma = sqrt((double)_sigma/len);

			__average += _average;
			__sigma += _sigma;
		}
		average.push_back((__average/cycles)>>3);
		sigma.push_back(__sigma/cycles);

		fclose(f);

		cmsi.checksums.push_back(checksum);
		/*wchar_t xxx[32];
		wsprintf(xxx, L"%d\n", checksum);
		MessageBox(0, xxx, xxx, 0);*/
	}

	sortFiles(sigma, cmsi.files, cmsi.checksums, average);
	sortFiles(average, cmsi.files, cmsi.checksums, sigma);

	return 0;
}

DWORD WINAPI createArchive(LPVOID lpParam){

	compressInfo *_cmsi = (compressInfo*)lpParam;
	compressInfo cmsi = *_cmsi;

	wstring textBuffer; //paths can be longer than MAX_PATH - do not use fixed buffers

	if(cmsi.wantV3()){
		//new multithreaded format (algorithm 7 without the compatibility option, 8, 9)
		DWORD r = createArchive3(cmsi);
		_cmsi->skippedPaths = cmsi.skippedPaths;
		return r;
	}

	//MessageBox(0, cmsi.archiveName.c_str(), L"", 0);
	compressDLL compressFunc;
	setModeDLL setModeFunc;
	FILE *archive;
	char rbuffer[READ_BUFF_SIZE] = {0};
	char wbuffer[WRITE_BUFF_SIZE] = {0};
	__int64 size;
	unsigned __int64 headerOffset;
	unsigned __int64 archiveSize;

	if(MakeChecksumsAndSort(cmsi) != 0)
		return GetLastError();
	//System::Windows::Forms::MessageBox::Show("");

	textBuffer = getHome() + L"paq" + to_wstring((int)cmsi.algorithm) + L".dll";
	HMODULE DLL = LoadLibraryW(textBuffer.c_str());
	if(DLL == NULL)
		return GetLastError();

	compressFunc = (compressDLL)GetProcAddress(DLL, "kgbcompress");
	if(compressFunc == NULL){
		DWORD err = GetLastError();
		FreeLibrary(DLL);
		return err;
	}

	setModeFunc = (setModeDLL)GetProcAddress(DLL, "setMode");
	if(setModeFunc == NULL){
		DWORD err = GetLastError();
		FreeLibrary(DLL);
		return err;
	}

	setModeFunc(cmsi.algoMode);

	archive = _wfopen(cmsi.archiveName.c_str(), L"w+b");
	if(archive == NULL){
		DWORD err = GetLastError();
		FreeLibrary(DLL);
		return err;
	}
	
	//SFX
	if(cmsi.sfx){
		/*FILE *sfx = _wfopen((getHome()+L"sfx_kgb.sfx").c_str(), L"rb");
		if(sfx == NULL){
			fclose(archive);
			FreeLibrary(DLL);
			return KGB_ERROR_SFX_NOT_FOUND;
		}
		while(!feof(sfx)){
			size = fread(rbuffer, sizeof(*rbuffer), READ_BUFF_SIZE, sfx);
			fwrite(rbuffer, sizeof(*rbuffer), size, archive);
		}
		fclose(sfx);
		if((size=_ftelli64(archive)%512) != 0){//write some garbage ;)
			size = 512-size;
			fwrite(rbuffer, sizeof(*rbuffer), size, archive);
		}


		fwrite("KGBSFXST", 1, 8, archive);*/
		
		textBuffer = getHome() + L"stub" + to_wstring((int)cmsi.algorithm) + L".exe";

		FILE *sfx = _wfopen(textBuffer.c_str(), L"rb");
		if(sfx == NULL){
			fclose(archive);
			FreeLibrary(DLL);
			return KGB_ERROR_SFX_NOT_FOUND;
		}
		while(!feof(sfx)){
			size = fread(rbuffer, sizeof(*rbuffer), READ_BUFF_SIZE, sfx);
			fwrite(rbuffer, sizeof(*rbuffer), size, archive);
		}
		fclose(sfx);
		//fwrite("KGBSFXEN", 1, 8, archive);

		if((size=_ftelli64(archive)%512) != 0){//write some garbage ;)
			size = 512-size;
			fwrite(rbuffer, sizeof(*rbuffer), size, archive);
		}

		/*fwrite("KGBSFXDL", 1, 8, archive);
		
		wsprintf(textBuffer, L"%wssfx\\paq%d.dll", getHome().c_str(), cmsi.algorithm);
		sfx = _wfopen(textBuffer, L"rb");
		if(sfx == NULL){
			fclose(archive);
			FreeLibrary(DLL);
			return KGB_ERROR_SFX_NOT_FOUND;
		}
		while(!feof(sfx)){
			size = fread(rbuffer, sizeof(*rbuffer), READ_BUFF_SIZE, sfx);
			fwrite(rbuffer, sizeof(*rbuffer), size, archive);
		}
		fclose(sfx);
		fwrite("KGBSFXEN", 1, 8, archive);

		if((size=_ftelli64(archive)%512) != 0){//write some garbage ;)
			size = 512-size;
			fwrite(rbuffer, sizeof(*rbuffer), size, archive);
		}*/
	}

	compressStatus.init(cmsi);

	setvbuf(archive, wbuffer, _IOFBF, WRITE_BUFF_SIZE);

	//write header of archive
	{
		//"KGB2" as UTF-16LE (the original wrote it with fwprintf to a binary stream)
		const unsigned char magic[8] = {'K', 0, 'G', 0, 'B', 0, (unsigned char)('0'+ARCHIVE_VERSION), 0};
		fwrite(magic, 1, sizeof(magic), archive);
	}
	{
		uint8_t enabled = cmsi.encryption.enabled ? 1 : 0;
		int8_t algorithm = (int8_t)cmsi.algorithm;
		int8_t algoMode = (int8_t)cmsi.algoMode;
		fwrite(&enabled, sizeof(enabled), 1, archive);
		fwrite(&algorithm, sizeof(algorithm), 1, archive);
		fwrite(&algoMode, sizeof(algoMode), 1, archive);
	}
	uint32_t count = (uint32_t)cmsi.files.size();
	fwrite(&count, sizeof(count), 1, archive);
	for(size_t i=0;i<cmsi.files.size();i++){
		uint32_t tmpSize = KGB_DISK_ENTRY_SIZE; //was size_t in the original source, 4 bytes on x86
		KgbDiskFileEntry diskEntry;
		uint64_t fileChecksum = cmsi.checksums[i];
		kgbEntryToDisk(cmsi.files[i], diskEntry);
		fwrite(&tmpSize, sizeof(tmpSize), 1, archive);
		fwrite(&diskEntry, sizeof(diskEntry), 1, archive);
		fwrite(&fileChecksum, sizeof(fileChecksum), 1, archive);
	}

	if(cmsi.encryption.enabled){
		uint64_t encChecksum = cmsi.encryption.checksum;
		fwrite(&encChecksum, sizeof(encChecksum), 1, archive);
	}

	//printf(" --> %d <-- \n", ftell(archive));
	headerOffset = _ftelli64(archive);

	for(unsigned __int64 i=0;i<cmsi.files.size();i++){
		compressStatus.uncompressed_cur = cmsi.files[i].size;
		compressStatus.done_cur = 0;
		compressStatus.filename = cmsi.files[i].name;
		FILE *fin = _wfopen(KGB_SRC_PATH(cmsi.files[i]), L"rb");
		if(fin == NULL)
			continue;

		while(!feof(fin)){
			size = fread(rbuffer, sizeof(*rbuffer), READ_BUFF_SIZE, fin);

			compressFunc(archive, rbuffer, size);
			compressStatus.done_cur += size;
			compressStatus.done_all += size;
			compressStatus.compressed_all = _ftelli64(archive);
		}
		//compressFunc(archive, "\0", 1);

		fclose(fin);
	}

	if(FreeLibrary(DLL) == 0)
		return GetLastError();

	if(cmsi.encryption.enabled){
		fflush(archive);
		archiveSize = _ftelli64(archive);
		setvbuf(archive, NULL, _IONBF, NULL);

		compressStatus.filename = L"\1";

		AES aes;
		aes.SetParameters(256); //convert to bits
		aes.StartEncryption(cmsi.encryption.pass);

		_fseeki64(archive, headerOffset, SEEK_SET);

		while(_ftelli64(archive) < archiveSize){
			size = fread(rbuffer, sizeof(*rbuffer), READ_BUFF_SIZE, archive);
			//The last block is padded to the AES block size. The original left stale bytes of the previous chunk in the padding.
			//The decoders read a few bytes past the end of the stream, where a plain archive has EOF, and the arithmetic decoder
			//can decode the last symbols wrongly when it gets garbage instead. So pad with what each decoder sees at EOF:
			//0 for paq1-paq6 and 255 for paq7 (verified experimentally for every algorithm). (Only the formerly undefined padding bytes change, not the format.)
			if(size%AES_BLOCK_SIZE != 0)
				memset(rbuffer+size, (cmsi.algorithm == ALGO_PAQ7) ? 0xFF : 0x00, AES_BLOCK_SIZE-size%AES_BLOCK_SIZE);

			aes.Encrypt((unsigned char*)rbuffer, (unsigned char*)wbuffer, (size%AES_BLOCK_SIZE==0 ? (size>>AES_BLOCK_SIZE_POWER) : (size>>AES_BLOCK_SIZE_POWER)+1), AES::BlockMode::ECB);
			//printf("size: %lld blocksize: %d blocks: %lld\n", size, AES_BLOCK_SIZE, (size%AES_BLOCK_SIZE==0 ? size/AES_BLOCK_SIZE : size/AES_BLOCK_SIZE+1));
			_fseeki64(archive, -size, SEEK_CUR);
			fwrite(wbuffer, sizeof(*wbuffer), (size%AES_BLOCK_SIZE==0 ? size/AES_BLOCK_SIZE : size/AES_BLOCK_SIZE+1)*AES_BLOCK_SIZE, archive);

			//computing checksum
			for(unsigned __int64 j=0;j<(size%AES_BLOCK_SIZE==0 ? (size>>AES_BLOCK_SIZE_POWER) : (size>>AES_BLOCK_SIZE_POWER)+1)*AES_BLOCK_SIZE;j++)
				cmsi.encryption.checksum = (cmsi.encryption.checksum+(unsigned char)rbuffer[j])%CHECKSUM_MOD;

			compressStatus.encrypted = _ftelli64(archive);
		}
		_fseeki64(archive, headerOffset-sizeof(cmsi.encryption.checksum), SEEK_SET);
		fwrite(&cmsi.encryption.checksum, sizeof(cmsi.encryption.checksum), 1, archive);
		//printf("checksum: %llu\n", cmsi.encryption.checksum);
	}

	fclose(archive);

	return 0;
}

#endif //SFX

//reads the header of the archive; the stream must be positioned just after the "KGB2" signature.
//If ok is not NULL it receives false when the header is truncated/corrupted.
void readHeader(FILE *archive, compressInfo *cmsi, int version=ARCHIVE_VERSION, bool *ok=NULL){
	cmsi->version = version;
	if(ok)
		*ok = true;
	if(version == ARCHIVE_VERSION){
		uint8_t enabled = 0;
		int8_t algorithm = 0, algoMode = 0;
		uint32_t count = 0;
		bool good = true;

		good = good && fread(&enabled, sizeof(enabled), 1, archive) == 1;
		good = good && fread(&algorithm, sizeof(algorithm), 1, archive) == 1;
		good = good && fread(&algoMode, sizeof(algoMode), 1, archive) == 1;
		good = good && fread(&count, sizeof(count), 1, archive) == 1;

		cmsi->encryption.enabled = (enabled != 0);
		cmsi->algorithm = algorithm;
		cmsi->algoMode = algoMode;

		cmsi->files.clear();
		cmsi->checksums.clear();
		for(uint32_t i=0;good && i<count;i++){
			uint32_t tmpSize = 0;
			KgbDiskFileEntry diskEntry;
			_wfinddatai64_t entry;
			uint64_t checksum = 0;

			good = fread(&tmpSize, sizeof(tmpSize), 1, archive) == 1;
			//the entry must at least contain everything up to the first character of the name
			if(!good || tmpSize < offsetof(KgbDiskFileEntry, name) + sizeof(wchar_t))
				{good = false; break;}

			memset(&diskEntry, 0, sizeof(diskEntry));
			uint32_t toRead = tmpSize < sizeof(diskEntry) ? tmpSize : (uint32_t)sizeof(diskEntry);
			if(fread(&diskEntry, 1, toRead, archive) != toRead)
				{good = false; break;}
			if(tmpSize > toRead && _fseeki64(archive, (__int64)(tmpSize-toRead), SEEK_CUR) != 0)
				{good = false; break;}

			kgbEntryFromDisk(diskEntry, entry);
			cmsi->files.push_back(entry);

			good = fread(&checksum, sizeof(checksum), 1, archive) == 1;
			cmsi->checksums.push_back(checksum);
		}

		if(good && cmsi->encryption.enabled){
			uint64_t encChecksum = 0;
			good = fread(&encChecksum, sizeof(encChecksum), 1, archive) == 1;
			cmsi->encryption.checksum = encChecksum;
		}

		cmsi->offset = _ftelli64(archive);
		if(!good && ok)
			*ok = false;
	}else if(version == 1){
		cmsi->algorithm = ALGO_PAQ6;

		_wfinddatai64_t fh;
		memset(&fh, 0, sizeof(fh));

		_fseeki64(archive, 0, SEEK_SET);

		/*from kgb archiver 1.2*/
		string s=getline(archive);
        if (s.substr(0, string("KGB_arch").size()) != "KGB_arch") {
           //printf("Archiwum %s nie jest w formacie " PROGNAME "\n", argv[1]);
           return;
        }
    
        // Get option -m where m is a digit
        if (s.size()>2 && s[s.size()-2]=='-') {
           int c=s[s.size()-1];
           if (c>='0' && c<='9')
               cmsi->algoMode=c-'0';
        }
        
        // Read "size filename" in "%d\t%s\r\n" format
		cmsi->files.clear();       
		while (true) {
              string s=getline(archive);
			  __int64 tmpSize;
			  sscanf(s.c_str(), "%lld", &tmpSize);
              if (s.size()>1) {
				  fh.size = tmpSize;//filesize.push_back(/*atol(s.c_str())*/tmpSize);
                 
				  string::iterator tab=find(s.begin(), s.end(), '\t');
				  if (tab!=s.end()){
					 mbstowcs(fh.name, string(tab+1, s.end()).c_str(), sizeof(fh.name)/sizeof(*fh.name));//filename.push_back(string(tab+1, s.end()));
                 /*else
                    filename.push_back("");*/
					cmsi->files.push_back(fh);
				  }
              }
              else
                  break;
        }
        
        // Test end of header for "\f\0"
        {
           int c1=0, c2=0;
           if ((c1=getc(archive))!='\f' || (c2=getc(archive))!=0) {
              //printf("%s: Zly format naglowka pliku %d %d\n", argv[1],
              //c1, c2)
              return;
           }
        }
		cmsi->offset = _ftelli64(archive);
	}
}

int readHeader(wstring filename, compressInfo *cmsi){
	kgb_u16 textBuffer[256] = {0}; //read buffer (512 bytes), not a path
	char	*charBuffer;
	bool headerOk = true;

	//compressInfo cmsi;
	FILE *archive = _wfopen(filename.c_str(), L"rb");
	if(archive == NULL)
		return GetLastError();

	cmsi->archiveName = filename;

	fread(textBuffer, sizeof(*textBuffer), 4, archive);
	charBuffer = (char*)textBuffer;

#ifdef KGB_HAVE_V3
	if(textBuffer[0] == L'K' && textBuffer[1] == L'G' && textBuffer[2] == L'B' && textBuffer[3] == L'3'){
		fclose(archive);
		return kgb3OpenInfo(filename, 0, cmsi, NULL);
	}
#endif
	if(textBuffer[0] == L'K' && textBuffer[1] == L'G' && textBuffer[2] == L'B' && textBuffer[3] == (L'0'+ARCHIVE_VERSION)){
		readHeader(archive, cmsi, 2, &headerOk);
		fclose(archive);
		if(!headerOk)
			return KGB_ERROR_BROKEN_ARCHIVE;
		return 0;
	}else if(charBuffer[0] == 'K' && charBuffer[1] == 'G' && charBuffer[2] == 'B' && charBuffer[3] == '_'){
		readHeader(archive, cmsi, 1);
		fclose(archive);
		return NULL;
	}else if(charBuffer[0] == 0x4D && charBuffer[1] == 0x5A){ //sfx archive
		_fseeki64(archive, 0, SEEK_SET);
		int sfxError = KGB_ERROR_BROKEN_ARCHIVE;
		for(unsigned __int64 i=1;fread(textBuffer, sizeof(*textBuffer), sizeof(textBuffer)/sizeof(*textBuffer), archive) && i <= 16384 /*look for the header only in the first 8MB: the stubs linked with the static CRT are bigger than the 250KB limit of the original*/;i++){
#ifdef KGB_HAVE_V3
			if(textBuffer[0] == L'K' && textBuffer[1] == L'G' && textBuffer[2] == L'B' && textBuffer[3] == L'3'){
				//a stub contains the signature as data now and then: the candidate has to be a valid v3 header
				int r3 = kgb3OpenInfo(filename, (uint64_t)(_ftelli64(archive) - sizeof(textBuffer)), cmsi, NULL);
				if(r3 == 0){
					cmsi->sfx = true;
					fclose(archive);
					return 0;
				}
				if(r3 != KGB_ERROR_BROKEN_ARCHIVE && r3 != KGB_ERROR_IO)
					sfxError = r3;
				continue;
			}
#endif
			if(textBuffer[0] == L'K' && textBuffer[1] == L'G' && textBuffer[2] == L'B' && textBuffer[3] == (L'0'+ARCHIVE_VERSION)){
				cmsi->sfx = true;
				
					_fseeki64(archive, -504/*-sizeof(*textBuffer)*252*/, SEEK_CUR);

					readHeader(archive, cmsi, 2, &headerOk);
					fclose(archive);
					if(!headerOk)
						return KGB_ERROR_BROKEN_ARCHIVE;
					return 0;
				}
			}
			fclose(archive);
			return sfxError;
	}/*else
		SetLastError(KGB_ERROR_BROKEN_ARCHIVE);//wprintf(L"Broken archive!");*/

	fclose(archive);
	return KGB_ERROR_BROKEN_ARCHIVE;
}

#ifdef _WIN32
int makeDirs(compressInfo &cmsi){
	wchar_t tmp[KGB_MAX_NAME_CHARS+1]; //names are at most 259 characters in the archive format
	int err;
	for(unsigned __int64 i=0;i<cmsi.files.size();i++){
		//tmp = cmsi.files[i].name;
		if(wcslen(cmsi.files[i].name) < 2)
			continue;
		for(int j=(cmsi.files[i].name[1] == L'\\'?3:0);j<wcslen(cmsi.files[i].name);j++){
			if(cmsi.files[i].name[j] == L'\\' || cmsi.files[i].name[j] == L'/'){
				wcscpy_s(tmp, sizeof(tmp)/sizeof(*tmp), cmsi.files[i].name);
				tmp[j] = L'\0';
				//MessageBox(0, tmp, L"", 0);
				err = NULL;
				if(CreateDirectory(tmp, NULL) == NULL && (err=GetLastError()) != ERROR_ALREADY_EXISTS)
					return err;
			}
		}
	}
	return 0;
}
#endif //_WIN32
//#define _kgb2compressor

#ifdef _kgb2compressor

#include "overwrite.h"
#include "KGB Archiver 2 .net/units.cpp"

#define OVERWRITE_ALL 3
#define OVERWRITE_YES 2
#define OVERWRITE_NO 1
#define OVERWRITE_NEVER 0

int overwriteMode;

using namespace kgb2compressor;

bool overwriteFile(_wfinddatai64_t *file){
	if(overwriteMode == OVERWRITE_ALL || overwriteMode == OVERWRITE_NEVER)
		return overwriteMode;
	
	System::Windows::Forms::DialogResult tmp;
	overwrite ^fOverwrite = gcnew overwrite();
	IO::FileInfo ^fi = gcnew IO::FileInfo(gcnew String(file->name));
	SHFILEINFO shfi;
	memset(&shfi,0,sizeof(shfi));
	SHGetFileInfo(file->name, FILE_ATTRIBUTE_NORMAL, &shfi, sizeof(shfi), SHGFI_ICON|SHGFI_USEFILEATTRIBUTES|/*SHGFI_SHELLICONSIZE|*/SHGFI_LARGEICON/*|SHGFI_TYPENAME*/);
	

	fOverwrite->gExisting->Text += IO::Path::GetFileName(gcnew System::String(file->name));
	fOverwrite->lExistSize->Text = gcnew String(convertUnits(fi->Length).c_str());
	fOverwrite->lExistModified->Text = fi->LastWriteTime.ToShortDateString() + L" " + fi->LastWriteTime.ToShortTimeString();
	if(shfi.hIcon != NULL)
		fOverwrite->pExisting->Image = System::Drawing::Icon::FromHandle(IntPtr(shfi.hIcon))->ToBitmap();

	fOverwrite->lNewSize->Text = gcnew String(convertUnits(file->size).c_str());
	fOverwrite->lNewModified->Text = System::DateTime(1970, 1, 1).AddSeconds(file->time_write).ToShortDateString() + L" " + System::DateTime(1970, 1, 1).AddSeconds(file->time_write).ToShortTimeString();
	fOverwrite->pNew->Image = fOverwrite->pExisting->Image;

	tmp = fOverwrite->ShowDialog();

	delete fOverwrite;
		
	switch(tmp){
		case System::Windows::Forms::DialogResult::OK: overwriteMode = OVERWRITE_ALL;
		case System::Windows::Forms::DialogResult::Yes: return true; break;
		case System::Windows::Forms::DialogResult::Cancel: overwriteMode = OVERWRITE_NEVER;
		case System::Windows::Forms::DialogResult::No: return false; break;
	}

	return true;
}

#endif //_kgb2compressor

#include "kgb3.cpp"

#ifndef _WIN32
//Linux: the names of a legacy archive become paths below the destination directory. Absolute paths, drive letters,
//".." components and characters Windows does not allow are refused before anything is written.
inline int kgbCheckNames(compressInfo &cmsi){
	for(size_t i=0;i<cmsi.files.size();i++){
		std::wstring n = cmsi.files[i].name;
		if(!kgb3SafePath(n)){
			kgbDetail() = L"the archive contains an invalid or unsafe path: " + n;
			return KGB_ERROR_BAD_PATH;
		}
	}
	return 0;
}

//creates the directories of the files (never through an existing symbolic link)
int makeDirs(compressInfo &cmsi){
	for(size_t i=0;i<cmsi.files.size();i++){
		std::wstring n = cmsi.files[i].name;
		for(size_t j=0;j<n.size();j++){
			if(n[j] == L'\\' && !kgb3EnsureDir(kgb3Ext(n.substr(0, j)))){
				kgbDetail() = L"cannot create the directory " + n.substr(0, j);
				return KGB_ERROR_IO;
			}
		}
	}
	return 0;
}
#endif

DWORD WINAPI extractArchive(LPVOID lpParam){

	/*needs at least archive name and password*/
	compressInfo *_cmsi = (compressInfo*)lpParam;
	compressInfo cmsi = *_cmsi;

	wstring textBuffer; //paths can be longer than MAX_PATH - do not use fixed buffers
	wchar_t tempDirBuffer[MAX_PATH+2];
	wchar_t tempFileBuffer[MAX_PATH+2];

	char rbuffer[READ_BUFF_SIZE] = {0};
	char wbuffer[WRITE_BUFF_SIZE] = {0};
	HMODULE DLL;
	decompressDLL decompressFunc;
	setModeDLL setModeFunc;
	__int64 tmpBuffSize, tmpBuffSize2;
	unsigned __int64 checksum;
	
//MessageBox(0, L"1", L"", 0);

	{
		int headerError = readHeader(cmsi.archiveName, &cmsi);
		if(headerError != 0)
			return headerError;
	}
#ifdef KGB_HAVE_V3
	if(cmsi.version == 3)
		return kgb3Extract(cmsi, false);
#endif
	compressStatus.init(cmsi);

	FILE *archive = _wfopen(cmsi.archiveName.c_str(), L"rb");
	if(archive == NULL){
		return GetLastError();
	}


	_fseeki64(archive, cmsi.offset, SEEK_SET);

	/*fread(textBuffer, sizeof(*textBuffer), 4, archive);
	charBuffer = (char*)textBuffer;*/

#ifdef _WIN32
	int mkdirerr;
	if((mkdirerr=makeDirs(cmsi)) != NULL)
		return mkdirerr;
#else
	{	//directories are created later, when the password is known to be right
		int nameError = kgbCheckNames(cmsi);
		if(nameError != 0){
			fclose(archive);
			return nameError;
		}
	}
#endif

	if(cmsi.version == 1/*charBuffer[0] == 'K' && charBuffer[1] == 'G' && charBuffer[2] == 'B' && charBuffer[3] == '_'*/){
		//old archive format

		/*readHeader(archive, &cmsi, 1);
		compressStatus.init(cmsi);*/

		//for(int i=0;i<cmsi.files.size();i++)
		//	printf("\n ->> %s: %lld\n", cmsi.files[i].name, cmsi.files[i].size);

#ifndef _WIN32
		{
			int mkdirerr = makeDirs(cmsi);
			if(mkdirerr != 0){
				fclose(archive);
				return mkdirerr;
			}
		}
#endif
		textBuffer = getHome() + L"paq6.dll";
		DLL = LoadLibraryW(textBuffer.c_str());

		if(DLL == NULL){
			fclose(archive);
			return GetLastError();
		}


		decompressFunc = (decompressDLL)GetProcAddress(DLL, "kgbdecompress");
		if(decompressFunc == NULL){
			fclose(archive);
			return GetLastError();
		}

		setModeFunc = (setModeDLL)GetProcAddress(DLL, "setMode");
		if(setModeFunc == NULL){
			fclose(archive);
			return GetLastError();
		}
		
		setModeFunc(cmsi.algoMode);

		

		//printf("%d\n", ftell(archive));
		//_fseeki64(archive, -1, SEEK_CUR);

		for(unsigned __int64 i=0;i<cmsi.files.size();i++){
			compressStatus.done_cur = 0;
			compressStatus.uncompressed_cur = cmsi.files[i].size;
			compressStatus.filename = cmsi.files[i].name;

#ifdef _kgb2compressor
			bool ow = true;
			
			if(_waccess((const wchar_t*)cmsi.files[i].name, 00) == NULL){
				ow = overwriteFile(&cmsi.files[i]);
			}
			if(ow){
				FILE *fout = _wfopen(cmsi.files[i].name, L"wb");
				if(!fout)
					compressStatus.filename = L"\3";
				else
					setvbuf(fout, wbuffer, _IOFBF, WRITE_BUFF_SIZE);		

				for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
					tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
					//printf("%lld %d %lld %lld : %lld ", i, tmpBuffSize < cmsi.files[i].size, tmpBuffSize, cmsi.files[i].size,  tmpBuffSize2);
					decompressFunc(archive, rbuffer, tmpBuffSize2);
					if(fout)
						fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);
					compressStatus.done_cur += tmpBuffSize2;
					compressStatus.done_all += tmpBuffSize2;
				}

				fclose(fout);
			}else{
				compressStatus.filename = L"Skipping...";
				for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
					tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
					//printf("%lld %d %lld %lld : %lld ", i, tmpBuffSize < cmsi.files[i].size, tmpBuffSize, cmsi.files[i].size,  tmpBuffSize2);
					decompressFunc(archive, rbuffer, tmpBuffSize2);
					//fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);
					compressStatus.done_cur += tmpBuffSize2;
					compressStatus.done_all += tmpBuffSize2;
				}
			}
#else
			FILE *fout = _wfopen(cmsi.files[i].name, L"wb");
			if(!fout)
				compressStatus.filename = L"\3";
			else
				setvbuf(fout, wbuffer, _IOFBF, WRITE_BUFF_SIZE);

			for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
				tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
				//printf("%lld %d %lld %lld : %lld ", i, tmpBuffSize < cmsi.files[i].size, tmpBuffSize, cmsi.files[i].size,  tmpBuffSize2);

				decompressFunc(archive, rbuffer, tmpBuffSize2);

				if(fout)
					fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);
				compressStatus.done_cur += tmpBuffSize2;
				compressStatus.done_all += tmpBuffSize2;
			}

			if(fout)
				fclose(fout);
#endif //_kgb2compressor
		}
		

		if(FreeLibrary(DLL) == 0)
			return GetLastError();

	}else if(cmsi.version == 2/*textBuffer[0] == L'K' && textBuffer[1] == L'G' && textBuffer[2] == L'B' && textBuffer[3] == (L'0'+ARCHIVE_VERSION)*/){
		//new format
#if defined(SFX_8) || defined(SFX_9)
		fclose(archive); //these stubs only contain the block API of format v3
		return KGB_ERROR_BROKEN_ARCHIVE;
#endif
		size_t tmpSize;
		HANDLE hTimestamp;
		FILETIME accTime;
		FILETIME modTime;
		FILETIME creTime;

		//readHeader(archive, &cmsi);

		/*for(int i=0;i<cmsi.files.size();i++){
			wprintf(L"  -> %s\n", cmsi.files[i].name);
		}*/

		//compressStatus.init(cmsi);
#ifndef SFX
		textBuffer = getHome() + L"paq" + to_wstring((int)cmsi.algorithm) + L".dll";
#else
		textBuffer = getHome() + L"decompressor.dll";
#endif

#ifndef SFX
		DLL = LoadLibraryW(textBuffer.c_str());
		if(DLL == NULL){
			fclose(archive);
			//wprintf(L"->> %s error: %d <<-\n", textBuffer, GetLastError());
			return GetLastError();
		}

		decompressFunc = (decompressDLL)GetProcAddress(DLL, "kgbdecompress");
		if(decompressFunc == NULL){
			fclose(archive);
			return GetLastError();
		}

		setModeFunc = (setModeDLL)GetProcAddress(DLL, "setMode");
		if(setModeFunc == NULL){
			fclose(archive);
			return GetLastError();
		}
#else
		decompressFunc = kgbdecompress;
		setModeFunc = setMode;
#endif

		setModeFunc(cmsi.algoMode);

		{
			__int64 _curPos = _ftelli64(archive);
			_fseeki64(archive, 0LL, SEEK_END);
			compressStatus.compressed_all = (unsigned __int64)_ftelli64(archive);
			_fseeki64(archive, _curPos, SEEK_SET);
		}

		//decryption
		if(cmsi.encryption.enabled){
			compressStatus.filename = L"\2";
			//setvbuf(archive, NULL, _IONBF, NULL);

			//fread(&cmsi.encryption.checksum, sizeof(cmsi.encryption.checksum), 1, archive);

			unsigned __int64 checksum = 0;
			AES aes;
			aes.SetParameters(256);
			aes.StartDecryption(cmsi.encryption.pass);

			GetTempPath(MAX_PATH, tempDirBuffer);
			GetTempFileName(tempDirBuffer, L"", 0, tempFileBuffer);
			FILE *tmpFile = _wfopen(tempFileBuffer, L"w+bTD"); //T - tempfile, D - delete after close
			if(tmpFile == NULL)
				return GetLastError();

			while(!feof(archive)){
				tmpSize = fread(rbuffer, sizeof(*rbuffer), READ_BUFF_SIZE, archive);
				
				aes.Decrypt((unsigned char*)rbuffer, (unsigned char*)wbuffer, (tmpSize>>AES_BLOCK_SIZE_POWER), AES::BlockMode::ECB);//tmpSize always is dividable by AES_BLOCK_SIZE

				fwrite(wbuffer, sizeof(*wbuffer), tmpSize, tmpFile);
				
				//computing checksum
				for(unsigned __int64 j=0;j<tmpSize;j++)
					checksum = (checksum+(unsigned char)wbuffer[j])%CHECKSUM_MOD;

				compressStatus.encrypted = _ftelli64(archive);
			}

			//fclose(tmpFile);
			fclose(archive);
			archive = tmpFile;
			//printf("checksum: %llu %llu\n", checksum, cmsi.encryption.checksum);
			if(checksum != cmsi.encryption.checksum){
				fclose(archive);
				//printf("wrong password!\n");
				return KGB_ERROR_WRONG_PASSWORD;
			}
			_fseeki64(archive, 0LL, SEEK_SET);
			
		}

		//MessageBox(0, L"", L"", 0);
#ifndef _WIN32
		{
			int mkdirerr = makeDirs(cmsi);
			if(mkdirerr != 0){
				FreeLibrary(DLL);
				fclose(archive);
				return mkdirerr;
			}
		}
#endif

		for(unsigned __int64 i=0;i<cmsi.files.size();i++){
			compressStatus.done_cur = 0;
			compressStatus.uncompressed_cur = cmsi.files[i].size;
			compressStatus.filename = cmsi.files[i].name;
			
			checksum = 0;
			bool isOpen = true;
			bool onList = true;

			if(cmsi.files2decompress.size() != 0){
				onList = false;
				for(unsigned __int64 j=0;j<cmsi.files2decompress.size();++j){
					if(cmsi.files2decompress[j] == (wstring)cmsi.files[i].name){
						onList = true;
						break;
					}
				}
			}

#ifdef _kgb2compressor
			bool ow = true;

			if(onList && _waccess((const wchar_t*)cmsi.files[i].name, 00) == NULL){
				ow = overwriteFile(&cmsi.files[i]);
			}
			if(onList && ow){
				FILE *fout = _wfopen(cmsi.files[i].name, L"wb");
				if(!fout){
					compressStatus.filename = L"\3";
					isOpen = false;
				}
				else
					setvbuf(fout, wbuffer, _IOFBF, WRITE_BUFF_SIZE);		
				
				for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
					tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
					
					decompressFunc(archive, rbuffer, tmpBuffSize2);
					
					for(int j=0;j<tmpBuffSize2;j++)
						checksum = (checksum + (unsigned char)rbuffer[j])%CHECKSUM_MOD;
					if(isOpen)
						fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);

					compressStatus.done_cur += tmpBuffSize2;
					compressStatus.done_all += tmpBuffSize2;
				}
				

				if(isOpen){
					fclose(fout);
			
					SetFileAttributes(cmsi.files[i].name, cmsi.files[i].attrib);
					hTimestamp = CreateFile(cmsi.files[i].name, FILE_WRITE_ATTRIBUTES, NULL, NULL, OPEN_EXISTING, cmsi.files[i].attrib, NULL);
					UnixTimeToFileTime(cmsi.files[i].time_access, &accTime);
					UnixTimeToFileTime(cmsi.files[i].time_create, &creTime);
					UnixTimeToFileTime(cmsi.files[i].time_write, &modTime);
					SetFileTime(hTimestamp, &creTime, &accTime, &modTime);
					CloseHandle(hTimestamp);
				}
			}else{
				compressStatus.filename = L"Skipping...";
				for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
					tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
					//printf("%lld %d %lld %lld : %lld ", i, tmpBuffSize < cmsi.files[i].size, tmpBuffSize, cmsi.files[i].size,  tmpBuffSize2);
					decompressFunc(archive, rbuffer, tmpBuffSize2);
					for(int j=0;j<tmpBuffSize2;j++)
						checksum = (checksum + (unsigned char)rbuffer[j])%CHECKSUM_MOD;
					//fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);
					compressStatus.done_cur += tmpBuffSize2;
					compressStatus.done_all += tmpBuffSize2;
				}
			}
#else
			FILE *fout = NULL;
			if(onList)
				fout = _wfopen(cmsi.files[i].name, L"wb");

			if(!fout){
				compressStatus.filename = L"\3";
				isOpen = false;
			}else
				setvbuf(fout, wbuffer, _IOFBF, WRITE_BUFF_SIZE);		
/*#ifdef SFX
			MessageBox(0, compressStatus.filename.c_str(), L"", 0);
#endif*/
			for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
				tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
				//printf("%lld %d %lld %lld : %lld ", i, tmpBuffSize < cmsi.files[i].size, tmpBuffSize, cmsi.files[i].size,  tmpBuffSize2);
				decompressFunc(archive, rbuffer, tmpBuffSize2);
				for(int j=0;j<tmpBuffSize2;j++)
					checksum = (checksum + (unsigned char)rbuffer[j])%CHECKSUM_MOD;
				if(isOpen)
					fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);
				compressStatus.done_cur += tmpBuffSize2;
				compressStatus.done_all += tmpBuffSize2;
			}

			if(isOpen){
				fclose(fout);
				
				SetFileAttributes(cmsi.files[i].name, cmsi.files[i].attrib);
				hTimestamp = CreateFile(cmsi.files[i].name, FILE_WRITE_ATTRIBUTES, NULL, NULL, OPEN_EXISTING, cmsi.files[i].attrib, NULL);
				UnixTimeToFileTime(cmsi.files[i].time_access, &accTime);
				UnixTimeToFileTime(cmsi.files[i].time_create, &creTime);
				UnixTimeToFileTime(cmsi.files[i].time_write, &modTime);
				SetFileTime(hTimestamp, &creTime, &accTime, &modTime);
				CloseHandle(hTimestamp);
			}
#endif //_kgb2compressor
			//MessageBox::Show(String::Format("{0}", checksum));
			if(checksum != cmsi.checksums[i]){
				FreeLibrary(DLL);
				fclose(archive);
				DeleteFile(cmsi.files[i].name);
				return KGB_ERROR_BROKEN_ARCHIVE;
			}
		}
#ifndef SFX
		if(FreeLibrary(DLL) == 0)
			return GetLastError();
#endif		

	}else{
		fclose(archive);
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	
	fclose(archive);
	return 0;
}
#ifndef SFX
DWORD WINAPI testArchive(LPVOID lpParam){

	/*needs at least archive name and password*/
	compressInfo *_cmsi = (compressInfo*)lpParam;
	compressInfo cmsi = *_cmsi;

	wstring textBuffer; //paths can be longer than MAX_PATH - do not use fixed buffers
	wchar_t tempDirBuffer[MAX_PATH+2];
	wchar_t tempFileBuffer[MAX_PATH+2];

	char rbuffer[READ_BUFF_SIZE] = {0};
	char wbuffer[WRITE_BUFF_SIZE] = {0};
	HMODULE DLL;
	decompressDLL decompressFunc;
	setModeDLL setModeFunc;
	__int64 tmpBuffSize, tmpBuffSize2;
	unsigned __int64 checksum;
	
//MessageBox(0, L"1", L"", 0);

	{
		int headerError = readHeader(cmsi.archiveName, &cmsi);
		if(headerError != 0)
			return headerError;
	}
#ifdef KGB_HAVE_V3
	if(cmsi.version == 3)
		return kgb3Extract(cmsi, true);
#endif
	compressStatus.init(cmsi);

	FILE *archive = _wfopen(cmsi.archiveName.c_str(), L"rb");
	if(archive == NULL)
		return GetLastError();
#ifndef _WIN32
	{
		int nameError = kgbCheckNames(cmsi);
		if(nameError != 0){
			fclose(archive);
			return nameError;
		}
	}
#endif
	//MessageBox::Show(String::Format("{0}", cmsi.offset));
	_fseeki64(archive, cmsi.offset, SEEK_SET);

	/*fread(textBuffer, sizeof(*textBuffer), 4, archive);
	charBuffer = (char*)textBuffer;*/

	if(cmsi.version == 1/*charBuffer[0] == 'K' && charBuffer[1] == 'G' && charBuffer[2] == 'B' && charBuffer[3] == '_'*/){
		//old archive format

		/*readHeader(archive, &cmsi, 1);
		compressStatus.init(cmsi);*/

		//for(int i=0;i<cmsi.files.size();i++)
		//	printf("\n ->> %s: %lld\n", cmsi.files[i].name, cmsi.files[i].size);

		textBuffer = getHome() + L"paq6.dll";
		DLL = LoadLibraryW(textBuffer.c_str());

		if(DLL == NULL){
			fclose(archive);
			return GetLastError();
		}

		decompressFunc = (decompressDLL)GetProcAddress(DLL, "kgbdecompress");
		if(decompressFunc == NULL){
			fclose(archive);
			return GetLastError();
		}

		setModeFunc = (setModeDLL)GetProcAddress(DLL, "setMode");
		if(setModeFunc == NULL){
			fclose(archive);
			return GetLastError();
		}
		
		setModeFunc(cmsi.algoMode);

		//printf("%d\n", ftell(archive));
		//_fseeki64(archive, -1, SEEK_CUR);

		for(unsigned __int64 i=0;i<cmsi.files.size();i++){
			compressStatus.done_cur = 0;
			compressStatus.uncompressed_cur = cmsi.files[i].size;
			compressStatus.filename = cmsi.files[i].name;

			FILE *fout = _wfopen(cmsi.files[i].name, L"wb");
			setvbuf(fout, wbuffer, _IOFBF, WRITE_BUFF_SIZE);		

			for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
				tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
				//printf("%lld %d %lld %lld : %lld ", i, tmpBuffSize < cmsi.files[i].size, tmpBuffSize, cmsi.files[i].size,  tmpBuffSize2);
				decompressFunc(archive, rbuffer, tmpBuffSize2);
				fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);
				compressStatus.done_cur += tmpBuffSize2;
				compressStatus.done_all += tmpBuffSize2;
			}

			fclose(fout);
		}
		

		if(FreeLibrary(DLL) == 0)
			return GetLastError();

	}else if(cmsi.version == 2/*textBuffer[0] == L'K' && textBuffer[1] == L'G' && textBuffer[2] == L'B' && textBuffer[3] == (L'0'+ARCHIVE_VERSION)*/){
		//new format

		size_t tmpSize;
		HANDLE hTimestamp;
		FILETIME accTime;
		FILETIME modTime;
		FILETIME creTime;

		//readHeader(archive, &cmsi);

		/*for(int i=0;i<cmsi.files.size();i++){
			wprintf(L"  -> %s\n", cmsi.files[i].name);
		}*/

		//compressStatus.init(cmsi);

		textBuffer = getHome() + L"paq" + to_wstring((int)cmsi.algorithm) + L".dll";
		DLL = LoadLibraryW(textBuffer.c_str());
		if(DLL == NULL){
			fclose(archive);
			//wprintf(L"->> %s error: %d <<-\n", textBuffer, GetLastError());
			return GetLastError();
		}

		decompressFunc = (decompressDLL)GetProcAddress(DLL, "kgbdecompress");
		if(decompressFunc == NULL){
			fclose(archive);
			return GetLastError();
		}


		setModeFunc = (setModeDLL)GetProcAddress(DLL, "setMode");
		if(setModeFunc == NULL){
			fclose(archive);
			return GetLastError();
		}
	
		setModeFunc(cmsi.algoMode);

		{
			__int64 _curPos = _ftelli64(archive);
			_fseeki64(archive, 0LL, SEEK_END);
			compressStatus.compressed_all = (unsigned __int64)_ftelli64(archive);
			_fseeki64(archive, _curPos, SEEK_SET);
		}

		//decryption
		if(cmsi.encryption.enabled){
			compressStatus.filename = L"\2";
			//setvbuf(archive, NULL, _IONBF, NULL);

			//fread(&cmsi.encryption.checksum, sizeof(cmsi.encryption.checksum), 1, archive);

			unsigned __int64 checksum = 0;
			AES aes;
			aes.SetParameters(256);
			aes.StartDecryption(cmsi.encryption.pass);

			GetTempPath(MAX_PATH, tempDirBuffer);
			GetTempFileName(tempDirBuffer, L"", 0, tempFileBuffer);
			FILE *tmpFile = _wfopen(tempFileBuffer, L"w+bTD"); //T - tempfile, D - delete after close
			if(tmpFile == NULL)
				return GetLastError();

			while(!feof(archive)){
				tmpSize = fread(rbuffer, sizeof(*rbuffer), READ_BUFF_SIZE, archive);
				
				aes.Decrypt((unsigned char*)rbuffer, (unsigned char*)wbuffer, (tmpSize>>AES_BLOCK_SIZE_POWER), AES::BlockMode::ECB);//tmpSize always is dividable by AES_BLOCK_SIZE

				fwrite(wbuffer, sizeof(*wbuffer), tmpSize, tmpFile);
				
				//computing checksum
				for(unsigned __int64 j=0;j<tmpSize;j++)
					checksum = (checksum+(unsigned char)wbuffer[j])%CHECKSUM_MOD;

				compressStatus.encrypted = _ftelli64(archive);
			}

			//fclose(tmpFile);
			fclose(archive);
			archive = tmpFile;
			//printf("checksum: %llu %llu\n", checksum, cmsi.encryption.checksum);
			if(checksum != cmsi.encryption.checksum){
				fclose(archive);
				//printf("wrong password!\n");
				return KGB_ERROR_WRONG_PASSWORD;
			}
			_fseeki64(archive, 0LL, SEEK_SET);
			
		}

		//MessageBox(0, L"", L"", 0);

		/*int mkdirerr;
		if((mkdirerr=makeDirs(cmsi)) != NULL)
			return mkdirerr;*/

		for(unsigned __int64 i=0;i<cmsi.files.size();i++){
			compressStatus.done_cur = 0;
			compressStatus.uncompressed_cur = cmsi.files[i].size;
			compressStatus.filename = cmsi.files[i].name;

			checksum = 0;

			/*FILE *fout = _wfopen(cmsi.files[i].name, L"wb");
			if(!fout)
				compressStatus.filename = (wstring)L"Cannot create " + cmsi.files[i].name + L", skipping...";
			setvbuf(fout, wbuffer, _IOFBF, WRITE_BUFF_SIZE);		
*/
			for(tmpBuffSize = 0;tmpBuffSize < cmsi.files[i].size;tmpBuffSize += READ_BUFF_SIZE){
				tmpBuffSize2=(cmsi.files[i].size-tmpBuffSize > READ_BUFF_SIZE ? READ_BUFF_SIZE : cmsi.files[i].size-tmpBuffSize);
				//printf("%lld %d %lld %lld : %lld ", i, tmpBuffSize < cmsi.files[i].size, tmpBuffSize, cmsi.files[i].size,  tmpBuffSize2);
				decompressFunc(archive, rbuffer, tmpBuffSize2);
				for(int j=0;j<tmpBuffSize2;j++)
					checksum = (checksum + (unsigned char)rbuffer[j])%CHECKSUM_MOD;
				//fwrite(rbuffer, sizeof(*rbuffer), tmpBuffSize2, fout);
				compressStatus.done_cur += tmpBuffSize2;
				compressStatus.done_all += tmpBuffSize2;
			}

			/*fclose(fout);
			
			SetFileAttributes(cmsi.files[i].name, cmsi.files[i].attrib);
			hTimestamp = CreateFile(cmsi.files[i].name, FILE_WRITE_ATTRIBUTES, NULL, NULL, OPEN_EXISTING, cmsi.files[i].attrib, NULL);
			UnixTimeToFileTime(cmsi.files[i].time_access, &accTime);
			UnixTimeToFileTime(cmsi.files[i].time_create, &creTime);
			UnixTimeToFileTime(cmsi.files[i].time_write, &modTime);
			SetFileTime(hTimestamp, &creTime, &accTime, &modTime);
			CloseHandle(hTimestamp);*/

			//System::Windows::Forms::MessageBox::Show(System::String::Format("{0}", checksum));

			if(checksum != cmsi.checksums[i]){
				FreeLibrary(DLL);
				fclose(archive);
				return KGB_ERROR_BROKEN_ARCHIVE;
			}
		}

		if(FreeLibrary(DLL) == 0)
			return GetLastError();
		

	}else{
		fclose(archive);
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	
	fclose(archive);
	return 0;
}

#endif //SFX