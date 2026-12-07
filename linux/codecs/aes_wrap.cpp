// aes_wrap.cpp - compiles src/aes/AES.cpp (Chris Lomont's AES, used by the legacy format v2 for passwords).
// The code takes unsigned long for a 32-bit word, as it is on Windows (LLP64); long is 64 bits on Linux (LP64),
// so inside this file "long" is int. AES.h itself uses the fixed width type AES_NBLOCKS.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <fstream>
#include <iostream>
#include <stdint.h>
//intrinsics of the Microsoft compiler used by AES.cpp (32-bit rotations)
static inline uint32_t _rotl(uint32_t x, int n){ return (x << n) | (x >> (32 - n)); }
static inline uint32_t _rotr(uint32_t x, int n){ return (x >> n) | (x << (32 - n)); }
#define long int
#include "../../src/aes/AES.cpp"
