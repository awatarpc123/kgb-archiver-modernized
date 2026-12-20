#pragma once

// KGB3 engine: archive format version 3 (see doc\FORMAT-v3.md).
// Included by compress.cpp after compressInfo/compressStatus (and, for kgb2compressor, overwriteFile) are defined.
// Everything here is plain native code (no managed types, no <thread>/<mutex>: those cannot be used from C++/CLI),
// threads are Win32/CRT threads synchronised with a CRITICAL_SECTION and CONDITION_VARIABLEs.
// The Linux build compiles this same file: linux/win32_shim.h provides the few Win32 calls used here on top of POSIX,
// and the code that really differs (cryptography, UTF-16 conversion of the names, path rules) is under #ifdef _WIN32.

#ifdef KGB_HAVE_V3

#ifdef _MANAGED
#pragma managed(push, off)
#endif

#define XXH_INLINE_ALL
#include "../third_party/zstd/lib/common/xxhash.h"

#ifndef _WIN32
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

//---------------------------------------------------------------------------------------------------------------
// small helpers
//---------------------------------------------------------------------------------------------------------------

inline uint64_t kgb3Hash(const void *p, size_t n){ return (uint64_t)XXH64(p, n, 0); }

struct Kgb3Hasher{
	XXH64_state_t st;
	Kgb3Hasher(){ XXH64_reset(&st, 0); }
	void reset(){ XXH64_reset(&st, 0); }
	void update(const void *p, size_t n){ XXH64_update(&st, p, n); }
	uint64_t digest(){ return (uint64_t)XXH64_digest(&st); }
};

inline void kgb3Set16(uint8_t *p, uint16_t x){ p[0] = (uint8_t)x; p[1] = (uint8_t)(x >> 8); }

//absolute path with the \\?\ prefix (no MAX_PATH limit)
inline std::wstring kgb3Full(const std::wstring &p){
	if(p.compare(0, 4, L"\\\\?\\") == 0)
		return p;
	DWORD n = GetFullPathNameW(p.c_str(), 0, NULL, NULL);
	if(n == 0)
		return p;
	std::vector<wchar_t> b(n + 1);
	n = GetFullPathNameW(p.c_str(), n + 1, &b[0], NULL);
	return std::wstring(&b[0], n);
}

inline std::wstring kgb3Ext(const std::wstring &p){
#ifndef _WIN32
	return kgb3Full(p);	//no \\?\ prefix and no MAX_PATH on Linux
#else
	if(p.compare(0, 4, L"\\\\?\\") == 0)
		return p;
	std::wstring f = kgb3Full(p);
	if(f.compare(0, 2, L"\\\\") == 0)
		return L"\\\\?\\UNC\\" + f.substr(2);
	return L"\\\\?\\" + f;
#endif
}

inline std::string kgb3Utf8(const std::wstring &w){
	if(w.empty())
		return std::string();
	int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
	std::string s((size_t)n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, NULL, NULL);
	return s;
}

inline std::wstring kgb3Err(const wchar_t *what, DWORD code){
#ifdef _WIN32
	wchar_t tmp[64];
	wsprintfW(tmp, L" (Windows error %u)", (unsigned)code);
	return std::wstring(what) + tmp;
#else
	char buf[160];
	std::wstring text;
	kgbU8ToW(strerror_r((int)code, buf, sizeof(buf)), text);
	return std::wstring(what) + L" (" + text + L")";
#endif
}

inline bool kgb3WriteAll(HANDLE h, const void *buf, uint64_t n){
	const uint8_t *p = (const uint8_t*)buf;
	while(n){
		DWORD c = n > 0x10000000ULL ? 0x10000000UL : (DWORD)n;
		DWORD w = 0;
		if(!WriteFile(h, p, c, &w, NULL) || w == 0)
			return false;
		p += w;
		n -= w;
	}
	return true;
}

inline bool kgb3ReadAt(HANDLE h, uint64_t off, void *buf, size_t n){
	LARGE_INTEGER li;
	li.QuadPart = (LONGLONG)off;
	if(!SetFilePointerEx(h, li, NULL, FILE_BEGIN))
		return false;
	uint8_t *p = (uint8_t*)buf;
	while(n){
		DWORD c = n > 0x10000000UL ? 0x10000000UL : (DWORD)n;
		DWORD r = 0;
		if(!ReadFile(h, p, c, &r, NULL) || r == 0)
			return false;
		p += r;
		n -= r;
	}
	return true;
}

inline uint64_t kgb3FileSize(HANDLE h){
	LARGE_INTEGER li;
	if(!GetFileSizeEx(h, &li))
		return 0;
	return (uint64_t)li.QuadPart;
}

//creates the directory and all its parents (path with the \\?\ prefix)
inline bool kgb3EnsureDir(const std::wstring &ext){
	DWORD a = GetFileAttributesW(ext.c_str());
	if(a != INVALID_FILE_ATTRIBUTES)
		return (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
	size_t slash = ext.find_last_of(L'\\');
#ifdef _WIN32
	const size_t rootLen = 6;	//\\?\X:
#else
	const size_t rootLen = 0;	//the root directory
#endif
	if(slash != std::wstring::npos && slash > rootLen){
		if(!kgb3EnsureDir(ext.substr(0, slash)))
			return false;
	}
	if(CreateDirectoryW(ext.c_str(), NULL))
		return true;
	DWORD e = GetLastError();
	if(e == ERROR_ALREADY_EXISTS){
		a = GetFileAttributesW(ext.c_str());
		return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
	}
	return false;
}

//a path stored in an archive must be relative, made of valid components, and must not leave the destination directory
inline bool kgb3SafePath(const std::wstring &p){
	if(p.empty() || p.size() > KGB3_MAX_NAME_CHARS)
		return false;
	size_t start = 0;
	for(size_t i = 0; i <= p.size(); i++){
		if(i == p.size() || p[i] == L'\\'){
			size_t len = i - start;
			if(len == 0)
				return false;
			if(len == 1 && p[start] == L'.')
				return false;
			if(len == 2 && p[start] == L'.' && p[start+1] == L'.')
				return false;
			start = i + 1;
		}else{
			wchar_t c = p[i];
#ifndef _WIN32
			if(c >= 0xD800 && c <= 0xDFFF)	//a lone UTF-16 surrogate cannot be written as a UTF-8 file name
				return false;
#endif
			if(c < 32 || c == L'/' || c == L':' || c == L'*' || c == L'?' || c == L'"' || c == L'<' || c == L'>' || c == L'|')
				return false;
		}
	}
	return true;
}

//---------------------------------------------------------------------------------------------------------------
// block API of the algorithm (DLL, or compiled in for the SFX stubs)
//---------------------------------------------------------------------------------------------------------------

#if defined(SFX_8) || defined(SFX_9)
extern "C" {
int    __cdecl kgbBlockVersion(void);
size_t __cdecl kgbBlockBound(int mode, size_t inLen);
unsigned long long __cdecl kgbBlockMemory(int mode);
int    __cdecl kgbBlockCompress(int mode, const void* in, size_t inLen, void* out, size_t outCap, size_t* outLen);
int    __cdecl kgbBlockDecompress(int mode, const void* in, size_t inLen, void* out, size_t outLen);
}
#endif

struct Kgb3Api{
	HMODULE dll;
	kgbBlockBound_t bound;
	kgbBlockMemory_t memory;
	kgbBlockCompress_t compress;
	kgbBlockDecompress_t decompress;
	Kgb3Api(){ dll = NULL; bound = NULL; memory = NULL; compress = NULL; decompress = NULL; }
	~Kgb3Api(){ unload(); }
	void unload(){ if(dll){ FreeLibrary(dll); dll = NULL; } }

	bool load(int algo){
#ifdef SFX
	#if defined(SFX_7)
		const int own = 7;
	#elif defined(SFX_8)
		const int own = 8;
	#else
		const int own = 9;
	#endif
		if(algo != own){
			kgbDetail() = L"this self extracting archive does not contain the code of the algorithm of the archive";
			return false;
		}
		bound = &kgbBlockBound;
		memory = &kgbBlockMemory;
		compress = &kgbBlockCompress;
		decompress = &kgbBlockDecompress;
		return true;
#else
		const wchar_t *name = (algo == 7 ? L"paq7.dll" : (algo == 8 ? L"paq8.dll" : (algo == 9 ? L"kgbzstd.dll" : NULL)));
		if(name == NULL){
			kgbDetail() = L"unsupported algorithm";
			return false;
		}
		dll = LoadLibraryW((getHome() + name).c_str());
		if(dll == NULL){
			kgbDetail() = kgb3Err((std::wstring(L"cannot load ") + name).c_str(), GetLastError());
			return false;
		}
		kgbBlockVersion_t ver = (kgbBlockVersion_t)GetProcAddress(dll, "kgbBlockVersion");
		bound = (kgbBlockBound_t)GetProcAddress(dll, "kgbBlockBound");
		memory = (kgbBlockMemory_t)GetProcAddress(dll, "kgbBlockMemory");
		compress = (kgbBlockCompress_t)GetProcAddress(dll, "kgbBlockCompress");
		decompress = (kgbBlockDecompress_t)GetProcAddress(dll, "kgbBlockDecompress");
		if(!ver || !bound || !memory || !compress || !decompress || ver() != KGB_BLOCK_API_VERSION){
			kgbDetail() = std::wstring(name) + L" does not provide the expected block API";
			unload();
			return false;
		}
		return true;
#endif
	}
};

//---------------------------------------------------------------------------------------------------------------
// cryptography (Windows CNG): PBKDF2-HMAC-SHA256 and AES-256-GCM
//---------------------------------------------------------------------------------------------------------------

#ifdef _WIN32
#define KGB3_STATUS_AUTH_TAG_MISMATCH ((NTSTATUS)0xC000A002L)

inline bool kgb3Random(uint8_t *p, ULONG n){
	return BCryptGenRandom(NULL, p, n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
}

inline bool kgb3DeriveKey(const std::wstring &pw, const uint8_t *salt, uint32_t iterations, uint8_t *key){
	std::string utf8 = kgb3Utf8(pw);
	BCRYPT_ALG_HANDLE h = NULL;
	if(BCryptOpenAlgorithmProvider(&h, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
		return false;
	static const uint8_t none = 0;
	NTSTATUS st = BCryptDeriveKeyPBKDF2(h, utf8.empty() ? (PUCHAR)&none : (PUCHAR)&utf8[0], (ULONG)utf8.size(), (PUCHAR)salt, 16, (ULONGLONG)iterations, key, 32, 0);
	BCryptCloseAlgorithmProvider(h, 0);
	if(!utf8.empty())
		SecureZeroMemory(&utf8[0], utf8.size());
	return st >= 0;
}

struct Kgb3Gcm{
	BCRYPT_ALG_HANDLE alg;
	BCRYPT_KEY_HANDLE key;
	Kgb3Gcm(){ alg = NULL; key = NULL; }
	~Kgb3Gcm(){ close(); }
	bool init(const uint8_t *k){
		if(BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, NULL, 0) < 0)
			return false;
		if(BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM, sizeof(BCRYPT_CHAIN_MODE_GCM), 0) < 0)
			return false;
		return BCryptGenerateSymmetricKey(alg, &key, NULL, 0, (PUCHAR)k, 32, 0) >= 0;
	}
	void close(){
		if(key){ BCryptDestroyKey(key); key = NULL; }
		if(alg){ BCryptCloseAlgorithmProvider(alg, 0); alg = NULL; }
	}
	//0 = ok, 1 = authentication failed (decrypt), 2 = other failure. in/out may be the same buffer.
	int crypt(bool enc, const uint8_t *nonce, const uint8_t *aad, ULONG aadLen, const uint8_t *in, ULONG n, uint8_t *out, uint8_t *tag){
		BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO ai;
		BCRYPT_INIT_AUTH_MODE_INFO(ai);
		ai.pbNonce = (PUCHAR)nonce;
		ai.cbNonce = 12;
		ai.pbAuthData = (PUCHAR)aad;
		ai.cbAuthData = aadLen;
		ai.pbTag = tag;
		ai.cbTag = 16;
		static const uint8_t dummy[1] = {0};
		if(n == 0){ in = dummy; out = (uint8_t*)dummy; }
		ULONG got = 0;
		NTSTATUS st = enc ? BCryptEncrypt(key, (PUCHAR)in, n, &ai, NULL, 0, out, n, &got, 0)
		                  : BCryptDecrypt(key, (PUCHAR)in, n, &ai, NULL, 0, out, n, &got, 0);
		if(st >= 0)
			return 0;
		return st == KGB3_STATUS_AUTH_TAG_MISMATCH ? 1 : 2;
	}
};

#else //!_WIN32: OpenSSL (libcrypto) instead of Windows CNG; the same algorithms, so the archives are identical

inline bool kgb3Random(uint8_t *p, ULONG n){
	return RAND_bytes(p, (int)n) == 1;
}

inline bool kgb3DeriveKey(const std::wstring &pw, const uint8_t *salt, uint32_t iterations, uint8_t *key){
	std::string utf8 = kgb3Utf8(pw);
	static const char none = 0;
	int ok = PKCS5_PBKDF2_HMAC(utf8.empty() ? &none : utf8.data(), (int)utf8.size(), salt, 16, (int)iterations, EVP_sha256(), 32, key);
	if(!utf8.empty())
		SecureZeroMemory(&utf8[0], utf8.size());
	return ok == 1;
}

struct Kgb3Gcm{
	EVP_CIPHER_CTX *ctx;
	uint8_t key[32];
	Kgb3Gcm(){ ctx = NULL; memset(key, 0, sizeof(key)); }
	~Kgb3Gcm(){ close(); }
	bool init(const uint8_t *k){
		memcpy(key, k, 32);
		ctx = EVP_CIPHER_CTX_new();
		return ctx != NULL;
	}
	void close(){
		if(ctx){ EVP_CIPHER_CTX_free(ctx); ctx = NULL; }
		SecureZeroMemory(key, sizeof(key));
	}
	//0 = ok, 1 = authentication failed (decrypt), 2 = other failure. in/out may be the same buffer.
	int crypt(bool enc, const uint8_t *nonce, const uint8_t *aad, ULONG aadLen, const uint8_t *in, ULONG n, uint8_t *out, uint8_t *tag){
		int len = 0;
		uint8_t fin[16];	//GCM produces no output in the final step
		if(EVP_CipherInit_ex(ctx, EVP_aes_256_gcm(), NULL, NULL, NULL, enc ? 1 : 0) != 1) return 2;
		if(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, 12, NULL) != 1) return 2;
		if(EVP_CipherInit_ex(ctx, NULL, NULL, key, nonce, enc ? 1 : 0) != 1) return 2;
		if(aadLen && EVP_CipherUpdate(ctx, NULL, &len, aad, (int)aadLen) != 1) return 2;
		if(n){
			if(EVP_CipherUpdate(ctx, out, &len, in, (int)n) != 1 || (ULONG)len != n) return 2;
		}
		if(enc){
			if(EVP_CipherFinal_ex(ctx, fin, &len) != 1) return 2;
			if(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, 16, tag) != 1) return 2;
			return 0;
		}
		if(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, tag) != 1) return 2;
		return EVP_CipherFinal_ex(ctx, fin, &len) == 1 ? 0 : 1;
	}
};
#endif

