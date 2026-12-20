// kgb2_console.cpp : Defines the entry point for the console application.
//

#include "stdafx.h"
#include <time.h>
#include <conio.h>
#include <io.h>
#include <fcntl.h>
#include "..\\compress.cpp"

#define HEADER L"KGB Archiver 2 console (format v2 and v3)\t(c)2005-2007 Tomasz Pawlak\n\n"
#define USAGE L"To compress:\n\tkgb2_console [-ax] [-my] [-c] [-tN] [-bN] [-s] [-p | -Ppassword] archive file_or_directory ...\nTo decompress:\n\tkgb2_console [-tN] [-p | -Ppassword] [-ddestination] archive\nTo list:\n\tkgb2_console [-p | -Ppassword] -l archive\nTo test:\n\tkgb2_console [-tN] [-p | -Ppassword] -v archive\n\n a - number of algorithm: 0 (no compression), 1-6 (PAQ1-PAQ6), 7 (PAQ7), 8 (PAQ8), 9 (ZSTD)\n m - number of compression mode, see table below\n c - compatibility: algorithm 7 writes the old KGB Archiver 2 format (single thread, readable by the 2008 program)\n t - number of threads (format v3, default 0 = automatic)\n b - block size in MiB, 1-256 (format v3, default 16, ZSTD 4)\n s - create a self extracting archive\n p - ask for a password (interactive)\n P - password given on the command line (VISIBLE in the process list of the system!)\n\n Algorithms 0-6 always write the old KGB2 format. Algorithm 7 writes the multithreaded KGB3 format\n (unless -c), algorithms 8 and 9 only exist in KGB3. KGB3 stores relative paths, directories are\n archived recursively. KGB3 archives are encrypted with AES-256-GCM, the key comes from PBKDF2-SHA256.\n\n"
#define MEMORY_USAGE L"Memory usage\n-----------------------------------------\n-a1 -  49MB, -my option ignored (default)\n-a2 -  51MB, -my option ignored\n-a3 - 192MB, -my option ignored\n-a4 - 335MB, -my option ignored\n-a5 - 358MB, -my option ignored\n-a6 -m from 0 (4MB) to 9 (1600MB)\n-a7 -m from 0 (22MB) to 9 (940MB) per thread\n-a8 -m from 0 to 9, PAQ8 level m+1 (limited to 8), about 170MB (m=0) to 1.5GB (m=7+) per thread\n-a9 -m from 0 (zstd 1) to 9 (zstd 22), 1MB to about 1GB per thread\n"

//reads a password of any length from the console (Unicode)
//absolute path (the destination option changes the current directory)
std::wstring absPath(const std::wstring &p){
	DWORD n = GetFullPathNameW(p.c_str(), 0, NULL, NULL);
	if(n == 0)
		return p;
	std::vector<wchar_t> b(n + 1);
	n = GetFullPathNameW(p.c_str(), n + 1, &b[0], NULL);
	return std::wstring(&b[0], n);
}

std::wstring getPasswdW(){
	std::wstring pw;
	wprintf(L"Enter password: ");
	DWORD mode;
	if(!GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode)){
		//input is redirected or there is no console: read one line from the stream, never wait forever
		wchar_t line[1024];
		if(!fgetws(line, 1024, stdin)){
			wprintf(L"\nNo password given (end of input).\n");
			exit(1);
		}
		pw = line;
		while(!pw.empty() && (pw[pw.size()-1] == L'\n' || pw[pw.size()-1] == L'\r'))
			pw.erase(pw.size()-1);
		putwchar(L'\n');
		return pw;
	}
	for(;;){
		wint_t c = _getwch();
		if(c == WEOF){
			wprintf(L"\nNo password given (end of input).\n");
			exit(1);
		}
		if(c == L'\r' || c == L'\n'){
			putwchar(L'\n');
			break;
		}
		if(c == 3){ //Ctrl+C
			putwchar(L'\n');
			exit(1);
		}
		if(c == 8){
			if(!pw.empty()){
				pw.erase(pw.size()-1);
				wprintf(L"\b \b");
			}
			continue;
		}
		if(c == 0 || c == 0xE0){ //function key: skip the second code
			_getwch();
			continue;
		}
		pw += (wchar_t)c;
		putwchar(L'*');
	}
	return pw;
}

