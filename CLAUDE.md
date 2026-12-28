# Handover

This repository is the Anti language. It holds `antic`, the `anti` tool, the
runtime, the standard library, the runtime archive with its native libraries,
and everything served from anti-lang.com. The book lives in
`FoundingFuture/book-writing-a-compiler` and is not a concern here.

## Branch v2

This branch builds Anti v2.0. `main` holds v1 and stays as it is. Since
2026-12-01 v2 is built from a small core. The feature review and the
inventory of incomplete features of that day in `docs/reports/` say why, and
`docs/reports/2026-12-02-v2-sprint-1.md` reports how the core was defined.

- Build what `docs/v2-spec.md` states and nothing beyond it. A rule id names
  each rule, and a test names the rules it checks.
- The tree is cut down in place. Each step deletes or changes one feature of
  the order of work in `docs/reports/2026-12-02-v2-reuse-compiler.md` and
  `docs/reports/2026-12-02-v2-reuse-rest.md`. It takes the code, the tests,
  the notes and its lines of `CLAUDE.md` with it, and ends with a green suite.
- Code that v2.0 does not need is deleted, never kept unbuilt. Git history
  keeps it.
- A step that removes a feature removes its examples from
  `docs/anti-syntax-overview.md`, the guide and the notes, so the tests that
  compile them stay green. The manuals are rewritten for v2 in the last step.
- Coders work in worktrees that the coordinating session creates, merges into
  `v2` and removes, two at a time. A coder works in its worktree alone,
  commits to its branch and never pushes. It configures its tree once with
  `cmake --preset host -DANTI_DEPS_DIR=<main checkout>/build/deps`, so it
  reads the pinned downloads of the main checkout.

## Order of authority

1. `docs/v2-decisions.md`, Eddie's decisions for v2.
2. `docs/v2-spec.md`, the specification of v2.0, with
   `docs/v2-feature-ledger.md`, which says for every v1 feature whether it is
   core, library, later or dropped.
3. The documents of v1: `docs/decisions.md`, `docs/anti-object-model.md`,
   `docs/anti-language-additions.md`, `docs/tooling.md`,
   `docs/tooling-addendum.md`, `docs/distribution.md` and
   `docs/libraries-for-c.md`. They hold the detail of what v2 keeps from v1
   unchanged. Where one disagrees with the first two, the first two win.

The choices inside a compiler pass are in `docs/notes/`.
`docs/notes/value-rules.md` holds the pinned outputs a change rewrites, the
leak-check pattern and the traps of the value rules. The design pages of the
runtime archive, the build tool and the standard library are in `docs/site/`.
The test machines are in `docs/vm-setup.md`, and the traps of the hosts, the
sanitizers, Windows and CMake scripts in `docs/notes/hosts-and-harness.md`. Do
not re-open a settled decision without asking Eddie.

## Rules

- No AI attribution anywhere: no Co-Authored-By lines, no session links, no
  "generated with" notes in commits, files or pull requests.
- Commit messages: a short subject line, a body that states what changed and
  why. No emoji, no trailers.
- Every tool a build runs comes from the pinned release of
  `anti-lang/llvm-tools` under `build/deps/`, on every host: the Mac,
  anti-linux and anti-windows alike. clang compiles, lld links, llvm-ar
  archives, and the tests assemble with llvm-mc. Never a compiler,
  linker, assembler or archiver of the host: no system gcc or clang, no
  Apple ld, no GNU ld, no MSVC. Each target's runtime is the cross build against its pinned
  sysroot, musl for Linux, the host's own target included. The configure
  step refuses a tree that would run a tool of the host, and the test
  `pinned_tools` checks it. See "Scope and toolchain" in
  `docs/decisions.md`.
- Warnings are errors in all of our own code. That is the compiler, the
  tools, the runtime and the native glue code. It is also the tests and
  anything the packer or the release script builds. A part of our code built without them is a gap to
  close. The set stands in `tools/warnings.cmake` alone, and the test
  `warning_set` refuses a flag spelled anywhere else.
