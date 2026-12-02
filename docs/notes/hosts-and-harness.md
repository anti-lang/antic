# Hosts and test scripts

`docs/vm-setup.md` gives the images, packages and SSH setup. This note holds what no other
file does.

## Reaching the machines

- The Linux ARM64 VM is `anti-linux` and the Windows 11 ARM64 VM is `anti-windows`, both
  in `~/.ssh/config` on the Mac with the user and the address. Name them and nothing else
  in a command or a document, so an address that changes is one edit in one file.
  `docs/vm-setup.md` gives the entry.
- Pass `-o BatchMode=yes` to every `ssh` and `scp`, so a missing key fails rather than
  asking. Use `ssh -n` inside a script, since `ssh` otherwise eats the input of the
  script.
- Both VMs hold their tools in the data directory of the user, under a name of their own:
  `~/.local/share/anti-vm` on Linux and `%LOCALAPPDATA%\anti-vm` on Windows. The name is
  of the test machines and of no product. A name of its own keeps it clear of an install
  of Anti in `~/.local/share/anti`, which step 5 of a release writes and removes on the
  same machine. The product installs to `%LOCALAPPDATA%\anti` as `docs/decisions.md`
  settles. The tree each
  run replaces is `~/antic-check` and `%USERPROFILE%\antic-check`, built with Ninja on
  Windows. Nothing of a VM stands outside the profile of its user, so a reset is those
  directories. `C:\anti` held the Windows tools once and is gone. A directory there is
  outside the profile, and no backup, sync or reset of the account reaches it.
- Send a tree as `git ls-files -z | xargs -0 tar cf tree.tar` and extract it with
  `tar -xmf`. Without `-m` the Mac's file times return, and Ninja keeps newer objects of an
  older source. That cost four false failures on 2026-09-19.
- On Windows, write the commands into a `.cmd` file with CRLF endings, copy it over and run
  `ssh -n ... "cmd /c %USERPROFILE%\x.cmd"`. The file calls `vcvarsall.bat arm64` first.
- A program built by `run_program.cmake` has no `.exe` suffix. `cmd` runs a copy named
  `x.exe`.

## Which host runs what

| Host | Suite | Sanitizers | Only there |
|---|---|---|---|
| Mac | 1663 | ASan, UBSan, 1662 each | macos-x86_64 under Rosetta, `emit_identity` with `WRITE=yes`, `anti sdk export`, lldb |
| Linux VM | 1595 | ASan, UBSan, 1594 each | glibc sysroot, linux-arm64 programs, linux-x86_64 under `qemu-x86_64`, gdb |
| Windows VM | 1583 | none | windows-arm64 programs, windows-x86_64 under the x64 emulation, the Win32 expected files |

The counts are of 2026-10-08. A host runs fewer tests than the Mac because a test that
needs something it lacks is not registered or skips. Linux skips the five tests of `./r` and
`macos_sdk`. Windows also skips `sysroot_digest`, `installer_github` and
`manifest_signature`.

On the VMs two scripts in the home directory run a whole check. `~/antic-check-run.sh`
on Linux builds and runs `host`, `asan` and `ubsan` into `~/run-host.log`,
`~/run-asan.log` and `~/run-ubsan.log`, and writes `~/run-done` at the end.
`%USERPROFILE%\check-run.cmd` on Windows configures `build`, not `build\host`, and
builds and runs the suite. Neither script is in the repository.

`debug_info` runs the debugger of the host, lldb on the Mac and gdb on Linux, and takes
neither from the other. No host here debugs a Windows program.

A sanitizer preset names no path of one machine. It takes the sysroot and the raylib
source of the host build, from the cache of `build/host/`, when its own default is not on
disk. That is the `antic_shared_path` macro of `CMakeLists.txt`. The presets held the
Mac's `build/sysroot` before, and `cmake --preset asan` on the Linux VM, whose downloads
live in `~/.local/share/anti-vm`, then built a runtime with no sysroot and failed to link
102 programs.

