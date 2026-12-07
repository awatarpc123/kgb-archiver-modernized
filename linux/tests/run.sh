#!/usr/bin/env bash
# Test suite of the Linux build of KGB Archiver 2 ("kgb").
#
#   linux/tests/run.sh [path/to/kgb]
#
# Environment:
#   KGB            the program to test (default: build/linux/kgb below the repository, or the first argument)
#   KGB_WIN_EXE    optional: path of the Windows kgb2_console.exe (needs WSL with Windows interop). Adds the
#                  cross-platform tests (archives made by one build are extracted by the other and the stored data is
#                  compared). The directory of the exe must also contain the paqN.dll files.
#   KGB_XP_DIR     where the cross-platform tests work; has to be on a drive that Windows can see
#                  (default: out/xptest in the repository)
#   KGB_FAST=1     skip the slow cases (PAQ8 and the biggest data)
#
# Needs: bash, python3, coreutils. The test data is generated, nothing outside the work directory is written.
# Memory: the algorithms are run in their low modes (PAQ7 -m0..1, PAQ8 -m0, at most 4 threads), 3 GB are enough.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
KGB=${1:-${KGB:-$ROOT/build/linux/kgb}}
CHECK="python3 $HERE/kgbcheck.py"
WORK=$(mktemp -d "${TMPDIR:-/tmp}/kgbtest.XXXXXX")
trap 'rm -rf "$WORK" /tmp/kgbtest_abs_evil' EXIT
PASS=0
FAIL=0
LOG="$WORK/last.log"
FAST=${KGB_FAST:-0}

[ -x "$KGB" ] || { echo "kgb not found or not executable: $KGB"; exit 2; }

pass() { PASS=$((PASS + 1)); }
fail() { FAIL=$((FAIL + 1)); echo "FAIL: $1"; [ -s "$LOG" ] && sed 's/^/        /' "$LOG" | tail -${2:-6}; }
# check "description" command...  : passes when the command succeeds
check() { local d=$1; shift; if "$@" >"$LOG" 2>&1; then pass; else fail "$d"; fi; }
# check_fail "description" command... : passes when the command fails (non-zero exit status)
check_fail() { local d=$1; shift; if "$@" >"$LOG" 2>&1; then fail "$d (succeeded, a failure was expected)"; else pass; fi; }
# check_out "description" "regex" command... : passes when the output matches
check_out() { local d=$1 re=$2; shift 2; "$@" >"$LOG" 2>&1; if grep -Eq -- "$re" "$LOG"; then pass; else fail "$d (no match for: $re)"; fi; }

# --- test data -------------------------------------------------------------------------------------------------
# tree with Unicode names, an empty file, an empty directory, nested directories, binary and text files
mktree() {
	local d=$1
	rm -rf "$d"
	mkdir -p "$d/źdźbło ąę/głęboko/w/drzewie" "$d/pusty katalog" "$d/spaces and 'quotes'"
	printf 'Zażółć gęślą jaźń. Żółw to zwierzę.\n' > "$d/źdźbło ąę/żółw.txt"
	: > "$d/pusty.txt"
	head -c 90000 /dev/urandom > "$d/losowy.bin"
	head -c 40000 /dev/urandom > "$d/źdźbło ąę/głęboko/w/drzewie/plik.bin"
	python3 - "$d/tekst.txt" <<'EOF'
import sys
open(sys.argv[1], 'w', encoding='utf-8').write(''.join('Wiersz %d: Zażółć gęślą jaźń, lorem ipsum dolor sit amet.\n' % i for i in range(1500)))
EOF
	printf 'quoted\n' > "$d/spaces and 'quotes'/it's here.txt"
	touch -d '2021-03-04 05:06:07' "$d/tekst.txt"
	touch -d '2019-11-12 13:14:15' "$d/źdźbło ąę/żółw.txt"
}