- A warning is fixed by changing the code so it is correct. No pragma, no
  `-Wno-` flag, no cast or `(void)` whose only purpose is to hide it. A
  warning that is genuinely wrong is silenced at that one line, with a
  comment giving the reason.
- Third-party sources in `src/native/` build with the warning flags of their
  own projects, from `src/native/warnings.cmake`, and are never patched to
  silence a warning. Our glue code around them stays under our flags. See
  "Warnings" in `docs/c-guidelines.md`.
- A commit that changes only files under `docs/`, or `CLAUDE.md`, `README.md`
  or `CHANGELOG.md`, runs the docs-style checker over its `.md` files and
  nothing else. That covers reports and notes. Prose is prose wherever it
  sits. A push made only of such commits needs no suite.
- A commit that changes anything else runs the tests of the code it
  changes, by the answer of 2026-12-22 in `docs/v2-decisions.md`: the tests
  it adds or changes and the tests that `./c test changed` selects. Before a
  push, by "Answers of 2026-12-26, second set", the full `host` suite runs once
  for a batch of merged steps, where code changed. The `ubsan` suite runs the
  areas that changed, `ctest --preset ubsan -L '^(<area>|...)$' -LE '^modes$'`.
  Its preset compiles with `address,undefined`, so no `asan` suite runs beside
  it. A run that passed is not repeated on the same code. The presets of `asan`
  and `ubsan` set `ASAN_OPTIONS=detect_leaks=1` and compile with `-g`, by Q8 of
  "Answers of 2026-10-24".
  UndefinedBehaviorSanitizer found a real defect on its first run here, a
  `bool` field read as 64 that the ordinary build passed over.
- The `host` suite finishes in under 20 minutes and each sanitizer suite in
  under 30 minutes with `ctest -j14`, the number of cores of the development
  Mac, by answer 1 of "Answers of 2026-12-03" in `docs/v2-decisions.md`.
  Until then the limit was 9 minutes for each. Every
  time a step measured stands in `docs/notes/suite-times.md`. The last ones
  are `host` 562 s and `ubsan` 308 s for 1262 tests, of the last batch of
  2026-12-28. A suite past its limit gets faster tests, never fewer: see
  "Repository layout" in `docs/decisions.md`.
- Every comment and every `.md` file follows the docs-style rules of
  `tools/docs-style/rules.md`. The checker reads `.md` files alone. Run `python3 tools/docs-style/check_docs.py <files>`
  on the `.md` files before committing, read its exit status without a pipe,
  and fix every finding. The configure step installs `tools/hooks/pre-commit`,
  which runs the checker on the staged `.md` files and refuses a commit with a
  finding. Comments in source and CMake files follow the rules
  for comments without the checker. The tool output under `docs/audit/data/`
  stays as the tools wrote it. The copy under `tools/` is pinned on purpose, so
  the rules do not change when the skill it came from syncs.
- No CI. Anti runs no GitHub workflow, and the test `no_workflows` refuses
  any file under `.github/workflows/`. Every suite runs on the development
  Mac and on the two VMs of `docs/vm-setup.md`.
- One commit per logical change, and no pull requests. On this branch the
  coordinating session pushes to `origin/v2` after every merged step, and a
  coder never pushes.
- The feature freeze of v1 gives way to the specification on this branch.
  antic, anti, the runtime and the standard library get what
  `docs/v2-spec.md` states, and no feature, module, option or command beyond
  it.
- The gap procedure. Where `docs/v2-spec.md` is silent, take the smallest
  option that keeps every struct C layout and the IR free of sizes. Record
  one `[provisional]` line under "## Provisional" of `docs/v2-decisions.md`
  with its reason, and continue.
  Questions go in the report at the end of the session and nowhere else.
