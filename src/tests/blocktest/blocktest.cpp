// blocktest.cpp - test harness of the block compression API (src\common\kgb_block_api.h)
//
// Loads paq7.dll, paq8.dll and kgbzstd.dll dynamically and checks, for every algorithm and mode:
//   - round trips of several kinds of input,
//   - the API contract (bound, too small output buffer, damaged input must not crash),
//   - thread safety: N threads compress the same input / N different inputs at the same time and every
//     output must be byte identical to the single threaded output of the same input and decompress back,
//   - writes the compressed blocks and an index (with SHA-256) to a folder, so that an x86 run can be compared
//     with an x64 run (--compare) and blocks of the other architecture can be decoded (--xdecode).
//
// Usage:
//   blocktest [--bin <dir with the dlls>] [--out <dir>] [--algos paq7,paq8,kgbzstd] [--modes 0,3,6]
//             [--cmodes 0,3] [--threads 8] [--cbytes <concurrency input size>] [--limit algo=bytes]...
//             [--binfile <file>] [--repo <repo root>] [--skip-conc]
//   blocktest --memtest <algo> <mode> [--bin dir] [--limit ..]     peak memory of one compression (own process)
//   blocktest --xdecode <dir written by another run> [--bin dir]  decode foreign blocks, verify SHA-256 of the data
//   blocktest --compare <dirA> <dirB>                              compressed blocks of two runs must be identical
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <psapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <thread>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "../../common/kgb_block_api.h"

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "psapi.lib")

namespace fs = std::filesystem;
typedef std::vector<unsigned char> Bytes;

// ------------------------------------------------------------------------------------------ helpers
static double now() {
  static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }();
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  return (double)c.QuadPart / (double)f.QuadPart;
}

static std::string sha256(const void* p, size_t n) {
  BCRYPT_ALG_HANDLE alg = 0;
  BCRYPT_HASH_HANDLE h = 0;
  unsigned char d[32] = {0};
  if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, 0, 0) == 0) {
    if (BCryptCreateHash(alg, &h, 0, 0, 0, 0, 0) == 0) {
      const unsigned char* b = (const unsigned char*)p;
      while (n) {
        ULONG k = n > 0x10000000 ? 0x10000000 : (ULONG)n;
        BCryptHashData(h, (PUCHAR)b, k, 0);
        b += k;
        n -= k;
      }
      BCryptFinishHash(h, d, 32, 0);
      BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
  }
  char s[65];
  for (int i = 0; i < 32; ++i) sprintf_s(s + 2 * i, 3, "%02x", d[i]);
  return s;
}

static Bytes readFile(const fs::path& p) {
  Bytes b;
  std::ifstream f(p, std::ios::binary);
  if (!f) return b;
  f.seekg(0, std::ios::end);
  std::streamoff n = f.tellg();
  f.seekg(0);
  b.resize((size_t)n);
  if (n) f.read((char*)b.data(), n);
  return b;
}

static bool writeFile(const fs::path& p, const void* d, size_t n) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  if (n) f.write((const char*)d, (std::streamsize)n);
  return (bool)f;
}

static double freeRamMB() {
  MEMORYSTATUSEX m = {sizeof(m)};
  GlobalMemoryStatusEx(&m);
  return (double)m.ullAvailPhys / (1024.0 * 1024.0);
}

// xorshift64* - deterministic on every platform
struct Rng {
  uint64_t s;
  explicit Rng(uint64_t seed) : s(seed ? seed : 88172645463325252ull) {}
  uint32_t next() {
    s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
    return (uint32_t)((s * 2685821657736338717ull) >> 32);
  }
};

// ------------------------------------------------------------------------------------------ algorithms
struct Algo {
  std::string name;
  HMODULE dll = 0;
  kgbBlockVersion_t version = 0;
  kgbBlockBound_t bound = 0;
  kgbBlockMemory_t memory = 0;
  kgbBlockCompress_t compress = 0;
  kgbBlockDecompress_t decompress = 0;
};

