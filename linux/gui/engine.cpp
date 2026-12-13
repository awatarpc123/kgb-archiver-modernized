// engine.cpp - implementation of engine.h. Like linux/kgb_main.cpp this file includes the whole archive engine
// (src/compress.cpp, which includes src/kgb3.cpp), so the archive code is the same as in the Windows program and in the
// command line "kgb". No Qt header may be included here (the engine redefines TRUE, MAX_PATH, ... see win32_shim.h).
#include "engine.h"

#include <signal.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <functional>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <dirent.h>
#include "../../src/compress.cpp"

//the abort hook of the legacy compressors (linux/codecs/registry.cpp)
extern std::atomic<int> kgbLegacyAbortFlag;

namespace kgbeng {

static std::string U8(const std::wstring &w){ return kgbWToU8(w); }
static std::wstring W8(const std::string &s){
	std::wstring w;
	if(!kgbU8ToW(s, w)){
		//not valid UTF-8: keep the ASCII part
		for(size_t i = 0; i < s.size(); i++)
			w += (unsigned char)s[i] < 0x80 ? (wchar_t)(unsigned char)s[i] : L'?';
	}
	return w;
}

//a native path as the engine writes paths (backslash separator); false when the name contains a backslash
static bool enginePath(const std::string &native, std::wstring &out){
	out = W8(native);
	for(size_t i = 0; i < out.size(); i++){
		if(out[i] == L'\\')
			return false;
		if(out[i] == L'/')
			out[i] = L'\\';
	}
	return true;
}

static std::string shown(std::wstring n){
	for(size_t i = 0; i < n.size(); i++)
		if(n[i] == L'\\')
			n[i] = L'/';
	return U8(n);
}

static std::string toEngineName(const std::string &archivePath){
	std::string s = archivePath;
	for(size_t i = 0; i < s.size(); i++)
		if(s[i] == '/')
			s[i] = '\\';
	return s;
}

static int64_t unixFromFileTime(uint64_t ft){
	if(ft == 0)
		return 0;
	return ((int64_t)ft - KGB_FILETIME_EPOCH) / 10000000LL;
}

//---------------------------------------------------------------------------------------------------------------
// memory estimates
//---------------------------------------------------------------------------------------------------------------

int blockModelMB(int algorithm, int level){
	static const int paq7[10] = {31, 33, 36, 44, 59, 90, 152, 283, 546, 1072};
	static const int paq8[10] = {43, 51, 66, 142, 248, 460, 884, 1732, 1732, 1732};
	static const int zstd[10] = {1, 2, 4, 7, 13, 49, 65, 49, 82, 642};
	if(level < 0) level = 0;
	if(level > 9) level = 9;
	return algorithm == 7 ? paq7[level] : (algorithm == 8 ? paq8[level] : zstd[level]);
}

unsigned threadMB(int algorithm, int level, int blockMiB){
	return (unsigned)blockModelMB(algorithm, level) + 2u * (unsigned)blockMiB;
}

unsigned legacyMB(int algorithm, int level){
	static const unsigned m[8][10] = {{12}, {58}, {60}, {201}, {344}, {367},
		{13, 15, 19, 31, 70, 158, 206, 406, 794, 1604},
		{31, 33, 37, 44, 59, 89, 145, 261, 492, 949}};
	if(algorithm < 0) algorithm = 0;
	if(algorithm > 7) algorithm = 7;
	if(level < 0) level = 0;
	if(level > 9) level = 9;
	return algorithm < 6 ? m[algorithm][0] : m[algorithm][level];
}

static unsigned long long meminfoMB(const char *key){
	FILE *f = fopen("/proc/meminfo", "r");
	if(!f)
		return 0;
	char line[256];
	unsigned long long kb = 0;
	size_t kl = strlen(key);
	while(fgets(line, sizeof(line), f)){
		if(strncmp(line, key, kl) == 0 && line[kl] == ':'){
			kb = strtoull(line + kl + 1, NULL, 10);
			break;
		}
	}
	fclose(f);
	return kb / 1024;
}

unsigned long long availableMemoryMB(){
	unsigned long long a = meminfoMB("MemAvailable");
	return a ? a : meminfoMB("MemFree");
}

unsigned long long availableCommitMB(){ return availableMemoryMB() + meminfoMB("SwapFree"); }

unsigned long long totalMemoryMB(){ return meminfoMB("MemTotal"); }

unsigned cpuCount(){
	long n = sysconf(_SC_NPROCESSORS_ONLN);
	return n < 1 ? 1u : (unsigned)n;
}

//the rule of the engine (kgb3AutoThreads): at most the CPUs and what 70% of the free memory holds
unsigned autoThreads(unsigned perThreadMB){
	if(perThreadMB == 0)
		perThreadMB = 1;
	unsigned long long budget = availableMemoryMB();
	budget = budget ? budget / 10 * 7 : 1024;
	unsigned long long byMem = budget / perThreadMB;
	unsigned long long t = cpuCount() < byMem ? cpuCount() : byMem;
	return t < 1 ? 1u : (unsigned)t;
}

//---------------------------------------------------------------------------------------------------------------
// opening an archive
//---------------------------------------------------------------------------------------------------------------

static void fillEntries(compressInfo &ci, ArchiveInfo &info){
	info.entries.clear();
	info.fileCount = info.dirCount = info.totalBytes = 0;
	if(ci.version == 3){
		const Kgb3Info &v = ci.v3;
		for(size_t i = 0; i < v.entries.size(); i++){
			const Kgb3Entry &e = v.entries[i];
			Entry x;
			x.path = shown(e.path);
			x.isDir = e.isDir;
			x.size = e.isDir ? 0 : e.size;
			x.mtime = unixFromFileTime(e.mtime);
			x.ctime = unixFromFileTime(e.ctime);
			x.atime = unixFromFileTime(e.atime);
			x.attrib = e.attrib;
			if(e.isDir) info.dirCount++; else { info.fileCount++; info.totalBytes += e.size; }
			info.entries.push_back(x);
		}
	}else{
		for(size_t i = 0; i < ci.files.size(); i++){
			const _wfinddatai64_t &f = ci.files[i];
			Entry x;
			x.path = shown(std::wstring(f.name));
			x.isDir = (f.attrib & 0x10) != 0;
			x.size = x.isDir ? 0 : (uint64_t)f.size;
			x.mtime = (int64_t)f.time_write;
			x.ctime = (int64_t)f.time_create;
			x.atime = (int64_t)f.time_access;
			x.attrib = f.attrib;
			if(x.isDir) info.dirCount++; else { info.fileCount++; info.totalBytes += x.size; }
			info.entries.push_back(x);
		}
	}
}

int openArchive(const std::string &path, const std::string &password, ArchiveInfo &info, std::string &detail){
	info = ArchiveInfo();
	detail.clear();
	kgbDetail().clear();
	std::wstring ep;
	if(!enginePath(path, ep)){
		detail = "A backslash in the name of the archive is not supported";
		return ErrBadArgs;
	}
	compressInfo ci;
	ci.archiveName = kgb3Full(ep);
	int rc = readHeader(ci.archiveName, &ci);
	if(rc != 0){
		detail = U8(kgbDetail());
		return rc;
	}
	info.valid = true;
	info.version = ci.version;
	info.sfx = ci.sfx;
	info.encrypted = ci.encryption.enabled;
	struct stat st;
	if(stat(path.c_str(), &st) == 0)
		info.archiveBytes = (uint64_t)st.st_size;
	if(ci.version == 3){
		info.algorithm = ci.v3.algorithm;
		info.mode = ci.v3.mode;
		info.blockMiB = ci.v3.blockSize >> 20;
		info.blockCount = ci.v3.blockCount;
		if(ci.encryption.enabled && password.empty()){
			info.listAvailable = false;
			return 0;
		}
		if(ci.encryption.enabled)
			ci.encryption.setPasswordW(W8(password));
		rc = kgb3LoadTables(ci);
		if(rc != 0){
			detail = U8(kgbDetail());
			info.listAvailable = false;
			return rc;
		}
		info.blockCount = ci.v3.blockCount;
		info.totalBytes = ci.v3.totalRaw;
	}else{
		info.algorithm = ci.algorithm;
		info.mode = ci.algoMode;
	}
	info.listAvailable = true;
	fillEntries(ci, info);
	if(ci.version == 3)
		info.totalBytes = ci.v3.totalRaw ? ci.v3.totalRaw : info.totalBytes;
	return 0;
}

//---------------------------------------------------------------------------------------------------------------
// jobs
//---------------------------------------------------------------------------------------------------------------

static std::atomic<bool> g_busy(false);

//The legacy (KGB2) compressors keep their model in static variables. On Windows every compressor is a DLL that is
//unloaded after the job and the program runs one job per process, so each job starts from scratch; here the codecs
//are linked in, and a second job in the same process would start with the state of the first one (a wrong result, or an
//archive that other programs cannot read). Therefore every legacy job runs in a child process made with fork(): the
//parent never touches those codecs. The child publishes its progress through this shared memory.
struct Shared {
	std::atomic<int> state;			//0 running, 1 finished normally
	std::atomic<int> cancel;
	int rc;
	uint64_t total, done, compressed, curSize, curDone, archiveBytes;
	unsigned threads, blockMiB, skipped;
	char detail[2048];
	char skippedText[32768];		//the skipped paths, one per line
};

static Shared *newShared(){
	void *p = mmap(NULL, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if(p == MAP_FAILED)
		return NULL;
	memset(p, 0, sizeof(Shared));
	return (Shared *)p;
}

static void publishStatus(Shared *sh){
	sh->total = compressStatus.uncompressed_all;
	sh->done = compressStatus.done_all;
	sh->compressed = compressStatus.compressed_all;
	sh->curSize = compressStatus.uncompressed_cur;
	sh->curDone = compressStatus.done_cur;
	sh->threads = compressStatus.threads;
	sh->blockMiB = compressStatus.blockMiB;
	sh->skipped = compressStatus.skipped;
}

struct Job::Impl {
	JobSpec spec;
	std::thread th;
	std::thread::id uiThread;
	pid_t uiTid = 0;
	std::atomic<bool> done{false};
	std::atomic<bool> cancelRequested{false};
	std::atomic<int> nice{0};
	int rc = 0;
	std::string detail;
	std::vector<std::string> skipped;
	std::chrono::steady_clock::time_point t0;
	double elapsedFinal = 0;
	uint64_t archiveBytesFinal = 0;
	// maps the number of processed bytes to the file being processed (without reading the engine's std::wstring)
	std::vector<uint64_t> cum;
	std::vector<std::string> names;
	std::vector<uint64_t> sizes;
	bool legacyCreate = false;
	bool started = false;
	std::string savedCwd;
	bool cwdChanged = false;
	int legacyModule = -1;
	Shared *sh = NULL;				//set while a legacy job runs in the child process
	std::atomic<bool> shReady{false};
	~Impl(){ if(sh) munmap(sh, sizeof(Shared)); }
	std::string destPath;
	std::atomic<pid_t> child{0};
	std::vector<std::wstring> childSkipped;

	int runIsolated(const std::function<int()> &body);
	void run();
	void runCreate();
	void runExtract(bool testOnly);
	void setNiceAll(int n);
};

Job::Job(const JobSpec &spec) : d(new Impl){
	d->spec = spec;
	d->nice = spec.nice;
}

Job::~Job(){
	if(d->started && d->th.joinable()){
		if(!d->done)
			cancel();
		d->th.join();
	}
}

const JobSpec &Job::spec() const { return d->spec; }
bool Job::busy(){ return g_busy.load(); }
bool Job::finished() const { return d->done.load(); }

void Job::wait(){
	if(d->th.joinable())
		d->th.join();
}

bool Job::start(){
	bool expected = false;
	if(!g_busy.compare_exchange_strong(expected, true))
		return false;
	compressStatus = _compressStatus();
	kgbCancelFlag() = 0;
	kgbLegacyAbortFlag = 0;
	d->uiTid = (pid_t)syscall(SYS_gettid);
	d->t0 = std::chrono::steady_clock::now();
	d->started = true;
	d->th = std::thread([this](){ d->run(); });
	return true;
}

void Job::cancel(){
	d->cancelRequested = true;
	kgbCancelFlag() = 1;
	kgbLegacyAbortFlag = 1;
}

void Job::Impl::setNiceAll(int n){
	if(n < -20) n = -20;
	if(n > 19) n = 19;
	pid_t cp = child.load();
	std::string td = cp > 0 ? "/proc/" + std::to_string((long)cp) + "/task" : std::string("/proc/self/task");
	DIR *dir = opendir(td.c_str());
	if(!dir)
		return;
	struct dirent *de;
	while((de = readdir(dir)) != NULL){
		if(de->d_name[0] < '0' || de->d_name[0] > '9')
			continue;
		pid_t tid = (pid_t)atoi(de->d_name);
		if(tid == uiTid)
			continue;	//the user interface keeps its priority
		setpriority(PRIO_PROCESS, (id_t)tid, n);
	}
	closedir(dir);
}

void Job::setNice(int nice){
	d->nice = nice;
	if(d->started && !d->done)
		d->setNiceAll(nice);
}

//runs body() in a child process; returns its result (a skipped list goes through the shared memory)
int Job::Impl::runIsolated(const std::function<int()> &body){
	sh = newShared();
	if(!sh){
		detail = "Cannot allocate shared memory";
		return ErrNoMemory;
	}
	shReady = true;
	pid_t pid = fork();
	if(pid < 0){
		detail = std::string("fork failed: ") + strerror(errno);
		return ErrIo;
	}
	if(pid == 0){
		//child: only this thread exists; the user interface of the parent is not touched
		Shared *s = sh;
		setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), nice.load());	//the threads of the engine inherit it
		std::atomic<bool> stop(false);
		std::thread pub([s, &stop](){
			while(!stop.load()){
				publishStatus(s);
				if(s->cancel.load()){
					kgbCancelFlag() = 1;
					kgbLegacyAbortFlag = 1;
				}
				usleep(30000);
			}
		});
		int r;
		try{
			r = body();
		}catch(const std::bad_alloc &){
			r = ErrNoMemory;
			kgbDetail() = L"out of memory";
		}catch(...){
			r = s->cancel.load() ? (int)ErrCancelled : (int)ErrIo;
			if(r == ErrIo)
				kgbDetail() = L"unexpected error";
		}
		stop = true;
		pub.join();
		publishStatus(s);
		s->rc = r;
		std::string dt = U8(kgbDetail());
		strncpy(s->detail, dt.c_str(), sizeof(s->detail) - 1);
		std::string sk;
		for(size_t i = 0; i < childSkipped.size(); i++)
			sk += U8(childSkipped[i]) + "\n";
		strncpy(s->skippedText, sk.c_str(), sizeof(s->skippedText) - 1);
		s->archiveBytes = s->compressed;
		s->state.store(1);
		_exit(0);
	}
	//parent: wait for the child, passing the cancel request on
	child = pid;
	std::chrono::steady_clock::time_point cancelAt;
	bool cancelSent = false;
	int status = 0;
	for(;;){
		pid_t w = waitpid(pid, &status, WNOHANG);
		if(w == pid)
			break;
		if(w < 0 && errno != EINTR)
			break;
		if(cancelRequested){
			if(!cancelSent){
				cancelSent = true;
				sh->cancel.store(1);
				cancelAt = std::chrono::steady_clock::now();
			}else if(std::chrono::steady_clock::now() - cancelAt > std::chrono::milliseconds(1500)){
				kill(pid, SIGKILL);	//a block of the compressor cannot be interrupted: stop the whole worker
			}
		}
		usleep(20000);
	}
	int r;
	if(sh->state.load() == 1){
		r = sh->rc;
		detail = sh->detail;
		std::string t = sh->skippedText;
		size_t p = 0;
		while(p < t.size()){
			size_t e = t.find('\n', p);
			if(e == std::string::npos)
				e = t.size();
			if(e > p)
				skipped.push_back(t.substr(p, e - p));
			p = e + 1;
		}
		archiveBytesFinal = sh->archiveBytes;
	}else{
		r = cancelRequested ? (int)ErrCancelled : (int)ErrIo;
		if(r == ErrIo)
			detail = "The worker process stopped unexpectedly";
		archiveBytesFinal = sh->compressed;
	}
	return r;
}