- A `[provisional]` entry is a decision made by a session that Eddie has not
  reviewed yet. It is binding until Eddie changes it. Nothing is ever removed,
  disabled or narrowed because it is provisional. Provisional entries are
  reviewed by Eddie in batches, and a review either removes the tag or changes
  the entry. No other action follows from the tag.
- Never two calls that emit code or have side effects in one argument list.
  Bind each to a local first. C leaves the order of the arguments unspecified.
  antic built by clang for Windows emitted another program when a call in
  lower.c passed two of them. The test `emit_identity` compares the output with
  the Mac's.
- Every session ends with a report in `docs/reports/<date>-<subject>.md`.

## Distribution

The target stands under "Binary distribution" in `docs/decisions.md`.

- Building Anti takes the pinned toolchain under `build/deps/`, clang included, on
  every host. Using Anti takes the pinned LLVM tools that travel inside every
  package. No C compiler ships, and no user needs one.
- Six packages, one per platform, each complete on its own. Each holds antic and
  anti with the pinned LLVM tools beside them in `bin/`, and the standard library.
  The library stands there as library files and as the dev objects of all six
  targets, which `antic --dev` links.
  It also holds the runtime of
  all six targets with its bitcode of full LTO, and the native libraries and their
  headers. mimalloc, the C allocator of every program of musl, stands beside the
  runtime of each Linux level. The sysroots of every target, the licence texts and the record of their upstream sources complete it. Nothing is downloaded at install time or later. One package builds for all
  six targets with no network. Apple's frameworks are the one thing a package lacks.
- antic and anti use only what is in the package. The three
  exceptions are `antic --linker platform`, `anti bind --clang` and the C compiler
  that the table `[c]` of a project's `anti.toml` names. A user asks for each by
  name to work with the user's own C world. A program without C sources never
  needs any of them.
- The installers download the package, `SHA256SUMS` and `SHA256SUMS.sig`, check
  the signature and the digest, unpack, run `antic --version` and `anti --version`
  of the package and put the two on the path. They run no CMake and lay out no
  sysroot, and the package carries no script or pin for them.
- A change that makes a package depend on something outside it, or on a tool of the
  host, is refused like a warning.

## Context and budget

- Read what the task needs. Name sections, not documents: "Tables and dispatch" in
  docs/anti-object-model.md, not the whole file. Never reread a file already in the
  context.
- Do not narrate. No summaries of what you are about to do, no restating of the
  task, no lists of what you read. Say what changed and what failed, in one line
  each, and only when a step completes.
- Run `./c test changed` once per commit that needs it, not per edit. While working on
  one test, run that test alone. The suites run once for a batch of
  steps, before a push, as "Rules" says.
- Do not print test output into the context. Redirect it to a file and grep for
  failures. Show me at most the failing lines.
- Do not show file contents you did not change. When you edit, show the diff, not
  the file.
- One task per session. When a task ends, write the report and stop. Do not start
  the next task in the same context.
- When context is compacted, first write the current state to
  docs/reports/<date>-state.md: steps done, step in progress, next command. Then
  continue from that file.
- Reports under two pages, as before. The state file under half a page.

## Building

```bash
./c            # Debug build in build/host
./c release    # Release build in build/release
./c test       # the Debug build, then its suite
./c coverage   # the coverage build, its suite and the coverage report
./c test changed  # the Debug build, then the tests the changes select
./c test areas <area>...  # the Debug build, then the tests of these areas
```

`./c test changed` runs the tests of the areas that the changed files
name, with the unit tests and the guards, and prints each area with its
count and its reason. `./c test changed origin/v2` adds every commit since
`origin/v2`, and `./c test areas flow errors` runs the areas it names. The
word `modes` after either runs every build of a program and not one.
`tests/test-areas.txt` holds the areas, a line for each source file and the
rules that give a test its areas by its name. A new source file needs a
line there, or the test `test_areas` fails. No source file selects
`guide_examples`, so run it by name after a change of the output of antic,
an error text, a library signature or a page of the guide. "Choosing the
tests of a change" in `docs/notes/hosts-and-harness.md` holds the rest.