const wchar_t *algoName(int a){
	static const wchar_t *n[] = {L"none", L"PAQ1", L"PAQ2", L"PAQ3", L"PAQ4", L"PAQ5", L"PAQ6", L"PAQ7", L"PAQ8", L"ZSTD"};
	return (a >= 0 && a <= 9) ? n[a] : L"?";
}

//prints the error of a finished operation, returns the exit code of the program
int reportError(DWORD exitCode){
	std::wstring d = kgbDetail();
	switch((int)exitCode){
		case KGB_ERROR_WRONG_PASSWORD: wprintf(L"\rWrong password!                         \n"); break;
		case KGB_ERROR_BROKEN_ARCHIVE: wprintf(L"\rArchive is broken!                         \n"); break;
		case KGB_ERROR_AUTH_FAILED: wprintf(L"\rAuthentication failed (AES-GCM): the archive was modified or is damaged.      \n"); break;
		case KGB_ERROR_CHECKSUM: wprintf(L"\rChecksum error: the archive is damaged.      \n"); break;
		case KGB_ERROR_NO_MEMORY: wprintf(L"\rNot enough memory (try fewer threads, a smaller block size or a lower mode).      \n"); break;
		case KGB_ERROR_CANCELLED: wprintf(L"\rCancelled.      \n"); break;
		case KGB_ERROR_BLOCK_DLL: wprintf(L"\rCannot load the compression module.      \n"); break;
		case KGB_ERROR_UNSUPPORTED: wprintf(L"\rUnsupported archive or parameters.      \n"); break;
		case KGB_ERROR_BAD_PATH: wprintf(L"\rUnsafe or invalid path in the archive.      \n"); break;
		case KGB_ERROR_INCOMPLETE: wprintf(L"\rThe archive is incomplete.      \n"); break;
		case KGB_ERROR_BAD_ARGS: wprintf(L"\rInvalid arguments.      \n"); break;
		case KGB_ERROR_SFX_NOT_FOUND: wprintf(L"\rSFX module (stub) not found!      \n"); break;
		case KGB_ERROR_SFX_TOO_BIG: wprintf(L"\rThe self extracting archive would exceed 4 GB and Windows could not start it. Create it without -s.      \n"); break;
		default: wprintf(L"\rUndefinied error, code: %d                         \n", exitCode); break;
	}
	if(!d.empty())
		wprintf(L"  %s\n", d.c_str());
	return 1;
}