static bool loadAlgo(Algo& a, const fs::path& bin) {
  fs::path p = bin / (a.name + ".dll");
  a.dll = LoadLibraryW(p.c_str());
  if (!a.dll) {
    printf("ERROR: cannot load %ls (%lu)\n", p.c_str(), GetLastError());
    return false;
  }
  a.version = (kgbBlockVersion_t)GetProcAddress(a.dll, "kgbBlockVersion");
  a.bound = (kgbBlockBound_t)GetProcAddress(a.dll, "kgbBlockBound");
  a.memory = (kgbBlockMemory_t)GetProcAddress(a.dll, "kgbBlockMemory");
  a.compress = (kgbBlockCompress_t)GetProcAddress(a.dll, "kgbBlockCompress");
  a.decompress = (kgbBlockDecompress_t)GetProcAddress(a.dll, "kgbBlockDecompress");
  if (!a.version || !a.bound || !a.memory || !a.compress || !a.decompress) {
    printf("ERROR: %ls does not export the whole block API\n", p.c_str());
    return false;
  }
  if (a.version() != KGB_BLOCK_API_VERSION) {
    printf("ERROR: %s API version %d\n", a.name.c_str(), a.version());
    return false;
  }
  return true;
}

// ------------------------------------------------------------------------------------------ inputs
struct Options {
  fs::path bin, out, repo, binfile;
  std::vector<std::string> algos = {"paq7", "paq8", "kgbzstd"};
  std::vector<int> modes = {0, 3, 6};
  std::vector<int> cmodes = {0, 3};
  int threads = 8;
  size_t cbytes = 1 << 20;
  std::map<std::string, size_t> limit;
  bool skipConc = false;
};

static Bytes makeText(const Options& o, size_t want) {
  std::vector<fs::path> files;
  auto scan = [&](const fs::path& root, std::set<std::string> ext) {
    std::error_code ec;
    if (!fs::exists(root, ec)) return;
    for (auto& e : fs::recursive_directory_iterator(root, ec)) {
      if (!e.is_regular_file()) continue;
      std::string x = e.path().extension().string();
      std::transform(x.begin(), x.end(), x.begin(), ::tolower);
      if (ext.count(x)) files.push_back(e.path());
    }
  };
  // the repo's original sources first (2 MB) then zstd's sources (immutable third party files) to reach ~4 MB
  scan(o.repo / "original", {".cpp", ".h"});
  std::sort(files.begin(), files.end());
  std::vector<fs::path> more;
  files.swap(more);
  scan(o.repo / "third_party" / "zstd" / "lib", {".c", ".h"});
  std::sort(files.begin(), files.end());
  more.insert(more.end(), files.begin(), files.end());
  Bytes t;
  for (auto& f : more) {
    Bytes b = readFile(f);
    t.insert(t.end(), b.begin(), b.end());
    if (t.size() >= want) break;
  }
  if (t.size() > want) t.resize(want);
  return t;
}

struct Input {
  std::string name;
  Bytes data;
};

static std::vector<Input> makeInputs(const Options& o) {
  std::vector<Input> v;
  v.push_back({"empty", Bytes()});
  v.push_back({"one", Bytes(1, 0x42)});
  {
    Bytes b(1 << 20);
    Rng r(12345);
    for (size_t i = 0; i < b.size(); ++i) b[i] = (unsigned char)(r.next() >> 11);
    v.push_back({"rand1M", b});
  }
  v.push_back({"text4M", makeText(o, 4u << 20)});
  {
    Bytes b = readFile(o.binfile);
    if (b.size() > (1u << 20)) b.resize(1u << 20);
    v.push_back({"bin1M", b});
  }
  {
    Bytes b(8u << 20);
    Rng r(777);
    unsigned char pat[1000];
    for (auto& c : pat) c = (unsigned char)(r.next() >> 9);
    for (size_t i = 0; i < b.size(); ++i) b[i] = pat[i % sizeof(pat)];
    for (size_t i = 65536; i < b.size(); i += 65536) b[i] ^= 0x5a;  // a little variation
    v.push_back({"rep8M", b});
  }
  return v;
}

// ------------------------------------------------------------------------------------------ results
struct Row {
  std::string algo, input;
  int mode;
  size_t in, out;
  double cMBs, dMBs;
  bool ok;
  std::string note;
};
static std::vector<Row> g_rows;
static int g_fail = 0;

static void check(bool c, const char* what) {
  if (!c) {
    printf("FAIL: %s\n", what);
    ++g_fail;
  }
}

