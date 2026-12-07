// paq7_wrap.cpp - compiles src/paq7/paq7.cpp (legacy interface and block API of algorithm 7) into the executable.
// Renamed with -D options (see linux/CMakeLists.txt): kgbcompress -> kgbcompress7, kgbBlockCompress -> kgbBlockCompress7 ...
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <ctype.h>
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <new>
#include <memory>
#include <emmintrin.h>

#define __int64 long long
#define __declspec(x)
#define __cdecl
#define APIENTRY
#define TRUE 1
#define DLL_PROCESS_DETACH 0
#define KGB_BLOCK_STATIC
typedef int BOOL;
typedef void *HMODULE;
typedef void *LPVOID;
typedef uint32_t DWORD;

//paq7.cpp keeps its own code in namespace kgbpaq7
#include "../../src/paq7/paq7.cpp"

extern "C" void kgbfinish7(){
	DllMain(0, DLL_PROCESS_DETACH, 0);
	kgbpaq7::e = NULL;
}