Anti uses no CI, and no machine here has an x86_64 processor. Each arm64 host runs the
x86_64 programs of its own system under emulation, as "x86_64 under emulation" in
`docs/vm-setup.md` says. `ANTIC_EMULATED_TARGET` of `tests/CMakeLists.txt` names the
target, and the program tests of that target run through `EMULATOR`, which is
`qemu-x86_64` on Linux and empty on macOS and Windows, which emulate without being
asked. The last run on real x86_64 hardware was the workflow run of 2026-10-08.

## Quirks

- `execute_process` with `OUTPUT_VARIABLE` drops the CR of each CRLF and every NUL on every
  host. A lone CR stays. `ENCODING NONE` changes nothing there. `OUTPUT_FILE` keeps all.
- On Windows CMake decodes captured output through the console code page unless
  `ENCODING NONE` is given, which turned UTF-8 into CP437.
- The C runtime of Windows answers `raise` from its own signal table. Its default ends the
  process with code 3. It resets a handler before it calls it. It adds
  its own console handler at the first `signal` of SIGINT or SIGBREAK. Windows calls console
  handlers newest first.
- `git mv` stages at once. A later `git add X && git commit` commits the whole index. Check
  `git diff --cached --stat` before every commit.
- zsh does not split `$OPTS` into words. Run such scripts with `bash`.
- `pkill -f` matches the `ssh` session that runs it.
- `tools/docs-style/check_docs.py` reads `CMakeLists.txt` as Markdown. Every comment is a
  heading to it, and code joins its sentences. Compare its count with that of HEAD.
- To test a staged tree before a commit, run `git checkout-index -a --prefix=<dir>/` and
  configure `<dir>` with the `ANTIC_*_DIR` values of `build/host/CMakeCache.txt`. A full run
  takes a minute on the Mac.
- The MSVC branch of `tests/binary_stdio.h` has never compiled. No host here builds with
  `cl`.
- The two debuggers read the debug information of `-g` differently. gdb gives a position to
  every frame of a backtrace. Apple's lldb gives one to the frame that stops and names the
  function alone below it, because the compile unit describes no function of its own yet.
  Neither reaches `main` by its Anti name: it shares its address with the symbol of the
  runtime entry, so lldb prints `app.main` and gdb `anti.rt[main]` for the same frame.
- gdb writes the last segment of a dotted symbol in brackets. `com.example.step.step` prints
  as `com.example.step[step]`, and a test that matches a function name leaves the character
  before the segment open.

## Sanitizers

- The runtime of AddressSanitizer for x86_64 stops under emulation. Under `qemu-x86_64`
  every program of `--memory-checks` ends at once with `CHECK failed:
  sanitizer_allocator_primary32.h:293`, before `main`. Under the x64 emulation of
  Windows it prints `interception_win: unhandled instruction` for three functions of
  the system and then `CHECK failed: asan_malloc_win.cpp:235`. Rosetta runs it, and
  `memory_checks_list.anti` built for macos-x86_64 at `--cpu v1` reports its read
  after free there. The Mac runs `memory_checks_list_macos-x86_64` and
  `std_builder_room_memory_checks_macos-x86_64` at `v1`, and no `memory_checks` of that
  target, whose pattern literal needs `anti.regex` at x86-64-v3. The tests of
  `--memory-checks` for linux-x86_64 and windows-x86_64 link their programs and report
  themselves skipped. They passed on real x86_64
  hardware on 2026-10-08, in the last workflow run.

- LeakSanitizer runs on the Mac only through the presets.
  `cmake --build --preset asan` and `ctest --preset asan` set
  `ASAN_OPTIONS=detect_leaks=1`. `ctest --test-dir build/asan` checks no leak on the
  Mac, and Linux checks leaks in every form.
- The build runs antic under ASan on the standard library. A leak there stops the
  build, and dozens of tests then fail with `cannot find module`. Read the first
  `Direct leak` of the build log.
