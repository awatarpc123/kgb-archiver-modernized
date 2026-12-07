# kgb - command line KGB Archiver 2 for Linux (x86-64).
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
#   sudo cmake --install build          (prefix /usr/local by default; -DCMAKE_INSTALL_PREFIX=/usr for packages)
#
# Needs: a C++17 compiler, CMake >= 3.16, OpenSSL (libcrypto) development files, pthreads.
# The compression code is the same source as the Windows DLLs (src/paq0 ... src/paq8, src/kgbzstd, third_party/zstd),
# linked into the executable (see codecs/*.cpp).
cmake_minimum_required(VERSION 3.16)
if(NOT PROJECT_NAME)
  project(kgb VERSION 2.2.1 LANGUAGES C CXX)
endif()

include(GNUInstallDirs)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
  message(FATAL_ERROR "kgb needs x86-64: the PAQ models use SSE2 and the archives must stay identical to the Windows build")
endif()
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

set(KGB_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
set(KGB_VERSION "${PROJECT_VERSION}")
# the legacy compressors rely on the behaviour of the Microsoft compiler for signed overflow and aliasing
set(KGB_CODEC_FLAGS -fwrapv -fno-strict-aliasing -w)

# --- legacy compressors paq0 ... paq6 (format KGB2) ---
set(KGB_OBJECTS)
foreach(n RANGE 0 6)
  add_library(kgb_paq${n} OBJECT codecs/legacy_wrap.cpp)
  target_compile_definitions(kgb_paq${n} PRIVATE KGB_PAQ_N=${n} KGB_NS=kgbleg${n} KGB_FINISH=kgbfinish${n}
    kgbcompress=kgbcompress${n} setMode=setMode${n} kgbdecompress=kgbdecompress${n})
  target_compile_options(kgb_paq${n} PRIVATE ${KGB_CODEC_FLAGS})
  list(APPEND KGB_OBJECTS $<TARGET_OBJECTS:kgb_paq${n}>)
endforeach()

# --- PAQ7 (legacy interface + block API), PAQ8 and Zstandard (block API, format KGB3) ---
add_library(kgb_paq7 OBJECT codecs/paq7_wrap.cpp)
target_compile_definitions(kgb_paq7 PRIVATE kgbcompress=kgbcompress7 setMode=setMode7 kgbdecompress=kgbdecompress7
  kgbBlockVersion=kgbBlockVersion7 kgbBlockBound=kgbBlockBound7 kgbBlockMemory=kgbBlockMemory7
  kgbBlockCompress=kgbBlockCompress7 kgbBlockDecompress=kgbBlockDecompress7)
add_library(kgb_paq8 OBJECT codecs/paq8_wrap.cpp)
target_compile_definitions(kgb_paq8 PRIVATE kgbBlockVersion=kgbBlockVersion8 kgbBlockBound=kgbBlockBound8
  kgbBlockMemory=kgbBlockMemory8 kgbBlockCompress=kgbBlockCompress8 kgbBlockDecompress=kgbBlockDecompress8)
add_library(kgb_kgbzstd OBJECT codecs/zstd_wrap.cpp)
target_compile_definitions(kgb_kgbzstd PRIVATE kgbBlockVersion=kgbBlockVersion9 kgbBlockBound=kgbBlockBound9
  kgbBlockMemory=kgbBlockMemory9 kgbBlockCompress=kgbBlockCompress9 kgbBlockDecompress=kgbBlockDecompress9)
target_include_directories(kgb_kgbzstd PRIVATE ${KGB_ROOT}/third_party/zstd/lib ${KGB_ROOT}/third_party/zstd/lib/common)
foreach(t kgb_paq7 kgb_paq8 kgb_kgbzstd)
  target_compile_options(${t} PRIVATE ${KGB_CODEC_FLAGS})
  list(APPEND KGB_OBJECTS $<TARGET_OBJECTS:${t}>)
endforeach()

# --- zstd 1.5.7 (the same files and options as src/kgbzstd/kgbzstd.vcxproj: single threaded, no assembler) ---
set(ZSTD_DIR ${KGB_ROOT}/third_party/zstd/lib)
set(ZSTD_SOURCES
  common/debug.c common/entropy_common.c common/error_private.c common/fse_decompress.c common/xxhash.c common/zstd_common.c
  compress/fse_compress.c compress/hist.c compress/huf_compress.c compress/zstd_compress.c compress/zstd_compress_literals.c
  compress/zstd_compress_sequences.c compress/zstd_compress_superblock.c compress/zstd_double_fast.c compress/zstd_fast.c
  compress/zstd_lazy.c compress/zstd_ldm.c compress/zstd_opt.c compress/zstd_preSplit.c
  decompress/huf_decompress.c decompress/zstd_ddict.c decompress/zstd_decompress.c decompress/zstd_decompress_block.c)
list(TRANSFORM ZSTD_SOURCES PREPEND ${ZSTD_DIR}/)
add_library(kgb_zstd OBJECT ${ZSTD_SOURCES})
target_include_directories(kgb_zstd PRIVATE ${ZSTD_DIR} ${ZSTD_DIR}/common)
target_compile_definitions(kgb_zstd PRIVATE ZSTD_DISABLE_ASM=1 ZSTD_LEGACY_SUPPORT=0 DEBUGLEVEL=0 ZSTD_STRIP_ERROR_STRINGS=0)
list(APPEND KGB_OBJECTS $<TARGET_OBJECTS:kgb_zstd>)

# --- AES of the legacy format ---
add_library(kgb_aes OBJECT codecs/aes_wrap.cpp)
target_compile_options(kgb_aes PRIVATE ${KGB_CODEC_FLAGS})
list(APPEND KGB_OBJECTS $<TARGET_OBJECTS:kgb_aes>)

add_library(kgb_registry OBJECT codecs/registry.cpp)
list(APPEND KGB_OBJECTS $<TARGET_OBJECTS:kgb_registry>)

# --- the program ---
add_executable(kgb kgb_main.cpp ${KGB_OBJECTS})
target_compile_definitions(kgb PRIVATE KGB_VERSION="${KGB_VERSION}" KGB_HAVE_V3_LINUX=1)
target_compile_options(kgb PRIVATE -fwrapv -fno-strict-aliasing -Wall -Wno-unused-function -Wno-sign-compare -Wno-parentheses -Wno-misleading-indentation -Wno-unused-variable -Wno-unused-but-set-variable -Wno-reorder)
target_include_directories(kgb PRIVATE ${KGB_ROOT}/src)
target_link_libraries(kgb PRIVATE OpenSSL::Crypto Threads::Threads)

# --- installation: binary, manual page (gzip -9n), copyright ---
install(TARGETS kgb RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
find_program(GZIP_PROGRAM gzip)
if(GZIP_PROGRAM)
  add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/kgb.1.gz
    COMMAND ${GZIP_PROGRAM} -9n -c ${CMAKE_CURRENT_LIST_DIR}/man/kgb.1 > ${CMAKE_CURRENT_BINARY_DIR}/kgb.1.gz
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/man/kgb.1 VERBATIM)
  add_custom_target(kgb_man ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/kgb.1.gz)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/kgb.1.gz DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
else()
  install(FILES ${CMAKE_CURRENT_LIST_DIR}/man/kgb.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
endif()
install(FILES ${CMAKE_CURRENT_LIST_DIR}/copyright DESTINATION ${CMAKE_INSTALL_DOCDIR})
