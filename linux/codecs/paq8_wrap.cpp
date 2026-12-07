// paq8_wrap.cpp - compiles src/paq8/paq8.cpp (block API of algorithm 8, paq8l) into the executable.
// Renamed with -D options (see linux/CMakeLists.txt): kgbBlockCompress -> kgbBlockCompress8 ...
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <new>
#include <memory>
#include <vector>
#include <emmintrin.h>

#define __declspec(x)
#define __cdecl
#define KGB_BLOCK_STATIC

//paq8.cpp keeps its own code in namespace kgbpaq8
#include "../../src/paq8/paq8.cpp"
