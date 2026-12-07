// zstd_wrap.cpp - compiles src/kgbzstd/kgbzstd.cpp (block API of algorithm 9) into the executable.
// Renamed with -D options (see linux/CMakeLists.txt): kgbBlockCompress -> kgbBlockCompress9 ...
#define __cdecl
#define KGB_BLOCK_STATIC
#include "../../src/kgbzstd/kgbzstd.cpp"
