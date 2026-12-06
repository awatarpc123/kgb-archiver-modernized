// kgb_block_api.h - thread-safe block compression API of the KGB Archiver 2 algorithm DLLs
//
// Implemented (and exported with exactly these names, extern "C", __cdecl) by
//   paq7.dll     (PAQ7  - the algorithm 7 of KGB Archiver 2, modes 0..9)
//   paq8.dll     (PAQ8L - modes 0..9 map to paq8l levels 1..8, see src\paq8\paq8.cpp)
//   kgbzstd.dll  (Zstandard - modes 0..9 map to zstd levels 1,3,5,7,9,12,15,17,19,22)
//
// Every function is thread-safe and reentrant: any number of threads may call any function
// concurrently, with no shared mutable state between calls. Each call creates a fresh model,
// so the output depends ONLY on (mode, input bytes). Output is byte-identical between x86 and
// x64 builds, and a block written by one build can be decoded by the other.
//
// Block formats (for paq7/paq8 the first byte is a tag):
//   paq7, paq8 : [0] raw stored bytes follow (incompressible block, size = inLen+1)
//                [1] arithmetic coded stream follows
//                -> the compressed size never exceeds inLen+1 (== kgbBlockBound)
//   kgbzstd    : one plain zstd frame (size <= ZSTD_compressBound(inLen))
// The container (stage C2) stores the exact original size of every block itself.
#ifndef KGB_BLOCK_API_H
#define KGB_BLOCK_API_H

#include <stddef.h>

#define KGB_BLOCK_API_VERSION 1

// The implementations are compiled either into a DLL (exported) or, with KGB_BLOCK_STATIC, straight into an
// executable (the self extracting stubs of stage C2).
#ifdef KGB_BLOCK_STATIC
#define KGB_BLOCK_EXPORT
#else
#define KGB_BLOCK_EXPORT __declspec(dllexport)
#endif

// return codes of kgbBlockCompress / kgbBlockDecompress
#define KGB_BLOCK_OK            0
#define KGB_BLOCK_ERR_PARAM     1   // invalid argument (null pointer, size too big, ...)
#define KGB_BLOCK_ERR_SMALL     2   // output buffer too small (compress: outCap < kgbBlockBound)
#define KGB_BLOCK_ERR_CORRUPT   3   // the compressed data is damaged / has the wrong length
#define KGB_BLOCK_ERR_NOMEM     4   // out of memory (a model of this mode did not fit)
#define KGB_BLOCK_ERR_INTERNAL  5   // unexpected failure

typedef int    (__cdecl *kgbBlockVersion_t)(void);                        // returns KGB_BLOCK_API_VERSION
typedef size_t (__cdecl *kgbBlockBound_t)(int mode, size_t inLen);        // max compressed size for inLen
typedef unsigned long long (__cdecl *kgbBlockMemory_t)(int mode);          // approx peak bytes used by ONE concurrent call
typedef int    (__cdecl *kgbBlockCompress_t)(int mode, const void* in, size_t inLen, void* out, size_t outCap, size_t* outLen);   // 0 = ok
typedef int    (__cdecl *kgbBlockDecompress_t)(int mode, const void* in, size_t inLen, void* out, size_t outLen);               // 0 = ok, outLen = exact original size (stored by the container)

// Exported names of the DLLs: kgbBlockVersion, kgbBlockBound, kgbBlockMemory, kgbBlockCompress, kgbBlockDecompress
// mode is clamped to 0..9. kgbBlockMemory(mode) counts the model/context memory of one call
// (not the caller's input and output buffers).

#endif
