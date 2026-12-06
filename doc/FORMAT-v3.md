# KGB3 - archive format version 3

Specification of the multithreaded archive format written by KGB Archiver 2 (modernised build) for the
algorithms 7 (PAQ7, unless the compatibility option is set), 8 (PAQ8L) and 9 (Zstandard).
The formats v1 and v2 (algorithms 0-6, and PAQ7 with the compatibility option) are unchanged, byte for byte;
see the comment at the top of `src\compress.cpp`.

Implementation: `src\kgb3.h`, `src\kgb3.cpp`. All numbers are **little endian**. "XXH64" is the 64 bit xxHash
(seed 0) of the zstd 1.5.7 distribution.

## 1. Overview

```
offset (from the "KGB3" magic)
0                      header                         192 bytes, never encrypted
192                    data blocks                    block 0, block 1, ... (dataOffset = 192)
indexOffset            block index                    one entry per block
tableOffset            file table                     files and directories
```

* The uncompressed data of all files, one after another, form one **stream** (files sorted as described in
  section 7). The stream is cut into **blocks** of exactly `blockSize` bytes (the last block is shorter).
  Every block is compressed independently with the block API of the algorithm
  (`kgbBlockCompress`, see `src\common\kgb_block_api.h`), so blocks can be compressed and decompressed in parallel.
* A file may span several blocks and a block may contain parts of several files.
* The header is written last (the first version of it is a placeholder without the `COMPLETE` flag), so an
  interrupted compression leaves an archive that is refused with "incomplete".
* Self extracting archives: the archive is appended to a stub exe, padded to a multiple of 512 bytes. The
  signature is searched on 512-byte boundaries; all offsets inside the archive are relative to the magic.
  The block index and the table are always read from the offsets in the header (never from the end of the file).

## 2. Header (192 bytes)

| offset | size | field |
|-------:|-----:|-------|
| 0   | 8  | magic: `K\0G\0B\0` `3\0` (UTF-16LE "KGB3"; the v2 magic is "KGB2") |
| 8   | 2  | format revision, currently 1 (a larger value: refused as "created by a newer version") |
| 10  | 2  | header size, 192 |
| 12  | 4  | flags: bit 0 = ENCRYPTED, bit 1 = COMPLETE (must be set), other bits must be 0 |
| 16  | 1  | algorithm: 7 = PAQ7, 8 = PAQ8L, 9 = Zstandard |
| 17  | 1  | mode (level) 0..9, passed to the block API |
| 18  | 2  | reserved, 0 |
| 20  | 4  | blockSize in bytes (4096 .. 256 MiB; the program writes 1 .. 256 MiB, default 16 MiB, 4 MiB for Zstandard) |
| 24  | 8  | totalRaw: size of the stream |
| 32  | 8  | blockCount (less than 0xFFFFFFF0) |
| 40  | 8  | entryCount: files + directories in the table |
| 48  | 8  | indexOffset |
| 56  | 8  | indexStored: stored size of the block index |
| 64  | 8  | tableOffset |
| 72  | 8  | tableStored |
| 80  | 8  | dataOffset (192) |
| 88  | 8  | dataSize: bytes of all stored blocks |
| 96  | 4  | kdfId: 0 = none, 1 = PBKDF2-HMAC-SHA256 |
| 100 | 4  | iterations (600000 when written by this version; accepted range 1000 .. 100000000) |
| 104 | 16 | salt |
| 120 | 8  | noncePrefix |
| 128 | 32 | keyCheck (16 bytes ciphertext + 16 bytes GCM tag) |
| 160 | 24 | reserved, 0 |
| 184 | 8  | XXH64 of bytes 0..183 |

For an unencrypted archive kdfId, iterations, salt, noncePrefix and keyCheck are zero.
All offsets are validated against the file size before anything is read; a damaged header is detected by the XXH64.

## 3. Data blocks

Block `i` is stored at `offset(i)` (see the index) with `compLen(i)` bytes.

* Unencrypted: the output of `kgbBlockCompress` as it is. PAQ7/PAQ8 blocks start with a tag byte
  (0 = stored raw, 1 = arithmetic coded), so a block never grows by more than 1 byte; a Zstandard block is one plain
  zstd frame.
* Encrypted: `ciphertext || tag(16)`, i.e. `compLen = len(compressed) + 16` (section 6).
* The checksum of the **uncompressed** block (XXH64) is kept in the index and verified after decompression.

## 4. Block index

`blockCount` entries of 24 bytes, followed by the integrity trailer of section 5.

| offset | size | field |
|-------:|-----:|-------|
| 0  | 8 | offset of the stored block, relative to the magic (ascending, no overlap, inside the data area) |
| 8  | 4 | compLen |
| 12 | 4 | rawLen: equal to blockSize for every block except the last one, never 0 |
| 16 | 8 | XXH64 of the uncompressed block |

The sum of rawLen must be `totalRaw`; `indexStored = blockCount * 24 + 8` (unencrypted) or `+ 16` (encrypted).

## 5. File table

Raw form (before the integrity trailer):