`./c` is a link to `tools/compile.sh`. It configures a tree on its first
build and takes `asan`, `ubsan`, `coverage`, `test` and `fresh` as well. The long form is
`cmake --preset host && cmake --build build/host -j8 && ctest --test-dir
build/host -j8`.

`CMakePresets.json` carries five configurations, each in `build/<preset>`:
`host`, the Debug build, `release`, the sanitizer configurations `asan`
and `ubsan`, and `coverage`. The suite runs in every tree. The three builds
a step of a driver proves are `host`, `asan` and `ubsan`.

`./c coverage` measures what the suite reaches. The preset `coverage` is a
Debug build in which the pinned clang compiles antic, anti, the C unit
tests and the runtime with `-fprofile-instr-generate -fcoverage-mapping`.
The runtime is that of the targets of the host's system and the glue of
`anti.regex`, and its library carries the members of the profile runtime,
so every program of the suite writes its counts as well. So does the
runtime of the fault tests, and the seam of `src/rt/fault.h` has one shape
with and without `ANTI_FAULTS` there, so the counts of the fault tests
merge with the others. The archive of
every other tree stays as it is. Each compile names where its profile
goes, so the suite leaves raw profiles in `build/coverage/profiles/`.
llvm-profdata merges them, and llvm-cov writes `build/coverage/summary.txt`
and the annotated sources in `build/coverage/html/`. The summary holds one
row per file of `src/antic/`, `src/anti/` and `src/rt/`, with its lines,
functions, regions and branches. A program that ends through a trap
writes no profile, and one that the runtime aborts writes its counts
first. The tests that read the bytes of the runtime as a package ships
it are disabled in that tree alone.

- `./c coverage part 1/3` runs one part of the suite per call, for a
  session whose command ends after ten minutes. The first part removes the
  profiles of the run before, and the last writes the report from the
  profiles of every part.
- `./c coverage report` writes the report again from the profiles on disk.
- `./c coverage` writes `build/coverage/commit.txt` beside the summary: the
  commit it measured and `clean` or `modified`. A batch takes a clean run of
  the batch before as its "before" run, by answer 3 of "Answers of
  2026-11-25". "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
  holds the rule.
- The measurement is no gate. A step runs it when its task says so.
- `tools/coverage.cmake` holds the flags and the directory of the profiles,
  and `tools/coverage-report.cmake` writes the report.
- The measurement was built and run on the development Mac alone.
  `docs/reports/2026-10-12-tests-coverage-baseline.md` holds the first one.
- `docs/notes/unreached-guards.md` names the guards that no input reaches
  and that Eddie kept, with the reason for each.

`tools/fuzz/` holds the fuzzer, after Csmith, in CMake scripts.
`cmake -DFIRST=1 -DCOUNT=200 -P tools/fuzz/run.cmake` writes the program
of each seed, builds it in dev mode, in release mode and with
`--memory-checks`, and saves each find under `build/fuzz/finds/<seed>/`.
`cmake -DFIND=build/fuzz/finds/<seed> -P tools/fuzz/reduce.cmake` shrinks
one. The test `fuzz_smoke` runs the seeds 1 to 20. See `docs/notes/fuzz.md`.

The pinned downloads lie in `build/deps/`, one copy for all three trees. A
release adds the LLVM tools of the other five hosts in
`build/deps/llvm-tools/<host>` for the packer. The
pinned clang in `build/deps/clang` compiles everything, and the configure step
installs it and the pinned LLVM tools in `build/deps/llvm/bin` with
`tools/get-clang.cmake` and `tools/get-llvm.cmake`. It then installs the
sysroots in `build/deps/sysroot` with `tools/get-sysroot.cmake`, and the
pinned raylib source in `build/deps/raylib` with `antic_get_source` of
`src/native/get-source.cmake`, so `./c` builds a fresh checkout.
`tools/clang-pin`, `tools/llvm-pin`, `tools/sysroot-pins` and
`tools/raylib-pin` hold the versions and the digests. clang and the LLVM tools
come from the releases of `anti-lang/llvm-tools`, and openssl checks their
signature. Windows configures with `-G Ninja`. `-DANTIC_SYSTEM_COMPILER=ON` is
for a reader's build and never for a release.