- The Linux VM has no llvm-symbolizer. Run with `ASAN_OPTIONS=symbolize=0`, take each
  `(binary+0xoffset)` of a stack and give the offset to `addr2line -f -C -s -e`.
- ASan on Linux checks a use after return by default and the Mac does not. A pointer
  into the frame of a returned function fails on Linux alone.
- glibc declares both pointers of `memcpy` non-null, and UBSan on Linux stops at
  `memcpy(p, NULL, 0)`. The C library of macOS declares nothing, so the Mac passes.
- glibc opens a directory as a stream, and its end reads as the largest offset. A read
  of the whole file then asks for 2^63 bytes, which ASan refuses with a stop.
- A race test on the slow ASan build of the VM sees orders the Mac never shows. A
  reader that stops at a flag reads once more after it.
- ctest starts a test that failed in the last run before every other one. The
  heaviest tests start then as well, and four of the 14 cores of the Mac are
  efficiency cores. A large matrix program whose dev build takes antic 20 s under
  UBSan then passes the 60 s of its runner, fails, and starts first again. Run
  that test alone once with `ctest --preset ubsan -R '^<test>$'`. It passes, and
  the next run of the suite starts it by its cost.
- `MallocScribble=1` fills fresh memory of macOS `malloc` with `0xaa`. A test of memory
  that must be zeroed sets it, as `program_alloc_owning` does.
- ctest and `cmake -P` on the Mac raise the stack limit of every child to the hard
  limit, 64 MB, and on Linux a child keeps 8 MB. Under ASan and UBSan at `-O0`,
  `io_expr_body` of `antl_tree.c` and `walk_at` of `antl_verify.c` take about 8 KB of
  stack each, so a walk of 1000 levels passes on the Mac and overflows on Linux. A
  binary run by hand on the Mac gets the 8 MB of the shell, as Linux does.

## Windows traps

- CMake's `file(WRITE)` writes CRLF on Windows. A file compared, hashed or read by its
  lines is written with `write_bytes` of `tests/program_output.cmake`, which gives the text
  to `cmake -E echo_append` with an `OUTPUT_FILE`. `file(CONFIGURE)` with
  `NEWLINE_STYLE UNIX` adds a newline after the last line, drops the CR of a CRLF and
  rewrites a line of `#cmakedefine`.
- clang for an MSVC target evaluates the arguments of a call from the last to the first.
  Two calls with effects in one argument list give other output there, in antic and in a
  C test program alike. Bind each to a local first.
- `if(EXISTS)` needs the `.exe` of a program, while `execute_process` finds it without.
  The tests name the tools of the runtime archive by `ANTIC_RUNTIME_OBJDUMP` and
  `ANTIC_RUNTIME_READOBJ`. Without the suffix, 13 checks of the runtime skipped.
- antic writes objects as `.obj`, and the tests name a dev object with `anti_object`.
- The `file://` URL of a Windows path is `file:///C:/dir`. anti refuses `file://C:/dir`.
  On macOS and Linux it refuses `file:///C:/dir` as a path of another system, by Q15 of
  "Answers of 2026-10-24" in `docs/decisions.md`.
- Windows follows no link written with `/`. `file(READ_SYMLINK)` gives a link back with
  backslashes. CMake reads a junction as a link to an absolute path such as
  `C:/Program Files`.
- Windows holds a program for a moment after it ran, and a write fails with `EACCES`.
  `platform_open` of the tools retries a write for up to two seconds.
- Smart App Control, in evaluation mode on anti-windows, maps a new program for 0.2 to
  1.6 s after it ran, through `AppIDSvc`, `CryptSvc` and the `applockerfltr` driver. A
  write in place then fails with `ERROR_USER_MAPPED_FILE`, which the C runtime gives as
  `EINVAL`, and `MoveFileExW` cannot replace the file. `files_copy_program` writes beside
  it and replaces it with `platform_replace_program`. `RmGetList` of the Restart Manager
  names the holders of a file.
