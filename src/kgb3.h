#pragma once

// KGB3 = archive format version 3 (multithreaded, block based). Types, constants and small helpers.
// The engine is in kgb3.cpp, the on-disk format is specified in doc\FORMAT-v3.md.
// This file is included by compress.cpp BEFORE any C++ standard header may be affected (see the notes there)
// and has to be usable from plain native, C++/CLI and SFX stub translation units.

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#include <process.h>
#else
//Linux: the Win32 API subset the engine uses, implemented on POSIX (see linux/win32_shim.h)
#include "../linux/win32_shim.h"
#endif
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>
#include "common/kgb_block_api.h"
#include "common/kgb_zstd_mem.h"

#ifdef _WIN32
#pragma comment(lib, "bcrypt.lib")
#endif

//16-bit code unit of the UTF-16 strings of the on-disk formats (wchar_t is 4 bytes on Linux)
#ifdef _WIN32
typedef wchar_t kgb_u16;
#else
typedef char16_t kgb_u16;
#endif

//v3 is compiled into everything except the stubs of the legacy algorithms 0..6 and the ZIP stub
#if !defined(SFX) || defined(SFX_7) || defined(SFX_8) || defined(SFX_9)
#define KGB_HAVE_V3 1
#endif

#define KGB3_VERSION_MAGIC '3'
#define KGB3_HEADER_SIZE 192
#define KGB3_FORMAT_VERSION 1
#define KGB3_FLAG_ENCRYPTED 1u
#define KGB3_FLAG_COMPLETE 2u
#define KGB3_KDF_NONE 0
#define KGB3_KDF_PBKDF2_SHA256 1
#define KGB3_KDF_ITERATIONS 600000u
#define KGB3_BLOCK_INDEX_ENTRY 24
#define KGB3_TABLE_FIXED 32
#define KGB3_ENTRY_FIXED 60
#define KGB3_MIN_BLOCK_MIB 1
#define KGB3_MAX_BLOCK_MIB 256
#define KGB3_MAX_NAME_CHARS 32000
#define KGB3_UNIT_BLOCK 0xFFFFFFF0u		//block indexes must stay below this
#define KGB3_NONCE_KEYCHECK 0xFFFFFFFDu
#define KGB3_NONCE_INDEX 0xFFFFFFFEu
#define KGB3_NONCE_TABLE 0xFFFFFFFFu

//additional error codes (negative, besides the legacy KGB_ERROR_*)
#define KGB_ERROR_AUTH_FAILED -30		//AES-GCM tag mismatch: the archive was modified or damaged
#define KGB_ERROR_CHECKSUM -31			//checksum mismatch of a block / file / table
#define KGB_ERROR_NO_MEMORY -32
#define KGB_ERROR_CANCELLED -33
#define KGB_ERROR_BLOCK_DLL -34			//paq7.dll / paq8.dll / kgbzstd.dll missing or incompatible
#define KGB_ERROR_UNSUPPORTED -35		//archive written by a newer version / unsupported parameters
#define KGB_ERROR_BAD_PATH -36			//unsafe or invalid path inside the archive
#define KGB_ERROR_IO -37				//read/write error (details in kgbDetail())
#define KGB_ERROR_INCOMPLETE -38		//archive was not finished (interrupted compression)
#define KGB_ERROR_BAD_ARGS -39
#define KGB_ERROR_SFX_TOO_BIG -40	//a self extracting archive would exceed the 4 GiB limit of Windows programs

//last error text of the engine (set by the thread that detected the problem, read by the front ends)
inline std::wstring& kgbDetail(){ static std::wstring s; return s; }
//set to non-zero to cancel a running createArchive/extractArchive/testArchive of format v3
inline volatile LONG& kgbCancelFlag(){ static volatile LONG f = 0; return f; }