inline void kgb3Nonce(const uint8_t *prefix, uint32_t idx, uint8_t *nonce12){
	memcpy(nonce12, prefix, 8);
	kgb3Set32(nonce12 + 8, idx);
}

//additional authenticated data: magic, format version, algorithm, mode, block size, unit type, raw length
inline ULONG kgb3Aad(const uint8_t *hdr, char unit, uint32_t rawLen, uint8_t *aad){
	memcpy(aad, hdr, 10);
	aad[10] = hdr[16];
	aad[11] = hdr[17];
	memcpy(aad + 12, hdr + 20, 4);
	aad[16] = (uint8_t)unit;
	kgb3Set32(aad + 17, rawLen);
	return 21;
}

static const uint8_t kgb3KeyCheckPlain[16] = {'K','G','B','3','-','K','E','Y','C','H','E','C','K','-','0','1'};

//header bytes -> 32 bytes key check (16 bytes ciphertext + 16 bytes tag)
inline bool kgb3MakeKeyCheck(Kgb3Info &v){
	Kgb3Gcm g;
	if(!g.init(v.key))
		return false;
	uint8_t nonce[12], aad[24];
	kgb3Nonce(v.noncePrefix, KGB3_NONCE_KEYCHECK, nonce);
	ULONG al = kgb3Aad(v.header, 'K', 16, aad);
	return g.crypt(true, nonce, aad, al, kgb3KeyCheckPlain, 16, v.keyCheck, v.keyCheck + 16) == 0;
}

//derives the key from the password and checks it against the key check of the header. 0 or KGB_ERROR_WRONG_PASSWORD
inline int kgb3PrepareKey(Kgb3Info &v, const std::wstring &password){
	if(v.keyValid)
		return 0;
	if(password.empty()){
		kgbDetail() = L"the archive is encrypted, a password is required";
		return KGB_ERROR_WRONG_PASSWORD;
	}
	uint8_t key[32];
	if(!kgb3DeriveKey(password, v.salt, v.iterations, key)){
		kgbDetail() = L"key derivation failed";
		return KGB_ERROR_IO;
	}
	Kgb3Gcm g;
	if(!g.init(key)){
		kgbDetail() = L"cannot initialise AES-GCM";
		return KGB_ERROR_IO;
	}
	uint8_t nonce[12], aad[24], plain[16];
	kgb3Nonce(v.noncePrefix, KGB3_NONCE_KEYCHECK, nonce);
	ULONG al = kgb3Aad(v.header, 'K', 16, aad);
	uint8_t tag[16];
	memcpy(tag, v.keyCheck + 16, 16);
	if(g.crypt(false, nonce, aad, al, v.keyCheck, 16, plain, tag) != 0 || memcmp(plain, kgb3KeyCheckPlain, 16) != 0){
		kgbDetail() = L"wrong password";
		return KGB_ERROR_WRONG_PASSWORD;
	}
	memcpy(v.key, key, 32);
	v.keyValid = true;
	SecureZeroMemory(key, sizeof(key));
	return 0;
}

//---------------------------------------------------------------------------------------------------------------
// header, block index and file table
//---------------------------------------------------------------------------------------------------------------

inline void kgb3BuildHeader(Kgb3Info &v){
	uint8_t *h = v.header;
	memset(h, 0, KGB3_HEADER_SIZE);
	const uint8_t magic[8] = {'K', 0, 'G', 0, 'B', 0, (uint8_t)KGB3_VERSION_MAGIC, 0};
	memcpy(h, magic, 8);
	kgb3Set16(h + 8, KGB3_FORMAT_VERSION);
	kgb3Set16(h + 10, KGB3_HEADER_SIZE);
	kgb3Set32(h + 12, v.flags);
	h[16] = v.algorithm;
	h[17] = v.mode;
	kgb3Set32(h + 20, v.blockSize);
	kgb3Set64(h + 24, v.totalRaw);
	kgb3Set64(h + 32, v.blockCount);
	kgb3Set64(h + 40, v.entryCount);
	kgb3Set64(h + 48, v.indexOffset);
	kgb3Set64(h + 56, v.indexStored);
	kgb3Set64(h + 64, v.tableOffset);
	kgb3Set64(h + 72, v.tableStored);
	kgb3Set64(h + 80, v.dataOffset);
	kgb3Set64(h + 88, v.dataSize);
	kgb3Set32(h + 96, v.kdfId);
	kgb3Set32(h + 100, v.iterations);
	memcpy(h + 104, v.salt, 16);
	memcpy(h + 120, v.noncePrefix, 8);
	memcpy(h + 128, v.keyCheck, 32);
	kgb3Set64(h + 184, kgb3Hash(h, 184));
}

