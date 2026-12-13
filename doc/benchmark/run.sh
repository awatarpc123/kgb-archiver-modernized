#!/usr/bin/env bash
# Reproducible compression benchmark for kgb (KGB Archiver 2 - Modernized) against common tools.
#
#   bash doc/benchmark/run.sh                 # all sets, writes doc/benchmark/RESULTS.md
#   SETS=cantrbry bash doc/benchmark/run.sh   # only the small set (about 15 minutes, PAQ8 is slow)
#   ONLY="zstd|xz" bash doc/benchmark/run.sh # only the rows whose label matches the regular expression
#   REPORT_ONLY=1 bash doc/benchmark/run.sh   # rebuild the report from the results of an earlier run (in $WORK)
#   KGB=/path/to/kgb WORK=/tmp/kgb-bench OUT=/tmp/RESULTS.md bash doc/benchmark/run.sh
#
# Needs: kgb 2.3.0 or later, curl, tar, zip, unzip, gzip, xz, zstd, 7z (p7zip-full or 7zip), GNU time, sha256sum.
# On Debian/Ubuntu:  sudo apt install zip unzip xz-utils zstd p7zip-full time curl
#
# Corpora (downloaded from corpus.canterbury.ac.nz, NOT stored in git; SHA-256 sums are in corpus.sha256):
#   cantrbry  the Canterbury corpus, 11 files, 2,810,784 bytes (text, source, html, Excel sheet, fax, binary)
#   large     the Large Canterbury corpus, 3 files, 11,159,482 bytes (E. coli genome, King James Bible, CIA World Factbook)
# Every single-threaded run uses one thread. PAQ8 is run at a moderate level because it needs about 1 GB per thread.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=${WORK:-/tmp/kgb-bench}
KGB=${KGB:-kgb}
OUT=${OUT:-$HERE/RESULTS.md}
SETS=${SETS:-"cantrbry large"}
URL=https://corpus.canterbury.ac.nz/resources
CORPUS=$WORK/corpus
mkdir -p "$WORK" "$CORPUS"

for t in curl tar zip unzip gzip xz zstd 7z sha256sum "$KGB" /usr/bin/time; do
  command -v "$t" >/dev/null 2>&1 || [ -x "$t" ] || { echo "missing tool: $t" >&2; exit 2; }
done

# ---- corpus: download once, verify the SHA-256 of every file ------------------------------------------------------
for s in $SETS; do
  if [ ! -d "$CORPUS/$s" ]; then
    echo "downloading $s ..."
    curl -fsSL --retry 3 -o "$WORK/$s.tar.gz" "$URL/$s.tar.gz" || { echo "download of $s failed" >&2; exit 2; }
    mkdir -p "$CORPUS/$s" && tar xzf "$WORK/$s.tar.gz" -C "$CORPUS/$s" --no-same-owner --no-same-permissions
    chmod -R u+rwX "$CORPUS/$s"
  fi
  ( cd "$CORPUS" && grep " $s/" "$HERE/corpus.sha256" | sha256sum -c --quiet - ) \
    || { echo "checksum mismatch in $s: the corpus is not the expected one" >&2; exit 2; }
done
echo "corpus checksums OK"

tree_hash() { ( cd "$1" && find . -type f | LC_ALL=C sort | xargs -d '\n' sha256sum | sha256sum | cut -d' ' -f1 ); }

# ---- one measured run: prints "seconds peakKiB"; repeats up to 3 times when the first run takes < 3 s (median) ------
measure() { # $1 = command (run with bash -c), $2 = command that prepares a clean state
  local n=1 i t m ts=() ms=() rc
  for ((i = 0; i < n; i++)); do
    bash -c "$2" >/dev/null 2>&1
    /usr/bin/time -f '%e %M' -o "$WORK/time.txt" bash -c "$1" >"$WORK/last.log" 2>&1; rc=$?
    [ $rc -eq 0 ] || { echo "FAILED (exit $rc): $1" >&2; tail -5 "$WORK/last.log" >&2; echo "FAIL FAIL"; return 1; }
    read -r t m < <(tail -1 "$WORK/time.txt")
    ts+=("$t"); ms+=("$m")
    if ((i == 0)) && awk -v t="$t" 'BEGIN{exit !(t < 3)}'; then n=3; fi
  done
  printf '%s\n' "${ts[@]}" | sort -n | sed -n "$(((${#ts[@]} + 1) / 2))p" | tr '\n' ' '
  printf '%s\n' "${ms[@]}" | sort -n | tail -1
}