static int compressTo(const Algo& a, int mode, const Bytes& in, Bytes& out) {
  size_t bound = a.bound(mode, in.size());
  out.assign(bound ? bound : 1, 0);
  size_t n = 0;
  int rc = a.compress(mode, in.data(), in.size(), out.data(), bound, &n);
  if (rc == 0) out.resize(n); else out.clear();
  return rc;
}

static void printHeader() {
  printf("%-8s %4s %-9s %10s %10s %7s %9s %9s  %s\n", "algo", "mode", "input", "in bytes", "out bytes", "ratio", "comp MB/s", "dec MB/s", "result");
}

static void printRow(const Row& r) {
  double ratio = r.in ? 100.0 * (double)r.out / (double)r.in : 0.0;
  printf("%-8s %4d %-9s %10zu %10zu %6.2f%% %9.2f %9.2f  %s%s%s\n", r.algo.c_str(), r.mode, r.input.c_str(), r.in, r.out, ratio, r.cMBs, r.dMBs, r.ok ? "OK" : "FAIL",
         r.note.empty() ? "" : "  ", r.note.c_str());
  fflush(stdout);
}

// ------------------------------------------------------------------------------------------ the suite
static void roundTrips(const Options& o, Algo& a, int mode, const std::vector<Input>& inputs, std::ofstream& index) {
  size_t lim = o.limit.count(a.name) ? o.limit.at(a.name) : (size_t)-1;
  for (auto& in0 : inputs) {
    Bytes in = in0.data;
    std::string note;
    if (in.size() > lim) {
      in.resize(lim);
      note = "input cut to the first " + std::to_string(lim) + " bytes (speed)";
    }
    Bytes comp, back;
    double t0 = now();
    int rc = compressTo(a, mode, in, comp);
    double t1 = now();
    bool ok = rc == 0;
    size_t bound = a.bound(mode, in.size());
    if (ok && comp.size() > bound) ok = false;
    back.assign(in.size() ? in.size() : 1, 0xcc);
    double t2 = now();
    int rd = ok ? a.decompress(mode, comp.data(), comp.size(), back.data(), in.size()) : -1;
    double t3 = now();
    if (rd != 0) ok = false;
    if (ok && in.size() && memcmp(back.data(), in.data(), in.size()) != 0) ok = false;
    if (!ok && note.empty()) note = "rc=" + std::to_string(rc) + " rd=" + std::to_string(rd);
    Row r{a.name, in0.name, mode, in.size(), comp.size(), in.size() / (1024.0 * 1024.0) / (t1 - t0 + 1e-9), in.size() / (1024.0 * 1024.0) / (t3 - t2 + 1e-9), ok, note};
    g_rows.push_back(r);
    printRow(r);
    if (!ok) ++g_fail;
    // block + index for the cross architecture checks
    std::string fname = a.name + "_m" + std::to_string(mode) + "_" + in0.name + ".cmp";
    if (ok) writeFile(o.out / fname, comp.data(), comp.size());
    index << a.name << ' ' << mode << ' ' << in0.name << ' ' << in.size() << ' ' << comp.size() << ' ' << sha256(in.data(), in.size()) << ' ' << sha256(comp.data(), comp.size()) << ' ' << fname << '\n';
  }
}

static void contract(Algo& a, int mode) {
  // bound, too small output buffer, damaged input
  Bytes in(100000);
  Rng r(99);
  for (auto& c : in) c = (unsigned char)(r.next() >> 13);  // incompressible
  size_t n = 0;
  Bytes out(a.bound(mode, in.size()));
  check(a.compress(mode, in.data(), in.size(), out.data(), out.size(), &n) == 0 && n <= out.size(), "compress incompressible data within bound");
  Bytes tiny(1000);
  size_t n2 = 123;
  int rc = a.compress(mode, in.data(), in.size(), tiny.data(), tiny.size(), &n2);
  check(rc != 0, "too small output buffer must be an error");
  check(a.compress(mode, in.data(), in.size(), out.data(), out.size(), nullptr) != 0, "null outLen must be an error");
  // damaged data must not crash (any return code is acceptable)
  Bytes junk(5000);
  for (auto& c : junk) c = (unsigned char)(r.next() >> 7);
  Bytes dst(20000);
  for (int tag = 0; tag < 3; ++tag) {
    junk[0] = (unsigned char)tag;
    a.decompress(mode, junk.data(), junk.size(), dst.data(), dst.size());
  }
  a.decompress(mode, junk.data(), 0, dst.data(), dst.size());
  // wrong length of a good block
  Bytes good;
  Bytes txt(50000);
  for (size_t i = 0; i < txt.size(); ++i) txt[i] = "the quick brown fox jumps over the lazy dog\n"[i % 44];
  if (compressTo(a, mode, txt, good) == 0) {
    Bytes d2(txt.size());
    check(a.decompress(mode, good.data(), good.size(), d2.data(), txt.size()) == 0 && d2 == txt, "good block decodes");
    Bytes cut(good.begin(), good.begin() + good.size() / 2);
    a.decompress(mode, cut.data(), cut.size(), d2.data(), txt.size());  // truncated: must not crash
  }
}