- clang ignores `--ld-path` for an MSVC target. `-fuse-ld=lld` with `-B<dir>` finds
  `lld-link` in that directory.
- The `arm_neon.h` of the MSVC CRT makes `float32x4_t` a union, which clang passes in
  integer registers. The C of the tests names the sysroot with `-idirafter`, so clang's
  own headers come first.
- clang writes the file name of a line marker of `-E` as a string of C, with each
  backslash doubled.
- `%LOCALAPPDATA%/anti-vm` expands to a path with both separators. A comparison of paths
  in a tool unescapes and compares text, never assumes one separator.
- An installed Anti in `%USERPROFILE%\.anti\bin` stood on the PATH of the VM, and CMake
  took `llvm-ar` and `lld-link` from it. The configure step now sets every tool itself.

## CMake traps

- `if(x IN_LIST y)` needs a policy that `cmake -P` does not set. Scripts use
  `list(FIND)`.
- `string(REGEX REPLACE "^[^=]*=" ...)` replaces again after each match, since `^` holds
  anew. Take a value with `REGEX MATCH` and `CMAKE_MATCH_1`.
- `file()` reads a backslash as a separator. A POSIX path that holds one is made with
  `mkdir` and `cp`.
- A tree configured before keeps the tools of its stored compiler information as plain
  variables over the cache. `antic_use_pinned_tools` sets them after `project()`.
- A list of CMake reads a `[` as the start of a group, so a list of `[=[` holds one
  element. A script loops over the brackets it names instead.

## Helpers of the runners

`tests/program_output.cmake` holds what more than one runner needs, one function
each:

- `antic_build` runs a build of antic that must end with 0 and print nothing, and
  `antic_program` builds a program through it. `antic_run` hands back the status and
  both outputs, for a refusal or a warning the runner reads. The test `antic_calls`
  refuses an `execute_process` of antic in a runner.
- `expect_same_bytes` and `expect_same_text` compare a whole output with what is
  expected and name the first line that differs. `bytes_difference` gives the same text
  without failing, which `run_emit_identity.cmake` prints for each text that moved.
- `tool_run` runs a tool beside antic, `anti_run` runs anti with a cache of its own,
  and the `fake_release_` functions write the release of the installer tests.

Two more files of `tests/` hold the shared part of one family of tests each.
`tests/package_tree.cmake` reads the package that `package_pack` packed and unpacked,
for the tests `package_<part>`, each in a directory of its own. `tests/release_copy.cmake`
makes the copy of the tree with its stand-ins and runs `./r --dry-run` on it once, for
each of the five tests of `./r`, which then run the script again as each needs.

## Test hooks

- `ANTI_DEV_CPU` compiles the processor simulation into `src/rt/cpu.c`. With it,
  `anti_rt_cpu_level` reads the level from the environment variable `ANTI_CPU_LEVEL`
  instead of the processor, so a test on this machine sees the refusal a lower machine
  gets. The unit tests are the only build that defines it. The runtime of the archive
  is compiled without it, so a shipped program reads no variable of its own and the
  one-environment-variable rule holds.

## What a fresh build and the VMs catch

- A build directory here has been configured more than once. That hides a read
  of a `find_program` variable above the call that writes it, since the first
  run alone takes an empty string. The release script configures a fresh export
  of the commit, which is the only build that sees it. `find_order` refuses the
  order now.
- `setenv` and `unsetenv` are POSIX and outside the C11 library. The headers of
  Apple declare them under `-std=c11` and musl and glibc do not, so a file that
  uses them without `_POSIX_C_SOURCE` compiles on the Mac alone.
- Every host builds the runtime of every target as the cross build since
  `7c0a805`. A Linux host built its own before, and failed seven tests. That
  library had the glibc headers, the build type of the tree and the outline
  atomics of libgcc.
- The Windows VM answers ssh with `cmd`, not with a shell. A command with `;`
  or `&&` in it reaches the program as arguments. Send a `.cmd` file, or call
  `cmd /c` with one command.