//validates and parses a header; returns 0 or a KGB_ERROR_*
inline int kgb3ParseHeader(const uint8_t *h, Kgb3Info &v, uint64_t base, uint64_t fileSize){
	static const uint8_t magic[8] = {'K', 0, 'G', 0, 'B', 0, (uint8_t)KGB3_VERSION_MAGIC, 0};
	if(memcmp(h, magic, 8) != 0)
		return KGB_ERROR_BROKEN_ARCHIVE;
	if(kgb3Get64(h + 184) != kgb3Hash(h, 184)){
		kgbDetail() = L"the archive header is damaged (checksum mismatch)";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	if(kgb3Get16(h + 8) == 0 || kgb3Get16(h + 8) > KGB3_FORMAT_VERSION || kgb3Get16(h + 10) != KGB3_HEADER_SIZE){
		kgbDetail() = L"the archive was created by a newer version of the program";
		return KGB_ERROR_UNSUPPORTED;
	}
	Kgb3Info t;
	memcpy(t.header, h, KGB3_HEADER_SIZE);
	t.base = base;
	t.formatVersion = kgb3Get16(h + 8);
	t.flags = kgb3Get32(h + 12);
	t.algorithm = h[16];
	t.mode = h[17];
	t.blockSize = kgb3Get32(h + 20);
	t.totalRaw = kgb3Get64(h + 24);
	t.blockCount = kgb3Get64(h + 32);
	t.entryCount = kgb3Get64(h + 40);
	t.indexOffset = kgb3Get64(h + 48);
	t.indexStored = kgb3Get64(h + 56);
	t.tableOffset = kgb3Get64(h + 64);
	t.tableStored = kgb3Get64(h + 72);
	t.dataOffset = kgb3Get64(h + 80);
	t.dataSize = kgb3Get64(h + 88);
	t.kdfId = kgb3Get32(h + 96);
	t.iterations = kgb3Get32(h + 100);
	memcpy(t.salt, h + 104, 16);
	memcpy(t.noncePrefix, h + 120, 8);
	memcpy(t.keyCheck, h + 128, 32);
	if((t.flags & ~(KGB3_FLAG_ENCRYPTED | KGB3_FLAG_COMPLETE)) != 0 || t.algorithm < 7 || t.algorithm > 9 || t.mode > 9){
		kgbDetail() = L"unsupported archive parameters";
		return KGB_ERROR_UNSUPPORTED;
	}
	if(!(t.flags & KGB3_FLAG_COMPLETE)){
		kgbDetail() = L"the archive is incomplete (compression was interrupted)";
		return KGB_ERROR_INCOMPLETE;
	}
	if(t.blockSize < 4096 || t.blockSize > ((uint32_t)KGB3_MAX_BLOCK_MIB << 20)){
		kgbDetail() = L"invalid block size in the archive header";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	if((t.flags & KGB3_FLAG_ENCRYPTED) && (t.kdfId != KGB3_KDF_PBKDF2_SHA256 || t.iterations < 1000 || t.iterations > 100000000u)){
		kgbDetail() = L"unsupported key derivation parameters";
		return KGB_ERROR_UNSUPPORTED;
	}
	uint64_t room = fileSize > base ? fileSize - base : 0;
	if(t.indexOffset > room || t.indexStored > room - t.indexOffset || t.tableOffset > room || t.tableStored > room - t.tableOffset ||
	   t.dataOffset > room || t.dataSize > room - t.dataOffset || t.dataOffset < KGB3_HEADER_SIZE ||
	   t.blockCount > 0xFFFFFFF0ULL || t.tableStored < KGB3_TABLE_FIXED || t.tableStored > 0x7FFFFFFFULL){
		kgbDetail() = L"the archive is truncated or its header is damaged";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	t.valid = true;
	v = t;
	return 0;
}

//wraps raw bytes of the index / table into the stored form (GCM unit or raw + XXH64)
inline bool kgb3Seal(const Kgb3Info &v, char unit, uint32_t nonceIdx, const std::vector<uint8_t> &raw, std::vector<uint8_t> &stored){
	if(v.flags & KGB3_FLAG_ENCRYPTED){
		Kgb3Gcm g;
		if(!g.init(v.key))
			return false;
		uint8_t nonce[12], aad[24];
		kgb3Nonce(v.noncePrefix, nonceIdx, nonce);
		ULONG al = kgb3Aad(v.header, unit, (uint32_t)raw.size(), aad);
		stored.assign(raw.size() + 16, 0);
		return g.crypt(true, nonce, aad, al, raw.empty() ? NULL : &raw[0], (ULONG)raw.size(), &stored[0], &stored[raw.size()]) == 0;
	}
	stored = raw;
	kgb3Put64(stored, kgb3Hash(raw.empty() ? (const void*)"" : &raw[0], raw.size()));
	return true;
}

inline int kgb3Unseal(const Kgb3Info &v, char unit, uint32_t nonceIdx, std::vector<uint8_t> &stored, std::vector<uint8_t> &raw){
	if(v.flags & KGB3_FLAG_ENCRYPTED){
		if(stored.size() < 16)
			return KGB_ERROR_BROKEN_ARCHIVE;
		Kgb3Gcm g;
		if(!g.init(v.key))
			return KGB_ERROR_IO;
		size_t n = stored.size() - 16;
		uint8_t nonce[12], aad[24];
		kgb3Nonce(v.noncePrefix, nonceIdx, nonce);
		ULONG al = kgb3Aad(v.header, unit, (uint32_t)n, aad);
		raw.assign(n, 0);
		int rc = g.crypt(false, nonce, aad, al, &stored[0], (ULONG)n, n ? &raw[0] : NULL, &stored[n]);
		if(rc == 1) return KGB_ERROR_AUTH_FAILED;
		return rc == 0 ? 0 : KGB_ERROR_IO;
	}
	if(stored.size() < 8)
		return KGB_ERROR_BROKEN_ARCHIVE;
	size_t n = stored.size() - 8;
	if(kgb3Hash(n ? (const void*)&stored[0] : (const void*)"", n) != kgb3Get64(&stored[n]))
		return KGB_ERROR_CHECKSUM;
	raw.assign(stored.begin(), stored.begin() + n);
	return 0;
}

inline void kgb3EncodeIndex(const Kgb3Info &v, std::vector<uint8_t> &raw){
	raw.clear();
	raw.reserve(v.blocks.size() * KGB3_BLOCK_INDEX_ENTRY);
	for(size_t i = 0; i < v.blocks.size(); i++){
		kgb3Put64(raw, v.blocks[i].offset);
		kgb3Put32(raw, v.blocks[i].compLen);
		kgb3Put32(raw, v.blocks[i].rawLen);
		kgb3Put64(raw, v.blocks[i].hash);
	}
}

//names in the file table are UTF-16LE (a wchar_t string is UTF-16 on Windows and UTF-32 on Linux)
inline std::vector<uint16_t> kgb3ToU16(const std::wstring &s){
	std::vector<uint16_t> v;
	v.reserve(s.size());
	for(size_t i = 0; i < s.size(); i++){
#ifdef _WIN32
		v.push_back((uint16_t)s[i]);
#else
		uint32_t c = (uint32_t)s[i];
		if(c >= 0x10000){
			c -= 0x10000;
			v.push_back((uint16_t)(0xD800 + (c >> 10)));
			v.push_back((uint16_t)(0xDC00 + (c & 0x3FF)));
		}else
			v.push_back((uint16_t)c);
#endif
	}
	return v;
}

inline std::wstring kgb3FromU16(const uint8_t *p, size_t n){
	std::wstring w;
	w.reserve(n);
	for(size_t j = 0; j < n; j++){
		uint32_t c = kgb3Get16(p + j * 2);
#ifndef _WIN32
		if(c >= 0xD800 && c <= 0xDBFF && j + 1 < n){
			uint32_t d = kgb3Get16(p + (j + 1) * 2);
			if(d >= 0xDC00 && d <= 0xDFFF){
				c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
				j++;
			}
		}
#endif
		w.push_back((wchar_t)c);
	}
	return w;
}

inline void kgb3EncodeTable(const Kgb3Info &v, std::vector<uint8_t> &raw){
	raw.clear();
	kgb3Put32(raw, 1);	//table format
	kgb3Put32(raw, 0);
	kgb3Put64(raw, v.entries.size());
	kgb3Put64(raw, v.blockCount);
	kgb3Put64(raw, v.totalRaw);
	for(size_t i = 0; i < v.entries.size(); i++){
		const Kgb3Entry &e = v.entries[i];
		std::vector<uint16_t> name = kgb3ToU16(e.path);
		kgb3Put32(raw, (uint32_t)(KGB3_ENTRY_FIXED + name.size() * 2));
		raw.push_back(e.isDir ? 1 : 0);
		raw.push_back(0);
		kgb3Put16(raw, (uint16_t)name.size());
		kgb3Put32(raw, e.attrib);
		kgb3Put64(raw, e.ctime);
		kgb3Put64(raw, e.atime);
		kgb3Put64(raw, e.mtime);
		kgb3Put64(raw, e.size);
		kgb3Put64(raw, e.checksum);
		kgb3Put64(raw, e.streamOffset);
		for(size_t j = 0; j < name.size(); j++)
			kgb3Put16(raw, name[j]);
	}
}

inline int kgb3DecodeIndex(Kgb3Info &v, const std::vector<uint8_t> &raw){
	if(raw.size() != v.blockCount * KGB3_BLOCK_INDEX_ENTRY){
		kgbDetail() = L"the block index has a wrong size";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	v.blocks.clear();
	v.blocks.reserve((size_t)v.blockCount);
	uint64_t total = 0, prevEnd = v.dataOffset;
	for(uint64_t i = 0; i < v.blockCount; i++){
		const uint8_t *p = &raw[(size_t)i * KGB3_BLOCK_INDEX_ENTRY];
		Kgb3Block b;
		b.offset = kgb3Get64(p);
		b.compLen = kgb3Get32(p + 8);
		b.rawLen = kgb3Get32(p + 12);
		b.hash = kgb3Get64(p + 16);
		bool last = (i + 1 == v.blockCount);
		if(b.rawLen == 0 || b.rawLen > v.blockSize || (!last && b.rawLen != v.blockSize) || b.offset < prevEnd ||
		   b.offset > v.dataOffset + v.dataSize || b.compLen > v.dataOffset + v.dataSize - b.offset){
			kgbDetail() = L"the block index is inconsistent";
			return KGB_ERROR_BROKEN_ARCHIVE;
		}
		prevEnd = b.offset + b.compLen;
		total += b.rawLen;
		v.blocks.push_back(b);
	}
	if(total != v.totalRaw){
		kgbDetail() = L"the block index does not match the archive header";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	return 0;
}

inline int kgb3DecodeTable(Kgb3Info &v, const std::vector<uint8_t> &raw){
	if(raw.size() < KGB3_TABLE_FIXED || kgb3Get32(&raw[0]) != 1){
		kgbDetail() = L"unsupported file table";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	uint64_t count = kgb3Get64(&raw[8]);
	if(count != v.entryCount || kgb3Get64(&raw[16]) != v.blockCount || kgb3Get64(&raw[24]) != v.totalRaw){
		kgbDetail() = L"the file table does not match the archive header";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	v.entries.clear();
	v.fileCount = v.dirCount = 0;
	size_t pos = KGB3_TABLE_FIXED;
	uint64_t prevEnd = 0;
	for(uint64_t i = 0; i < count; i++){
		if(raw.size() - pos < KGB3_ENTRY_FIXED){
			kgbDetail() = L"the file table is truncated";
			return KGB_ERROR_BROKEN_ARCHIVE;
		}
		const uint8_t *p = &raw[pos];
		uint32_t esize = kgb3Get32(p);
		uint16_t nlen = kgb3Get16(p + 6);
		if(esize < KGB3_ENTRY_FIXED + (size_t)nlen * 2 || esize > raw.size() - pos){
			kgbDetail() = L"the file table is damaged";
			return KGB_ERROR_BROKEN_ARCHIVE;
		}
		Kgb3Entry e;
		e.isDir = (p[4] == 1);
		if(p[4] > 1){
			kgbDetail() = L"unsupported entry type in the file table";
			return KGB_ERROR_UNSUPPORTED;
		}
		e.attrib = kgb3Get32(p + 8);
		e.ctime = kgb3Get64(p + 12);
		e.atime = kgb3Get64(p + 20);
		e.mtime = kgb3Get64(p + 28);
		e.size = kgb3Get64(p + 36);
		e.checksum = kgb3Get64(p + 44);
		e.streamOffset = kgb3Get64(p + 52);
		e.path = kgb3FromU16(p + KGB3_ENTRY_FIXED, nlen);
		if(!kgb3SafePath(e.path)){
			kgbDetail() = L"the archive contains an invalid or unsafe path: " + e.path;
			return KGB_ERROR_BAD_PATH;
		}
		if(e.isDir){
			v.dirCount++;
		}else{
			if(e.streamOffset < prevEnd || e.size > v.totalRaw || e.streamOffset > v.totalRaw - e.size){
				kgbDetail() = L"the file table is inconsistent: " + e.path;
				return KGB_ERROR_BROKEN_ARCHIVE;
			}
			prevEnd = e.streamOffset + e.size;
			v.fileCount++;
		}
		v.entries.push_back(e);
		pos += esize;
	}
	return 0;
}

//copies the file entries to the legacy list the GUI code shows (names are cut to 259 characters there)
inline void kgb3MirrorFiles(compressInfo &ci){
	ci.files.clear();
	ci.checksums.clear();
	for(size_t i = 0; i < ci.v3.entries.size(); i++){
		const Kgb3Entry &e = ci.v3.entries[i];
		if(e.isDir)
			continue;
		_wfinddatai64_t f;
		memset(&f, 0, sizeof(f));
		f.attrib = e.attrib;
		f.size = (__int64)e.size;
		f.time_create = (__time64_t)((e.ctime - 116444736000000000ULL) / 10000000ULL);
		f.time_access = (__time64_t)((e.atime - 116444736000000000ULL) / 10000000ULL);
		f.time_write = (__time64_t)((e.mtime - 116444736000000000ULL) / 10000000ULL);
		size_t n = e.path.size() < 259 ? e.path.size() : 259;
		for(size_t j = 0; j < n; j++)
			f.name[j] = e.path[j];
		ci.files.push_back(f);
		ci.checksums.push_back(e.checksum);
	}
}

//reads (and decrypts) the block index and the file table of ci.v3; needs ci.encryption.passwordW for encrypted archives
inline int kgb3LoadTables(compressInfo &ci){
	Kgb3Info &v = ci.v3;
	if(v.tableLoaded)
		return 0;
	if(!v.valid)
		return KGB_ERROR_BROKEN_ARCHIVE;
	int rc;
	if(v.flags & KGB3_FLAG_ENCRYPTED){
		if((rc = kgb3PrepareKey(v, ci.encryption.passwordW)) != 0)
			return rc;
	}
	HANDLE h = CreateFileW(kgb3Ext(ci.archiveName).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if(h == INVALID_HANDLE_VALUE){
		kgbDetail() = kgb3Err(L"cannot open the archive", GetLastError());
		return KGB_ERROR_IO;
	}
	std::vector<uint8_t> stored, raw;
	uint64_t ovh = (v.flags & KGB3_FLAG_ENCRYPTED) ? 16 : 8;
	if(v.indexStored != v.blockCount * KGB3_BLOCK_INDEX_ENTRY + ovh){
		CloseHandle(h);
		kgbDetail() = L"the block index has a wrong size";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	stored.resize((size_t)v.indexStored);
	if(!kgb3ReadAt(h, v.base + v.indexOffset, &stored[0], stored.size())){
		CloseHandle(h);
		kgbDetail() = L"cannot read the block index (archive truncated?)";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	if((rc = kgb3Unseal(v, 'I', KGB3_NONCE_INDEX, stored, raw)) != 0){
		CloseHandle(h);
		kgbDetail() = (rc == KGB_ERROR_AUTH_FAILED) ? L"authentication of the block index failed: the archive was modified or damaged" : L"the block index is damaged (checksum mismatch)";
		return rc;
	}
	if((rc = kgb3DecodeIndex(v, raw)) != 0){
		CloseHandle(h);
		return rc;
	}
	stored.resize((size_t)v.tableStored);
	if(!kgb3ReadAt(h, v.base + v.tableOffset, &stored[0], stored.size())){
		CloseHandle(h);
		kgbDetail() = L"cannot read the file table (archive truncated?)";
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	CloseHandle(h);
	if((rc = kgb3Unseal(v, 'T', KGB3_NONCE_TABLE, stored, raw)) != 0){
		kgbDetail() = (rc == KGB_ERROR_AUTH_FAILED) ? L"authentication of the file table failed: the archive was modified or damaged" : L"the file table is damaged (checksum mismatch)";
		return rc;
	}
	if((rc = kgb3DecodeTable(v, raw)) != 0)
		return rc;
	v.tableLoaded = true;
	kgb3MirrorFiles(ci);
	return 0;
}

//reads and validates the header at 'base'; loads the tables of unencrypted archives. Returns 0 or KGB_ERROR_*
inline int kgb3OpenInfo(const std::wstring &filename, uint64_t base, compressInfo *ci, bool *notV3){
	if(notV3)
		*notV3 = false;
	HANDLE h = CreateFileW(kgb3Ext(filename).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if(h == INVALID_HANDLE_VALUE)
		return KGB_ERROR_IO;
	uint8_t hdr[KGB3_HEADER_SIZE];
	uint64_t fsize = kgb3FileSize(h);
	bool ok = kgb3ReadAt(h, base, hdr, sizeof(hdr));
	CloseHandle(h);
	if(!ok){
		if(notV3) *notV3 = true;
		return KGB_ERROR_BROKEN_ARCHIVE;
	}
	Kgb3Info v;
	int rc = kgb3ParseHeader(hdr, v, base, fsize);
	if(rc != 0){
		if(notV3 && rc == KGB_ERROR_BROKEN_ARCHIVE && memcmp(hdr, "K\0G\0B\0" "3\0", 8) != 0)
			*notV3 = true;
		return rc;
	}
	ci->v3 = v;
	ci->version = 3;
	ci->archiveName = filename;
	ci->algorithm = (char)v.algorithm;
	ci->algoMode = (char)v.mode;
	ci->encryption.enabled = (v.flags & KGB3_FLAG_ENCRYPTED) != 0;
	ci->offset = (__int64)(base + KGB3_HEADER_SIZE);
	ci->files.clear();
	ci->checksums.clear();
	if(!ci->encryption.enabled){
		rc = kgb3LoadTables(*ci);
		if(rc != 0)
			return rc;
	}
	return 0;
}

//---------------------------------------------------------------------------------------------------------------
// building the list of sources
//---------------------------------------------------------------------------------------------------------------

inline void kgb3FillSource(Kgb3Source &s, const WIN32_FIND_DATAW &fd){
	s.e.attrib = fd.dwFileAttributes;
	s.e.ctime = kgb3FileTimeToU64(fd.ftCreationTime);
	s.e.atime = kgb3FileTimeToU64(fd.ftLastAccessTime);
	s.e.mtime = kgb3FileTimeToU64(fd.ftLastWriteTime);
	s.e.size = ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
	s.e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	if(s.e.isDir)
		s.e.size = 0;
}

//adds a file or a directory (recursively, with empty directories) to ci.sources; the name in the archive is relative.
//Returns 0 or a Windows error code when the item itself cannot be found.
inline int kgb3AddPath(compressInfo &ci, std::wstring path, bool keepFull = false){
	while(path.size() > 1 && (path[path.size()-1] == L'\\' || path[path.size()-1] == L'/') && !(path.size() == 3 && path[1] == L':'))
		path.erase(path.size() - 1);
	for(size_t i = 0; i < path.size(); i++)
		if(path[i] == L'/')
			path[i] = L'\\';
	std::wstring full = kgb3Full(path);
	std::wstring ext = kgb3Ext(path);

	WIN32_FILE_ATTRIBUTE_DATA ad;
	if(!GetFileAttributesExW(ext.c_str(), GetFileExInfoStandard, &ad))
		return (int)GetLastError();

	//name in the archive: the path as given when it is relative and stays below the current directory, else its last component
	std::wstring arch;
	bool relative = !(path.size() >= 2 && (path[1] == L':' || (path[0] == L'\\' && path[1] == L'\\'))) && path[0] != L'\\';
	if(relative){
		arch = path;
		while(arch.compare(0, 2, L".\\") == 0)
			arch.erase(0, 2);
		size_t s = 0;
		for(size_t i = 0; i <= arch.size(); i++){
			if(i == arch.size() || arch[i] == L'\\'){
				if(arch.compare(s, i - s, L"..") == 0 || i == s)
					relative = false;
				s = i + 1;
			}
		}
	}
	if(!relative){
		std::wstring f = full;
		if(f.compare(0, 4, L"\\\\?\\") == 0) f.erase(0, 4);
		while(f.size() > 3 && f[f.size()-1] == L'\\')
			f.erase(f.size() - 1);
		size_t sl = f.find_last_of(L'\\');
		arch = (sl == std::wstring::npos) ? f : f.substr(sl + 1);
		if(keepFull){
			//"keep full path": everything below the drive (X:\) or below the share (\\server\share\)
			if(f.size() > 3 && f[1] == L':' && f[2] == L'\\')
				arch = f.substr(3);
			else if(f.compare(0, 2, L"\\\\") == 0){
				size_t a = f.find(L'\\', 2);
				size_t b = (a == std::wstring::npos) ? a : f.find(L'\\', a + 1);
				if(b != std::wstring::npos && b + 1 < f.size())
					arch = f.substr(b + 1);
			}
		}
#ifdef _WIN32
		if(arch.empty() || arch.find(L':') != std::wstring::npos){
			arch = L"root";
			if(f.size() >= 1 && f[0] != L'\\')
				arch = std::wstring(1, f[0]);
		}
#else
		if(arch.empty())
			arch = L"root";	//the root directory
#endif
	}
#ifndef _WIN32
	if(!kgb3SafePath(arch))
		return ENOTSUP;	//a Linux name that the format cannot hold (':', '*', '?', '"', '<', '>', '|', control characters)
#endif

	Kgb3Source top;
	top.fullPath = ext;
	top.e.path = arch;
	top.e.attrib = ad.dwFileAttributes;
	top.e.ctime = kgb3FileTimeToU64(ad.ftCreationTime);
	top.e.atime = kgb3FileTimeToU64(ad.ftLastAccessTime);
	top.e.mtime = kgb3FileTimeToU64(ad.ftLastWriteTime);
	top.e.size = ((uint64_t)ad.nFileSizeHigh << 32) | ad.nFileSizeLow;
	top.e.isDir = (ad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	if(top.e.isDir)
		top.e.size = 0;
	ci.sources.push_back(top);

	if(top.e.isDir && !(ad.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)){
		std::vector<std::pair<std::wstring, std::wstring> > stack;
		stack.push_back(std::make_pair(ext, arch));
		while(!stack.empty()){
			std::pair<std::wstring, std::wstring> cur = stack.back();
			stack.pop_back();
			WIN32_FIND_DATAW fd;
			HANDLE hf = FindFirstFileExW((cur.first + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
			if(hf == INVALID_HANDLE_VALUE){
				ci.skippedPaths.push_back(cur.first);
				continue;
			}
			do{
				if(fd.cFileName[0] == L'.' && (fd.cFileName[1] == 0 || (fd.cFileName[1] == L'.' && fd.cFileName[2] == 0)))
					continue;
#ifndef _WIN32
				if(fd.dwFileAttributes & (KGB_ATTR_BADNAME | KGB_ATTR_SPECIAL | FILE_ATTRIBUTE_REPARSE_POINT)){
					const wchar_t *why = (fd.dwFileAttributes & KGB_ATTR_BADNAME) ? L" (the name is not valid UTF-8 or contains a backslash)" :
						((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? L" (symbolic link, not followed)" : L" (not a regular file or directory)");
					ci.skippedPaths.push_back(cur.first + L"\\" + fd.cFileName + why);
					continue;
				}
#endif
				Kgb3Source s;
				s.fullPath = cur.first + L"\\" + fd.cFileName;
				s.e.path = cur.second + L"\\" + fd.cFileName;
				kgb3FillSource(s, fd);
				if(s.e.path.size() > KGB3_MAX_NAME_CHARS){
					ci.skippedPaths.push_back(s.fullPath);
					continue;
				}
#ifndef _WIN32
				if(!kgb3SafePath(s.e.path)){
					ci.skippedPaths.push_back(s.fullPath + L" (the name cannot be stored in a KGB archive: it contains one of : * ? \" < > | or a control character)");
					continue;
				}
#endif
				ci.sources.push_back(s);
				if(s.e.isDir && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
					stack.push_back(std::make_pair(s.fullPath, s.e.path));
			}while(FindNextFileW(hf, &fd));
			FindClose(hf);
		}
	}
	return 0;
}

inline std::wstring kgb3Lower(const std::wstring &s){
	std::wstring r = s;
	if(!r.empty())
		CharLowerBuffW(&r[0], (DWORD)r.size());
	return r;
}

struct Kgb3SortItem{
	std::wstring ext, path;
	size_t idx;
	bool operator<(const Kgb3SortItem &o) const{
		if(ext != o.ext) return ext < o.ext;
		if(path != o.path) return path < o.path;
		return idx < o.idx;
	}
};

//directories first, then the files ordered by extension and path (similar data ends up in the same block), duplicates removed
inline void kgb3SortSources(std::vector<Kgb3Source> &src){
	std::vector<Kgb3SortItem> items;
	for(size_t i = 0; i < src.size(); i++){
		Kgb3SortItem it;
		it.idx = i;
		it.path = kgb3Lower(src[i].e.path);
		if(src[i].e.isDir){
			it.ext = L"";
		}else{
			size_t sl = it.path.find_last_of(L'\\');
			size_t dot = it.path.find_last_of(L'.');
			it.ext = (dot != std::wstring::npos && (sl == std::wstring::npos || dot > sl)) ? it.path.substr(dot) : L"";
			it.ext = L"\x1" + it.ext;	//files after directories
		}
		items.push_back(it);
	}
	std::sort(items.begin(), items.end());
	std::vector<Kgb3Source> out;
	for(size_t i = 0; i < items.size(); i++){
		if(i > 0 && items[i].path == items[i-1].path && src[items[i].idx].e.isDir == src[items[i-1].idx].e.isDir)
			continue;
		out.push_back(src[items[i].idx]);
	}
	src.swap(out);
}

//---------------------------------------------------------------------------------------------------------------
// threads
//---------------------------------------------------------------------------------------------------------------

inline unsigned kgb3AutoThreads(unsigned long long perThread, unsigned long long maxByWork){
	unsigned cpus = (unsigned)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
	if(cpus == 0)
		cpus = 1;
	MEMORYSTATUSEX ms;
	ms.dwLength = sizeof(ms);
	unsigned long long budget = 1ULL << 30;
	if(GlobalMemoryStatusEx(&ms))
		budget = ms.ullAvailPhys / 10 * 7;
	if(perThread == 0)
		perThread = 1;
	unsigned long long byMem = budget / perThread;
	if(sizeof(void*) == 4){
		unsigned long long cap = (1536ULL << 20) / perThread;
		if(byMem > cap)
			byMem = cap;
	}
	unsigned long long t = cpus < byMem ? cpus : byMem;
	if(t > maxByWork)
		t = maxByWork;
	if(t < 1)
		t = 1;
	return (unsigned)t;
}

struct Kgb3Pipe{
	CRITICAL_SECTION cs;
	CONDITION_VARIABLE cvFree, cvWork, cvDone;
	volatile LONG abort;
	int error;
	uint64_t produced, claimed;
	bool readerDone;
	Kgb3Pipe(){ InitializeCriticalSection(&cs); InitializeConditionVariable(&cvFree); InitializeConditionVariable(&cvWork); InitializeConditionVariable(&cvDone);
		abort = 0; error = 0; produced = claimed = 0; readerDone = false; }
	~Kgb3Pipe(){ DeleteCriticalSection(&cs); }
	void fail(int code, const std::wstring &text){
		EnterCriticalSection(&cs);
		if(error == 0){
			error = code;
			kgbDetail() = text;
		}
		abort = 1;
		LeaveCriticalSection(&cs);
		WakeAllConditionVariable(&cvFree);
		WakeAllConditionVariable(&cvWork);
		WakeAllConditionVariable(&cvDone);
	}
	bool stopped(){
		if(abort)
			return true;
		if(kgbCancelFlag()){
			fail(KGB_ERROR_CANCELLED, L"cancelled");
			return true;
		}
		return false;
	}
};

struct Kgb3Slot{
	uint8_t *buf;		//compress: uncompressed data of the block; extract: compressed data read from the archive
	size_t cap;
	size_t len;			//valid bytes in buf
	uint8_t *res;		//compress: stored block; extract: decoded data
	size_t resCap, resLen;
	uint64_t seq;		//extract: index of the block in the archive
	uint64_t hash;
	int state;			//0 free, 1 queued, 2 done
	Kgb3Slot(){ buf = res = NULL; cap = len = resCap = resLen = 0; seq = 0; hash = 0; state = 0; }
	~Kgb3Slot(){ free(buf); free(res); }
};

//---------------------------------------------------------------------------------------------------------------
// compression
//---------------------------------------------------------------------------------------------------------------

struct Kgb3CPipe : public Kgb3Pipe{
	std::vector<Kgb3Slot> slots;
	unsigned S;
	Kgb3Api *api;
	int mode;
	uint32_t blockSize;
	bool enc;
	const uint8_t *header;	//for the AAD
	uint8_t key[32];
	uint8_t prefix[8];
	size_t bound;
	std::vector<Kgb3Source> *sources;
	std::vector<Kgb3Entry> fileEntries;
	std::vector<std::wstring> skipped;
	uint64_t streamPos;
};

inline unsigned __stdcall kgb3ReaderThread(void *arg){
	Kgb3CPipe *p = (Kgb3CPipe*)arg;
	uint64_t blockIdx = 0;
	Kgb3Slot *cur = NULL;
	size_t fill = 0;
	const size_t chunkMax = 8u << 20;

	for(size_t si = 0; si < p->sources->size() && !p->stopped(); si++){
		Kgb3Source &src = (*p->sources)[si];
		if(src.e.isDir)
			continue;
		compressStatus.filename = src.e.path;
		compressStatus.uncompressed_cur = src.e.size ? src.e.size : 1;
		compressStatus.done_cur = 0;
		HANDLE h = CreateFileW(src.fullPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
		if(h == INVALID_HANDLE_VALUE){
			p->skipped.push_back(src.e.path + kgb3Err(L": cannot open", GetLastError()));
			continue;
		}
		Kgb3Hasher hs;
		uint64_t start = p->streamPos, got = 0;
		bool bad = false;
		for(;;){
			if(cur == NULL){
				Kgb3Slot *s = &p->slots[(size_t)(blockIdx % p->S)];
				EnterCriticalSection(&p->cs);
				while(s->state != 0 && !p->abort)
					SleepConditionVariableCS(&p->cvFree, &p->cs, 100);
				LeaveCriticalSection(&p->cs);
				if(p->stopped()){ CloseHandle(h); return 0; }
				if(s->buf == NULL){
					s->buf = (uint8_t*)malloc(p->blockSize);
					if(s->buf == NULL){
						p->fail(KGB_ERROR_NO_MEMORY, L"out of memory (block buffer)");
						CloseHandle(h);
						return 0;
					}
					s->cap = p->blockSize;
				}
				cur = s;
				fill = 0;
			}
			size_t want = p->blockSize - fill;
			if(want > chunkMax)
				want = chunkMax;
			DWORD n = 0;
			if(!ReadFile(h, cur->buf + fill, (DWORD)want, &n, NULL)){
				p->skipped.push_back(src.e.path + kgb3Err(L": read error", GetLastError()));
				bad = true;
				break;
			}
			if(n == 0)
				break;
			hs.update(cur->buf + fill, n);
			fill += n;
			got += n;
			p->streamPos += n;
			compressStatus.done_cur += n;
			if(fill == p->blockSize){
				EnterCriticalSection(&p->cs);
				cur->len = fill;
				cur->state = 1;
				blockIdx++;
				p->produced = blockIdx;
				LeaveCriticalSection(&p->cs);
				WakeAllConditionVariable(&p->cvWork);
				cur = NULL;
				if(p->stopped()){ CloseHandle(h); return 0; }
			}
		}
		CloseHandle(h);
		if(!bad){
			Kgb3Entry e = src.e;
			e.size = got;
			e.checksum = hs.digest();
			e.streamOffset = start;
			p->fileEntries.push_back(e);
		}
	}
	if(!p->stopped() && cur != NULL && fill > 0){
		EnterCriticalSection(&p->cs);
		cur->len = fill;
		cur->state = 1;
		blockIdx++;
		p->produced = blockIdx;
		LeaveCriticalSection(&p->cs);
	}
	EnterCriticalSection(&p->cs);
	p->readerDone = true;
	LeaveCriticalSection(&p->cs);
	WakeAllConditionVariable(&p->cvWork);
	WakeAllConditionVariable(&p->cvDone);
	return 0;
}

inline unsigned __stdcall kgb3CompressWorker(void *arg){
	Kgb3CPipe *p = (Kgb3CPipe*)arg;
	uint8_t *scratch = (uint8_t*)malloc(p->bound);
	Kgb3Gcm gcm;
	if(scratch == NULL){
		p->fail(KGB_ERROR_NO_MEMORY, L"out of memory (compression buffer)");
		return 0;
	}
	if(p->enc && !gcm.init(p->key)){
		p->fail(KGB_ERROR_IO, L"cannot initialise AES-GCM");
		free(scratch);
		return 0;
	}
	for(;;){
		uint64_t idx;
		EnterCriticalSection(&p->cs);
		while(p->claimed >= p->produced && !p->readerDone && !p->abort)
			SleepConditionVariableCS(&p->cvWork, &p->cs, 100);
		if(p->abort || p->claimed >= p->produced){
			LeaveCriticalSection(&p->cs);
			break;
		}
		idx = p->claimed++;
		LeaveCriticalSection(&p->cs);
		Kgb3Slot *s = &p->slots[(size_t)(idx % p->S)];

		size_t outLen = 0;
		int rc = p->api->compress(p->mode, s->buf, s->len, scratch, p->bound, &outLen);
		if(rc != KGB_BLOCK_OK){
			p->fail(rc == KGB_BLOCK_ERR_NOMEM ? KGB_ERROR_NO_MEMORY : KGB_ERROR_IO, std::wstring(L"block compression failed (code ") + std::to_wstring(rc) + L")");
			break;
		}
		s->hash = kgb3Hash(s->buf, s->len);
		size_t total = outLen + (p->enc ? 16 : 0);
		uint8_t *res = (uint8_t*)malloc(total ? total : 1);
		if(res == NULL){
			p->fail(KGB_ERROR_NO_MEMORY, L"out of memory (compressed block)");
			break;
		}
		if(p->enc){
			uint8_t nonce[12], aad[24];
			kgb3Nonce(p->prefix, (uint32_t)idx, nonce);
			ULONG al = kgb3Aad(p->header, 'B', (uint32_t)s->len, aad);
			if(gcm.crypt(true, nonce, aad, al, scratch, (ULONG)outLen, res, res + outLen) != 0){
				free(res);
				p->fail(KGB_ERROR_IO, L"encryption of a block failed");
				break;
			}
		}else{
			memcpy(res, scratch, outLen);
		}
		EnterCriticalSection(&p->cs);
		s->res = res;
		s->resLen = total;
		s->state = 2;
		LeaveCriticalSection(&p->cs);
		WakeAllConditionVariable(&p->cvDone);
	}
	free(scratch);
	return 0;
}

inline DWORD createArchive3(compressInfo &ci){
	kgbDetail().clear();
	kgbCancelFlag() = 0;
	if(ci.algorithm < 7 || ci.algorithm > 9){
		kgbDetail() = L"the KGB3 format supports algorithms 7, 8 and 9";
		return (DWORD)KGB_ERROR_BAD_ARGS;
	}
	Kgb3Info v;
	v.algorithm = (uint8_t)ci.algorithm;
	int m = ci.algoMode;
	v.mode = (uint8_t)(m < 0 ? 0 : (m > 9 ? 9 : m));
	unsigned mib = ci.blockMiB > 0 ? (unsigned)ci.blockMiB : (ci.algorithm == 9 ? 4u : 16u);
	if(mib < KGB3_MIN_BLOCK_MIB || mib > KGB3_MAX_BLOCK_MIB){
		kgbDetail() = L"block size must be between 1 and 256 MiB";
		return (DWORD)KGB_ERROR_BAD_ARGS;
	}
	v.blockSize = mib << 20;

	Kgb3Api api;
	if(!api.load(ci.algorithm))
		return (DWORD)KGB_ERROR_BLOCK_DLL;

	std::wstring stubPath;
	if(ci.sfx){
		stubPath = getHome() + L"stub" + std::to_wstring((int)ci.algorithm) + L".exe";
		if(GetFileAttributesW(stubPath.c_str()) == INVALID_FILE_ATTRIBUTES)
			return (DWORD)KGB_ERROR_SFX_NOT_FOUND;
	}

	if(ci.sources.empty()){
		//callers that only filled the legacy list (insertFile / insertDir)
		for(size_t i = 0; i < ci.files.size(); i++)
			kgb3AddPath(ci, ci.files[i].name);
	}
	kgb3SortSources(ci.sources);
	uint64_t totalBytes = 0;
	for(size_t i = 0; i < ci.sources.size(); i++)
		if(!ci.sources[i].e.isDir)
			totalBytes += ci.sources[i].e.size;

	//threads
	unsigned long long mem = api.memory(v.mode);
	if(v.algorithm == 9)	//depends on the block size, the module only knows the worst case
		mem = (unsigned long long)kgbZstdModelMB(v.mode, mib) << 20;
	if(mem == 0)
		mem = 64ULL << 20;
	unsigned long long perThread = mem + 2ULL * v.blockSize;
	unsigned long long blocksWork = (totalBytes + v.blockSize - 1) / v.blockSize;
	if(blocksWork == 0)
		blocksWork = 1;
	unsigned threads;
	if(ci.threads > 0){
		threads = (unsigned)ci.threads;
		if(threads > 256) threads = 256;
		if(threads > blocksWork) threads = (unsigned)blocksWork;
	}else{
		threads = kgb3AutoThreads(perThread, blocksWork);
	}
	compressStatus.threads = threads;
	compressStatus.blockMiB = mib;

	//encryption
	v.flags = 0;
	if(ci.encryption.enabled){
		if(ci.encryption.passwordW.empty()){
			kgbDetail() = L"empty password";
			return (DWORD)KGB_ERROR_BAD_ARGS;
		}
		v.flags |= KGB3_FLAG_ENCRYPTED;
		v.kdfId = KGB3_KDF_PBKDF2_SHA256;
		v.iterations = KGB3_KDF_ITERATIONS;
		if(!kgb3Random(v.salt, 16) || !kgb3Random(v.noncePrefix, 8) || !kgb3DeriveKey(ci.encryption.passwordW, v.salt, v.iterations, v.key)){
			kgbDetail() = L"cannot generate the encryption key";
			return (DWORD)KGB_ERROR_IO;
		}
		v.keyValid = true;
		//the key check is bound to the header fields that are final from the start
		kgb3BuildHeader(v);
		if(!kgb3MakeKeyCheck(v)){
			kgbDetail() = L"cannot initialise AES-GCM";
			return (DWORD)KGB_ERROR_IO;
		}
	}
	v.dataOffset = KGB3_HEADER_SIZE;
	kgb3BuildHeader(v);	//placeholder: not COMPLETE

	//output file
	std::wstring outExt = kgb3Ext(ci.archiveName);
	HANDLE out = CreateFileW(outExt.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if(out == INVALID_HANDLE_VALUE){
		DWORD e = GetLastError();
		kgbDetail() = kgb3Err(L"cannot create the archive", e);
		return e ? e : (DWORD)KGB_ERROR_IO;
	}
	uint64_t base = 0;
	bool ioOk = true;
	if(ci.sfx){
		HANDLE hs = CreateFileW(kgb3Ext(stubPath).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if(hs == INVALID_HANDLE_VALUE){
			CloseHandle(out); DeleteFileW(outExt.c_str());
			return (DWORD)KGB_ERROR_SFX_NOT_FOUND;
		}
		std::vector<uint8_t> tmp(1 << 20);
		DWORD r;
		while(ReadFile(hs, &tmp[0], (DWORD)tmp.size(), &r, NULL) && r > 0){
			if(!kgb3WriteAll(out, &tmp[0], r)){ ioOk = false; break; }
			base += r;
		}
		CloseHandle(hs);
		if(base % 512 != 0 && ioOk){
			std::vector<uint8_t> pad((size_t)(512 - base % 512), 0);
			ioOk = kgb3WriteAll(out, &pad[0], pad.size());
			base += pad.size();
		}
	}
	v.base = base;
	if(ioOk)
		ioOk = kgb3WriteAll(out, v.header, KGB3_HEADER_SIZE);
	if(!ioOk){
		DWORD e = GetLastError();
		kgbDetail() = kgb3Err(L"cannot write the archive", e);
		CloseHandle(out); DeleteFileW(outExt.c_str());
		return (DWORD)KGB_ERROR_IO;
	}

	//status for the front ends
	compressStatus.uncompressed_all = totalBytes ? totalBytes : 1;
	compressStatus.uncompressed_cur = 1;
	compressStatus.done_all = 0;
	compressStatus.done_cur = 0;
	compressStatus.compressed_all = base + KGB3_HEADER_SIZE;
	compressStatus.startTime = time(NULL);
	compressStatus.filename = L"";

	//pipeline
	Kgb3CPipe *pp = new Kgb3CPipe();
	Kgb3CPipe &P = *pp;
	P.S = threads + 2;
	P.slots.resize(P.S);
	P.api = &api;
	P.mode = v.mode;
	P.blockSize = v.blockSize;
	P.enc = (v.flags & KGB3_FLAG_ENCRYPTED) != 0;
	P.header = v.header;
	memcpy(P.key, v.key, 32);
	memcpy(P.prefix, v.noncePrefix, 8);
	P.bound = api.bound(v.mode, v.blockSize);
	P.sources = &ci.sources;
	P.streamPos = 0;

	std::vector<HANDLE> hThreads;
	uintptr_t t = _beginthreadex(NULL, 0, &kgb3ReaderThread, &P, 0, NULL);
	if(t == 0){
		P.fail(KGB_ERROR_NO_MEMORY, L"cannot create a thread");
	}else{
		hThreads.push_back((HANDLE)t);
	}
	for(unsigned i = 0; i < threads && !P.abort; i++){
		t = _beginthreadex(NULL, 0, &kgb3CompressWorker, &P, 0, NULL);
		if(t == 0){
			P.fail(KGB_ERROR_NO_MEMORY, L"cannot create a thread");
			break;
		}
		hThreads.push_back((HANDLE)t);
	}

	//writer: this thread, blocks in order
	uint64_t pos = base + KGB3_HEADER_SIZE;	//absolute position in the file
	for(uint64_t idx = 0; !P.abort; idx++){
		bool finished = false;
		EnterCriticalSection(&P.cs);
		while(!P.abort){
			if(idx < P.produced && P.slots[(size_t)(idx % P.S)].state == 2)
				break;
			if(P.readerDone && idx >= P.produced){ finished = true; break; }
			SleepConditionVariableCS(&P.cvDone, &P.cs, 100);
			if(kgbCancelFlag()){ LeaveCriticalSection(&P.cs); P.fail(KGB_ERROR_CANCELLED, L"cancelled"); EnterCriticalSection(&P.cs); }
		}
		LeaveCriticalSection(&P.cs);
		if(P.abort || finished)
			break;
		Kgb3Slot *s = &P.slots[(size_t)(idx % P.S)];
		if(idx >= KGB3_UNIT_BLOCK){
			P.fail(KGB_ERROR_BAD_ARGS, L"too many blocks");
			break;
		}
		//Windows cannot start a program of 4 GiB or more: stop instead of writing for hours a file nobody can open
		//(the margin is for the block index and the file table that follow the blocks)
		if(ci.sfx && pos + s->resLen > (1ULL << 32) - (16ULL << 20)){
			P.fail(KGB_ERROR_SFX_TOO_BIG, L"");
			break;
		}
		if(!kgb3WriteAll(out, s->res, s->resLen)){
			P.fail(KGB_ERROR_IO, kgb3Err(L"cannot write the archive (disk full?)", GetLastError()));
			break;
		}
		Kgb3Block b;
		b.offset = pos - base;
		b.compLen = (uint32_t)s->resLen;
		b.rawLen = (uint32_t)s->len;
		b.hash = s->hash;
		v.blocks.push_back(b);
		pos += s->resLen;
		compressStatus.done_all += s->len;
		compressStatus.compressed_all = pos;
		free(s->res);
		s->res = NULL;
		EnterCriticalSection(&P.cs);
		s->state = 0;
		LeaveCriticalSection(&P.cs);
		WakeAllConditionVariable(&P.cvFree);
	}
	if(!P.abort){
		//normal end: the reader has finished, the workers are leaving
	}
	for(size_t i = 0; i < hThreads.size(); i++){
		WaitForSingleObject(hThreads[i], INFINITE);
		CloseHandle(hThreads[i]);
	}
	int error = P.error;
	std::vector<Kgb3Entry> fileEntries = P.fileEntries;
	std::vector<std::wstring> skipped = P.skipped;
	delete pp;

	if(error != 0){
		CloseHandle(out);
		DeleteFileW(outExt.c_str());
		SecureZeroMemory(v.key, 32);
		return (DWORD)error;
	}

	//metadata
	v.blockCount = v.blocks.size();
	v.totalRaw = 0;
	for(size_t i = 0; i < v.blocks.size(); i++)
		v.totalRaw += v.blocks[i].rawLen;
	v.dataSize = (pos - base) - KGB3_HEADER_SIZE;
	for(size_t i = 0; i < ci.sources.size(); i++)
		if(ci.sources[i].e.isDir)
			v.entries.push_back(ci.sources[i].e);
	for(size_t i = 0; i < fileEntries.size(); i++)
		v.entries.push_back(fileEntries[i]);
	v.entryCount = v.entries.size();

	std::vector<uint8_t> raw, stored;
	kgb3EncodeIndex(v, raw);
	bool good = kgb3Seal(v, 'I', KGB3_NONCE_INDEX, raw, stored);
	v.indexOffset = pos - base;
	v.indexStored = stored.size();
	if(good) good = kgb3WriteAll(out, &stored[0], stored.size());
	pos += stored.size();
	kgb3EncodeTable(v, raw);
	if(good) good = kgb3Seal(v, 'T', KGB3_NONCE_TABLE, raw, stored);
	v.tableOffset = pos - base;
	v.tableStored = stored.size();
	if(good) good = kgb3WriteAll(out, &stored[0], stored.size());
	pos += stored.size();
	if(good) good = (FlushFileBuffers(out) != 0);
	if(good){
		v.flags |= KGB3_FLAG_COMPLETE;
		kgb3BuildHeader(v);
		good = false;
		LARGE_INTEGER li;
		li.QuadPart = (LONGLONG)base;
		if(SetFilePointerEx(out, li, NULL, FILE_BEGIN) && kgb3WriteAll(out, v.header, KGB3_HEADER_SIZE))
			good = true;
	}
	DWORD werr = GetLastError();
	CloseHandle(out);
	SecureZeroMemory(v.key, 32);
	if(!good){
		kgbDetail() = kgb3Err(L"cannot finish the archive", werr);
		DeleteFileW(outExt.c_str());
		return (DWORD)KGB_ERROR_IO;
	}
	compressStatus.compressed_all = pos;
	compressStatus.skipped = (unsigned)skipped.size();
	ci.skippedPaths.insert(ci.skippedPaths.end(), skipped.begin(), skipped.end());
	compressStatus.done_all = compressStatus.uncompressed_all;
	return 0;
}

//---------------------------------------------------------------------------------------------------------------
// extraction / test
//---------------------------------------------------------------------------------------------------------------

struct Kgb3XPipe : public Kgb3Pipe{
	std::vector<Kgb3Slot> slots;
	unsigned S;
	Kgb3Api *api;
	Kgb3Info *v;
	std::vector<uint64_t> needed;	//indexes of the blocks to decode, ascending
	std::wstring archive;
};

inline unsigned __stdcall kgb3ExtractReader(void *arg){
	Kgb3XPipe *p = (Kgb3XPipe*)arg;
	HANDLE h = CreateFileW(kgb3Ext(p->archive).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	if(h == INVALID_HANDLE_VALUE){
		p->fail(KGB_ERROR_IO, kgb3Err(L"cannot open the archive", GetLastError()));
		return 0;
	}
	for(size_t k = 0; k < p->needed.size() && !p->stopped(); k++){
		const Kgb3Block &b = p->v->blocks[(size_t)p->needed[k]];
		Kgb3Slot *s = &p->slots[k % p->S];
		EnterCriticalSection(&p->cs);
		while(s->state != 0 && !p->abort)
			SleepConditionVariableCS(&p->cvFree, &p->cs, 100);
		LeaveCriticalSection(&p->cs);
		if(p->stopped())
			break;
		if(s->cap < b.compLen){
			free(s->buf);
			s->buf = (uint8_t*)malloc(b.compLen ? b.compLen : 1);
			if(s->buf == NULL){ s->cap = 0; p->fail(KGB_ERROR_NO_MEMORY, L"out of memory (block buffer)"); break; }
			s->cap = b.compLen;
		}
		if(!kgb3ReadAt(h, p->v->base + b.offset, s->buf, b.compLen)){
			p->fail(KGB_ERROR_BROKEN_ARCHIVE, L"block " + std::to_wstring((unsigned long long)p->needed[k]) + L": cannot read (archive truncated?)");
			break;
		}
		EnterCriticalSection(&p->cs);
		s->len = b.compLen;
		s->seq = p->needed[k];
		s->state = 1;
		p->produced = k + 1;
		LeaveCriticalSection(&p->cs);
		WakeAllConditionVariable(&p->cvWork);
	}
	CloseHandle(h);
	EnterCriticalSection(&p->cs);
	p->readerDone = true;
	LeaveCriticalSection(&p->cs);
	WakeAllConditionVariable(&p->cvWork);
	WakeAllConditionVariable(&p->cvDone);
	return 0;
}

inline unsigned __stdcall kgb3ExtractWorker(void *arg){
	Kgb3XPipe *p = (Kgb3XPipe*)arg;
	Kgb3Gcm gcm;
	bool enc = (p->v->flags & KGB3_FLAG_ENCRYPTED) != 0;
	if(enc && !gcm.init(p->v->key)){
		p->fail(KGB_ERROR_IO, L"cannot initialise AES-GCM");
		return 0;
	}
	for(;;){
		uint64_t k;
		EnterCriticalSection(&p->cs);
		while(p->claimed >= p->produced && !p->readerDone && !p->abort)
			SleepConditionVariableCS(&p->cvWork, &p->cs, 100);
		if(p->abort || p->claimed >= p->produced){
			LeaveCriticalSection(&p->cs);
			break;
		}
		k = p->claimed++;
		LeaveCriticalSection(&p->cs);
		Kgb3Slot *s = &p->slots[(size_t)(k % p->S)];
		const Kgb3Block &b = p->v->blocks[(size_t)s->seq];
		std::wstring bn = L"block " + std::to_wstring((unsigned long long)s->seq) + L": ";

		size_t clen = s->len;
		if(enc){
			if(clen < 16){ p->fail(KGB_ERROR_BROKEN_ARCHIVE, bn + L"too short"); break; }
			clen -= 16;
			uint8_t nonce[12], aad[24];
			kgb3Nonce(p->v->noncePrefix, (uint32_t)s->seq, nonce);
			ULONG al = kgb3Aad(p->v->header, 'B', b.rawLen, aad);
			int rc = gcm.crypt(false, nonce, aad, al, s->buf, (ULONG)clen, s->buf, s->buf + clen);
			if(rc != 0){
				p->fail(rc == 1 ? KGB_ERROR_AUTH_FAILED : KGB_ERROR_IO, bn + (rc == 1 ? L"authentication failed: the archive was modified or damaged (AES-GCM tag mismatch)" : L"decryption failed"));
				break;
			}
		}
		if(s->resCap < b.rawLen){
			free(s->res);
			s->res = (uint8_t*)malloc(b.rawLen);
			if(s->res == NULL){ s->resCap = 0; p->fail(KGB_ERROR_NO_MEMORY, L"out of memory (block)"); break; }
			s->resCap = b.rawLen;
		}
		int rc = p->api->decompress(p->v->mode, s->buf, clen, s->res, b.rawLen);
		if(rc != KGB_BLOCK_OK){
			p->fail(rc == KGB_BLOCK_ERR_NOMEM ? KGB_ERROR_NO_MEMORY : KGB_ERROR_CHECKSUM, bn + (rc == KGB_BLOCK_ERR_NOMEM ? L"out of memory" : L"the compressed data is damaged"));
			break;
		}
		if(kgb3Hash(s->res, b.rawLen) != b.hash){
			p->fail(KGB_ERROR_CHECKSUM, bn + L"checksum mismatch: the archive is damaged");
			break;
		}
		s->resLen = b.rawLen;
		EnterCriticalSection(&p->cs);
		s->state = 2;
		LeaveCriticalSection(&p->cs);
		WakeAllConditionVariable(&p->cvDone);
	}
	return 0;
}

struct Kgb3OutFile{
	HANDLE h;
	Kgb3Hasher hs;
	bool open, skip;
	std::wstring ext;
	Kgb3OutFile(){ h = INVALID_HANDLE_VALUE; open = skip = false; }
};

inline DWORD kgb3Extract(compressInfo &ci, bool testOnly){
	kgbDetail().clear();
	kgbCancelFlag() = 0;
	Kgb3Info &v = ci.v3;
	int rc;
	if(!v.valid)
		return (DWORD)KGB_ERROR_BROKEN_ARCHIVE;
	//password / key / tables first: nothing is written when the password is wrong
	if((rc = kgb3LoadTables(ci)) != 0)
		return (DWORD)rc;
	for(size_t i = 0; i < v.entries.size(); i++){
		if(!kgb3SafePath(v.entries[i].path)){
			kgbDetail() = L"unsafe path in the archive: " + v.entries[i].path;
			return (DWORD)KGB_ERROR_BAD_PATH;
		}
	}

	//selection
	std::vector<size_t> sel;	//files with data, ascending stream offsets
	std::vector<size_t> empties, dirs;
	bool all = ci.files2decompress.empty();
	std::vector<std::wstring> want = ci.files2decompress;
	std::sort(want.begin(), want.end());
	uint64_t selBytes = 0;
	for(size_t i = 0; i < v.entries.size(); i++){
		const Kgb3Entry &e = v.entries[i];
		if(e.isDir){
			if(all)
				dirs.push_back(i);
			continue;
		}
		bool on = all;
		if(!on){
			on = std::binary_search(want.begin(), want.end(), e.path);
			if(!on && e.path.size() > 259)
				on = std::binary_search(want.begin(), want.end(), e.path.substr(0, 259));
		}
		if(!on)
			continue;
		if(e.size == 0) empties.push_back(i);
		else{ sel.push_back(i); selBytes += e.size; }
	}

	std::vector<uint64_t> needed;
	{
		uint64_t last = (uint64_t)-1;
		for(size_t k = 0; k < sel.size(); k++){
			const Kgb3Entry &e = v.entries[sel[k]];
			uint64_t b0 = e.streamOffset / v.blockSize, b1 = (e.streamOffset + e.size - 1) / v.blockSize;
			for(uint64_t b = b0; b <= b1; b++){
				if(last == (uint64_t)-1 || b > last){ needed.push_back(b); last = b; }
			}
		}
	}

	Kgb3Api api;
	if(!api.load(v.algorithm))
		return (DWORD)KGB_ERROR_BLOCK_DLL;

	unsigned long long mem = api.memory(v.mode);
	if(v.algorithm == 9)
		mem = (unsigned long long)kgbZstdModelMB(v.mode, v.blockSize >> 20) << 20;
	if(mem == 0) mem = 64ULL << 20;
	unsigned long long perThread = mem + 2ULL * v.blockSize;
	unsigned threads;
	if(ci.threads > 0){
		threads = (unsigned)ci.threads;
		if(threads > 256) threads = 256;
		if(threads > needed.size()) threads = (unsigned)needed.size();
		if(threads < 1) threads = 1;
	}else{
		threads = kgb3AutoThreads(perThread, needed.empty() ? 1 : needed.size());
	}
	compressStatus.threads = threads;
	compressStatus.blockMiB = v.blockSize >> 20;

	compressStatus.uncompressed_all = selBytes ? selBytes : 1;
	compressStatus.uncompressed_cur = 1;
	compressStatus.done_all = 0;
	compressStatus.done_cur = 0;
	compressStatus.startTime = time(NULL);
	compressStatus.filename = L"";
	{
		HANDLE hf = CreateFileW(kgb3Ext(ci.archiveName).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if(hf != INVALID_HANDLE_VALUE){ compressStatus.compressed_all = kgb3FileSize(hf); CloseHandle(hf); }
	}

#ifdef _WIN32
	wchar_t cwd[MAX_PATH * 4];
	DWORD cl = GetCurrentDirectoryW(sizeof(cwd) / sizeof(*cwd), cwd);
	std::wstring dest = kgb3Ext(cl ? std::wstring(cwd, cl) : std::wstring(L"."));
#else
	std::wstring dest = kgb3Ext(L".");
#endif
	while(dest.size() > 7 && dest[dest.size()-1] == L'\\')
		dest.erase(dest.size() - 1);

	if(!testOnly){
		for(size_t i = 0; i < dirs.size(); i++){
			if(!kgb3EnsureDir(dest + L"\\" + v.entries[dirs[i]].path)){
				kgbDetail() = kgb3Err(L"cannot create directory ", GetLastError()) + v.entries[dirs[i]].path;
				return (DWORD)KGB_ERROR_IO;
			}
		}
	}

	Kgb3XPipe *pp = new Kgb3XPipe();
	Kgb3XPipe &P = *pp;
	P.S = threads + 2;
	P.slots.resize(P.S);
	P.api = &api;
	P.v = &v;
	P.needed = needed;
	P.archive = ci.archiveName;
	std::vector<HANDLE> hThreads;
	if(!needed.empty()){
		uintptr_t t = _beginthreadex(NULL, 0, &kgb3ExtractReader, &P, 0, NULL);
		if(t == 0) P.fail(KGB_ERROR_NO_MEMORY, L"cannot create a thread"); else hThreads.push_back((HANDLE)t);
		for(unsigned i = 0; i < threads && !P.abort; i++){
			t = _beginthreadex(NULL, 0, &kgb3ExtractWorker, &P, 0, NULL);
			if(t == 0){ P.fail(KGB_ERROR_NO_MEMORY, L"cannot create a thread"); break; }
			hThreads.push_back((HANDLE)t);
		}
	}

	Kgb3OutFile of;
	int fileError = 0;
	size_t curSel = 0;
	std::vector<size_t> doneFiles;

	//closes the current output file: time stamps, attributes, checksum
	#define KGB3_FINISH_FILE(entry) { \
		bool okHash = (of.hs.digest() == (entry).checksum); \
		if(of.open && !of.skip && of.h != INVALID_HANDLE_VALUE){ \
			FILETIME c = kgb3U64ToFileTime((entry).ctime), a = kgb3U64ToFileTime((entry).atime), w = kgb3U64ToFileTime((entry).mtime); \
			if(okHash) SetFileTime(of.h, &c, &a, &w); \
			CloseHandle(of.h); of.h = INVALID_HANDLE_VALUE; \
			if(okHash) SetFileAttributesW(of.ext.c_str(), ((entry).attrib & (FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_ARCHIVE|FILE_ATTRIBUTE_NOT_CONTENT_INDEXED)) | 0); \
			else DeleteFileW(of.ext.c_str()); \
		} \
		if(!okHash){ P.fail(KGB_ERROR_CHECKSUM, L"checksum mismatch of file " + (entry).path); } \
		of.open = false; of.skip = false; \
	}

	//zero length files
	if(!testOnly){
		for(size_t i = 0; i < empties.size() && !P.abort; i++){
			const Kgb3Entry &e = v.entries[empties[i]];
			std::wstring ext = dest + L"\\" + e.path;
			size_t sl = ext.find_last_of(L'\\');
			if(!kgb3EnsureDir(ext.substr(0, sl))){ P.fail(KGB_ERROR_IO, kgb3Err(L"cannot create directory for ", GetLastError()) + e.path); break; }
			HANDLE h = CreateFileW(ext.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
			if(h == INVALID_HANDLE_VALUE){ P.fail(KGB_ERROR_IO, kgb3Err(L"cannot create ", GetLastError()) + e.path); break; }
			FILETIME c = kgb3U64ToFileTime(e.ctime), a = kgb3U64ToFileTime(e.atime), w = kgb3U64ToFileTime(e.mtime);
			SetFileTime(h, &c, &a, &w);
			CloseHandle(h);
			SetFileAttributesW(ext.c_str(), e.attrib & (FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_ARCHIVE|FILE_ATTRIBUTE_NOT_CONTENT_INDEXED));
		}
	}

	for(size_t k = 0; k < needed.size() && !P.abort; k++){
		bool dummy = false;
		EnterCriticalSection(&P.cs);
		while(!P.abort){
			if(k < P.produced && P.slots[k % P.S].state == 2)
				break;
			if(P.readerDone && k >= P.produced){ dummy = true; break; }
			SleepConditionVariableCS(&P.cvDone, &P.cs, 100);
			if(kgbCancelFlag()){ LeaveCriticalSection(&P.cs); P.fail(KGB_ERROR_CANCELLED, L"cancelled"); EnterCriticalSection(&P.cs); }
		}
		LeaveCriticalSection(&P.cs);
		if(P.abort || dummy)
			break;
		Kgb3Slot *s = &P.slots[k % P.S];
		uint64_t bs = needed[k] * (uint64_t)v.blockSize, be = bs + s->resLen;
		while(curSel < sel.size() && !P.abort){
			const Kgb3Entry &e = v.entries[sel[curSel]];
			uint64_t es = e.streamOffset, ee = es + e.size;
			if(es >= be)
				break;
			if(!of.open){
				of.open = true;
				of.skip = false;
				of.hs.reset();
				compressStatus.filename = e.path;
				compressStatus.uncompressed_cur = e.size;
				compressStatus.done_cur = 0;
				if(!testOnly){
					of.ext = dest + L"\\" + e.path;
#ifdef _kgb2compressor
					if(GetFileAttributesW(of.ext.c_str()) != INVALID_FILE_ATTRIBUTES){
						_wfinddatai64_t fd;
						memset(&fd, 0, sizeof(fd));
						size_t n = e.path.size() < 259 ? e.path.size() : 259;
						for(size_t j = 0; j < n; j++) fd.name[j] = e.path[j];
						fd.size = (__int64)e.size;
						fd.time_write = (__time64_t)((e.mtime - 116444736000000000ULL) / 10000000ULL);
						if(!overwriteFile(&fd))
							of.skip = true;
					}
#endif
					if(!of.skip){
						size_t sl = of.ext.find_last_of(L'\\');
						if(!kgb3EnsureDir(of.ext.substr(0, sl))){ P.fail(KGB_ERROR_IO, kgb3Err(L"cannot create directory for ", GetLastError()) + e.path); break; }
						DWORD oldAttr = GetFileAttributesW(of.ext.c_str());
						if(oldAttr != INVALID_FILE_ATTRIBUTES && (oldAttr & FILE_ATTRIBUTE_READONLY))
							SetFileAttributesW(of.ext.c_str(), FILE_ATTRIBUTE_NORMAL);
						of.h = CreateFileW(of.ext.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
						if(of.h == INVALID_HANDLE_VALUE){ P.fail(KGB_ERROR_IO, kgb3Err(L"cannot create ", GetLastError()) + e.path); of.open = false; break; }
					}
				}
			}
			uint64_t from = es > bs ? es : bs, to = ee < be ? ee : be;
			const uint8_t *sp = s->res + (size_t)(from - bs);
			size_t n = (size_t)(to - from);
			of.hs.update(sp, n);
			if(!testOnly && !of.skip && of.h != INVALID_HANDLE_VALUE){
				if(!kgb3WriteAll(of.h, sp, n)){
					P.fail(KGB_ERROR_IO, kgb3Err(L"cannot write ", GetLastError()) + e.path);
					CloseHandle(of.h); of.h = INVALID_HANDLE_VALUE;
					DeleteFileW(of.ext.c_str());
					of.open = false;
					break;
				}
			}
			compressStatus.done_cur += n;
			compressStatus.done_all += n;
			if(ee <= be){
				KGB3_FINISH_FILE(e);
				curSel++;
			}else
				break;
		}
		EnterCriticalSection(&P.cs);
		s->state = 0;
		LeaveCriticalSection(&P.cs);
		WakeAllConditionVariable(&P.cvFree);
	}

	for(size_t i = 0; i < hThreads.size(); i++){
		WaitForSingleObject(hThreads[i], INFINITE);
		CloseHandle(hThreads[i]);
	}
	//a failed / cancelled run leaves no half written file
	if(P.abort && of.open && of.h != INVALID_HANDLE_VALUE){
		CloseHandle(of.h);
		of.h = INVALID_HANDLE_VALUE;
		DeleteFileW(of.ext.c_str());
	}
	int error = P.error;
	delete pp;
	if(error != 0)
		return (DWORD)error;
	if(curSel != sel.size()){
		kgbDetail() = L"the archive ended before all files were extracted";
		return (DWORD)KGB_ERROR_BROKEN_ARCHIVE;
	}

	//directory time stamps (after the files were created in them), deepest first
	if(!testOnly){
		for(size_t i = dirs.size(); i-- > 0;){
			const Kgb3Entry &e = v.entries[dirs[i]];
			std::wstring ext = dest + L"\\" + e.path;
			HANDLE h = CreateFileW(ext.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
			if(h != INVALID_HANDLE_VALUE){
				FILETIME c = kgb3U64ToFileTime(e.ctime), a = kgb3U64ToFileTime(e.atime), w = kgb3U64ToFileTime(e.mtime);
				SetFileTime(h, &c, &a, &w);
				CloseHandle(h);
			}
			DWORD at = e.attrib & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
			if(at)
				SetFileAttributesW(ext.c_str(), at | FILE_ATTRIBUTE_DIRECTORY);
		}
	}
	compressStatus.done_all = compressStatus.uncompressed_all;
	return 0;
}

#ifdef _MANAGED
#pragma managed(pop)
#endif

#endif //KGB_HAVE_V3