struct ThreadJob {
  Bytes in, comp, back, ref;
  int rcC = -1, rcD = -1;
};

static void concurrency(const Options& o, Algo& a, int mode, const std::vector<Input>& inputs) {
  size_t csz = o.cbytes;
  if (o.limit.count(a.name) && o.limit.at(a.name) < csz) csz = o.limit.at(a.name);
  const Bytes& text = inputs[3].data;
  const Bytes& bin = inputs[4].data;
  unsigned long long mem = a.memory(mode);
  double budgetMB = std::min(8192.0, 0.7 * freeRamMB());
  if (sizeof(void*) == 4) budgetMB = std::min(budgetMB, 1400.0);
  int threads = o.threads;
  double perMB = (double)mem / (1024.0 * 1024.0) + 3.0 * (double)csz / (1024.0 * 1024.0);
  while (threads > 1 && perMB * threads > budgetMB) --threads;
  char note[200] = "";
  if (threads != o.threads) sprintf_s(note, "threads reduced %d -> %d (memory per call %.0f MB, budget %.0f MB)", o.threads, threads, perMB, budgetMB);
  if (perMB > budgetMB) {
    printf("%-8s %4d %-9s  SKIPPED (one call needs %.0f MB > budget %.0f MB)\n", a.name.c_str(), mode, "conc", perMB, budgetMB);
    return;
  }

  for (int variant = 0; variant < 2; ++variant) {
    std::vector<ThreadJob> jobs(threads);
    for (int i = 0; i < threads; ++i) {
      ThreadJob& j = jobs[i];
      if (variant == 0) {  // the same input in every thread
        size_t n = std::min(csz, text.size());
        j.in.assign(text.begin() + 100000, text.begin() + 100000 + std::min(n, text.size() - 100000));
      } else {  // different inputs: text slices, random, binary, repetitive
        size_t n = csz;
        switch (i % 8) {
          case 0: case 1: case 2: case 3: {
            size_t off = std::min(text.size() - std::min(n, text.size()), (size_t)(i % 8) * n);
            j.in.assign(text.begin() + off, text.begin() + off + std::min(n, text.size()));
            break;
          }
          case 4: case 5: {
            j.in.resize(n);
            Rng r(1000 + i);
            for (auto& c : j.in) c = (unsigned char)(r.next() >> 11);
            break;
          }
          case 6: {
            size_t k = std::min(n, bin.size());
            j.in.assign(bin.begin(), bin.begin() + k);
            break;
          }
          default: {
            j.in.resize(n);
            Rng r(31337 + i);
            unsigned char pat[333];
            for (auto& c : pat) c = (unsigned char)(r.next() >> 9);
            for (size_t k = 0; k < n; ++k) j.in[k] = pat[k % sizeof(pat)];
            break;
          }
        }
      }
    }
    // single threaded reference (the same input is compressed only once)
    double tr0 = now();
    std::vector<Bytes> refs(threads);
    std::map<std::string, int> seen;
    for (int i = 0; i < threads; ++i) {
      std::string h = sha256(jobs[i].in.data(), jobs[i].in.size());
      if (seen.count(h)) { refs[i] = refs[seen[h]]; continue; }
      seen[h] = i;
      if (compressTo(a, mode, jobs[i].in, refs[i]) != 0) { check(false, "reference compression"); return; }
    }
    double tr1 = now();
    // all threads together
    std::atomic<int> ready(0);
    std::atomic<bool> go(false);
    std::vector<std::thread> th;
    double tc0 = now();
    for (int i = 0; i < threads; ++i) {
      th.emplace_back([&, i] {
        ThreadJob& j = jobs[i];
        ++ready;
        while (!go) std::this_thread::yield();
        j.rcC = compressTo(a, mode, j.in, j.comp);
      });
    }
    while (ready < threads) std::this_thread::yield();
    tc0 = now();
    go = true;
    for (auto& t : th) t.join();
    double tc1 = now();
    // decompression in all threads together
    th.clear();
    ready = 0;
    go = false;
    for (int i = 0; i < threads; ++i) {
      th.emplace_back([&, i] {
        ThreadJob& j = jobs[i];
        j.back.assign(j.in.size() ? j.in.size() : 1, 0);
        ++ready;
        while (!go) std::this_thread::yield();
        j.rcD = j.rcC == 0 ? a.decompress(mode, j.comp.data(), j.comp.size(), j.back.data(), j.in.size()) : -1;
      });
    }
    while (ready < threads) std::this_thread::yield();
    double td0 = now();
    go = true;
    for (auto& t : th) t.join();
    double td1 = now();
    bool ok = true;
    size_t totalIn = 0, totalOut = 0;
    for (int i = 0; i < threads; ++i) {
      ThreadJob& j = jobs[i];
      totalIn += j.in.size();
      totalOut += j.comp.size();
      if (j.rcC != 0 || j.comp != refs[i]) { ok = false; printf("  thread %d: compressed output differs from the single threaded one (rc=%d)\n", i, j.rcC); }
      if (j.rcD != 0 || memcmp(j.back.data(), j.in.data(), j.in.size()) != 0) { ok = false; printf("  thread %d: round trip failed (rc=%d)\n", i, j.rcD); }
    }
    (void)tr0; (void)tr1;
    Row r{a.name, variant == 0 ? "same x" + std::to_string(threads) : "diff x" + std::to_string(threads), mode, totalIn, totalOut,
          totalIn / (1024.0 * 1024.0) / (tc1 - tc0 + 1e-9), totalIn / (1024.0 * 1024.0) / (td1 - td0 + 1e-9), ok, note};
    g_rows.push_back(r);
    printRow(r);
    if (!ok) ++g_fail;
  }
}