void Job::Impl::run(){
	{
		pid_t me = (pid_t)syscall(SYS_gettid);
		setpriority(PRIO_PROCESS, (id_t)me, nice.load());	//threads created by the engine inherit it
	}
	try{
		switch(spec.kind){
			case JobSpec::Create: runCreate(); break;
			case JobSpec::Extract: runExtract(false); break;
			case JobSpec::Test: runExtract(true); break;
		}
	}catch(const std::bad_alloc &){
		rc = ErrNoMemory;
		detail = "out of memory";
	}catch(const std::exception &e){
		rc = ErrIo;
		detail = e.what();
	}catch(...){
		//kgbLegacyAbort thrown by a legacy compressor entry point (see registry.cpp)
		rc = kgbLegacyAbortFlag.load() ? ErrCancelled : ErrIo;
		if(rc == ErrIo)
			detail = "unexpected error";
		//let the compressor start from scratch next time
		if(legacyModule >= 0)
			kgbCodecFinish(legacyModule);
	}
	if(cancelRequested && rc != 0)
		rc = ErrCancelled;
	if(detail.empty())
		detail = U8(kgbDetail());
	elapsedFinal = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	if(!sh)
		archiveBytesFinal = compressStatus.compressed_all;
	if(cwdChanged && !savedCwd.empty())
		if(chdir(savedCwd.c_str()) != 0){ /* nothing sensible to do */ }
	if(spec.kind == JobSpec::Create && rc != 0)
		unlink(spec.archive.c_str());	//never leave a half written archive
	done = true;
	g_busy = false;
}

