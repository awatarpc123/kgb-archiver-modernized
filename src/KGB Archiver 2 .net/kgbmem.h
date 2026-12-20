#pragma once
// Memory estimates (MB) used by the GUI dialogs for the archive format v3 (KGB3).
// The numbers are kgbBlockMemory(mode) of paq7.dll / paq8.dll / kgbzstd.dll (model memory of ONE concurrent block),
// rounded up. One worker thread needs this plus its input and output buffer (2 x block size).

#include "../common/kgb_zstd_mem.h"

inline int kgbBlockModelMB(int algorithm, int level, int blockMiB){
	static const int paq7[10] = {31, 33, 36, 44, 59, 90, 152, 283, 546, 1072};
	static const int paq8[10] = {43, 51, 66, 142, 248, 460, 884, 1732, 1732, 1732};
	if(level < 0) level = 0;
	if(level > 9) level = 9;
	return algorithm == 7 ? paq7[level] : (algorithm == 8 ? paq8[level] : (int)kgbZstdModelMB(level, blockMiB));
}

// memory of one worker thread of format v3 in MB
inline unsigned kgbThreadMB(int algorithm, int level, int blockMiB){
	return (unsigned)kgbBlockModelMB(algorithm, level, blockMiB) + 2u * (unsigned)blockMiB;
}

// number of threads the program picks by itself (the same rule as the engine: at most the CPUs and 70% of the free RAM,
// in a 32 bit process at most 1.5 GB); perThreadMB = kgbThreadMB(...)
inline unsigned kgbAutoThreads(unsigned perThreadMB){
	unsigned cpus = (unsigned)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
	if(cpus == 0) cpus = 1;
	if(perThreadMB == 0) perThreadMB = 1;
	MEMORYSTATUSEX ms;
	ms.dwLength = sizeof(ms);
	unsigned long long budget = 1ULL << 30;
	if(GlobalMemoryStatusEx(&ms))
		budget = ms.ullAvailPhys / 10 * 7;
	unsigned long long byMem = (budget >> 20) / perThreadMB;
	if(sizeof(void*) == 4 && byMem > 1536 / perThreadMB)
		byMem = 1536 / perThreadMB;
	unsigned long long t = cpus < byMem ? cpus : byMem;
	return t < 1 ? 1 : (unsigned)t;
}