## Layout

| Path | Contents |
|---|---|
| `src/antic/` | The compiler |
| `src/anti/` | The `anti` tool |
| `src/rt/` | anti_rt sources, starting with `src/rt/start.c`, 0BSD |
| `src/std/` | The standard library in Anti, 0BSD |
| `src/native/` | The recipes that build the third-party C libraries of the runtime archive |
| `tests/` | Test programs, expected outputs, the runner |
| `tests/matrix/` | The matrix of constructs and contexts, by decision 28 of "Decisions of 2026-10-11" |
| `tests/runners/` | The runners `run_*.cmake` of the tests, by decision 13 of "Decisions of 2026-10-11" |
| `tools/` | Helper scripts, the pins, the installers, the docs-style checker and the fuzzer |
| `tools/keys/` | `release.pem`, the public key that checks the LLVM tools, and the ignored `private/` |
| `docs/` | The specifications, the decisions and the reports |
| `examples/` | Complete programs for a reader, one project per directory, each checked by a test `example_<name>` |
| `LICENSES/` | Licence texts of bundled components |
| `build/` | Every build tree, the downloads in `deps/` and the driver state in `drive/`. Never committed |

`docs/notes/source-tree.md` gives the purpose of every file of the root,
`src/`, `tests/unit/`, `tools/` and `tests/runners/`, and of every script
and directory of `tests/`. A commit that adds, moves or removes such a file
changes its row, and the test `source_tree` refuses a file without one.

## Repository layout

- The top level holds exactly `build/`, `docs/`, `examples/`, `LICENSES/`,
  `src/`, `tests/` and `tools/`, plus the root files `CLAUDE.md`, `README.md`, `CHANGELOG.md`,
  `LICENSE`, `CMakeLists.txt`, `CMakePresets.json` and `.gitignore`.
- Files that tools require in the root, the release link `r` and the build
  link `c`: `.gitattributes`, `.editorconfig`, a tracked
  `.claude/settings.json` if there is one, `r` and `c`.
- `src/` holds exactly `antic/`, `anti/`, `rt/`, `std/` and `native/`.
- `docs/` holds exactly the directories `audit/`, `notes/`, `reports/` and
  `site/`. `docs/audit/` holds the reports of the code audit and their
  machine data.
- Every new file goes into the directory its kind already has: compiler code
  in `src/antic/`, tool code in `src/anti/`, runtime C in `src/rt/`, Anti
  library code in `src/std/`, native library recipes in `src/native/`, a test
  in the `tests/` subdirectory of its kind, a runner `run_*.cmake` in
  `tests/runners/`, a report in `docs/reports/`, a note in `docs/notes/`,
  an audit report or its data in `docs/audit/`.
- No new directory at the top level, or directly under `src/`, `tests/` or
  `docs/`, without Eddie's decision. A session that needs one stops and
  reports BLOCKED with the reason.
- Scratch work, temporary files and generated output go under `build/` only,
  never in the source tree. Nothing under `build/` is committed.

The test `repo_layout` reads `git ls-files` and holds these lists and the
directories of `tests/` and `docs/`. It refuses a file directly in `src/`
and the output of a tool anywhere. Adding to any list is Eddie's decision.

## Tests

A new construct, diagnostic or option comes with its test, in the commit that
builds it. A construct is tested in every context it can stand in. A
diagnostic is tested by a program that gets it, and an option by a run that
passes it.

Each test fails for one reason. A program prints what it checks, and a
refusal holds the one message it expects. A test that needs a long program
tests two things and becomes two tests.

A test names each rule it checks as `[<id>]`, by "The open lists of the v2
specification" in `docs/notes/hosts-and-harness.md`.