# same files (and, with dirs=1, the same directories) and the same contents
same_tree() {
	local a=$1 b=$2 dirs=${3:-1}
	[ -d "$a" ] && [ -d "$b" ] || return 1
	local fa fb
	fa=$(cd "$a" && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum) || return 1
	fb=$(cd "$b" && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum) || return 1
	[ -n "$fa" ] && [ "$fa" = "$fb" ] || { echo "files differ"; return 1; }
	if [ "$dirs" = 1 ]; then
		[ "$(cd "$a" && find . -type d | LC_ALL=C sort)" = "$(cd "$b" && find . -type d | LC_ALL=C sort)" ] || { echo "directories differ"; return 1; }
	fi
	return 0
}

nothing_written() { [ -z "$(find "$1" -mindepth 1 2>/dev/null | head -1)" ]; }

SRC="$WORK/src"
mkdir -p "$SRC"
mktree "$SRC/tree"
cd "$SRC" || exit 2

echo "kgb under test: $KGB ($("$KGB" --version))"

# --- command line ------------------------------------------------------------------------------------------------
check "--version" "$KGB" --version
check_out "--help prints the usage" "kgb \[-ax\]" "$KGB" --help
check_out "-s gives a clear error" "only supported by the Windows" "$KGB" -s "$WORK/s.kgb" tree
check_fail "-s exit status" "$KGB" -s "$WORK/s.kgb" tree
check_fail "unknown option" "$KGB" -Z "$WORK/z.kgb" tree
check_fail "missing archive" "$KGB" -l "$WORK/does-not-exist.kgb"
printf 'this is not an archive' > "$WORK/garbage.kgb"
check_fail "garbage file" "$KGB" -v "$WORK/garbage.kgb"
check_fail "nothing to compress" "$KGB" "$WORK/none.kgb" "$WORK/missing-file"

# --- legacy format KGB2: algorithms 0-6 and 7 with -c ------------------------------------------------------------
V2="0 1 2 3 4 5 6 7c"
for a in $V2; do
	opt="-a${a%c}"
	[ "$a" = 7c ] && opt="-a7 -c -m0"
	[ "$a" = 6 ] && opt="-a6 -m1"
	n="v2_$a"
	check "[$n] create" "$KGB" $opt "$WORK/$n.kgb" tree
	check_out "[$n] list" "KGB2 format.*5 file|żółw.txt" "$KGB" -l "$WORK/$n.kgb"
	check_out "[$n] list shows the Unicode name" "tree/źdźbło ąę/żółw.txt" "$KGB" -l "$WORK/$n.kgb"
	check "[$n] test" "$KGB" -v "$WORK/$n.kgb"
	rm -rf "$WORK/o_$n"
	check "[$n] extract" "$KGB" -d"$WORK/o_$n" "$WORK/$n.kgb"
	check "[$n] extracted files are the same" same_tree "$SRC/tree" "$WORK/o_$n/tree" 0
	check "[$n] modification time restored" test "$(stat -c %Y "$WORK/o_$n/tree/tekst.txt")" = "$(stat -c %Y "$SRC/tree/tekst.txt")"
	# with a password (the old format only uses 32 bytes of an ANSI password)
	check "[$n] create, password" "$KGB" $opt -Phaslo123 "$WORK/${n}p.kgb" tree
	rm -rf "$WORK/o_${n}p"
	check "[$n] extract, password" "$KGB" -Phaslo123 -d"$WORK/o_${n}p" "$WORK/${n}p.kgb"
	check "[$n] extracted files are the same, password" same_tree "$SRC/tree" "$WORK/o_${n}p/tree" 0
	mkdir -p "$WORK/o_${n}w"
	check_fail "[$n] wrong password fails" "$KGB" -Pwrong -d"$WORK/o_${n}w" "$WORK/${n}p.kgb"
	check "[$n] wrong password: nothing is written" nothing_written "$WORK/o_${n}w"
	[ "$a" = 3 ] && rm -f "$WORK/ref_v2.kgb" && cp "$WORK/$n.kgb" "$WORK/ref_v2.kgb"
