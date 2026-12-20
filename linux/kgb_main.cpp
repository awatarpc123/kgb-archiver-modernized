// kgb_main.cpp - command line front end of KGB Archiver 2 for Linux ("kgb"), same options as kgb2_console.exe.
//
// Like src/kgb2_console/kgb2_console.cpp this file includes the whole engine (src/compress.cpp, which includes
// src/kgb3.cpp), so the archive code is the same as in the Windows build. Texts are UTF-8 (std::wstring in the engine
// is UTF-32 here, see win32_shim.h).
#include <locale.h>
#include <signal.h>
#include <sys/statvfs.h>
#include <termios.h>
#include <atomic>
#include <chrono>
#include "../src/compress.cpp"

#ifndef KGB_VERSION
#define KGB_VERSION "2.3.2"
#endif

#define HEADER "KGB Archiver 2 console (format v2 and v3), version " KGB_VERSION "\t(c)2005-2007 Tomasz Pawlak\n\n"
#define USAGE "To compress:\n\tkgb [-ax] [-my] [-c] [-tN] [-bN] [-p | -Ppassword] archive file_or_directory ...\nTo decompress:\n\tkgb [-tN] [-p | -Ppassword] [-ddestination] archive\nTo list:\n\tkgb [-p | -Ppassword] -l archive\nTo test:\n\tkgb [-tN] [-p | -Ppassword] -v archive\n\n a - number of algorithm: 0 (no compression), 1-6 (PAQ1-PAQ6), 7 (PAQ7), 8 (PAQ8), 9 (ZSTD)\n m - number of compression mode, see table below\n c - compatibility: algorithm 7 writes the old KGB Archiver 2 format (single thread, readable by the 2008 program)\n t - number of threads (format v3, default 0 = automatic)\n b - block size in MiB, 1-256 (format v3, default 16, ZSTD 4)\n p - ask for a password (interactive, nothing is echoed)\n P - password given on the command line (VISIBLE in the process list of the system!)\n s - self extracting archive: only available in the Windows version\n --version, --help\n\n Algorithms 0-6 always write the old KGB2 format. Algorithm 7 writes the multithreaded KGB3 format\n (unless -c), algorithms 8 and 9 only exist in KGB3. KGB3 stores relative paths, directories are\n archived recursively. KGB3 archives are encrypted with AES-256-GCM, the key comes from PBKDF2-SHA256.\n The old format (KGB2) has no directories; only the files are stored, with their relative paths.\n\n"
#define MEMORY_USAGE "Memory usage\n-----------------------------------------\n-a1 -  49MB, -my option ignored (default)\n-a2 -  51MB, -my option ignored\n-a3 - 192MB, -my option ignored\n-a4 - 335MB, -my option ignored\n-a5 - 358MB, -my option ignored\n-a6 -m from 0 (4MB) to 9 (1600MB)\n-a7 -m from 0 (22MB) to 9 (940MB) per thread\n-a8 -m from 0 to 9, PAQ8 level m+1 (limited to 8), about 170MB (m=0) to 1.5GB (m=7+) per thread\n-a9 -m from 0 (zstd 1) to 9 (zstd 22), 1MB to about 1GB per thread\n"

static bool g_tty = false;	//stdout is a terminal: show the progress line

static std::string U8(const std::wstring &w){ return kgbWToU8(w); }

static const char *algoName(int a){
	static const char *n[] = {"none", "PAQ1", "PAQ2", "PAQ3", "PAQ4", "PAQ5", "PAQ6", "PAQ7", "PAQ8", "ZSTD"};
	return (a >= 0 && a <= 9) ? n[a] : "?";
}

//names are shown with '/' (the archive has '\')
static std::string shownName(std::wstring n){
	for(size_t i = 0; i < n.size(); i++)
		if(n[i] == L'\\')
			n[i] = L'/';
	return U8(n);
}

static struct termios g_savedTermios;
static bool g_termiosSaved = false;
static void onSignal(int sig){
	if(g_termiosSaved)
		tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_savedTermios);
	signal(sig, SIG_DFL);
	raise(sig);
}