Where a test goes:

- `tests/matrix/`: a construct in a context, as a program or as a refusal.
  The next list holds its rules.
- `tests/programs/`: a program whose subject is one feature. Each runs in
  release mode as `program_<name>`, and a list of `tests/CMakeLists.txt`
  names the ones that run in another mode as well.
- `tests/std/`: a program whose subject is a module of the standard library,
  `std_<name>`.
- `tests/errors/`: a refusal that needs options of its own, `error_<name>`.
  Its case stands in the list of `tests/CMakeLists.txt`, and the test
  `errors_registered` refuses a program without one.
- `tests/traps/`: a check of dev mode or of `--memory-checks` that stops a
  program, `check_<name>`.
- `tests/dump/`: what antic prints for a stage, `dump_<stage>_<subject>`.
- `tests/asm/`: the code antic writes for a target and a level, read from
  its assembly or its object, as `atomics_<target>_<level>` and
  `unwind_<target>`. By Q9 of "Answers of 2026-10-24" each directory
  holds one kind of test, so the expected C headers stand in
  `tests/clib/headers/`.
- `tests/modules/`: a program of more than one module, in release mode and
  in dev mode. A refusal at the boundary of a module is a program
  `tests/errors/modules_<name>.anti`, whose case in `tests/CMakeLists.txt`
  names the tree of its library files.
- `tests/abi/` and `tests/clib/`: Anti against C, as the caller and as the
  library. `program_abi_ctypes` and `clib_ctypes` hold every C type.
- `tests/trace/` and `tests/conf/`: stack traces and the options of the
  runtime. The output of a trace holds addresses and paths, so pattern files
  hold it.
- `tests/anti-build/`, `tests/anti-test/`, `tests/anti-symbols/`,
  `tests/check/`, `tests/fmt/`, `tests/doc/` and `tests/bind/`: the commands
  of `anti`.
- `messages.cmake` in each of those seven directories: one case per message
  of the command, `anti_<command>_message_<case>`. A case writes its files,
  runs anti and holds the whole standard error. An output with empty
  lines stands in `<command>_message_<case>.out` beside its table, which
  the case names with `OUT_FILE`. `tests/anti_messages.cmake`
  holds the cases of `anti new`, `anti license` and `anti sdk`, which have
  no directory. `tests/antic_messages.cmake` holds the messages of the
  driver of antic that stand at no position of a source, as
  `antic_message_<case>`, through the same runner. The name of a case registers its test, and the header of
  `tests/runners/run_anti_messages.cmake` states the form.
- `tests/unit/`: the C unit tests, `unit_<file>` for `test_<file>.c`.
  `unit_<file>_messages` compares the standard error of a group with
  `tests/unit/<file>.err`, for `zip` and `syms`.
- `tests/opt/`, `tests/emit-identity/`, `tests/link-identity/`, `tests/raw/`
  and `tests/framework/`: the IR around the optimizer, the pinned bytes of
  the output, the raw-bytes rule and a framework of Apple.
- `tests/runners/run_antic_options.cmake` and `tests/runners/run_anti_options.cmake`: an
  option beside the run without it, `antic_option_<case>` and
  `anti_option_<case>`. A case runs the tool twice and names what differs,
  so it fails for an option the tool takes and ignores. The header of
  each runner lists its cases.
- `tests/runners/run_usage.cmake`: the usage, and a command line a tool refuses
  with it, `antic_usage_<case>` and `anti_usage_<case>`.
- `tests/bench/`: the benchmarks, outside the suite.
- Fault injection: a case of a table of messages with `FAULT
  <kind>:<n>:<error>` runs `antic_faults` or `anti_faults`, and
  `<name>.faults` beside a program of `tests/programs/` or `tests/std/`
  holds its cases against `runtime-faults/`, as `<kind>_<name>_fault_<case>`.
  `src/rt/fault.h` holds the seam and `tools/faults.cmake` the option
  `ANTIC_FAULTS`, on in the presets `host`, `asan`, `ubsan` and `coverage`.