# ---- the cases: label | compress | decompress | archive name ---------------------------------------------------------
# cwd for compress = $CORPUS; $S = set directory, $A = archive path, $D = extraction directory
CASES=(
  'kgb -a3 (PAQ3)~$KGB -a3 -t1 "$A" "$S"~$KGB -t1 -d"$D" "$A"~a.kgb'
  'kgb -a7 -m3 (PAQ7)~$KGB -a7 -m3 -t1 "$A" "$S"~$KGB -t1 -d"$D" "$A"~a.kgb'
  'kgb -a7 -m5 (PAQ7)~$KGB -a7 -m5 -t1 "$A" "$S"~$KGB -t1 -d"$D" "$A"~a.kgb'
  'kgb -a8 -m4 -t1 (PAQ8 level 5)~$KGB -a8 -m4 -t1 "$A" "$S"~$KGB -t1 -d"$D" "$A"~a.kgb'
  'kgb -a8 -m4 -t2 -b4 (PAQ8 level 5, 4 MiB blocks)~$KGB -a8 -m4 -t2 -b4 "$A" "$S"~$KGB -t2 -d"$D" "$A"~a.kgb'
  'kgb -a9 -m3 (Zstandard 7)~$KGB -a9 -m3 -t1 "$A" "$S"~$KGB -t1 -d"$D" "$A"~a.kgb'
  'kgb -a9 -m9 (Zstandard 22)~$KGB -a9 -m9 -t1 "$A" "$S"~$KGB -t1 -d"$D" "$A"~a.kgb'
  'zip -9~zip -q -9 -r "$A" "$S"~unzip -q -d "$D" "$A"~a.zip'
  'gzip -9 (tar.gz)~tar cf - "$S" | gzip -9 > "$A"~mkdir -p "$D" && gzip -dc "$A" | tar xf - -C "$D"~a.tar.gz'
  'xz -9 (tar.xz)~tar cf - "$S" | xz -9 -T1 > "$A"~mkdir -p "$D" && xz -dc "$A" | tar xf - -C "$D"~a.tar.xz'
  'zstd -19 (tar.zst)~tar cf - "$S" | zstd -q -19 -T1 > "$A"~mkdir -p "$D" && zstd -dcq "$A" | tar xf - -C "$D"~a.tar.zst'
  '7z -mx9 (LZMA2)~7z a -mx9 -mmt1 -bso0 -bsp0 "$A" "$S"~7z x -bso0 -bsp0 -o"$D" "$A"~a.7z'
)

mkdir -p "$WORK/res"; RES="$WORK/res/results.tsv"
if [ -z "${REPORT_ONLY:-}" ]; then   # REPORT_ONLY=1 only rebuilds the report from an existing $WORK/res/results.tsv
: > "$RES"
for S in $SETS; do
  orig=$(find "$CORPUS/$S" -type f -printf '%s\n' | awk '{s+=$1} END{print s}')
  want=$(tree_hash "$CORPUS/$S")
  for c in "${CASES[@]}"; do
    IFS='~' read -r label ccmd dcmd aname <<<"$c"
    [[ -n ${ONLY:-} && ! $label =~ $ONLY ]] && continue   # ONLY="zstd|xz" runs just the matching rows (for tests)
    A=$WORK/res/$S.$aname; D=$WORK/res/$S.out; export A D S KGB
    echo ">>> $S: $label" >&2
    read -r ct cm < <(cd "$CORPUS" && measure "$ccmd" "rm -rf \"$A\"")
    [ "$ct" = FAIL ] && { printf '%s\t%s\tFAIL\n' "$S" "$label" >> "$RES"; continue; }
    size=$(stat -c %s "$A")
    read -r dt dm < <(cd "$CORPUS" && measure "$dcmd" "rm -rf \"$D\"")
    ok=NO
    if [ "$dt" != FAIL ]; then
      got=$(tree_hash "$D/$S" 2>/dev/null)
      [ "$got" = "$want" ] && ok=yes
    fi
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$S" "$label" "$orig" "$size" "$ct" "$dt" "$cm" "$dm" "$ok" >> "$RES"
    rm -rf "$A" "$D"
  done
done
fi

