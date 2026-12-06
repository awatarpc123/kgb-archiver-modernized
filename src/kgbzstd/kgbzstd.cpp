// kgbzstd.cpp - Zstandard block compression DLL for KGB Archiver 2 (stage C1)
//
// Wraps zstd 1.5.7 (third_party\zstd\lib, BSD/GPLv2, compiled statically into this DLL, single threaded)
// in the thread-safe block API of src\common\kgb_block_api.h.
//
//  - every call creates its own ZSTD_CCtx / ZSTD_DCtx (no shared state, nothing thread local);
//  - ZSTD_compress2() one-shot with the source size known: zstd then picks the window / table sizes from the
//    block size, so the window of the frame (and the memory the decoder needs) never exceeds the block size.
//    No --long mode (long distance matching), no checksum, no dictionary, nbWorkers = 0 (the library is built
//    without ZSTD_MULTITHREAD).  The output depends only on (level, input bytes) and is identical on x86 and x64.
//  - decompression refuses frames that need a window bigger than 2^27 (128 MB).
//
// mode -> zstd level:   0   1   2   3   4    5    6    7    8    9
//                       1   3   5   7   9   12   15   17   19   22
#define ZSTD_STATIC_LINKING_ONLY
#include "zstd.h"
#include "zstd_errors.h"
#include "../common/kgb_block_api.h"

static const int kLevels[10] = {1, 3, 5, 7, 9, 12, 15, 17, 19, 22};

// kgbBlockMemory() assumes blocks of up to this size (the parameters of zstd depend on the source size)
static const unsigned long long kMemoryBlockAssumption = 64ull << 20;

static int levelFor(int mode) {
  if (mode < 0) mode = 0;
  if (mode > 9) mode = 9;
  return kLevels[mode];
}

extern "C" __declspec(dllexport) int __cdecl kgbBlockVersion(void) {
  return KGB_BLOCK_API_VERSION;
}

extern "C" __declspec(dllexport) size_t __cdecl kgbBlockBound(int mode, size_t inLen) {
  (void)mode;
  return ZSTD_compressBound(inLen);
}

// Compression context of one call, for blocks up to 64 MB (smaller blocks need less).
extern "C" __declspec(dllexport) unsigned long long __cdecl kgbBlockMemory(int mode) {
  ZSTD_compressionParameters cp = ZSTD_getCParams(levelFor(mode), kMemoryBlockAssumption, 0);
  size_t s = ZSTD_estimateCCtxSize_usingCParams(cp);
  return ZSTD_isError(s) ? 0ull : (unsigned long long)s;
}

extern "C" __declspec(dllexport) int __cdecl kgbBlockCompress(int mode, const void* in, size_t inLen, void* out, size_t outCap, size_t* outLen) {
  if (!outLen) return KGB_BLOCK_ERR_PARAM;
  *outLen = 0;
  if ((!in && inLen) || (!out && outCap)) return KGB_BLOCK_ERR_PARAM;
  static const char dummy = 0;
  if (!in) in = &dummy;
  if (!out) out = (void*)&dummy;
  ZSTD_CCtx* c = ZSTD_createCCtx();
  if (!c) return KGB_BLOCK_ERR_NOMEM;
  int rc = KGB_BLOCK_OK;
  size_t r = ZSTD_CCtx_setParameter(c, ZSTD_c_compressionLevel, levelFor(mode));
  if (!ZSTD_isError(r)) r = ZSTD_CCtx_setParameter(c, ZSTD_c_checksumFlag, 0);
  if (!ZSTD_isError(r)) r = ZSTD_compress2(c, out, outCap, in, inLen);
  if (ZSTD_isError(r)) {
    switch (ZSTD_getErrorCode(r)) {
      case ZSTD_error_dstSize_tooSmall: rc = KGB_BLOCK_ERR_SMALL; break;
      case ZSTD_error_memory_allocation: rc = KGB_BLOCK_ERR_NOMEM; break;
      default: rc = KGB_BLOCK_ERR_INTERNAL; break;
    }
  } else {
    *outLen = r;
  }
  ZSTD_freeCCtx(c);
  return rc;
}

extern "C" __declspec(dllexport) int __cdecl kgbBlockDecompress(int mode, const void* in, size_t inLen, void* out, size_t outLen) {
  (void)mode;
  if ((!in && inLen) || (!out && outLen)) return KGB_BLOCK_ERR_PARAM;
  static const char dummy = 0;
  if (!in) in = &dummy;
  if (!out) out = (void*)&dummy;
  ZSTD_DCtx* d = ZSTD_createDCtx();
  if (!d) return KGB_BLOCK_ERR_NOMEM;
  int rc = KGB_BLOCK_OK;
  size_t r = ZSTD_DCtx_setParameter(d, ZSTD_d_windowLogMax, 27);
  if (!ZSTD_isError(r)) r = ZSTD_decompressDCtx(d, out, outLen, in, inLen);
  if (ZSTD_isError(r)) {
    rc = (ZSTD_getErrorCode(r) == ZSTD_error_memory_allocation) ? KGB_BLOCK_ERR_NOMEM : KGB_BLOCK_ERR_CORRUPT;
  } else if (r != outLen) {
    rc = KGB_BLOCK_ERR_CORRUPT;  // the container stored the exact size: anything else is damage
  }
  ZSTD_freeDCtx(d);
  return rc;
}