The matrix, by decision 28 of "Decisions of 2026-10-11":

- `<name>.anti` with `<name>.expected` is a program. It runs as
  `matrix_<name>_dev`, `matrix_<name>_release` and
  `matrix_<name>_memory_checks`. Each compares the whole output with the one
  expected file, so a program whose output differs between the three fails.
- `<name>.anti` with `<name>.err` is a refusal, `matrix_<name>_refused`.
  antic runs the whole build in `tests/matrix/`, exits with 1 and prints the
  bytes of the `.err` file.
- The file name registers the tests, and no list of `tests/CMakeLists.txt`
  names a matrix file. A name holds small letters, digits and `_`.
- The expected file starts with the line `exit N`, as in `tests/programs/`,
  and `<name>.args` holds the arguments of a program.
- The dev build links the dev object of every module of the standard library
  that the program imports. The configure step reads them from the `import`
  lines at the start of a line.
- The runner stops antic and the program after 60 seconds each.
- The test `matrix_files` refuses a file that registers no test.
- A program may hold one construct in every context of its row, one
  function and one line of output per context. Every program is an
  executable the suite builds three times, and `flow_<construct>` of the
  area flow shows the form. A program may hold more than one construct
  as well, as `values_aggregates_arrays` does, where a line of output names its
  construct and its place. antic 0.2.0 takes 21 s for 150 such functions
  in one program, so a program stays below about 80. A cell that shows a
  defect gets a program of its own, so the list of the known failures
  names that cell alone.
- `<name>_lib.anti` beside the program `<name>.anti`, with no expected
  file of its own, is the library module `matrix.<name>_lib` that the
  program imports. Each of the three runs compiles it to its library file
  first, and the dev run to its dev object as well. `<name>_lib.h` beside
  it is its C header, and `matrix_<name>_header` writes the header with
  `--lib static`, compares it and compiles it as C. These two are the
  contexts "across a library file" and "C header" of the definition of
  done of `docs/v2-spec.md`. `harness_library_file` holds both.
- No build of the matrix keeps a `tests` block.
  `anti_test_flow` runs a module of `tests/anti-test/` through
  `tests/runners/run_anti_test_module.cmake` for it.

The known failures, by decision 30 of "Decisions of 2026-10-11":

- A test that shows a defect stays in the suite, written as the rule says
  the program must behave. No test is weakened to pass.
- The defect gets the next free id and one row in
  `docs/audit/tests-findings.md`, whose header describes the row.
- The test gets one line in `tests/known-failures.txt`: its name, the id and
  one sentence. A second test of the same defect names the same id.
- A defect that shows on some hosts alone ends its line with
  `host=linux`, `host=windows` or `host=macos,linux`. The suite of every
  other host expects the test to pass.
- `tests/CMakeLists.txt` sets `WILL_FAIL` on every listed test. A listed
  test that passes fails the suite, so a fix removes the line. It also
  writes `fixed` into the row.
- A listed test passes for any failure. Read its output before listing it,
  with `ctest --test-dir build/host -V -R '^<test>$'`. It must fail for the
  reason its finding names.
- ctest counts a test that its own time limit stops, or whose command
  crashes, as failed whatever the list says. A listed test therefore runs
  through a `cmake -P` runner, which reports both as an ordinary failure.
- The list takes effect when the tree is configured, which a build does
  after a change of it.
- The test `known_failures` compares the list with the table and with the
  tree. `tests/known_failures.cmake` reads the list for both.

The two guards and the lists of the matrix:

- `diagnostics_covered` reads every message of `src/antic/` and of
  `src/anti/` and fails for one that no expected output under `tests/`
  holds. `options_covered` reads the options of antic and the commands and
  options of anti and fails for one that no test passes.