- A build compiles antic and anti for its own host alone. `host_sources_<host>`
  compiles their sources for the Linux and Windows hosts with the options of a
  package. A warning of another host's headers then fails on the Mac.
- Run the Windows suite under `vcvarsall.bat`, as `%USERPROFILE%\test.cmd`
  does. Without it, CMake finds no Ninja and `deps_dir` fails. The full suite
  with `-j4` took 8 min 36 s on 2026-10-02.

## Choosing the tests of a change

Every test carries one area or more as a label of ctest, by answer 2 of "Answers of
2026-11-25" in `docs/decisions.md`. The line `areas:` of `tests/test-areas.txt` names
the set, and each area has one rule:

| Area | A test carries it when it |
|---|---|
| `compiler` | runs antic, itself, through anti or through a runner, or reads `src/antic/` |
| `runtime` | runs antic or anti, names the runtime archive, or reads `src/rt/` or `src/native/` |
| `std` | runs antic or anti, names the runtime archive, whose `std/` holds the library, or reads `src/std/` |
| `tool` | runs anti, or reads `src/anti/` |
| `packaging` | checks the pins, the toolchain, a package, the installers, `./r` or `deps_dir` |
| `repo` | is a guard that reads files of the whole tree |
| `unit` | is a C unit test, `unit_<file>`, or a program of the runtime of `tests/unit/` |

- `tests/test_areas.cmake` reads the map. In `tests/CMakeLists.txt` and
  `src/native/CMakeLists.txt` a call `antic_test_area(<area>...)` opens a section, and
  the next call gives every test registered in between the areas of the section. A
  test of another area inside a section stands between two calls of its own.
- `test_areas` refuses a test without an area and a label outside the set. It reads the
  command of each test: one that names antic lacks no area of `compiler`, `runtime` and
  `std`, and one that names anti lacks no area of those and `tool`. A program name
  counts only before `,` or the end of its word, so `antic_unit_tests` is no antic.
- A test of `packaging` carries `packaging` alone, and `repo` or `unit` when it is one,
  by answer 2 of "Answers of 2026-11-28". The names of its command ask for no area, and
  `test_areas` refuses one that carries `compiler`, `runtime`, `std` or `tool`.
- The same test refuses a line of the map whose path names nothing. It also refuses a
  script of `-DSCRIPTS` that does not spell the path of the map. `tools/compile.sh` is
  that script.
- `./c test changed` reads `git diff --name-only --no-renames HEAD` and the untracked
  files outside `build/`. `./c test changed origin/main` reads every commit since
  `origin/main` as well, which is what a push holds.
- The first line of the map that names a path decides for it. `none` selects nothing,
  `all` every test, and a path no line names selects every test. Every change that
  selects a test adds `unit` and `repo`.
- A change of `src/antic/`, `src/rt/` or `src/std/` selects `unit` and `repo` alone, by
  answer 1 of "Answers of 2026-11-28", and the full suites of the push run the rest. The
  areas `compiler`, `runtime` and `std` stay labels that `ctest -L` reads by hand:
  `tools/fuzz/` selects `compiler`, `src/native/`, `LICENSES/` and `LICENSE` select
  `runtime`, and no path selects `std`.
- `named` selects the tests whose line in a `CTestTestfile.cmake` of the tree names the
  file, a file of its stem beside it or a directory of `tests/` that holds it. A path
  that no test names in any of the three ways selects every test. A program of
  `tests/matrix/` is three tests, and every refusal of the matrix runs in that directory.
- `lines`, the word of `tests/known-failures.txt`, reads `git diff -U0` of the file. Each
  line the change adds or removes names a test by its first word, and the change selects
  those tests. An empty line, a comment or a name that is no test of the tree selects
  every test.