//password of any length (UTF-8); nothing is echoed when stdin is a terminal
static std::wstring readPassword(){
	fputs("Enter password: ", stderr);
	fflush(stderr);
	bool tty = isatty(STDIN_FILENO);
	if(tty && tcgetattr(STDIN_FILENO, &g_savedTermios) == 0){
		struct termios t = g_savedTermios;
		t.c_lflag &= ~(tcflag_t)ECHO;
		if(tcsetattr(STDIN_FILENO, TCSAFLUSH, &t) == 0){
			g_termiosSaved = true;
			signal(SIGINT, onSignal);
			signal(SIGTERM, onSignal);
		}
	}
	char *line = NULL;
	size_t cap = 0;
	ssize_t n = getline(&line, &cap, stdin);
	if(g_termiosSaved){
		tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_savedTermios);
		g_termiosSaved = false;
		signal(SIGINT, SIG_DFL);
		signal(SIGTERM, SIG_DFL);
	}
	if(tty || n < 0)
		fputc('\n', stderr);
	if(n < 0){
		fputs("No password given (end of input).\n", stderr);
		exit(1);
	}
	std::string pw(line, (size_t)n);
	if(!pw.empty() && pw[pw.size()-1] == '\n') pw.erase(pw.size()-1);
	if(!pw.empty() && pw[pw.size()-1] == '\r') pw.erase(pw.size()-1);
	SecureZeroMemory(line, cap);
	free(line);
	std::wstring w;
	if(!kgbU8ToW(pw, w)){
		fputs("The password is not valid UTF-8.\n", stderr);
		exit(1);
	}
	SecureZeroMemory(&pw[0], pw.size());
	return w;
}

//prints the error of a finished operation, returns the exit code of the program
static int reportError(DWORD exitCode){
	std::string d = U8(kgbDetail());
	const char *r = g_tty ? "\r" : "";
	switch((int)exitCode){
		case KGB_ERROR_WRONG_PASSWORD: fprintf(stderr, "%sWrong password!                         \n", r); break;
		case KGB_ERROR_BROKEN_ARCHIVE: fprintf(stderr, "%sArchive is broken!                         \n", r); break;
		case KGB_ERROR_AUTH_FAILED: fprintf(stderr, "%sAuthentication failed (AES-GCM): the archive was modified or is damaged.      \n", r); break;
		case KGB_ERROR_CHECKSUM: fprintf(stderr, "%sChecksum error: the archive is damaged.      \n", r); break;
		case KGB_ERROR_NO_MEMORY: fprintf(stderr, "%sNot enough memory (try fewer threads, a smaller block size or a lower mode).      \n", r); break;
		case KGB_ERROR_CANCELLED: fprintf(stderr, "%sCancelled.      \n", r); break;
		case KGB_ERROR_BLOCK_DLL: fprintf(stderr, "%sCannot load the compression module.      \n", r); break;
		case KGB_ERROR_UNSUPPORTED: fprintf(stderr, "%sUnsupported archive or parameters.      \n", r); break;
		case KGB_ERROR_BAD_PATH: fprintf(stderr, "%sUnsafe or invalid path in the archive.      \n", r); break;
		case KGB_ERROR_INCOMPLETE: fprintf(stderr, "%sThe archive is incomplete.      \n", r); break;
		case KGB_ERROR_BAD_ARGS: fprintf(stderr, "%sInvalid arguments.      \n", r); break;
		case KGB_ERROR_IO: fprintf(stderr, "%sInput/output error.      \n", r); break;
		default:
			if((int)exitCode > 0) fprintf(stderr, "%s%s (error %d)      \n", r, strerror((int)exitCode), (int)exitCode);
			else fprintf(stderr, "%sUndefinied error, code: %d                         \n", r, (int)exitCode);
			break;
	}
	if(!d.empty())
		fprintf(stderr, "  %s\n", d.c_str());
	return 1;
}

static double seconds(std::chrono::steady_clock::time_point t0){
	double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	return s < 0.001 ? 0.001 : s;
}