- `tests/diagnostics-open.txt` and `tests/options-open.txt` list what had no
  test on 2026-10-12. A line leaves its list in the commit that adds the
  test. A new message or option comes with its test and never with a line.
  `tests/options-open.txt` holds no line since 2026-10-12.
- A message that stays in `tests/diagnostics-open.txt` for good has the
  lines `# Stays: ...` before it, which give the reason. One reason is
  that no program and no input a test can write reaches it. The other is
  that antic gives it as the second message of one mistake alone, and a
  finding holds that. Every line of the list has such a reason since
  2026-10-12.
- Each guard fails for a line whose message or option a test covers, and for
  a line that names nothing of the sources.
- The diagnostics guard reads the functions its runner names. A new function
  that hands a format on to `diagnostics_add` goes into `TEXTS_ANTIC` of
  `tests/runners/run_diagnostics_covered.cmake`.
- `done_covered` reads the table "Definition of done" of
  `docs/v2-spec.md` and fails for a required cell that no test names with
  a line `// done: <rule id> <context>...` and `tests/done-open.txt` does
  not list. A line leaves the list in the commit that adds its test.
  "The contexts of the definition of done" in `docs/notes/test-matrix.md`
  gives the form.
- `docs/notes/test-matrix.md` holds the constructs, the contexts, the kinds
  of value and the matrix, with each cell open or held by a source.

## First sessions, in order

The work orders of v1 and what each session built stand in this section of
`CLAUDE.md` on `main`. v2 follows the order of work of the two reuse maps.


## State

- Branch `v2` starts at `9a576236` of `main`, which holds all of v1. The
  section "State" of `CLAUDE.md` on `main` describes that tree, and
  `git show main:CLAUDE.md` prints it. Each step of v2 changes the tree it
  describes, and `docs/v2-feature-ledger.md` says where each feature goes.
- Sprint 1 defined the core. Sprint 2 has built every step of its plan, with
  the manuals. No rule and no example of the specification is without a test.
  `docs/reports/2026-12-23-v2-batch-close.md` says what is open.
  `docs/reports/2026-12-23-v2-manual.md` lists the defects that the check of the
  manual found. `docs/reports/2026-12-24-v2-answers-and-defects.md` says which
  of them are mended, and how Eddie's answers of that day were built.
  `docs/reports/2026-12-24-v2-c-code.md` holds the C code of a project and the rest
  of those defects. `docs/reports/2026-12-24-v2-names-traces.md` holds the names of
  C, the check of owned values and the traces.
  `docs/reports/2026-12-24-v2-order-parts.md` holds the checks of the order of ends and
  of stored parts, and the search in a bad text.
  `docs/reports/2026-12-24-v2-dev-objects.md` holds the dev objects of the library, the
  refused settings of a pattern and the limits of generics and memory.
  `docs/reports/2026-12-25-v2-messages-patterns.md` holds the mended messages, the
  warning `pattern-verb` and the matches that PCRE2 lost.
  `docs/reports/2026-12-26-v2-keep-memory-coding.md` holds the check of `keep`, the
  memory checks, the names of enums in lists and the chapters on programming.
  `docs/reports/2026-12-28-v2-sprites-manual.md` holds the manual in plain language, the
  sprites and the images that a program draws itself.
  `docs/reports/2026-12-28-v2-known-faults.md` holds PCRE2 10.50, the flags of a second
  window and the check of the elements of an iterator.
- 7918 ctest tests pass on the development Mac, and two of them, the
  `mimalloc_environment` tests, skip there, since they need a Linux host.
  `tests/known-failures.txt` holds the line of T138, which carries
  `host=windows`, and the lines of T1671,
  T1672, T1700, T1702 and T1756.
  The ASan and the UBSan builds hold 7916 each
  with the same skips, without
  the `no_paths` test, which needs a build that no sanitizer wrote paths
  into, and without `antic_message_license_text_with_a_nul_byte`, which
  shows a leak of antic under AddressSanitizer. `overview_examples` compiles every
  `anti` block of `docs/anti-syntax-overview.md` through the front end.