- `cases`, the word of `tests/CMakeLists.txt`, reads `git diff -U0` of the file, the file
  at the base and the list of `ctest --show-only=json-v1`. A list of cases is the
  arguments of a `foreach(case ...)` after its first line, or of a `set(<name>_cases ...)`
  that a `foreach(case IN LISTS <name>_cases)` reads. When every changed line stands in
  such a list, the change selects the tests whose registration the list of ctest places
  in the body of the loop. A line that is empty or a comment alone, outside a text that
  spans lines, selects no test. A hunk that removes cases and adds none, a removed line
  outside a list and a loop that registers no test select every test.
- A line that `cases` reads as added outside a list of cases, such as a new `add_test` or
  a new call of a helper, selects the tests that ctest registers from it, by answer 1 of
  "Answers of 2026-11-28, second set". The line ties to the command it stands in, and
  the command to the tests whose chain of frames in the list of ctest holds its first
  line in `tests/CMakeLists.txt`, the reading of the lists of cases. A command that
  registers no test, such as a `set(...)`, a `function(...)` or an `antic_test_area(...)`,
  and a command that the change adds in part, its first line kept, select every test.
  A new test with its new runner selects every test, by the line `tests/runners/ all`.
- `tests/test_areas.cmake` run with `cmake -P` and `SELECT=words`, `lines` or `cases`
  does the reading for `./c test changed`, and the test `test_areas_selection` holds the
  three on the map of the tree and on made-up files.
- The word prints the number of changed paths, the areas and the number of tests. It
  runs `ctest -j<cores> -L` on the areas, then `--tests-from-file` on the tests outside
  them that `named`, `lines` and `cases` select. ctest adds the fixtures a selected test needs, such as
  `dev_object_<module>`, beyond the count.

## Reusing a coverage run

A batch of the coverage phase measures the suite before its first commit and after its
last. Answer 3 of "Answers of 2026-11-25" in `docs/decisions.md` lets it take the
"after" run of the batch before as its own "before" run. That holds when nothing that
the suite measures changed since.

- `./c coverage` writes `build/coverage/commit.txt` beside `summary.txt` when the last
  part ends. Line 1 is the commit of `HEAD`, line 2 `clean` or `modified`. The first
  part removes the file, so a run cut short leaves none.
- A run is `clean` when no file outside `docs/`, `CLAUDE.md`, `README.md` and
  `CHANGELOG.md` differed from `HEAD` at the start of the first part and at the end of
  the last, and `HEAD` stayed the same.
- A batch reuses the run when line 2 is `clean` and both commands print nothing:

```bash
git diff --name-only "$(head -1 build/coverage/commit.txt)" -- . ':!docs/' \
    ':!CLAUDE.md' ':!README.md' ':!CHANGELOG.md'
git status --porcelain -- . ':!docs/' ':!CLAUDE.md' ':!README.md' ':!CHANGELOG.md'
```

- Otherwise it runs `./c coverage` as before, and its parts with `./c coverage part
  1/3` in a session whose command ends after ten minutes.
- A batch runs its "after" run at its last commit that changes a file outside those
  texts, so the next batch can take it. The report and the records of the times then
  follow as commits of texts alone.

## The open lists of the v2 specification

Two tests hold the steps of v2 to `docs/v2-spec.md`, each with a list of what is open.

- `spec_examples` builds every `anti` block of the specification through
  `tests/runners/run_document_examples.cmake` with `SPECIFICATION=ON`. An example is
  its rule id, a `.` and its place under the rule, as `S-15.1`.
  `tests/spec-examples-open.txt` lists the examples that do not pass yet.
- A program of the specification prints its result, has a `text` block with the output
  and exits with 0, so `spec_examples` runs it. `E-12` reads a file and `LIB-26` opens a
  window. Both have no `text` block and are built alone.
- `spec_rules_named` reads every file under `tests/` for a rule id in square brackets,
  through `tests/runners/run_spec_rules.cmake`. An Anti source names a rule with the
  comment `// [S-15]`, and a CMake file with `# [S-15]`. `tests/spec-rules-open.txt`
  lists the ids that no test names yet.
- A step that builds a rule removes the line of each example the rule makes pass. The
  comment before the line goes with it, in the commit that makes the example pass.
  `spec_examples` fails for a listed example that passes, so no line stays behind.
