#pragma once
// Memory (MB) of one Zstandard compression context for the modes 0..9 of KGB3 (levels 1..22).
// Zstandard shrinks its tables to the size of the input, so the need depends on the block size: with the default
// 4 MiB blocks mode 9 takes 66 MB, not the 642 MB of a 64 MiB block. Used for the automatic number of threads and
// for the estimates in the dialogs. Values: ZSTD_estimateCCtxSize_usingCParams() of zstd 1.5.7, rounded up.
inline unsigned kgbZstdModelMB(int mode, unsigned blockMiB){
	static const unsigned mb[4][10] = {
		{1, 2, 4, 7, 13, 13, 17, 17, 18, 18},		//blocks up to 1 MiB
		{1, 2, 4, 7, 13, 49, 65, 49, 50, 66},		//up to 4 MiB
		{1, 2, 4, 7, 13, 49, 65, 49, 82, 258},		//up to 16 MiB
		{1, 2, 4, 7, 13, 49, 65, 49, 82, 706}};		//larger (up to 256 MiB)
	if(mode < 0) mode = 0;
	if(mode > 9) mode = 9;
	return mb[blockMiB <= 1 ? 0 : (blockMiB <= 4 ? 1 : (blockMiB <= 16 ? 2 : 3))][mode];
}