struct Kgb3Entry{
	std::wstring path;			//relative, backslash separated, UTF-16, no length limit
	uint32_t attrib;			//FILE_ATTRIBUTE_*
	uint64_t ctime, atime, mtime;	//FILETIME (100 ns since 1601-01-01 UTC)
	uint64_t size;
	uint64_t checksum;			//XXH64 of the file contents (0 for directories)
	uint64_t streamOffset;		//start of the file in the concatenated uncompressed stream
	bool isDir;
	Kgb3Entry(){ attrib = 0; ctime = atime = mtime = 0; size = 0; checksum = 0; streamOffset = 0; isDir = false; }
};

struct Kgb3Source{
	std::wstring fullPath;		//where to read it from
	Kgb3Entry e;				//e.path = name in the archive
};

struct Kgb3Block{
	uint64_t offset;			//of the stored block, relative to the start of the archive (the "KGB3" magic)
	uint32_t compLen;			//stored bytes (including the 16 byte GCM tag of encrypted archives)
	uint32_t rawLen;
	uint64_t hash;				//XXH64 of the uncompressed block
};

struct Kgb3Info{
	bool valid;
	bool tableLoaded;			//block index and file table were read (needs the password of an encrypted archive)
	uint64_t base;				//offset of the "KGB3" magic in the file (not 0 for SFX archives)
	uint16_t formatVersion;
	uint32_t flags;
	uint8_t algorithm, mode;
	uint32_t blockSize;
	uint64_t totalRaw, blockCount, entryCount;
	uint64_t indexOffset, indexStored, tableOffset, tableStored, dataOffset, dataSize;
	uint32_t kdfId, iterations;
	uint8_t salt[16];
	uint8_t noncePrefix[8];
	uint8_t keyCheck[32];
	uint8_t header[KGB3_HEADER_SIZE];
	uint8_t key[32];
	bool keyValid;
	std::vector<Kgb3Block> blocks;
	std::vector<Kgb3Entry> entries;
	uint64_t fileCount, dirCount;
	Kgb3Info(){ valid = false; tableLoaded = false; keyValid = false; base = 0; formatVersion = 0; flags = 0; algorithm = 0; mode = 0; blockSize = 0;
		totalRaw = blockCount = entryCount = indexOffset = indexStored = tableOffset = tableStored = dataOffset = dataSize = 0;
		kdfId = 0; iterations = 0; fileCount = dirCount = 0;
		memset(salt, 0, sizeof(salt)); memset(noncePrefix, 0, sizeof(noncePrefix)); memset(keyCheck, 0, sizeof(keyCheck));
		memset(header, 0, sizeof(header)); memset(key, 0, sizeof(key)); }
};

//---- little endian helpers ----
inline void kgb3Put16(std::vector<uint8_t>& v, uint16_t x){ v.push_back((uint8_t)x); v.push_back((uint8_t)(x >> 8)); }
inline void kgb3Put32(std::vector<uint8_t>& v, uint32_t x){ for(int i=0;i<4;i++) v.push_back((uint8_t)(x >> (8*i))); }
inline void kgb3Put64(std::vector<uint8_t>& v, uint64_t x){ for(int i=0;i<8;i++) v.push_back((uint8_t)(x >> (8*i))); }
inline void kgb3Set32(uint8_t* p, uint32_t x){ for(int i=0;i<4;i++) p[i] = (uint8_t)(x >> (8*i)); }
inline void kgb3Set64(uint8_t* p, uint64_t x){ for(int i=0;i<8;i++) p[i] = (uint8_t)(x >> (8*i)); }
inline uint16_t kgb3Get16(const uint8_t* p){ return (uint16_t)(p[0] | (p[1] << 8)); }
inline uint32_t kgb3Get32(const uint8_t* p){ return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
inline uint64_t kgb3Get64(const uint8_t* p){ return (uint64_t)kgb3Get32(p) | ((uint64_t)kgb3Get32(p+4) << 32); }

inline uint64_t kgb3FileTimeToU64(const FILETIME& ft){ return ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime; }
inline FILETIME kgb3U64ToFileTime(uint64_t t){ FILETIME ft; ft.dwLowDateTime = (DWORD)t; ft.dwHighDateTime = (DWORD)(t >> 32); return ft; }