```
u32 tableFormat = 1
u32 reserved = 0
u64 entryCount           (= header.entryCount)
u64 blockCount           (= header.blockCount)
u64 totalRaw             (= header.totalRaw)
entries ...
```

Entry (`entrySize` bytes, 60 fixed + 2 * nameLength):

| offset | size | field |
|-------:|-----:|-------|
| 0  | 4 | entrySize (so that future versions can append fields) |
| 4  | 1 | type: 0 = file, 1 = directory |
| 5  | 1 | reserved |
| 6  | 2 | nameLength in UTF-16 code units (names are limited to 32000 units) |
| 8  | 4 | attributes (FILE_ATTRIBUTE_*) |
| 12 | 8 | creation time (FILETIME) |
| 20 | 8 | last access time |
| 28 | 8 | last write time |
| 36 | 8 | size (0 for directories) |
| 44 | 8 | XXH64 of the whole file (0 for directories) |
| 52 | 8 | streamOffset: position of the file in the stream |
| 60 | 2*n | name, UTF-16LE, relative, `\` as the separator, no length limit of MAX_PATH |

Directories come first (so empty directories are restored), then the files in stream order
(`streamOffset` ascending, files do not overlap, each inside `totalRaw`).
Names must not be empty, must not contain `.`/`..` components, `:`, `/`, `*`, `?`, `"`, `<`, `>`, `|` or control
characters; an archive with such a name is refused (`KGB_ERROR_BAD_PATH`) - no path can leave the destination directory.

**Integrity trailer** of the index and the table (they are "units"):

* unencrypted: raw bytes followed by `u64 XXH64(raw)`; a mismatch is `KGB_ERROR_CHECKSUM`;
* encrypted: AES-256-GCM unit `ciphertext || tag(16)`; a mismatch is `KGB_ERROR_AUTH_FAILED`.

## 6. Encryption

Flag ENCRYPTED set. The file names and sizes are in the table, so they are encrypted as well; only the header
(algorithm, block size, totals, offsets, KDF parameters) is readable.

* Key: `PBKDF2-HMAC-SHA256(password as UTF-8, salt, iterations)`, 32 bytes. Passwords are full Unicode strings
  of any length (the GUI allows 256 characters; the legacy formats used only 32 ANSI bytes).
  Windows CNG (`BCryptDeriveKeyPBKDF2`) is used.
* Cipher: AES-256-GCM (CNG), 16-byte tags.
* Nonce (12 bytes): `noncePrefix (8 bytes) || u32 index`. Index = block number for data blocks;
  `0xFFFFFFFD` for the key check, `0xFFFFFFFE` for the block index, `0xFFFFFFFF` for the file table.
  Blocks therefore must have numbers below `0xFFFFFFF0`. The prefix is random per archive, so a (key, nonce) pair is never reused.
* Additional authenticated data (21 bytes): header bytes 0..9 (magic, revision, header size), the algorithm,
  the mode, the block size (header bytes 20..23), the unit letter (`B` block, `I` index, `T` table, `K` key check) and
  `u32` length of the plaintext. This binds every unit to the archive parameters, so units cannot be swapped between
  positions, archives or kinds.
* keyCheck = AES-GCM of the 16 bytes `KGB3-KEYCHECK-01` with the nonce and AAD of the unit `K`. It allows reporting
  "wrong password" before any data is read or any file is created, and distinguishes it from damage (which is
  reported as an authentication failure).
* Any modification of the encrypted data (bit flip, truncation of a unit, swapped blocks) fails the GCM check of that unit.
  Removing blocks at the end is detected by the table/index/header consistency checks.

Unencrypted archives are protected against damage (not against deliberate modification) by the XXH64 values:
header, every block, index, table and every file.

## 7. Order of the files in the stream

Directories first, then files ordered by (extension, full path), compared case-insensitively. Files of the same
type are neighbours, which improves the compression in the blocks. Duplicate paths are removed. The order is
chosen by the writer only; readers use `streamOffset`.

## 8. Reading an archive

1. Read and validate the header (magic, header checksum, version, flags, ranges).
2. Encrypted: derive the key, verify keyCheck (wrong password -> `KGB_ERROR_WRONG_PASSWORD`).
3. Read the index and the table (units), decode and validate them.
4. Blocks are read in order by a reader thread, decrypted/decompressed by N workers, verified against the index
   (XXH64), and written by the single writer in order; each file is checked against the XXH64 of the table.
   A file that is extracted partially is deleted when an error is found.

Return codes are defined in `src\kgb3.h` (`KGB_ERROR_AUTH_FAILED` -30 ... `KGB_ERROR_BAD_ARGS` -39) next to the
legacy `KGB_ERROR_*` of `src\compress.cpp`.

## 9. Limits

| item | limit |
|------|-------|
| block size | 1 MiB .. 256 MiB (header allows 4 KiB .. 256 MiB) |
| blocks | < 4 294 967 280 |
| total size | 2^64 bytes (offsets are 64 bit; the 5 GB test of the project stays well inside) |
| file name | 32000 UTF-16 units |
| files | 2^64 entries (the table is held in memory: ~100 bytes + name per entry) |