//the files of the sources (no directories) become the entries of a legacy archive (as linux/kgb_main.cpp does)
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

void Job::Impl::runCreate(){
	compressInfo ci;
	std::wstring ep;
	if(!enginePath(spec.archive, ep)){
		rc = ErrBadArgs;
		detail = "A backslash in the name of the archive is not supported";
		return;
	}
	ci.archiveName = kgb3Full(ep);
	ci.algorithm = (char)spec.algorithm;
	ci.algoMode = (char)spec.mode;
	ci.compat = spec.compat;
	ci.threads = spec.threads;
	ci.blockMiB = spec.blockMiB;
	if(!spec.password.empty()){
		ci.encryption.enabled = true;
		ci.encryption.setPasswordW(W8(spec.password));
	}
	bool v3 = ci.wantV3();
	legacyModule = v3 ? -1 : (int)ci.algorithm;
	legacyCreate = !v3;
	kgbSourcePaths().clear();
	for(size_t i = 0; i < spec.inputs.size(); i++){
		std::wstring p;
		if(!enginePath(spec.inputs[i], p)){
			skipped.push_back(spec.inputs[i] + " (a backslash in a path is not supported)");
			continue;
		}
		size_t before = ci.sources.size();
		int err = kgb3AddPath(ci, p);
		if(!v3 && err == 0 && ci.sources.size() - before > 1){
			std::vector<Kgb3Source> part(ci.sources.begin() + before, ci.sources.end());
			kgb3SortSources(part);
			std::copy(part.begin(), part.end(), ci.sources.begin() + before);
		}
		if(err != 0){
			if(err == ENOTSUP)
				skipped.push_back(spec.inputs[i] + " (the name cannot be stored in a KGB archive)");
			else
				skipped.push_back(spec.inputs[i] + " (" + strerror(err) + ")");
		}
	}
	if(!v3)
		buildLegacyList(ci);
	if(v3 ? ci.sources.empty() : ci.files.empty()){
		for(size_t i = 0; i < ci.skippedPaths.size(); i++)
			skipped.push_back(U8(ci.skippedPaths[i]));
		rc = ErrBadArgs;
		detail = "Nothing to compress";
		return;
	}
	if(v3){
		//the same order as createArchive3 uses (it sorts the sources itself); lets the front end name the current file
		kgb3SortSources(ci.sources);
		uint64_t c = 0;
		for(size_t i = 0; i < ci.sources.size(); i++){
			const Kgb3Entry &e = ci.sources[i].e;
			if(e.isDir || e.size == 0)
				continue;
			c += e.size;
			cum.push_back(c);
			names.push_back(shown(e.path));
			sizes.push_back(e.size);
		}
	}
	if(!v3){
		//the files in the order of the engine: lets the front end name the current file from the processed bytes
		uint64_t c = 0;
		for(size_t i = 0; i < ci.files.size(); i++){
			c += (uint64_t)ci.files[i].size;
			cum.push_back(c);
			names.push_back(shown(std::wstring(ci.files[i].name)));
			sizes.push_back((uint64_t)ci.files[i].size);
		}
	}
	rc = runIsolated([&]() -> int {
		int r = (int)createArchive(&ci);
		childSkipped = ci.skippedPaths;
		return r;
	});
	for(size_t i = 0; i < ci.skippedPaths.size(); i++)
		skipped.push_back(U8(ci.skippedPaths[i]));
}

