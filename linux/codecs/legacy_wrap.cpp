// legacy_wrap.cpp - compiles one of the legacy compressors src/paq0 ... src/paq6 into the executable.
//
// On Windows every compressor is a DLL (paqN.dll) that exports kgbcompress / setMode / kgbdecompress. Here the same
// sources are linked in: each one is wrapped in its own namespace (they all define classes with the same names) and its
// three entry points are renamed with -D options (kgbcompress -> kgbcompress3 ...), see linux/CMakeLists.txt.
// Compile definitions: KGB_PAQ_N (the number), KGB_NS (namespace), KGB_FINISH (name of the "unload" function).
//
// The sources are the unchanged Windows ones; this file only supplies what they take from <windows.h>.
// The standard headers are included first, so that the names the sources define (#define hash ___hash in paq5/paq6)
// cannot disturb them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cmath>
#include <ctime>
#include <cassert>
#include <new>
#include <string>
#include <vector>
#include <algorithm>
#include <map>
#include <memory>

#define __int64 long long
#define __declspec(x)
#define APIENTRY
#define TRUE 1
#define DLL_PROCESS_DETACH 0
typedef int BOOL;
typedef void *HMODULE;
typedef void *LPVOID;
typedef uint32_t DWORD;

#define KGB_STR2(x) #x
#define KGB_INC1(n) KGB_STR2(../../src/paq##n/paq##n.cpp)
#define KGB_INC(n) KGB_INC1(n)

namespace KGB_NS {
#include KGB_INC(KGB_PAQ_N)
}

//what DllMain(DLL_PROCESS_DETACH) does on Windows when the DLL is unloaded: flush the arithmetic coder to the archive.
//Afterwards the compressor starts from scratch with the next call (the previous instance is not freed: the legacy
//destructors write to the archive, and the process is short lived).
extern "C" void KGB_FINISH(){
	KGB_NS::DllMain(0, DLL_PROCESS_DETACH, 0);
#if KGB_PAQ_N == 6
	KGB_NS::kgbEnc = NULL;
#elif KGB_PAQ_N >= 1
	KGB_NS::e = NULL;
#endif
}
