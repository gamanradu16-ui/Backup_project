# Teddy Picker

![CI](https://github.com/gamanradu16-ui/Backup_project/actions/workflows/ci.yml/badge.svg)

An incremental folder backup tool for Windows, written in C++20.

It copies new files, updates changed ones, and leaves unchanged files alone. A failure on one file is reported in the summary and doesn't stop the rest of the backup.

## Features

- **Incremental backup.** Only new and changed files are written. Unchanged files are detected and skipped.
- **Fast change detection.** Files are first compared by size and modification time, which needs no file to be opened. Contents are compared only when the size matches but the time differs.
- **Crash-safe updates.** A changed file is first copied to a temporary file next to the backup copy and then swapped in with `ReplaceFileW`. If the program is interrupted, the old backup copy stays intact.
- **Dry run.** `--dry-run` reports what would be copied, updated, created or moved without writing anything to disk.
- **Mirror mode with an undo.** `--mirror` also removes files and folders from the backup that no longer exist in the source. They aren't deleted: they're moved into a dated `_deleted` folder inside the backup, so an accidental deletion in the source can still be recovered.
- **Per-file error handling.** Unreadable or locked files are recorded with their error message and listed in the summary. The rest of the backup continues.
- **Empty folders preserved.** Folders without any files are recreated in the backup.
- **Mirror safety limit.** A `--mirror` run is refused if it would move more than 30% of the backup's files, or more than 30% of its data, into `_deleted`. This protects against a wrong or empty source path. `--force` overrides the limit.
- **Safety checks.** Refuses to run if the destination is inside the source (which would make the backup copy itself), or if the destination exists but is not a folder. Symbolic links are skipped.

## Usage

```
teddy <source> <destination> [--dry-run] [--mirror] [--force]
```

| Option | Effect |
|---|---|
| `--dry-run` | Show what would happen, change nothing |
| `--mirror` | Also move files and folders that no longer exist in the source into `_deleted` |
| `--force` | Run a `--mirror` backup even if it exceeds the safety limit |

The options can be given in any order and combined. An unknown option, or the same option twice, stops the program with an error, so a typo like `--miror` can't silently run a different kind of backup.

Paths with spaces must be in quotes. Don't end a quoted path with a backslash (`"C:\backup\"`): Windows reads `\"` as a literal quote character.

**Example: a normal run**

```
> teddy "C:\Users\me\Documents" "D:\Backup\Documents"
Summary :
10100 ---> Total changes
0 ---> Successful updates
100 ---> New directories
10000 ---> Copies made
0 ---> Failed files
0 ---> Files moved to deleted
```

**Example: a dry run with mirror**

A file `d.txt` was added to the source, and `c.txt` was deleted from it. The dry run reports both and writes nothing:

```
> teddy "C:\Users\me\Documents" "D:\Backup\Documents" --dry-run --mirror
Total number of changes = 2
Number of updates ---> 0
Number of new files ---> 1
New directory --->0
Failed reads ---> 0
Deleted directories ---> 0
Deleted files ---> 1
See paths of deleted files and directories
Would move : D:\Backup\Documents\c.txt --> D:\Backup\Documents\_deleted\2026-12-18_19-04-53\c.txt
```

(Paths shortened; the output is otherwise as printed.)

The program returns exit code `1` for invalid arguments or paths, when a mirror run is refused by the safety limit, and when any file failed (in a dry run: when any file couldn't be compared). Otherwise it returns `0`.

## How it works

The backup runs in two separate phases.

**1. Scan (decide, don't touch).** `files_to_be_changed` walks the source recursively and compares every entry with the matching path in the destination. Each entry that needs work is recorded with a state:

| State | Meaning |
|---|---|
| `NEW_FILE` | The file doesn't exist in the backup yet |
| `NEEDS_UPDATE` | The file exists but its contents differ |
| `NEW_DIRECTORY` | The folder doesn't exist in the backup yet |
| `FAILED_READ` | The file couldn't be compared (e.g. locked by another program) |
| `DELETED_FILE` | (`--mirror` only) The file exists in the backup but no longer in the source |
| `DELETED_DIRECTORY` | (`--mirror` only) The folder exists in the backup but no longer in the source |

The scan only reads. It never writes to the destination.

**How a file is judged "changed":**

| Size | Modification time | Result |
|---|---|---|
| Different | (any) | Changed, without opening the files |
| Same | Same | Unchanged, without opening the files |
| Same | Different | Contents are compared in 64 KB blocks; changed only if they differ |

Most files in a typical run are unchanged, so most files are never opened. This works because Windows keeps the source's modification time when a file is copied (`CopyFileW`) and when the backup copy is replaced (`ReplaceFileW`), so a correctly backed-up file always has the same time as its source. This was verified by updating 10,000 files and checking that the next run found 0 changes.

**2. Execute.** `copy_files` carries out each recorded action and builds the summary. `--dry-run` is simply phase 1 without phase 2.

### Mirror mode

With `--mirror`, the scan has a second part that walks the **backup** and looks for entries that no longer exist in the source.

- **No file system queries for the check.** While walking the source, the scan stores every relative path in an `unordered_set`. Checking a backup entry is then a lookup in memory, instead of asking the file system whether the source file exists.
- **Case-insensitive, like Windows.** Windows treats `Report.docx` and `report.docx` as the same file. The paths are stored in lowercase (as wide strings, so letters like `Ă` and `Ș` are handled too) and looked up in lowercase. Without this, renaming a file by changing only its case would move it to `_deleted`, while the normal scan would consider it already backed up, and the file would disappear from the backup.
- **Only the highest deleted folder is moved.** The directory iterator visits a folder before its contents. When a folder is missing from the source, it is recorded and the iterator is told not to descend into it (`disable_recursion_pending`). Its contents move with it, so they aren't recorded separately.
- **The tool's own files are skipped:** the `_deleted` folder at the top of the backup, and leftover `.teddytmp` files from interrupted updates.

Moved entries keep their original path inside a folder named after the time of the run:

```
D:\Backup\Documents\_deleted\2026-12-16_14-53-00\Photos\2025\
```

The timestamp is taken once per run, so everything moved in one run ends up in one folder. The format goes from the largest unit to the smallest, so sorting the folders by name also sorts them by time. It uses dashes instead of colons, because Windows doesn't allow `:` in file names. Moves are done with `rename`: `_deleted` is on the same drive as the backup, so no data is copied, even for large folders.

### Mirror safety limit

If the source path is wrong (an empty or disconnected drive, a typo that points to another folder), every file in the backup looks "deleted from the source". Without a check, a `--mirror` run would move the whole backup into `_deleted`. Nothing would be lost, but it would be a mess and a scare.

After the scan, the tool adds up what the mirror part would move and compares it with the backup's total:

- **by number of files**, counting every file inside a moved folder (a moved folder is a single entry in the plan, so its files are counted with a separate walk), and
- **by size in bytes**.

The two are checked **separately**, and the run is refused if **either** exceeds its limit (30% by default, set by `MAX_PERCENT_FILE_CHANGE` and `MAX_PERCENT_SIZE_CHANGE` in `backup_engine.h`). They aren't averaged: moving 60% of the files that make up 1% of the data, or 5% of the files that make up 90% of the data, are both suspicious, and an average of the two would hide both.

The backup's total doesn't include the `_deleted` folder. Otherwise every earlier mirror run would make the next one look smaller in comparison.

- A normal run refuses and exits with code `1`. `--force` runs it anyway.
- A dry run doesn't stop. It reports that a real run would be refused.
- The limit is not applied to a first backup (there is nothing to mirror yet).

### Design decisions

- **Separate planning from doing.** This keeps the dry run honest, since it runs exactly the same scan as a real backup, and it makes the scan testable on its own.
- **Atomic replace instead of overwrite.** Overwriting a backup file in place means a crash midway leaves a half-written file, so the old good copy is lost too. Writing to `file.teddytmp` and swapping it in with `ReplaceFileW` means the backup always holds either the complete old version or the complete new one. The unusual suffix avoids clashing with users' own `.tmp` files.
- **Mirror moves instead of deleting, and is off by default.** A backup that copies deletions also copies mistakes: an accidentally deleted folder, or files deleted by ransomware, would disappear from the backup on the next run. So mirroring is opt-in, and removed entries are moved into `_deleted` rather than destroyed.
- **Fail per file, not per run.** One locked file shouldn't cost the whole backup. Errors are caught per file, stored with their message, and reported at the end.
- **Size and modification time before contents.** Opening a file is the most expensive per-file operation on Windows, partly because antivirus software checks every open. Skipping the open for unchanged files made no-change runs about 4.5× faster (see Benchmarks). The trade-off: a file whose contents changed while its size and time stayed the same is not detected. The same trade-off is made by tools like rsync.
- **Contents are compared in 64 KB blocks.** Both files are read block by block with `read`, and each pair of blocks is compared with `memcmp`. The comparison stops at the first differing block. If the two reads return different byte counts, the files are treated as different, which also covers a file that changes while it's being read. Read errors are reported as a failed file, never as "unchanged". The block size was chosen by measurement (see Benchmarks).
- **Paths are computed from text, not from the disk.** The relative path of each file is computed with `lexically_relative`, a pure string operation, instead of `std::filesystem::relative`, which queries the file system twice per file. This is safe because the source path is canonicalized once at the start, and every path from the directory iterator starts with it.
- **Destination-inside-source check.** If the destination were inside the source, each run would back up the previous backup, so the backup would grow with every run.

## Benchmarks

Measured with `Measure-Command` on a Release x64 build. The test data is generated with `generate_test_data.ps1` (fixed seed, so it's reproducible).

**Test machine:** AMD Ryzen 7 8845HS (Radeon 780M graphics), 16 GB DDR5-5600, NVMe SSD (HFS001TEJ9X110N). L2 cache: 8 MB in total. Source and backup are on the same drive.

### Optimizing no-change runs (`small`: 10,000 files × 10 KB, 100 folders)

A no-change run is the most common case: the backup already exists and only a few files, or none, have changed.

| Version | No-change run (steady) | Per file | Speed-up |
|---|---|---|---|
| Original: `std::filesystem::relative`, every same-size file read byte by byte | 9.1 s | 0.91 ms | 1× |
| Relative paths with `lexically_relative` | 8.0 s | 0.80 ms | 1.1× |
| Plus size and modification time check (unchanged files are never opened) | ~2 s | ~0.2 ms | ~4.5× |

### All scenarios (current version)

| Data set | Initial copy | No-change run | Every file changed (update all) | Run after the update |
|---|---|---|---|---|
| small: 10,000 files × 10 KB | 16.8 s | ~2 s | 130–137 s (two runs) | ~2.3 s (0 changes) |
| medium: 200 files × 1–5 MB (574 MB total) | 0.60 s | ~0.07 s | 4.4–5.7 s (two runs) | ~0.06 s (0 changes) |
| large: 1 file × 3 GB | 1.8 s | 0.016 s | 9.4–10.2 s (two runs) | ~0.02 s (0 changes) |

"Every file changed" is measured after running `generate_test_data.ps1 -ChangeLastByte`, which flips the last byte of every file and keeps the sizes the same. This is the worst case: each file must be read to the end before the difference is found, then copied and swapped in.

For `medium`, the comparison alone (`--dry-run` after `-ChangeLastByte`) took 3.2 s on the first run and about **1.3 s** on the following runs (1.36, 1.31, 1.28 s). That's 2 × 574 MB in 1.3 s, about 0.9 GB/s, close to the ~1 GB/s measured for `large`. So the comparison speed barely depends on whether the data is in one big file or in 200 smaller ones.

For `large`, the 10.2 s splits into about **6.2 s for the comparison** (measured on its own with `--dry-run`: 2 × 3 GB read and compared, about 1 GB/s) and about **3.5 s for the update** (copy to the temporary file and swap).

### Choosing the block size (`large`, comparison only, `--dry-run`)

| Block size | Memory for both buffers | Comparison time |
|---|---|---|
| 4 KB | 8 KB | ~6.35 s |
| **64 KB** (used) | 128 KB | **~6.2 s** |
| 256 KB | 512 KB | ~8 s |
| 1 MB | 2 MB | ~12.6 s |

Small blocks (4–64 KB) are fastest and about equal. Above 64 KB, the comparison gets steadily slower, up to 2× at 1 MB.

- **Why 4 KB isn't slower:** the number of `read` calls is not the bottleneck. Below the program there are more layers of buffering: `ifstream` keeps its own buffer, and Windows reads ahead in large blocks when it detects sequential reading. So even small requests result in large disk reads.
- **Why large blocks are slower:** not proven. The file is most likely already in the OS file cache during these runs, so the test mostly measures memory speed: copying from the OS cache into the buffers, then `memcmp`. Larger buffers probably make poorer use of the CPU caches. The simplest version of this explanation (a sudden slowdown once both buffers exceed one core's L2 cache) doesn't fully match the data, since 256 KB is already slower than 64 KB.
- **Windows' own copy is faster than this comparison:** copying `large` (3 GB read + 3 GB written) took 1.8 s, while comparing it (2 × 3 GB read) takes 6.2 s. The comparison reads the two files strictly in turn and copies each block twice in memory (into the `ifstream` buffer, then into the program's buffer), while the system copy overlaps reading and writing.

**Observations:**

- **Debug vs Release.** The initial copy of `small` took 18.4 s in Debug and 16.8 s in Release, only about 9% less. Most of the copy time is spent in the operating system, not in this program's code.
- **The first run after files are created or modified is much slower.** On `small`, the first no-change run after the copy took 79.9 s and later runs about 9 s. On `medium`, the first comparison after `-ChangeLastByte` took 3.2 s and later runs about 1.3 s. The likely cause is Windows Defender scanning each newly created file the first time it's opened.
- **Small files are limited by per-file overhead, not by data.** Before optimizing, a steady no-change run spent about 0.9 ms per file, while comparing 20 KB already in memory takes microseconds. The time went into file system calls made for each file, above all into opening two files per pair. Removing those opens gave the biggest gain.
- **Updates are the most expensive operation.** At about 13.7 ms per file, an update costs about 8× more than a plain copy: both files are read completely, the new contents are written to a new temporary file (which antivirus software scans), and the swap happens.

## Building

Requirements: Windows, Visual Studio 2022 (or later), C++20.

1. Open `Backup_project.sln` in Visual Studio.
2. Select the **Release** configuration and **x64**.
3. Build with **Build → Build Solution** (Ctrl+Shift+B).

The executable is created in `x64\Release\`.

## Testing

The tests use [Catch2](https://github.com/catchorg/Catch2) (version 3, downloaded by CMake) and call the engine directly, without running the program. Each test builds its own source and backup folders in the system's temp folder, runs the scan and the copy, and checks both the plan and the files on disk. The cases include the bugs found while building the tool:

- new file copied; changed file updated, with no leftover temporary file and 0 changes on the next run
- empty folder recreated
- mirror: a deleted file and a deleted folder are moved into a dated `_deleted` folder (a folder counts as one entry, not one per file)
- mirror ignores leftover `.teddytmp` files, and a rename that only changes the case of a file name isn't treated as a deletion
- safety limit: refused when too many files, or too many bytes, would be moved. One case is built so that the files and bytes percentages averaged would stay under the limit, which shows that either one alone is enough
- same size, different contents and modification time: detected as changed

To build and run them:

```
cmake -S . -B build
cmake --build build --config Release
build\Release\teddy_tests.exe
```

A GitHub Actions workflow (`.github/workflows/ci.yml`) does the same on every push, on a clean Windows machine.

## Project structure

| File | Contents |
|---|---|
| `Back_up_project/main.cpp` | `main`: argument parsing, path validation, output |
| `Back_up_project/backup_engine.h` | Data types (`State`, `SourceAndDest`, the summary), the safety-limit constants and function declarations |
| `Back_up_project/backup_engine.cpp` | Scan, file comparison, mirror search and copy/update logic |
| `tests/test_backup.cpp` | Catch2 tests for the engine |
| `CMakeLists.txt` | CMake build: the engine as a library, `teddy`, and `teddy_tests` |
| `.github/workflows/ci.yml` | Builds and tests on every push |
| `generate_test_data.ps1` | Generates reproducible benchmark data |

## Limitations

- **Windows only.** Updates use the Win32 function `ReplaceFileW`.
- **Without `--mirror`, deleted files stay in the backup.** Files removed from the source are not removed from the backup unless `--mirror` is given.
- **The mirror safety limit has no minimum backup size.** In a backup of 3 files, moving one is 33% and is refused. For very small backups use `--force`.
- **The limit is a fixed 30%.** It's a compile-time constant, not a command-line option.
- **On a first run, `--mirror` is silently ignored.** There is no backup to mirror yet, so the run is a plain backup.
- **`_deleted` is never cleaned up.** It grows with every mirror run that moves something. Old timestamp folders have to be deleted by hand.
- **A top-level folder named `_deleted` in the source** would be backed up into the same place the tool uses for moved entries, and the mirror scan would skip it.
- **Case-insensitive matching is approximate.** Paths are lowercased one character at a time with `towlower`. This covers common letters, including Romanian ones, but doesn't follow Windows' own file name comparison rules exactly for every character.
- **Mirror keeps every source path in memory.** For a source with millions of files and long paths, this can take a few hundred MB.
- **Changes that keep the size and modification time are missed.** If a program changes a file's contents and then resets its modification time, the file is not backed up. This is rare; a future `--checksum` option could force a full content comparison.
- **Backups to FAT32 or exFAT drives.** These file systems store modification times less precisely than NTFS (FAT32: 2 seconds). When backing up from NTFS to such a drive, the times won't match exactly, so every file is treated as possibly changed and its contents are compared on every run. A tolerance (e.g. 2 seconds) would fix this.
- **Files with identical contents but different times are re-read on every run.** If a file has the same size and contents as its backup copy but a different modification time (e.g. it was saved without changes), the contents are compared, the file is reported as unchanged, and the times stay different. The next run compares it again. Fixing the backup copy's time after a successful comparison would avoid this.
- **Paths with non-ASCII characters** (e.g. `ă`, `ș`) may not be handled correctly, because arguments are read as narrow `char` strings.
- **A symbolic link in the destination stops the run** instead of being reported as a single failed file.

## Roadmap

- [x] Compare size and modification time before contents
- [x] Compute relative paths without file system calls (`lexically_relative`)
- [x] Compare contents in 64 KB blocks instead of byte by byte
- [ ] Set the backup copy's modification time when the contents turn out identical, so the file isn't re-read on every run
- [ ] Overlap the reads of the two files (or read with the Win32 API directly) to get closer to the speed of the system copy
- [ ] Fewer file system calls per file for the destination (`exists`, `is_symlink` and others are called separately)
- [ ] `--checksum`: always compare contents
- [ ] Time tolerance for FAT32/exFAT destinations
- [x] `--mirror`: move files and folders that no longer exist in the source into a dated `_deleted` folder
- [x] Options in any order; unknown options rejected
- [x] Mirror safety limit: refuse when more than 30% of the files or of the data would be moved, with `--force` to override
- [x] Dry run: list each planned move with its target path
- [x] `--mirror` on a first run: skip the mirror part instead of stopping
- [ ] Minimum backup size for the safety limit, and a command-line option for the percentage
- [ ] An option to remove `_deleted` folders older than a given age
- [x] Non-zero exit code when any file failed
- [ ] Unicode paths
- [x] Unit tests (Catch2)
- [x] CMake build and GitHub Actions CI
- [ ] Progress output while backing up (a long run currently prints nothing until the end)