- A step that adds a test of a rule writes the id in brackets in the test. The same
  commit removes the id from `tests/spec-rules-open.txt`. `spec_rules_named` fails for
  a listed id that a test names.
- A change of the specification that adds an example or a rule adds its line in the
  same commit. A commit that makes the new example pass or adds the test of the new rule
  adds none. The line of an example names its first error.
- Both lists select the area `repo`, so `./c test changed` runs both tests for a change
  of either list. A change of `docs/v2-spec.md` alone selects no test, so the commit
  that changes it runs `ctest -R '^spec_(examples|rules_named)$'` as well.

## For the next session

- Auto mode refuses `git checkout -- .` and other resets of the working tree. To split
  a finished change into commits, save `git diff` as a patch, cut it by file and hunk and
  apply each part with `git apply --cached`. The working tree stays as it is.
- Copy the checkout with `git archive` or `git ls-files`, never with `cp -r .`, which
  copies `build/` into itself.
- One suite per build tree at a time. Two `ctest` runs in one tree fail each other's
  tests. A command started with `&` in a tool call keeps running after the call returns.

- The toolchain is frozen at `23.1.1-anti.8` on Linux and Windows and at
  `23.1.1-anti.9` on macOS, whose tools add llvm-objcopy, llvm-strip and dsymutil.
  `23.1.1-anti.5` added opt, llc and
  `libunwind.a` to `23.1.1-anti.3` for the LLVM back end, anti.6 added
  llvm-profdata and the profile runtime for profile-guided optimisation,
  anti.7 gave every static musl tool a thread stack of 8 MiB, and anti.8 added
  llvm-cov for the coverage measurement, which no package carries. A toolchain change goes to
  `docs/toolchain-later.md` as one line.
- Both VMs ran the suite after the libc check. Linux passed 408 of 408, and both
  sanitizer suites 407 of 407 with `cmake --preset asan` and `ubsan` and no other option.
  Windows passed 388 of 388 and skipped `sysroot_digest`, which a Windows host always
  skips. `emit_identity` passed on both.
- The `std_toml` segmentation fault of `d32dd31` is fixed. It was never the error path:
  antic supplied the out pointer of a `catch` binding over stack storage it never zeroed,
  and the `=` in `Document.read` tore down whatever the frame held. `docs/decisions.md`
  holds it under "Object model", and `program_out_slot` pins it on every host.
- `trap_table` reads the two labels with `table[._]run:` and `table[._]main:`. Each host
  spells them its own way: `table.run:` on ELF, `_table.run:` on Mach-O and
  `_A5table_run:` on COFF, which writes the last segment of a dotted name after an `_`.
  The pattern held the dotted form alone, so the match was empty on Windows and the test
  reported that release mode checks a table in a dispatch.
- Windows has no debugger test. The CodeView line table of a `-g` build was read instead,
  with `build\runtime\bin\llvm-readobj.exe --codeview` on the object of the two sources
  that `tests/runners/run_debug.cmake` writes. It names `com/example/step.anti` and `app.anti` in
  its `FileChecksums`, and one `FunctionLineTable` per function with the statement lines:
  1, 3 and 4 for `step`, 3 and 5 for `helper`, 8, 10 and 11 for `main`. A debugger check
  on Windows, with lldb of the tools or WinDbg, is the one debug test not run on any host.
- antic takes the search roots and the sources of `-I` with forward slashes on Windows. A
  root spelled with backslashes matches no source, and every module path is then the whole
  path, which is not a lowercase identifier.
- On Windows, `%USERPROFILE%\main-suite.cmd` extracts `%USERPROFILE%\tree.tar` into the
  tree, then configures, builds and runs the suite into `main-*.log` there.
- The next session starts at item 14 of "First sessions" in `CLAUDE.md`.
- A signed enum on Windows turns a comparison with a `size_t`, or a conversion to an
  unsigned operand, into an error that the Mac never shows. Convert the enum first.
