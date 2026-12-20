// engine.h - a Qt-free interface to the archive engine (src/compress.cpp and src/kgb3.cpp, the same source code as the
// Windows program) for the graphical front end. The implementation (engine.cpp) is the only translation unit that
// includes the engine; nothing of the Win32 emulation layer leaks into the Qt code through this header.
//
// All texts are UTF-8. Archive paths use '/' as the separator (the archive itself stores '\').
// The engine keeps its state in globals (as the Windows program does, which runs one operation per process), so only
// ONE Job can run at a time (Job::busy()).
#pragma once
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>

namespace kgbeng {

enum Err {
	ErrOk = 0,
	ErrBroken = -1,
	ErrWrongPassword = -2,
	ErrAuthFailed = -30,
	ErrChecksum = -31,
	ErrNoMemory = -32,
	ErrCancelled = -33,
	ErrBlockModule = -34,
	ErrUnsupported = -35,
	ErrBadPath = -36,
	ErrIo = -37,
	ErrIncomplete = -38,
	ErrBadArgs = -39
};

enum Attr {
	AttrReadOnly = 0x1,
	AttrHidden = 0x2,
	AttrSystem = 0x4,
	AttrDirectory = 0x10,
	AttrArchive = 0x20
};

struct Entry {
	std::string path;			// relative, '/' separated
	bool isDir = false;
	uint64_t size = 0;
	int64_t mtime = 0, ctime = 0, atime = 0;	// seconds since 1970 (0 = unknown)
	uint32_t attrib = 0;		// Attr
};

struct ArchiveInfo {
	bool valid = false;
	int version = 0;			// 1 (KGB_), 2 (KGB2), 3 (KGB3)
	int algorithm = 0;			// 0..9
	int mode = 0;
	bool encrypted = false;
	bool sfx = false;
	bool listAvailable = false;	// "entries" is filled (false for an encrypted KGB3 archive opened without the password)
	unsigned blockMiB = 0;		// KGB3
	uint64_t blockCount = 0;	// KGB3
	uint64_t fileCount = 0, dirCount = 0;
	uint64_t totalBytes = 0;	// size of the files before compression
	uint64_t archiveBytes = 0;	// size of the archive file
	std::vector<Entry> entries;
};

// Reads the header (and the file list). Returns 0 or an Err / errno value; "detail" gets the engine's explanation.
// An encrypted KGB3 archive opened with an empty password returns 0 with listAvailable == false; with a wrong password
// the result is ErrWrongPassword (or ErrAuthFailed).
int openArchive(const std::string &path, const std::string &password, ArchiveInfo &info, std::string &detail);

struct JobSpec {
	enum Kind { Create, Extract, Test } kind = Create;
	std::string archive;					// absolute path
	// Create
	std::vector<std::string> inputs;		// absolute paths of files and directories
	int algorithm = 7, mode = 3;
	bool compat = false;					// algorithm 7: write the old KGB2 format
	int threads = 0;						// 0 = automatic
	int blockMiB = 0;						// 0 = default of the algorithm
	std::string password;					// Create: encrypt when not empty; Extract/Test: the password
	// Extract
	std::string destDir;					// absolute path, created when needed
	std::vector<std::string> selection;		// archive paths of the files to extract; empty = everything
	// when set, nothing is changed in the process directory (used by tests); the destination is always entered with chdir
	int nice = 0;							// initial priority (nice value) of the worker
};

struct Progress {
	bool finished = false;
	int result = 0;							// valid when finished
	std::string detail;						// explanation of an error
	uint64_t totalBytes = 0, doneBytes = 0;	// all files
	uint64_t fileSize = 0, fileDone = 0;	// current file
	uint64_t compressedBytes = 0;			// archive bytes written (Create) or the archive size
	std::string currentFile;
	unsigned threads = 0, blockMiB = 0, skipped = 0;
	double elapsed = 0;						// seconds
	std::vector<std::string> skippedPaths;	// valid when finished
};

class Job {
public:
	explicit Job(const JobSpec &spec);
	~Job();
	// false when another job is running
	bool start();
	// asks the running job to stop; the result becomes ErrCancelled
	void cancel();
	Progress progress();
	bool finished() const;
	void wait();
	// priority of the worker threads (nice value -20..19); raising needs privileges
	void setNice(int nice);
	static bool busy();
	const JobSpec &spec() const;
private:
	struct Impl;
	std::unique_ptr<Impl> d;
};

// memory estimates in MB (the numbers of src/KGB Archiver 2 .net/kgbmem.h and newArchive.h)
int blockModelMB(int algorithm, int level, int blockMiB);
unsigned threadMB(int algorithm, int level, int blockMiB);
// memory of the legacy format (KGB2) of an algorithm / level
unsigned legacyMB(int algorithm, int level);
unsigned long long availableMemoryMB();
// free memory plus free swap (what a process can still get)
unsigned long long availableCommitMB();
unsigned long long totalMemoryMB();
unsigned cpuCount();
unsigned autoThreads(unsigned perThreadMB);

}	// namespace kgbeng