done
check "[v2] the read-only flag is restored" bash -c "cd '$SRC' && chmod 444 tree/pusty.txt && '$KGB' -a1 '$WORK/ro.kgb' tree/pusty.txt tree/tekst.txt >/dev/null && mkdir -p '$WORK/o_ro' && '$KGB' -d'$WORK/o_ro' '$WORK/ro.kgb' >/dev/null && [ ! -w '$WORK/o_ro/tree/pusty.txt' ] || [ \$(id -u) = 0 ]; chmod 644 tree/pusty.txt"

# --- format KGB3: algorithms 7, 8, 9, threads 1 and 4, with and without a (Unicode) password ------------------------
PW='hasło-żółć-🔑 123'
V3="7:-m1 9:-m3"
[ "$FAST" = 1 ] || V3="$V3 8:-m0"
for spec in $V3; do
	a=${spec%%:*}
	m=${spec#*:}
	for t in 1 4; do
		n="v3_a${a}_t${t}"
		check "[$n] create" "$KGB" -a$a $m -t$t "$WORK/$n.kgb" tree
		check_out "[$n] list" "KGB3 format, algorithm .*, not encrypted" "$KGB" -l "$WORK/$n.kgb"
		check_out "[$n] list shows the Unicode names" "tree/źdźbło ąę/żółw.txt" "$KGB" -l "$WORK/$n.kgb"
		check_out "[$n] list shows the empty directory" "<DIR>.*tree/pusty katalog/" "$KGB" -l "$WORK/$n.kgb"
		check "[$n] test" "$KGB" -v -t$t "$WORK/$n.kgb"
		rm -rf "$WORK/o_$n"
		check "[$n] extract" "$KGB" -t$t -d"$WORK/o_$n" "$WORK/$n.kgb"
		check "[$n] extracted tree is the same (empty file and directory too)" same_tree "$SRC/tree" "$WORK/o_$n/tree" 1
		check "[$n] modification time restored" test "$(stat -c %Y "$WORK/o_$n/tree/źdźbło ąę/żółw.txt")" = "$(stat -c %Y "$SRC/tree/źdźbło ąę/żółw.txt")"
		# encrypted
		e="${n}_enc"
		check "[$e] create" "$KGB" -a$a $m -t$t -P"$PW" "$WORK/$e.kgb" tree
		check_out "[$e] list" "encrypted \(AES-256-GCM\)" "$KGB" -P"$PW" -l "$WORK/$e.kgb"
		check "[$e] test" "$KGB" -P"$PW" -v -t$t "$WORK/$e.kgb"
		rm -rf "$WORK/o_$e"
		check "[$e] extract" "$KGB" -P"$PW" -t$t -d"$WORK/o_$e" "$WORK/$e.kgb"
		check "[$e] extracted tree is the same" same_tree "$SRC/tree" "$WORK/o_$e/tree" 1
		rm -rf "$WORK/o_${e}w"; mkdir -p "$WORK/o_${e}w"
		check_fail "[$e] wrong password fails" "$KGB" -Pwrong -d"$WORK/o_${e}w" "$WORK/$e.kgb"
		check_out "[$e] wrong password is reported" "Wrong password" "$KGB" -Pwrong -d"$WORK/o_${e}w" "$WORK/$e.kgb"
		check "[$e] wrong password: nothing is written" nothing_written "$WORK/o_${e}w"
		check_fail "[$e] list with a wrong password fails" "$KGB" -Pwrong -l "$WORK/$e.kgb"
		# encrypted file names are not readable
		check "[$e] file names are not visible in the file" bash -c "! grep -qa 'drzewie' '$WORK/$e.kgb' && ! python3 -c \"import sys; d=open(sys.argv[1],'rb').read(); sys.exit(0 if 'drzewie'.encode('utf-16-le') in d else 1)\" '$WORK/$e.kgb'"
		# tampering
		cp "$WORK/$e.kgb" "$WORK/${e}_t1.kgb"; $CHECK flip "$WORK/${e}_t1.kgb" 300      # a data block
		rm -rf "$WORK/o_${e}t1"; mkdir -p "$WORK/o_${e}t1"
		check_fail "[$e] modified data block is refused" "$KGB" -P"$PW" -d"$WORK/o_${e}t1" "$WORK/${e}_t1.kgb"
		check_out "[$e] modified data block: authentication failure" "Authentication failed" "$KGB" -P"$PW" -d"$WORK/o_${e}t1" "$WORK/${e}_t1.kgb"
		check_fail "[$e] modified data block: extraction does not report success" bash -c "'$KGB' -P'$PW' -d'$WORK/o_${e}t1' '$WORK/${e}_t1.kgb' 2>&1 | grep -q 'Archive extracted'"
		cp "$WORK/$e.kgb" "$WORK/${e}_t2.kgb"; $CHECK flip "$WORK/${e}_t2.kgb" -40      # the file table
		rm -rf "$WORK/o_${e}t2"; mkdir -p "$WORK/o_${e}t2"
		check_fail "[$e] modified file table is refused" "$KGB" -P"$PW" -d"$WORK/o_${e}t2" "$WORK/${e}_t2.kgb"
		check "[$e] modified file table: nothing is written" nothing_written "$WORK/o_${e}t2"
		cp "$WORK/$e.kgb" "$WORK/${e}_t3.kgb"; truncate -s -60 "$WORK/${e}_t3.kgb"
		check_fail "[$e] truncated archive is refused" "$KGB" -P"$PW" -v "$WORK/${e}_t3.kgb"
	done
	# (the file table holds the access times, which change when the sources are read, so only the data and the index are compared)
	check "[v3_a$a] -t1 and -t4 write identical blocks and block index" $CHECK samedata "$WORK/v3_a${a}_t1.kgb" "$WORK/v3_a${a}_t4.kgb"
	# unencrypted archives: a damaged block is detected by the checksums
	cp "$WORK/v3_a${a}_t1.kgb" "$WORK/v3_a${a}_bad.kgb"; $CHECK flip "$WORK/v3_a${a}_bad.kgb" 400
	check_fail "[v3_a$a] a flipped bit is detected" "$KGB" -v "$WORK/v3_a${a}_bad.kgb"
done

# many blocks (zstd, 1 MiB blocks): the threads share the work and the output does not depend on it
python3 - "$SRC/big.bin" <<'EOF'
import os, sys
chunk = os.urandom(150000)
with open(sys.argv[1], 'wb') as f:
    for i in range(36):
        f.write(chunk if i % 3 else os.urandom(150000))
        f.write(b'The quick brown fox jumps over the lazy dog. ' * 3000)
EOF
check "[multi-block] create -t1" "$KGB" -a9 -m3 -b1 -t1 "$WORK/mb1.kgb" big.bin tree
check "[multi-block] create -t4" "$KGB" -a9 -m3 -b1 -t4 "$WORK/mb4.kgb" big.bin tree
check "[multi-block] identical blocks and block index with 1 and 4 threads" $CHECK samedata "$WORK/mb1.kgb" "$WORK/mb4.kgb"
check_out "[multi-block] several blocks" "block\(s\)" "$KGB" -l "$WORK/mb4.kgb"
check "[multi-block] extract -t4" "$KGB" -t4 -d"$WORK/o_mb" "$WORK/mb4.kgb"
check "[multi-block] big file is the same" cmp "$SRC/big.bin" "$WORK/o_mb/big.bin"
check "[multi-block] encrypted create -t4" "$KGB" -a9 -m1 -b1 -t4 -P"$PW" "$WORK/mbe.kgb" big.bin
check "[multi-block] encrypted extract -t2" "$KGB" -P"$PW" -t2 -d"$WORK/o_mbe" "$WORK/mbe.kgb"
check "[multi-block] encrypted big file is the same" cmp "$SRC/big.bin" "$WORK/o_mbe/big.bin"
rm -f "$SRC/big.bin"

# --- password prompt (input from a pipe, no terminal) -------------------------------------------------------------
check "[prompt] create with -p" bash -c "printf 'tajne hasło\n' | '$KGB' -a9 -p '$WORK/pr.kgb' tree"
check "[prompt] extract with the prompt" bash -c "printf 'tajne hasło\n' | '$KGB' -d'$WORK/o_pr' '$WORK/pr.kgb'"
check "[prompt] extracted tree is the same" same_tree "$SRC/tree" "$WORK/o_pr/tree" 1
check_fail "[prompt] wrong password at the prompt" bash -c "printf 'inne\n' | '$KGB' -d'$WORK/o_pr2' '$WORK/pr.kgb'"
check_fail "[prompt] end of input" bash -c "'$KGB' -d'$WORK/o_pr3' '$WORK/pr.kgb' </dev/null"
check "[prompt] the prompt goes to stderr, not to stdout" bash -c "! printf 'tajne hasło\n' | '$KGB' -l '$WORK/pr.kgb' 2>/dev/null | grep -q 'Enter password'"

# --- security of extraction ---------------------------------------------------------------------------------------
for name in "../kgbtest_evil.txt" "a/../../kgbtest_evil.txt" "/tmp/kgbtest_abs_evil" "C:/kgbtest_evil.txt" "a/./b.txt" "a//b.txt" "dir/.." ; do
	$CHECK evil3 "$WORK/evil.kgb" "$name"
	rm -rf "$WORK/o_evil"; mkdir -p "$WORK/o_evil"
	check_fail "[evil v3] '$name' is refused" "$KGB" -d"$WORK/o_evil" "$WORK/evil.kgb"
	check_out "[evil v3] '$name': reported as unsafe" "Unsafe or invalid path" "$KGB" -d"$WORK/o_evil" "$WORK/evil.kgb"
	check "[evil v3] '$name': nothing written" bash -c "nothing_written() { [ -z \"\$(find \"\$1\" -mindepth 1 | head -1)\" ]; }; nothing_written '$WORK/o_evil' && [ ! -e '$WORK/kgbtest_evil.txt' ] && [ ! -e /tmp/kgbtest_abs_evil ] && [ ! -e '$WORK/../kgbtest_evil.txt' ]"
	$CHECK evil2 "$WORK/ref_v2.kgb" "$WORK/evil2.kgb" "$name"
	check_fail "[evil v2] '$name' is refused" "$KGB" -d"$WORK/o_evil" "$WORK/evil2.kgb"
	check "[evil v2] '$name': nothing written" bash -c "[ -z \"\$(find '$WORK/o_evil' -mindepth 1 | head -1)\" ] && [ ! -e /tmp/kgbtest_abs_evil ] && [ ! -e '$WORK/kgbtest_evil.txt' ]"
done
$CHECK evil3 "$WORK/fine.kgb" "ok/fine.txt"
check "[evil v3] the crafted archive format is valid with a safe name" "$KGB" -v "$WORK/fine.kgb"

# the destination contains a symbolic link: it is never followed
for v in v3_a9_t1 v2_1; do
	rm -rf "$WORK/sd" "$WORK/escape"; mkdir -p "$WORK/sd" "$WORK/escape"
	ln -s "$WORK/escape" "$WORK/sd/tree"
	check_fail "[symlink $v] extraction through a symbolic link of the destination is refused" "$KGB" -d"$WORK/sd" "$WORK/$v.kgb"
	check "[symlink $v] nothing written through the link" nothing_written "$WORK/escape"
	rm -rf "$WORK/sd" "$WORK/escape"; mkdir -p "$WORK/sd" "$WORK/escape"
	mkdir "$WORK/sd/tree"; ln -s "$WORK/escape" "$WORK/sd/tree/tekst.txt"
	"$KGB" -d"$WORK/sd" "$WORK/$v.kgb" >"$LOG" 2>&1
	check "[symlink $v] a symbolic link as the target file is not followed" nothing_written "$WORK/escape"
done

# --- what is archived ---------------------------------------------------------------------------------------------
rm -rf "$SRC/odd"; mkdir -p "$SRC/odd/sub"
echo ok > "$SRC/odd/sub/good.txt"; echo ok > "$SRC/odd/colon: name.txt"; echo ok > "$SRC/odd/star*.txt"
ln -s ../tree/tekst.txt "$SRC/odd/link-to-file"; ln -s ../tree "$SRC/odd/link-to-dir"; mkfifo "$SRC/odd/fifo"
printf 'back\n' > "$SRC/odd/back"$'\\'"slash.txt"
for opt in "-a9" "-a1"; do
	check "[odd $opt] create" "$KGB" $opt "$WORK/odd.kgb" odd
	"$KGB" $opt "$WORK/odd.kgb" odd >"$WORK/odd.log" 2>&1
	check_out "[odd $opt] symbolic links are skipped with a warning" "link-to-file.*symbolic link" cat "$WORK/odd.log"
	check_out "[odd $opt] directory symbolic links are skipped with a warning" "link-to-dir.*symbolic link" cat "$WORK/odd.log"
	check_out "[odd $opt] names that cannot be stored are skipped with a warning" "colon: name.txt.*cannot be stored" cat "$WORK/odd.log"
	check_out "[odd $opt] fifo skipped" "fifo.*not a regular file" cat "$WORK/odd.log"
	check_out "[odd $opt] backslash names skipped" "slash.txt.*backslash" cat "$WORK/odd.log"
	check_out "[odd $opt] the good file is in the archive" "odd/sub/good.txt" "$KGB" -l "$WORK/odd.kgb"
	check_fail "[odd $opt] no link or odd name in the archive" bash -c "'$KGB' -l '$WORK/odd.kgb' | grep -E 'link-to|colon|star|fifo|slash'"
done
# a symbolic link named on the command line is followed
check "[odd] explicit symbolic link argument is followed" bash -c "cd '$SRC' && '$KGB' -a9 '$WORK/ln.kgb' odd/link-to-file >/dev/null && '$KGB' -l '$WORK/ln.kgb' | grep -q 'link-to-file'"
# an absolute path or ".." given on the command line: only the last component is stored
check "[paths] absolute path argument is stored by its last component" bash -c "'$KGB' -a9 '$WORK/abs.kgb' '$SRC/tree/tekst.txt' >/dev/null && '$KGB' -l '$WORK/abs.kgb' | grep -qE ' tekst.txt\$'"
check "[paths] a name starting with .. is stored by its last component" bash -c "cd '$SRC/tree' && '$KGB' -a9 '$WORK/dd.kgb' ../tree/tekst.txt >/dev/null && '$KGB' -l '$WORK/dd.kgb' | grep -qE ' tekst.txt\$'"

# --- other formats ----------------------------------------------------------------------------------------------
check "[v2] extract into a destination that does not exist yet (nested)" "$KGB" -d"$WORK/new/nested/dir" "$WORK/ref_v2.kgb"
check "[v2] files are in the destination" test -f "$WORK/new/nested/dir/tree/tekst.txt"
check "[v3] extract into the current directory" bash -c "mkdir -p '$WORK/cwd' && cd '$WORK/cwd' && '$KGB' '$WORK/v3_a9_t1.kgb' >/dev/null && [ -f tree/tekst.txt ] && [ -d 'tree/pusty katalog' ]"
check "[v3] extracting twice overwrites" bash -c "cd '$WORK/cwd' && '$KGB' '$WORK/v3_a9_t1.kgb' >/dev/null"
check "[v3] an empty file stays empty" bash -c "[ -f '$WORK/cwd/tree/pusty.txt' ] && [ ! -s '$WORK/cwd/tree/pusty.txt' ]"

###################################################################################################################
# cross-platform: archives of the Windows build (kgb2_console.exe) and of this build must be interchangeable
###################################################################################################################
if [ -n "${KGB_WIN_EXE:-}" ]; then
	echo "--- cross-platform tests against $KGB_WIN_EXE"
	XP=${KGB_XP_DIR:-$ROOT/out/xptest}
	rm -rf "$XP"; mkdir -p "$XP/src"
	cp -a "$SRC/tree" "$XP/src/tree"
	cd "$XP/src" || exit 2
	WIN() { "$KGB_WIN_EXE" "$@"; }
	# flat files for the old format (the Windows console stores the plain names of the files it is given)
	mkdir -p "$XP/flat"
	cp "$SRC/tree/tekst.txt" "$SRC/tree/losowy.bin" "$SRC/tree/źdźbło ąę/żółw.txt" "$XP/flat/"
	head -c 60000 /dev/urandom | od -An -tx1 > "$XP/flat/hex.dat"
	cd "$XP/flat" || exit 2
	for a in $V2; do
		opt="-a${a%c}"; [ "$a" = 7c ] && opt="-a7 -c -m0"; [ "$a" = 6 ] && opt="-a6 -m1"
		files="tekst.txt losowy.bin żółw.txt hex.dat"
		rm -f "$XP/w_$a.kgb" "$XP/l_$a.kgb"
		check "[xp v2 $a] Windows creates" WIN $opt "../w_$a.kgb" $files
		check "[xp v2 $a] Linux creates" "$KGB" $opt "../l_$a.kgb" $files
		hdr=$((15 + 4 * (4 + 560 + 8)))
		check "[xp v2 $a] the compressed data is byte for byte the same (after the $hdr byte header)" bash -c "cmp <(tail -c +$((hdr + 1)) '$XP/w_$a.kgb') <(tail -c +$((hdr + 1)) '$XP/l_$a.kgb')"
		check "[xp v2 $a] same size" test "$(stat -c %s "$XP/w_$a.kgb")" = "$(stat -c %s "$XP/l_$a.kgb")"
		rm -rf "$XP/lx_$a" "$XP/wx_$a"; mkdir -p "$XP/lx_$a" "$XP/wx_$a"
		check "[xp v2 $a] Linux extracts the Windows archive" "$KGB" -d"$XP/lx_$a" "$XP/w_$a.kgb"
		check "[xp v2 $a] ... files identical" bash -c "cd '$XP/flat' && for f in $files; do cmp \"\$f\" '$XP/lx_$a/'\"\$f\" || exit 1; done"
		check "[xp v2 $a] Windows extracts the Linux archive" bash -c "cd '$XP/wx_$a' && '$KGB_WIN_EXE' '../l_$a.kgb'"
		check "[xp v2 $a] ... files identical" bash -c "cd '$XP/flat' && for f in $files; do cmp \"\$f\" '$XP/wx_$a/'\"\$f\" || exit 1; done"
	done
	# encrypted legacy archives (old AES-ECB)
	rm -f "$XP/w_pw.kgb" "$XP/l_pw.kgb"
	check "[xp v2 enc] Windows creates (PAQ3, password)" WIN -a3 -m2 -Pabc123 "../w_pw.kgb" tekst.txt losowy.bin
	check "[xp v2 enc] Linux creates (PAQ3, password)" "$KGB" -a3 -m2 -Pabc123 "../l_pw.kgb" tekst.txt losowy.bin
	check "[xp v2 enc] same size" test "$(stat -c %s "$XP/w_pw.kgb")" = "$(stat -c %s "$XP/l_pw.kgb")"
	rm -rf "$XP/lx_pw" "$XP/wx_pw"; mkdir -p "$XP/lx_pw" "$XP/wx_pw"
	check "[xp v2 enc] Linux extracts the Windows archive" "$KGB" -Pabc123 -d"$XP/lx_pw" "$XP/w_pw.kgb"
	check "[xp v2 enc] ... files identical" bash -c "cmp tekst.txt '$XP/lx_pw/tekst.txt' && cmp losowy.bin '$XP/lx_pw/losowy.bin'"
	check "[xp v2 enc] Windows extracts the Linux archive" bash -c "cd '$XP/wx_pw' && '$KGB_WIN_EXE' -Pabc123 '../l_pw.kgb'"
	check "[xp v2 enc] ... files identical" bash -c "cmp tekst.txt '$XP/wx_pw/tekst.txt' && cmp losowy.bin '$XP/wx_pw/losowy.bin'"

	# format KGB3: the stored blocks and the block index are identical, the archives are interchangeable
	cd "$XP/src" || exit 2
	XP3="7:-m1 9:-m3"; [ "$FAST" = 1 ] || XP3="$XP3 8:-m0"
	for spec in $XP3; do
		a=${spec%%:*}; m=${spec#*:}
		rm -f "$XP/w3_$a.kgb" "$XP/l3_$a.kgb"
		check "[xp v3 a$a] Windows creates" WIN -a$a $m -t1 "../w3_$a.kgb" tree
		check "[xp v3 a$a] Linux creates" "$KGB" -a$a $m -t1 "../l3_$a.kgb" tree
		check_out "[xp v3 a$a] block payloads and block index are identical" "data blocks identical: True.*|block index identical: True" $CHECK samedata "$XP/w3_$a.kgb" "$XP/l3_$a.kgb"
		check "[xp v3 a$a] samedata exit status" $CHECK samedata "$XP/w3_$a.kgb" "$XP/l3_$a.kgb"
		rm -rf "$XP/lx3_$a" "$XP/wx3_$a"; mkdir -p "$XP/lx3_$a" "$XP/wx3_$a"
		check "[xp v3 a$a] Linux extracts the Windows archive" "$KGB" -d"$XP/lx3_$a" "$XP/w3_$a.kgb"
		check "[xp v3 a$a] ... tree identical (directories too)" same_tree "$XP/src/tree" "$XP/lx3_$a/tree" 1
		check "[xp v3 a$a] Windows extracts the Linux archive" bash -c "cd '$XP/wx3_$a' && '$KGB_WIN_EXE' '../l3_$a.kgb'"
		check "[xp v3 a$a] ... tree identical (directories too)" same_tree "$XP/src/tree" "$XP/wx3_$a/tree" 1
		# encrypted, Unicode password
		rm -f "$XP/w3e_$a.kgb" "$XP/l3e_$a.kgb"
		check "[xp v3 a$a enc] Windows creates" WIN -a$a $m -t2 -P"$PW" "../w3e_$a.kgb" tree
		check "[xp v3 a$a enc] Linux creates" "$KGB" -a$a $m -t2 -P"$PW" "../l3e_$a.kgb" tree
		rm -rf "$XP/lx3e_$a" "$XP/wx3e_$a"; mkdir -p "$XP/lx3e_$a" "$XP/wx3e_$a"
		check "[xp v3 a$a enc] Linux extracts the Windows archive" "$KGB" -P"$PW" -d"$XP/lx3e_$a" "$XP/w3e_$a.kgb"
		check "[xp v3 a$a enc] ... tree identical" same_tree "$XP/src/tree" "$XP/lx3e_$a/tree" 1
		check "[xp v3 a$a enc] Windows extracts the Linux archive" bash -c "cd '$XP/wx3e_$a' && '$KGB_WIN_EXE' -P'$PW' '../l3e_$a.kgb'"
		check "[xp v3 a$a enc] ... tree identical" same_tree "$XP/src/tree" "$XP/wx3e_$a/tree" 1
	done
	check "[xp v3] modification time of the Windows archive's files restored on Linux" test "$(stat -c %Y "$XP/lx3_9/tree/tekst.txt")" = "$(stat -c %Y "$XP/src/tree/tekst.txt")"
	cd "$SRC" || exit 2
else
	echo "--- cross-platform tests skipped (set KGB_WIN_EXE to the path of kgb2_console.exe)"
fi

echo
echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" = 0 ]