// ------------------------------------------------------------------------------------------ other commands
static int cmdMemtest(const Options& o, const std::string& algo, int mode) {
  Algo a;
  a.name = algo;
  if (!loadAlgo(a, o.bin)) return 2;
  Options oo = o;
  size_t want = o.limit.count(algo) ? o.limit.at(algo) : (4u << 20);
  Bytes in = makeText(oo, 4u << 20);
  if (in.size() > want) in.resize(want);
  PROCESS_MEMORY_COUNTERS_EX before = {sizeof(before)};
  GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&before, sizeof(before));
  unsigned long long reported = a.memory(mode);
  Bytes comp;
  double t0 = now();
  int rc = compressTo(a, mode, in, comp);
  double t1 = now();
  PROCESS_MEMORY_COUNTERS_EX after = {sizeof(after)};
  GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&after, sizeof(after));
  // decompression
  Bytes back(in.size());
  rc |= a.decompress(mode, comp.data(), comp.size(), back.data(), in.size());
  PROCESS_MEMORY_COUNTERS_EX after2 = {sizeof(after2)};
  GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&after2, sizeof(after2));
  double MB = 1024.0 * 1024.0;
  // the input, output and decoded copies are in the process too: subtract them to get the model only
  double bufs = (double)(in.size() + comp.size()) / MB;
  printf("%-8s mode %d  input %.1f MB (%.1f MB compressed, %.1f s)  kgbBlockMemory %.1f MB | peak working set %.1f MB (baseline %.1f), peak commit %.1f MB (baseline %.1f) -> model ~ %.1f MB ws / %.1f MB commit | after decode: peak ws %.1f MB  rc=%d %s\n",
         algo.c_str(), mode, in.size() / MB, comp.size() / MB, t1 - t0, reported / MB,
         after.PeakWorkingSetSize / MB, before.PeakWorkingSetSize / MB, after.PeakPagefileUsage / MB, before.PeakPagefileUsage / MB,
         (after.PeakWorkingSetSize - before.PeakWorkingSetSize) / MB - bufs, (after.PeakPagefileUsage - before.PeakPagefileUsage) / MB - bufs,
         after2.PeakWorkingSetSize / MB, rc, back == in ? "roundtrip OK" : "ROUNDTRIP FAIL");
  return (rc == 0 && back == in) ? 0 : 1;
}