int _tmain(int argc, _TCHAR* argv[])
{
	compressInfo cmsi;
	clock_t benchmark;
	HANDLE hThread;
	DWORD exitCode;

	_setmode(_fileno(stdout), _O_U8TEXT); //UTF-8 output: file names of any language, also when redirected
	wprintf(HEADER);

	//--- options ---
	bool askPass = false, havePass = false, list = false, verify = false;
	std::wstring password, dest;
	std::vector<std::wstring> positional;
	for(int i=1;i<argc;i++){
		if(argv[i][0] == '-' && argv[i][1] != 0){
			switch(argv[i][1]){
				case 'a': cmsi.algorithm = argv[i][2]-'0'; break;
				case 'm': cmsi.algoMode = argv[i][2]-'0'; break;
				case 'p': askPass = true; break;
				case 'P': password = argv[i]+2; havePass = true; break;
				case 'c': cmsi.compat = true; break;
				case 't': cmsi.threads = _wtoi(argv[i]+2); break;
				case 'b': cmsi.blockMiB = _wtoi(argv[i]+2); break;
				case 's': cmsi.sfx = true; break;
				case 'l': list = true; break;
				case 'v': verify = true; break;
				case 'd': dest = argv[i]+2; break;
				default: wprintf(L"Unrecognized option: %s\n", argv[i]); return 1;
			}
		}else
			positional.push_back(argv[i]);
	}
	if(cmsi.algorithm < 0 || cmsi.algorithm > 9){
		wprintf(L"Unsupported algorithm\n");
		return 1;
	}

	if(list || verify || positional.size() == 1){ //list / test / decompress
		if(positional.size() != 1){
			wprintf(L"%s%s", USAGE, MEMORY_USAGE);
			return 1;
		}
		cmsi.archiveName = absPath(positional[0]);
		int rc = readHeader(cmsi.archiveName, &cmsi);
		if(rc != 0){
			if(rc == KGB_ERROR_BROKEN_ARCHIVE && kgbDetail().empty())
				wprintf(L"Archive is broken!\n");
			else
				reportError((DWORD)rc);
			return 1;
		}
		if(cmsi.encryption.enabled){
			if(havePass)
				cmsi.encryption.setPasswordW(password);
			else{
				password = getPasswdW();
				cmsi.encryption.setPasswordW(password);
			}
		}
		if(cmsi.version == 3 && cmsi.encryption.enabled){
			rc = kgb3LoadTables(cmsi);
			if(rc != 0)
				return reportError((DWORD)rc);
		}

		if(list){
			if(cmsi.version == 3){
				const Kgb3Info &v = cmsi.v3;
				wprintf(L"Archive %s: KGB3 format, algorithm %s, mode %d, block size %u MiB, %llu block(s), %s%s\n", cmsi.archiveName.c_str(),
					algoName(v.algorithm), v.mode, v.blockSize >> 20, (unsigned long long)v.blockCount, cmsi.encryption.enabled ? L"encrypted (AES-256-GCM)" : L"not encrypted", cmsi.sfx ? L", self extracting" : L"");
				wprintf(L"%llu file(s), %llu director%s, %llu bytes\n\n", (unsigned long long)v.fileCount, (unsigned long long)v.dirCount, v.dirCount == 1 ? L"y" : L"ies", (unsigned long long)v.totalRaw);
				for(size_t i=0;i<v.entries.size();i++){
					const Kgb3Entry &e = v.entries[i];
					FILETIME ft = kgb3U64ToFileTime(e.mtime), lt;
					SYSTEMTIME st;
					FileTimeToLocalFileTime(&ft, &lt);
					FileTimeToSystemTime(&lt, &st);
					if(e.isDir)
						wprintf(L"%04d-%02d-%02d %02d:%02d  %12s  %s\\\n", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, L"<DIR>", e.path.c_str());
					else
						wprintf(L"%04d-%02d-%02d %02d:%02d  %12llu  %s\n", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, (unsigned long long)e.size, e.path.c_str());
				}
			}else{
				wprintf(L"Archive %s: KGB%d format, algorithm %s, mode %d%s, %d file(s)\n\n", cmsi.archiveName.c_str(), cmsi.version, algoName(cmsi.algorithm), cmsi.algoMode, cmsi.encryption.enabled ? L", encrypted" : L"", (int)cmsi.files.size());
				for(size_t i=0;i<cmsi.files.size();i++)
					wprintf(L"%12lld  %s\n", (long long)cmsi.files[i].size, cmsi.files[i].name);
			}
			return 0;
		}

		if(!dest.empty()){
			std::wstring d = kgb3Ext(dest);
			if(!kgb3EnsureDir(d) || !SetCurrentDirectoryW(dest.c_str())){
				wprintf(L"Cannot use the destination directory %s\n", dest.c_str());
				return 1;
			}
		}

		benchmark = clock();
		const wchar_t *verb = verify ? L"Testing" : L"Extracting";
		wprintf(L"%s archive %s...", verb, cmsi.archiveName.c_str());
		bool threadsShown = false;
		hThread = CreateThread(NULL, NULL, verify ? &testArchive : &extractArchive, &cmsi, NULL, NULL);
		while(WaitForSingleObject(hThread, 500) == WAIT_TIMEOUT){
			if(!threadsShown && compressStatus.threads != 0){
				wprintf(L"\n%u thread(s), block size %u MiB\n", compressStatus.threads, compressStatus.blockMiB);
				threadsShown = true;
			}
			wprintf(L"\r%s archive %s... %5.2f%%", verb, cmsi.archiveName.c_str(), (float)(compressStatus.done_all*100)/(float)compressStatus.uncompressed_all);
		}
		GetExitCodeThread(hThread, &exitCode);
		if(!threadsShown && compressStatus.threads != 0)
			wprintf(L"\n%u thread(s), block size %u MiB\n", compressStatus.threads, compressStatus.blockMiB);
		if(exitCode == 0){
			wprintf(L"\r%s, speed: %.2fKB/s   \n", verify ? L"Archive is OK" : L"Archive extracted", ((float)compressStatus.uncompressed_all/1024.0f)/((float)(clock()-benchmark)/1000.0f));
			return 0;
		}
		return reportError(exitCode);
	}else if(positional.size() >= 2){//compress
		cmsi.archiveName = absPath(positional[0]);
		if(cmsi.encryption.enabled || askPass || havePass){
			if(!havePass)
				password = getPasswdW();
			cmsi.encryption.enabled = true;
			cmsi.encryption.setPasswordW(password);
		}
		if(cmsi.sfx && cmsi.algorithm != 7 && cmsi.algorithm != 8 && cmsi.algorithm != 9 && cmsi.algorithm > 7){
			wprintf(L"Invalid algorithm for a self extracting archive\n");
			return 1;
		}
		bool v3 = cmsi.wantV3();
		int missing = 0;
		for(size_t i=1;i<positional.size();i++){
			if(v3){
				int err = kgb3AddPath(cmsi, positional[i]);
				if(err != 0){
					wprintf(L"Cannot access %s (error %d), skipping\n", positional[i].c_str(), err);
					missing++;
				}
			}else
				cmsi.insertFile(positional[i]);
		}
		if(v3 ? cmsi.sources.empty() : cmsi.files.empty()){
			wprintf(L"Nothing to compress\n");
			return 1;
		}
		wprintf(L"Creating archive %s (%s, format %s)...", cmsi.archiveName.c_str(), algoName(cmsi.algorithm), v3 ? L"KGB3" : L"KGB2");
		//the size of the archive is not known in advance: warn (a script must not stop at a question)
		{
			unsigned long long total = 0;
			for(size_t k = 0; k < cmsi.sources.size(); k++)
				if(!cmsi.sources[k].e.isDir)
					total += cmsi.sources[k].e.size;
			for(size_t k = 0; k < cmsi.files.size(); k++)
				if(!(cmsi.files[k].attrib & _A_SUBDIR))
					total += (unsigned long long)cmsi.files[k].size;
			std::wstring folder = cmsi.archiveName;
			std::wstring::size_type slash = folder.find_last_of(L"\\/");
			folder = slash == std::wstring::npos ? std::wstring(L".\\") : folder.substr(0, slash + 1);
			ULARGE_INTEGER avail;
			if(GetDiskFreeSpaceExW(folder.c_str(), &avail, NULL, NULL) && avail.QuadPart < total)
				wprintf(L"\nWarning: the input takes %.1f GB, only %.1f GB are free on the destination disk.\n", total / 1073741824.0, avail.QuadPart / 1073741824.0);
			if(cmsi.sfx && total >= (1ULL << 32))
				wprintf(L"\nWarning: Windows cannot start a program larger than 4 GB, the self extracting archive may be useless (create it without -s).\n");
		}
		hThread = CreateThread(NULL, NULL, &createArchive, &cmsi, NULL, NULL);
		benchmark = clock();
		bool threadsShown = false;
		while(WaitForSingleObject(hThread, 500) == WAIT_TIMEOUT){
			if(!threadsShown && compressStatus.threads != 0){
				wprintf(L"\n%u thread(s), block size %u MiB\n", compressStatus.threads, compressStatus.blockMiB);
				threadsShown = true;
			}
			wprintf(L"\rCreating archive %s... %5.2f%%",  cmsi.archiveName.c_str(), (float)(compressStatus.done_all*100)/(float)compressStatus.uncompressed_all);
		}
		GetExitCodeThread(hThread, &exitCode);
		if(!threadsShown && compressStatus.threads != 0)
			wprintf(L"\n%u thread(s), block size %u MiB\n", compressStatus.threads, compressStatus.blockMiB);
		for(size_t i=0;i<cmsi.skippedPaths.size();i++)
			wprintf(L"Skipped: %s\n", cmsi.skippedPaths[i].c_str());
		if(exitCode == 0){
			wprintf(L"\rArchive created, ratio: %.2f%%, speed: %.2fKB/s\n", (float)(compressStatus.compressed_all*100)/(float)compressStatus.uncompressed_all, ((float)compressStatus.uncompressed_all/1024.0f)/((float)(clock()-benchmark)/1000.0f));
			return 0;
		}
		return reportError(exitCode);
	}else
		wprintf(L"%s%s", USAGE, MEMORY_USAGE);

	return 0;
}