void Job::Impl::runExtract(bool testOnly){
	compressInfo ci;
	std::wstring ep;
	if(!enginePath(spec.archive, ep)){
		rc = ErrBadArgs;
		detail = "A backslash in the name of the archive is not supported";
		return;
	}
	ci.archiveName = kgb3Full(ep);
	rc = readHeader(ci.archiveName, &ci);
	if(rc != 0)
		return;
	if(ci.version != 3)
		legacyModule = ci.version == 1 ? 6 : (int)ci.algorithm;
	if(ci.encryption.enabled)
		ci.encryption.setPasswordW(W8(spec.password));
	if(ci.version == 3 && ci.encryption.enabled){
		rc = kgb3LoadTables(ci);
		if(rc != 0)
			return;
	}
	for(size_t i = 0; i < spec.selection.size(); i++)
		ci.files2decompress.push_back(W8(toEngineName(spec.selection[i])));

	//the files that are going to be processed, in the order of the engine (for the "current file" display)
	if(ci.version == 3){
		std::vector<std::pair<uint64_t, size_t> > order;
		std::vector<std::wstring> want = ci.files2decompress;
		std::sort(want.begin(), want.end());
		for(size_t i = 0; i < ci.v3.entries.size(); i++){
			const Kgb3Entry &e = ci.v3.entries[i];
			if(e.isDir || e.size == 0)
				continue;
			if(!want.empty() && !std::binary_search(want.begin(), want.end(), e.path))
				continue;
			order.push_back(std::make_pair(e.streamOffset, i));
		}
		std::sort(order.begin(), order.end());
		uint64_t c = 0;
		for(size_t k = 0; k < order.size(); k++){
			const Kgb3Entry &e = ci.v3.entries[order[k].second];
			c += e.size;
			cum.push_back(c);
			names.push_back(shown(e.path));
			sizes.push_back(e.size);
		}
	}else{
		std::vector<std::wstring> want = ci.files2decompress;
		std::sort(want.begin(), want.end());
		uint64_t c = 0;
		for(size_t i = 0; i < ci.files.size(); i++){
			if(!want.empty() && !std::binary_search(want.begin(), want.end(), std::wstring(ci.files[i].name)))
				continue;
			c += (uint64_t)ci.files[i].size;
			cum.push_back(c);
			names.push_back(shown(std::wstring(ci.files[i].name)));
			sizes.push_back((uint64_t)ci.files[i].size);
		}
	}

	std::string destNative;
	if(!testOnly){
		std::wstring dp;
		if(!enginePath(spec.destDir, dp)){
			rc = ErrBadArgs;
			detail = "A backslash in the destination directory is not supported";
			return;
		}
		std::wstring d = kgb3Ext(dp);
		if(!kgb3EnsureDir(d)){
			rc = ErrIo;
			detail = "Cannot create the destination directory " + spec.destDir;
			return;
		}
		destNative = kgbNative(d);
		destPath = destNative;
	}
	//in a child process (see runIsolated); the destination is entered there
	rc = runIsolated([&]() -> int {
		if(!testOnly && chdir(destNative.c_str()) != 0){
			kgbDetail() = L"Cannot use the destination directory";
			return ErrIo;
		}
		return (int)(testOnly ? testArchive(&ci) : extractArchive(&ci));
	});
	if(rc == ErrCancelled && !testOnly && sh){
		//a cancelled extraction can leave a half written file: remove the file that was being written
		size_t k = std::upper_bound(cum.begin(), cum.end(), (uint64_t)sh->done) - cum.begin();
		if(k < names.size())
			unlink((destPath + "/" + names[k]).c_str());
	}
}