struct IndexLine {
  std::string algo, input, shaIn, shaOut, file;
  int mode;
  size_t in, out;
};

static std::vector<IndexLine> readIndex(const fs::path& dir) {
  std::vector<IndexLine> v;
  std::ifstream f(dir / "index.txt");
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream s(line);
    IndexLine l;
    if (s >> l.algo >> l.mode >> l.input >> l.in >> l.out >> l.shaIn >> l.shaOut >> l.file) v.push_back(l);
  }
  return v;
}

static int cmdXDecode(const Options& o, const fs::path& dir) {
  auto idx = readIndex(dir);
  std::map<std::string, Algo> algos;
  int bad = 0, n = 0;
  for (auto& l : idx) {
    if (!algos.count(l.algo)) {
      Algo a;
      a.name = l.algo;
      if (!loadAlgo(a, o.bin)) return 2;
      algos[l.algo] = a;
    }
    Algo& a = algos[l.algo];
    Bytes comp = readFile(dir / l.file);
    if (comp.empty() && l.out) { printf("missing %s\n", l.file.c_str()); ++bad; continue; }
    Bytes back(l.in ? l.in : 1);
    int rc = a.decompress(l.mode, comp.data(), comp.size(), back.data(), l.in);
    bool ok = rc == 0 && sha256(back.data(), l.in) == l.shaIn && sha256(comp.data(), comp.size()) == l.shaOut;
    ++n;
    if (!ok) ++bad;
    printf("%-8s mode %d %-9s %10zu -> %10zu  %s\n", l.algo.c_str(), l.mode, l.input.c_str(), l.out, l.in, ok ? "OK" : "FAIL");
  }
  printf("xdecode of %s: %d blocks, %d failures (decoder: %s build)\n", dir.string().c_str(), n, bad, sizeof(void*) == 8 ? "x64" : "x86");
  return bad || !n ? 1 : 0;
}

static int cmdCompare(const fs::path& a, const fs::path& b) {
  auto ia = readIndex(a), ib = readIndex(b);
  std::map<std::string, IndexLine> mb;
  for (auto& l : ib) mb[l.file] = l;
  int same = 0, diff = 0, missing = 0;
  for (auto& l : ia) {
    auto it = mb.find(l.file);
    if (it == mb.end()) { ++missing; printf("only in %s: %s\n", a.string().c_str(), l.file.c_str()); continue; }
    bool eq = it->second.shaOut == l.shaOut && it->second.out == l.out && it->second.shaIn == l.shaIn && it->second.in == l.in;
    if (eq) {  // really compare the files, not only the index
      Bytes x = readFile(a / l.file), y = readFile(b / l.file);
      eq = x == y;
    }
    printf("%-40s %10zu %10zu  %s\n", l.file.c_str(), l.out, it->second.out, eq ? "IDENTICAL" : "DIFFERENT");
    eq ? ++same : ++diff;
  }
  printf("compare: %d identical, %d different, %d missing\n", same, diff, missing);
  return diff || missing || !same ? 1 : 0;
}

// ------------------------------------------------------------------------------------------ main
static std::vector<std::string> split(const std::string& s, char c) {
  std::vector<std::string> v;
  std::string cur;
  for (char ch : s) {
    if (ch == c) { v.push_back(cur); cur.clear(); } else cur += ch;
  }
  if (!cur.empty()) v.push_back(cur);
  return v;
}

