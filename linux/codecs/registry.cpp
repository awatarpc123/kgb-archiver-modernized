// registry.cpp - the table of the linked in compressors: what LoadLibraryW / GetProcAddress of the Windows build do
// with paqN.dll and kgbzstd.dll (see win32_shim.h).
//   module 0..7 : paq0 ... paq7 - legacy interface kgbcompress / setMode / kgbdecompress (format v2)
//   module 7, 8, 9 : paq7, paq8, kgbzstd - block API kgbBlock* (format v3)
#include <stdio.h>
#include <string.h>
#include <string>
#include <atomic>

//Set by the graphical front end (never by the command line program) to stop a running legacy (KGB2) compression or
//extraction: the legacy compressors have no cancel hook, so the entry points handed out below throw
//kgbLegacyAbort between two chunks and the front end catches it around createArchive / extractArchive.
std::atomic<int> kgbLegacyAbortFlag(0);
struct kgbLegacyAbort{};

extern "C" {
#define KGB_LEGACY(n) void kgbcompress##n(FILE *, char *, unsigned long long); void setMode##n(char); void kgbdecompress##n(FILE *, char *, unsigned long long); void kgbfinish##n();
KGB_LEGACY(0) KGB_LEGACY(1) KGB_LEGACY(2) KGB_LEGACY(3) KGB_LEGACY(4) KGB_LEGACY(5) KGB_LEGACY(6) KGB_LEGACY(7)
#define KGB_BLOCK(n) int kgbBlockVersion##n(void); size_t kgbBlockBound##n(int, size_t); unsigned long long kgbBlockMemory##n(int); \
	int kgbBlockCompress##n(int, const void *, size_t, void *, size_t, size_t *); int kgbBlockDecompress##n(int, const void *, size_t, void *, size_t);
KGB_BLOCK(7) KGB_BLOCK(8) KGB_BLOCK(9)
}

struct Sym{ const char *name; void *fn; };
struct Mod{ const Sym *syms; int n; void (*finish)(); };

//the entry points of the legacy compressors, with the abort check in front
#define KGB_TRAMP(n) static void kgbtc##n(FILE *f, char *b, unsigned long long l){ if(kgbLegacyAbortFlag.load(std::memory_order_relaxed)) throw kgbLegacyAbort(); kgbcompress##n(f, b, l); } \
	static void kgbtd##n(FILE *f, char *b, unsigned long long l){ if(kgbLegacyAbortFlag.load(std::memory_order_relaxed)) throw kgbLegacyAbort(); kgbdecompress##n(f, b, l); }
KGB_TRAMP(0) KGB_TRAMP(1) KGB_TRAMP(2) KGB_TRAMP(3) KGB_TRAMP(4) KGB_TRAMP(5) KGB_TRAMP(6) KGB_TRAMP(7)
#define LEG(n) {"kgbcompress", (void*)&kgbtc##n}, {"setMode", (void*)&setMode##n}, {"kgbdecompress", (void*)&kgbtd##n}
#define BLK(n) {"kgbBlockVersion", (void*)&kgbBlockVersion##n}, {"kgbBlockBound", (void*)&kgbBlockBound##n}, {"kgbBlockMemory", (void*)&kgbBlockMemory##n}, \
	{"kgbBlockCompress", (void*)&kgbBlockCompress##n}, {"kgbBlockDecompress", (void*)&kgbBlockDecompress##n}

static const Sym s0[] = {LEG(0)}, s1[] = {LEG(1)}, s2[] = {LEG(2)}, s3[] = {LEG(3)}, s4[] = {LEG(4)}, s5[] = {LEG(5)}, s6[] = {LEG(6)};
static const Sym s7[] = {LEG(7), BLK(7)}, s8[] = {BLK(8)}, s9[] = {BLK(9)};

static const Mod mods[10] = {
	{s0, 3, &kgbfinish0}, {s1, 3, &kgbfinish1}, {s2, 3, &kgbfinish2}, {s3, 3, &kgbfinish3}, {s4, 3, &kgbfinish4},
	{s5, 3, &kgbfinish5}, {s6, 3, &kgbfinish6}, {s7, 8, &kgbfinish7}, {s8, 5, NULL}, {s9, 5, NULL}
};

int kgbCodecModule(const std::wstring &n){
	if(n == L"kgbzstd.dll")
		return 9;
	if(n.size() == 8 && n.compare(0, 3, L"paq") == 0 && n.compare(4, 4, L".dll") == 0 && n[3] >= L'0' && n[3] <= L'8')
		return (int)(n[3] - L'0');
	return -1;
}

void *kgbCodecSymbol(int m, const char *name){
	if(m < 0 || m > 9)
		return NULL;
	for(int i = 0; i < mods[m].n; i++)
		if(strcmp(mods[m].syms[i].name, name) == 0)
			return mods[m].syms[i].fn;
	return NULL;
}

void kgbCodecFinish(int m){
	if(m >= 0 && m <= 9 && mods[m].finish)
		mods[m].finish();
}