Progress Job::progress(){
	Progress p;
	if(d->cancelRequested && !d->done){
		kgbCancelFlag() = 1;	//the engine clears the flag when it starts: make sure an early request is not lost
		kgbLegacyAbortFlag = 1;
	}
	bool fin = d->done.load();
	p.finished = fin;
	if(fin){
		p.result = d->rc;
		p.detail = d->detail;
		p.skippedPaths = d->skipped;
		p.elapsed = d->elapsedFinal;
	}else
		p.elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - d->t0).count();
	if(d->shReady.load()){
		//a legacy job: the child process publishes the numbers
		const Shared *s = d->sh;
		p.totalBytes = s->total;
		p.doneBytes = s->done;
		p.compressedBytes = fin ? d->archiveBytesFinal : s->compressed;
		p.threads = s->threads;
		p.blockMiB = s->blockMiB;
		p.skipped = s->skipped;
	}else{
		p.totalBytes = compressStatus.uncompressed_all;
		p.doneBytes = compressStatus.done_all;
		p.compressedBytes = fin ? d->archiveBytesFinal : compressStatus.compressed_all;
		p.threads = compressStatus.threads;
		p.blockMiB = compressStatus.blockMiB;
		p.skipped = compressStatus.skipped;
	}
	if(!d->cum.empty()){
		size_t k = std::upper_bound(d->cum.begin(), d->cum.end(), p.doneBytes) - d->cum.begin();
		if(k >= d->cum.size())
			k = d->cum.size() - 1;
		uint64_t start = k ? d->cum[k - 1] : 0;
		p.currentFile = d->names[k];
		p.fileSize = d->sizes[k];
		p.fileDone = p.doneBytes > start ? p.doneBytes - start : 0;
		if(p.fileDone > p.fileSize)
			p.fileDone = p.fileSize;
	}
	return p;
}

}	// namespace kgbeng