# ---- report ---------------------------------------------------------------------------------------------------
{
  echo "# Benchmark results"
  echo
  echo "Generated by \`doc/benchmark/run.sh\` on $(date -u +%Y-%m-%d)."
  echo
  echo "## Machine and tools"
  echo
  echo "* Machine: $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2 | sed 's/^ //'), $(nproc) logical CPUs visible to this system, $(awk '/MemTotal/{printf "%.1f GiB", $2/1048576}' /proc/meminfo) RAM"
  echo "* System: $(. /etc/os-release; echo "$PRETTY_NAME"), kernel $(uname -r)$(grep -qi microsoft /proc/version && echo " (WSL2; the work directory is on the virtual ext4 disk, not on a Windows drive)")"
  echo "* kgb: $("$KGB" --version 2>&1 | head -1)"
  echo "* zip: $(zip -v | sed -n 2p | sed 's/^This is //; s/, by .*//'); gzip: $(gzip --version | head -1); xz: $(xz --version | head -1); zstd: $(zstd --version | sed 's/\*\*\* //; s/ \*\*\*.*//; s/, by .*//' | head -1)"
  echo "* 7z: $(7z 2>&1 | sed -n 2p | sed 's/ *: .*//')"
  echo
  cat <<'NOTE'
## Method

* Corpora: **cantrbry** (Canterbury corpus, 11 files, mixed types) and **large** (Large Canterbury corpus: E. coli genome,
  King James Bible, CIA World Factbook), downloaded from <https://corpus.canterbury.ac.nz/> and checked against the SHA-256
  sums in `corpus.sha256`. The files are not stored in this repository.
* Every program compresses the whole directory of the set into one archive (gzip, xz, zstd: `tar` piped into the compressor, so
  they are solid archives like KGB3; zip compresses each file separately; 7z is solid).
* All programs run with **one thread** (`-t1`, `-T1`, `-mmt1`) so the numbers compare the algorithms and not the CPU count.
  The only multithreaded row is `kgb -a8 -m4 -t2 -b4`: PAQ8 with two threads and 4 MiB blocks. Blocks are compressed
  independently, so smaller blocks allow parallelism but cost some ratio. With the default 16 MiB block these data sets
  fit in one block, so a second thread would not help.
* Time is wall-clock seconds from GNU `time`; when the first run takes under 3 s it is repeated three times and the median is
  shown. Slow runs are measured once. "RAM" is the peak resident memory of the compression run (GNU `time` `%M`).
* **Round trip:** after every compression the archive was extracted and the SHA-256 of every extracted file was compared with the
  original files (column "OK"). A row without "yes" would be a failure.
* Ratio is compressed size divided by original size; smaller is better.
* PAQ8 is run at level 5 only (`-m4`): the strongest levels need about 1.5 GB of RAM per thread and are very slow. PAQ8 here is
  PAQ8L from 2007, so a current PAQ8 variant (or cmix) would compress better.
* Absolute times depend on the machine (a laptop CPU in a WSL2 virtual machine); look at the relations between the rows.
  The machine is not isolated: other work in the same virtual machine disturbs the timings, so differences below about 20 % between
  rows mean nothing, and times under about 5 s are dominated by process start-up and noise. A fixed block size also decides what
  is measured: `kgb -a8 -m4 -t2 -b4` on `cantrbry` (2.7 MiB) is a single block, i.e. the same work as `-t1`, so any time difference
  between those two rows is noise. Parallel speed-up only shows on `large` (3 blocks of 4 MiB).
* A single run of each row, on one machine, on two small corpora: this is an illustration, not a scientific benchmark. The result
  depends on the data: in these runs PAQ8 produced about a third less than xz on `cantrbry` and about a fifth less on `large`.
NOTE
  echo
  for S in $SETS; do
    orig=$(find "$CORPUS/$S" -type f -printf '%s\n' | awk '{s+=$1} END{print s}')
    nf=$(find "$CORPUS/$S" -type f | wc -l)
    echo "## Set \`$S\` ($nf files, $(printf "%'d" "$orig" | tr ',' ' ') bytes)"
    echo
    echo "| Program | Size (bytes) | Ratio | Compress (s) | Decompress (s) | RAM compress (MiB) | OK |"
    echo "|---|---:|---:|---:|---:|---:|:---:|"
    awk -F'\t' -v s="$S" '$1 == s {
        if ($3 == "FAIL") { printf "| %s | failed | | | | | no |\n", $2; next }
        printf "| `%s` | %d | %.2f%% | %.2f | %.2f | %d | %s |\n", $2, $4, 100 * $4 / $3, $5, $6, $7 / 1024, $9 }' "$RES"
    echo
  done
} > "$OUT"
echo "wrote $OUT"