int wmain(int argc, wchar_t** argv) {
  Options o;
  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(0, exe, MAX_PATH);
  o.bin = fs::path(exe).parent_path();
  std::vector<std::wstring> args(argv + 1, argv + argc);
  std::string cmd, cmdA, cmdB;
  auto narrow = [](const std::wstring& w) { return fs::path(w).string(); };
  for (size_t i = 0; i < args.size(); ++i) {
    const std::wstring& a = args[i];
    auto next = [&]() -> std::wstring { return i + 1 < args.size() ? args[++i] : L""; };
    if (a == L"--bin") o.bin = next();
    else if (a == L"--out") o.out = next();
    else if (a == L"--repo") o.repo = next();
    else if (a == L"--binfile") o.binfile = next();
    else if (a == L"--algos") o.algos = split(narrow(next()), ',');
    else if (a == L"--modes") { o.modes.clear(); for (auto& s : split(narrow(next()), ',')) o.modes.push_back(atoi(s.c_str())); }
    else if (a == L"--cmodes") { o.cmodes.clear(); for (auto& s : split(narrow(next()), ',')) o.cmodes.push_back(atoi(s.c_str())); }
    else if (a == L"--threads") o.threads = _wtoi(next().c_str());
    else if (a == L"--cbytes") o.cbytes = (size_t)_wtoi64(next().c_str());
    else if (a == L"--skip-conc") o.skipConc = true;
    else if (a == L"--limit") {
      std::string s = narrow(next());
      size_t eq = s.find('=');
      if (eq != std::string::npos) o.limit[s.substr(0, eq)] = (size_t)_atoi64(s.c_str() + eq + 1);
    }
    else if (a == L"--memtest") { cmd = "memtest"; cmdA = narrow(next()); cmdB = narrow(next()); }
    else if (a == L"--xdecode") { cmd = "xdecode"; cmdA = narrow(next()); }
    else if (a == L"--compare") { cmd = "compare"; cmdA = narrow(next()); cmdB = narrow(next()); }
    else { printf("unknown argument %ls\n", a.c_str()); return 2; }
  }
  // repo root: look for the folder "original" upwards from the exe
  if (o.repo.empty()) {
    fs::path p = fs::path(exe).parent_path();
    for (int i = 0; i < 6 && !p.empty(); ++i, p = p.parent_path())
      if (fs::exists(p / "original") && fs::exists(p / "third_party")) { o.repo = p; break; }
  }
  if (o.binfile.empty()) o.binfile = o.bin / "paq7.dll";
  if (o.out.empty()) o.out = fs::path(_wgetenv(L"TEMP")) / (sizeof(void*) == 8 ? L"blocktest_x64" : L"blocktest_x86");

  const char* arch = sizeof(void*) == 8 ? "x64" : "x86";
  if (cmd == "compare") return cmdCompare(cmdA, cmdB);
  if (cmd == "xdecode") return cmdXDecode(o, cmdA);
  if (cmd == "memtest") return cmdMemtest(o, cmdA, atoi(cmdB.c_str()));

  printf("blocktest %s build, bin=%ls out=%ls repo=%ls\n", arch, o.bin.c_str(), o.out.c_str(), o.repo.c_str());
  printf("free RAM at start: %.0f MB, logical CPUs: %u\n", freeRamMB(), std::thread::hardware_concurrency());
  std::error_code ec;
  fs::create_directories(o.out, ec);
  std::ofstream index(o.out / "index.txt", std::ios::trunc);
  auto inputs = makeInputs(o);
  for (auto& i : inputs) printf("input %-8s %10zu bytes sha256 %s\n", i.name.c_str(), i.data.size(), sha256(i.data.data(), i.data.size()).c_str());
  if (inputs[3].data.size() < (3u << 20) || inputs[4].data.empty()) { printf("ERROR: text or binary input missing (use --repo / --binfile)\n"); return 2; }

  printf("\n=== round trips ===\n");
  printHeader();
  std::vector<Algo> algos;
  for (auto& n : o.algos) {
    Algo a;
    a.name = n;
    if (!loadAlgo(a, o.bin)) return 2;
    algos.push_back(a);
  }
  for (auto& a : algos) {
    for (int mode : o.modes) {
      printf("-- %s mode %d: kgbBlockMemory = %.1f MB, bound(1 MB) = %zu\n", a.name.c_str(), mode, a.memory(mode) / (1024.0 * 1024.0), a.bound(mode, 1 << 20));
      contract(a, mode);
      roundTrips(o, a, mode, inputs, index);
    }
  }
  index.close();

  if (!o.skipConc) {
    printf("\n=== concurrency (%d threads, %zu bytes per thread) ===\n", o.threads, o.cbytes);
    printHeader();
    for (auto& a : algos)
      for (int mode : o.cmodes) concurrency(o, a, mode, inputs);
  }

  printf("\n=== summary (%s) ===\n", arch);
  int bad = 0;
  for (auto& r : g_rows) if (!r.ok) ++bad;
  printf("%zu rows, %d failed rows, %d failed checks -> %s\n", g_rows.size(), bad, g_fail, (bad || g_fail) ? "FAIL" : "ALL OK");
  return (bad || g_fail) ? 1 : 0;
}