//runs createArchive / extractArchive / testArchive in a thread and shows the progress
static DWORD runJob(DWORD (*fn)(LPVOID), compressInfo *ci, const char *verb, const std::string &archive){
	std::atomic<int> finished(0);
	DWORD rc = 0;
	std::thread worker([&](){ rc = fn(ci); finished = 1; });
	bool threadsShown = false;
	if(g_tty)
		printf("%s archive %s...", verb, archive.c_str());
	else
		printf("%s archive %s...\n", verb, archive.c_str());
	fflush(stdout);
	int ticks = 0;
	while(!finished){
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		if(!threadsShown && compressStatus.threads != 0){
			printf("%s%u thread(s), block size %u MiB\n", g_tty ? "\n" : "", compressStatus.threads, compressStatus.blockMiB);
			threadsShown = true;
		}
		if(g_tty && ++ticks % 10 == 0){
			printf("\r%s archive %s... %5.2f%%", verb, archive.c_str(), (float)(compressStatus.done_all * 100) / (float)compressStatus.uncompressed_all);
			fflush(stdout);
		}
	}
	worker.join();
	if(!threadsShown && compressStatus.threads != 0)
		printf("%s%u thread(s), block size %u MiB\n", g_tty ? "\n" : "", compressStatus.threads, compressStatus.blockMiB);
	return rc;
}

//legacy format: the files of the sources (no directories) become the entries of the archive
//(the order is that of the command line, as in the Windows program, which the old format keeps: the order of the
//files decides what the compressor learns; the files found in a directory are sorted by name)
static void buildLegacyList(compressInfo &ci){
	for(size_t i = 0; i < ci.sources.size(); i++){
		const Kgb3Entry &e = ci.sources[i].e;
		if(e.isDir)
			continue;
		if(kgb3ToU16(e.path).size() > (size_t)KGB_MAX_NAME_CHARS){
			ci.skippedPaths.push_back(ci.sources[i].fullPath + L" (the name is longer than 259 characters, too long for the KGB2 format)");
			continue;
		}
		_wfinddatai64_t f;
		memset(&f, 0, sizeof(f));
		f.attrib = e.attrib;
		f.time_create = ((int64_t)e.ctime - KGB_FILETIME_EPOCH) / 10000000LL;
		f.time_access = ((int64_t)e.atime - KGB_FILETIME_EPOCH) / 10000000LL;
		f.time_write = ((int64_t)e.mtime - KGB_FILETIME_EPOCH) / 10000000LL;
		f.size = (long long)e.size;
		wcsncpy(f.name, e.path.c_str(), 259);
		f.srcIndex = (unsigned)kgbSourcePaths().size();
		kgbSourcePaths().push_back(ci.sources[i].fullPath);
		ci.files.push_back(f);
	}
}

//a path of the command line (native, '/') as the engine paths are written (with a backslash); false when it contains a backslash
static bool enginePath(const std::wstring &in, std::wstring &out){
	out = in;
	for(size_t i = 0; i < out.size(); i++){
		if(out[i] == L'\\')
			return false;
		if(out[i] == L'/')
			out[i] = L'\\';
	}
	return true;
}

int main(int argc, char **argv){
	if(setlocale(LC_CTYPE, "C.UTF-8") == NULL)
		setlocale(LC_CTYPE, "");
	g_tty = isatty(STDOUT_FILENO);

	compressInfo cmsi;
	bool askPass = false, havePass = false, list = false, verify = false, sfx = false;
	std::wstring password, dest;
	std::vector<std::wstring> positional;

	for(int i = 1; i < argc; i++){
		std::string a = argv[i];
		if(a == "--version"){
			printf("kgb %s\n", KGB_VERSION);
			return 0;
		}
		if(a == "--help" || a == "-h" || a == "-?"){
			printf("%s%s%s", HEADER, USAGE, MEMORY_USAGE);
			return 0;
		}
		std::wstring w;
		if(!kgbU8ToW(a, w)){
			fprintf(stderr, "The argument %d is not valid UTF-8.\n", i);
			return 1;
		}
		if(w.size() > 1 && w[0] == L'-'){
			const wchar_t *v = w.c_str() + 2;
			switch(w[1]){
				case L'a': cmsi.algorithm = (char)(w[2] - L'0'); break;
				case L'm': cmsi.algoMode = (char)(w[2] - L'0'); break;
				case L'p': askPass = true; break;
				case L'P': password = v; havePass = true; break;
				case L'c': cmsi.compat = true; break;
				case L't': cmsi.threads = (int)wcstol(v, NULL, 10); break;
				case L'b': cmsi.blockMiB = (int)wcstol(v, NULL, 10); break;
				case L's': sfx = true; break;
				case L'l': list = true; break;
				case L'v': verify = true; break;
				case L'd': dest = v; break;
				default: fprintf(stderr, "Unrecognized option: %s\n", a.c_str()); return 1;
			}
		}else
			positional.push_back(w);
	}
	if(sfx){
		fprintf(stderr, "Self extracting archives (-s) are only supported by the Windows version of KGB Archiver.\n");
		return 1;
	}
	if(cmsi.algorithm < 0 || cmsi.algorithm > 9){
		fprintf(stderr, "Unsupported algorithm\n");
		return 1;
	}

	if(list || verify || positional.size() == 1){ //list / test / decompress
		if(positional.size() != 1){
			printf("%s%s%s", HEADER, USAGE, MEMORY_USAGE);
			return 1;
		}
		std::wstring arch;
		if(!enginePath(positional[0], arch)){
			fprintf(stderr, "A backslash in the name of the archive is not supported: %s\n", U8(positional[0]).c_str());
			return 1;
		}
		cmsi.archiveName = kgb3Full(arch);
		std::string archiveShown = U8(positional[0]);
		int rc = readHeader(cmsi.archiveName, &cmsi);
		if(rc != 0){
			if(rc == KGB_ERROR_BROKEN_ARCHIVE && kgbDetail().empty())
				fprintf(stderr, "Archive is broken!\n");
			else
				reportError((DWORD)rc);
			return 1;
		}
		if(cmsi.encryption.enabled){
			if(!havePass)
				password = readPassword();
			cmsi.encryption.setPasswordW(password);
		}
		if(cmsi.version == 3 && cmsi.encryption.enabled){
			rc = kgb3LoadTables(cmsi);
			if(rc != 0)
				return reportError((DWORD)rc);
		}

		if(list){
			if(cmsi.version == 3){
				const Kgb3Info &v = cmsi.v3;
				printf("Archive %s: KGB3 format, algorithm %s, mode %d, block size %u MiB, %llu block(s), %s%s\n", archiveShown.c_str(),
					algoName(v.algorithm), v.mode, v.blockSize >> 20, (unsigned long long)v.blockCount, cmsi.encryption.enabled ? "encrypted (AES-256-GCM)" : "not encrypted", cmsi.sfx ? ", self extracting" : "");
				printf("%llu file(s), %llu director%s, %llu bytes\n\n", (unsigned long long)v.fileCount, (unsigned long long)v.dirCount, v.dirCount == 1 ? "y" : "ies", (unsigned long long)v.totalRaw);
				for(size_t i = 0; i < v.entries.size(); i++){
					const Kgb3Entry &e = v.entries[i];
					timespec ts = kgbFileTimeToTimespec(e.mtime);
					time_t tt = ts.tv_sec;
					struct tm tmv;
					localtime_r(&tt, &tmv);
					if(e.isDir)
						printf("%04d-%02d-%02d %02d:%02d  %12s  %s/\n", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, "<DIR>", shownName(e.path).c_str());
					else
						printf("%04d-%02d-%02d %02d:%02d  %12llu  %s\n", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, (unsigned long long)e.size, shownName(e.path).c_str());
				}
			}else{
				printf("Archive %s: KGB%d format, algorithm %s, mode %d%s, %d file(s)\n\n", archiveShown.c_str(), cmsi.version, algoName(cmsi.algorithm), cmsi.algoMode, cmsi.encryption.enabled ? ", encrypted" : "", (int)cmsi.files.size());
				for(size_t i = 0; i < cmsi.files.size(); i++)
					printf("%12lld  %s\n", (long long)cmsi.files[i].size, shownName(cmsi.files[i].name).c_str());
			}
			return 0;
		}

		if(!dest.empty()){
			std::wstring dd;
			if(!enginePath(dest, dd)){
				fprintf(stderr, "A backslash in the destination directory is not supported: %s\n", U8(dest).c_str());
				return 1;
			}
			std::wstring d = kgb3Ext(dd);
			if(!kgb3EnsureDir(d) || chdir(kgbNative(d).c_str()) != 0){
				fprintf(stderr, "Cannot use the destination directory %s\n", U8(dest).c_str());
				return 1;
			}
		}

		auto t0 = std::chrono::steady_clock::now();
		const char *verb = verify ? "Testing" : "Extracting";
		DWORD exitCode = runJob(verify ? &testArchive : &extractArchive, &cmsi, verb, archiveShown);
		if(exitCode == 0){
			printf("%s%s, speed: %.2fKB/s   \n", g_tty ? "\r" : "", verify ? "Archive is OK" : "Archive extracted", ((double)compressStatus.uncompressed_all / 1024.0) / seconds(t0));
			return 0;
		}
		return reportError(exitCode);
	}else if(positional.size() >= 2){//compress
		std::wstring arch;
		if(!enginePath(positional[0], arch)){
			fprintf(stderr, "A backslash in the name of the archive is not supported: %s\n", U8(positional[0]).c_str());
			return 1;
		}
		cmsi.archiveName = kgb3Full(arch);
		std::string archiveShown = U8(positional[0]);
		if(askPass || havePass){
			if(!havePass)
				password = readPassword();
			if(password.empty()){
				fprintf(stderr, "Empty password.\n");
				return 1;
			}
			cmsi.encryption.enabled = true;
			cmsi.encryption.setPasswordW(password);
		}
		bool v3 = cmsi.wantV3();
		for(size_t i = 1; i < positional.size(); i++){
			if(positional[i].find(L'\\') != std::wstring::npos){
				fprintf(stderr, "Skipping %s: a backslash in a path is not supported\n", U8(positional[i]).c_str());
				continue;
			}
			size_t before = cmsi.sources.size();
			int err = kgb3AddPath(cmsi, positional[i]);
			if(!v3 && err == 0 && cmsi.sources.size() - before > 1){
				std::vector<Kgb3Source> part(cmsi.sources.begin() + before, cmsi.sources.end());
				kgb3SortSources(part);
				std::copy(part.begin(), part.end(), cmsi.sources.begin() + before);
			}
			if(err != 0){
				if(err == ENOTSUP)
					fprintf(stderr, "Cannot archive %s: the name cannot be stored in a KGB archive, skipping\n", U8(positional[i]).c_str());
				else
					fprintf(stderr, "Cannot access %s (%s), skipping\n", U8(positional[i]).c_str(), strerror(err));
			}
		}
		if(!v3)
			buildLegacyList(cmsi);
		if(v3 ? cmsi.sources.empty() : cmsi.files.empty()){
			for(size_t i = 0; i < cmsi.skippedPaths.size(); i++)
				fprintf(stderr, "Skipped: %s\n", U8(cmsi.skippedPaths[i]).c_str());
			fprintf(stderr, "Nothing to compress\n");
			return 1;
		}
		//the size of the archive is not known in advance: warn (a script must not stop at a question)
		{
			unsigned long long total = 0;
			for(size_t k = 0; k < cmsi.sources.size(); k++)
				if(!cmsi.sources[k].e.isDir)
					total += cmsi.sources[k].e.size;
			std::string::size_type slash = archiveShown.find_last_of('/');
			std::string folder = slash == std::string::npos ? std::string(".") : archiveShown.substr(0, slash + 1);
			struct statvfs fs;
			if(statvfs(folder.c_str(), &fs) == 0){
				unsigned long long avail = (unsigned long long)fs.f_bavail * fs.f_frsize;
				if(avail < total)
					fprintf(stderr, "Warning: the input takes %.1f GB, only %.1f GB are free on the destination disk.\n",
						total / 1073741824.0, avail / 1073741824.0);
			}
		}
		auto t0 = std::chrono::steady_clock::now();
		DWORD exitCode = runJob(&createArchive, &cmsi, "Creating", archiveShown);
		for(size_t i = 0; i < cmsi.skippedPaths.size(); i++)
			fprintf(stderr, "Skipped: %s\n", U8(cmsi.skippedPaths[i]).c_str());
		if(exitCode == 0){
			printf("%sArchive created, ratio: %.2f%%, speed: %.2fKB/s\n", g_tty ? "\r" : "", (float)(compressStatus.compressed_all * 100) / (float)compressStatus.uncompressed_all, ((double)compressStatus.uncompressed_all / 1024.0) / seconds(t0));
			return 0;
		}
		return reportError(exitCode);
	}else
		printf("%s%s%s", HEADER, USAGE, MEMORY_USAGE);

	return 0;
}
