# The build command

The choices inside `anti build`, `anti run` and `anti new`. The decisions they
follow are under "The build command" in `docs/decisions.md`, and the
specification is "Commands", "Project layout", "Manifest", "Lock file",
"Dependencies", "Repositories", "Cache" and "Resolution" in `docs/tooling.md`
with "Build modes and caching" in `docs/tooling-addendum.md`.

## Three files and one order

`src/anti/manifest.c` reads `anti.toml`, `src/anti/repo.c` fetches from a
repository into the cache of the user, `src/anti/deps.c` resolves the graph
and writes `anti.lock`, and `src/anti/build.c` compiles. A build reads the
manifest, checks the compiler version it asks for, resolves the graph, reads
the modules under the source directory and then builds each target.

The reader of the manifest is `src/anti/toml.c`, the one parser that every
reader of TOML in the tool shares. It gained inline tables for this step. A
dependency is written `{ version = "1.2.4", repo = "ff" }`, and the modules
of a version of an index are an array of them.

## Where a file lands

Everything the compiler writes lands under `build/<target>/<mode>/`, and the
tool copies the deliverable into `dist/<target>/<mode>/`. The split of
`docs/tooling.md` then holds: `build/` is disposable and `dist/` is what a user
runs or links against. antic writes the object beside the output it is given,
so a link straight into `dist/` would put it there.

The library file of each module stands under `build/<target>/<mode>/lib/`, as
the module path spells it, and the object under `obj/`. A library project, one
whose modules declare no `main`, copies each library file into `dist/` instead,
which is what a dependency of a path reads.

## The cache of a module

The key of an output is the SHA-256 of its input, the version of antic, the
target and the processor level, with a mark for `-g`, `strict` and
`memory-checks`, in `cache_key` of `src/anti/cache.c`. `options_key` of
`src/anti/build.c` adds every option the compile takes from the manifest and
the command. `imports_key` adds the digest of every library file the input
reaches through its imports and of every library file of the graph, through
`cache_imports`. That is decision 15 of "Decisions of
2026-10-11".
It stands in a file
beside the output, under the name of the output and `.key`. A compile drops the
key first and writes it after, so a run that stops halfway leaves no key that
the next build would trust.

The key of a library file is over the source, and the key of an object is over
the library file. A change that reaches neither the interface nor the IR of a
module or of its imports therefore leaves its object alone. The IR holds no
sizes. A struct of an import that grows leaves the library file of a module the
same bytes. The imports in the key of its object build it again. A comment or a line break rewrites
the library file to the same bytes, and the object is not written again.

## The link of a dev build

A dev build compiles one module into its own object, so the link needs an
object of every module it reaches. That is the modules of the project, the
modules of the dependency graph and the modules of the standard library below
them. `driver_libraries` of the compiler walks the imports of a seed and gives
all three, and the build writes an object of each. `anti test` links the same
way.

antic stops a dev build of a library file at its object and never links one.
The module that carries `main` is therefore compiled from its source, and it
links in the same call. By Q2 of "Answers of 2026-11-06, fourth set" the
build skips that call when the key of the program stands beside it.
`program_reuse` writes the key. It holds the key of the source, the options
and the digests of the library files the module reaches. The key of every
object and the options of the link follow. By Q2 of "Answers of 2026-11-07",
`cache_runtime` adds the digest of every archive of the runtime archive the
link may take: the native libraries of the target, the runtime of the level
with its bitcode, and the libraries of the sysroot, in both modes of Linux.
The fault seam counts none of those reads. By Q4 of "Answers of 2026-11-07,
second set", `archive-digests.txt` in the cache of the user keeps the digest
of each archive beside its size, its time of change in nanoseconds, its
device and its file. `archive_digest` hashes an archive again only when one
of the four differs, and the file is written beside itself and renamed into
place when a digest changed. A build with nothing changed then took 0.027 s
for macos-arm64 and 0.032 s for linux-arm64 with the release `anti`, against
0.049 s and 0.134 s before. A release build keys its one
call the same way, and keeps the program and its symbols together.
`<program>.links` records what the link took for the notice.

## The C code of a project

`ccode_build` of `src/anti/ccode.c` runs the compiler of `[c]` for each source
and gives the objects, which the link of a program, of a library for C and of
a runner of `anti test` takes behind the objects of Anti. An object stands at
`obj/c-files/<name>-<16 digits>.o`, where the digits are of the SHA-256 of the
path of the source. Its key holds the source, the path of the compiler with
the state of its file, the flags, and the path and the digest of every file
that the dep file of the last compile names. The state is what
`platform_identity` gives, as for an archive of the runtime. `anti` never asks
a compiler for its version, since that would start it at every build. For a target of
macOS the key also holds the value of `MACOSX_DEPLOYMENT_TARGET` that the
compiler got, through `platform_run_with`.

A line `beside <path>` of the key names a file that an include could have
taken instead of the one it took. `rivals_of` finds them. It tries each end of
the path of a header in each include directory of the flags. It does the same
in the directory of each file of the compile. A new header in one of them so changes
the key.

Which headers a source reads is known after its compile alone, so `anti` writes
a file right before the compile. A header with the same or a later time of
change may not be the one the compiler read. The object is linked then and gets
no key, so the next build compiles the source again.

`ccode_fits` refuses a target that lacks a compiler or objects before any
target builds. `path_dependency` of `src/anti/build.c` refuses a project with
`[c]`, so no compiler that a dependency names ever runs.

A release link of macOS reads the C objects by their second names below the
directory of the link, and dsymutil reads them there again. `linked_install`
therefore removes those names, and `linked_run` does so for a dev link alone.

## The memory checks

`decide_memory_checks` of `src/anti/main.c` is the one place that reads
`--memory-checks`, `--no-memory-checks` and `--release` together, for `build`,
`run`, `test` and `license --project`. `run` and `test` have the checks in dev
mode by default. Both build in the directory of the dev mode of `anti build`,
whose objects and program have none. The key of each object and of the program
holds `memory-checks`, so a `run` after a `build` compiles and links again, and
so does a `build` after a `run`.

The standard error of a program with the checks is a pipe that `anti` reads
for the frames of a report. `report_write` of `src/anti/memreport.c` writes the
start of a line at once, unless it may become a frame. A question without a
line break therefore shows before its answer.

## The objects of `anti test`

A dev run of `anti test` in a project links, for every module it does not
test, the object that a dev build of `anti build` writes from the same library
file with the memory checks of the run. `build_object` compiles it under the
key of `anti build`, from what the
build of the run records in `struct build_tested`. A module under test has an
object of its own with `--tests`, at `obj/<module>.tests.o`, and the run caches
its library file and its runner beside it. A run with memory checks, the
default, has its `obj/` in `<mode>-memory-checks/` beside the mode. So does a build with
them, and the two kinds never write one file.

## Resolution

The lock file answers the manifest when every dependency of a repository is in
it. Each stands there with a version its constraint takes and the repository it
names. The dependencies of the manifest also reach every package of the lock
through the `needs` of each, the packages its version needs. A package that
nothing reaches is one the manifest dropped, and the lock no longer answers. A
dependency of a path never answers, because the files under it are the
developer's own and carry no version. A project with one therefore walks. That
costs an index read per package of a repository, and an index is checked
against its repository at most once an hour.

A lock file can hold packages and no longer answer a dependency of a
repository. It then gets the line `anti: ./anti.lock no longer answers the
manifest, so the build writes it again`, and the build walks. A path dependency alone gives
no line, since its project walks on every build. A lock file that is no TOML is
an error that names it. Both are R167 of "Rules of 2026-10-13".

The walk keeps one requirement per constraint and one pick per package. A round
resolves every package that has no pick. It resolves one whose pick no longer
satisfies every constraint on it as well. The walk ends when a round changes
nothing. A graph that still moves after sixty-four rounds holds a pair of
constraints that pull at each other. That is an error rather than a loop.

A dependency of a path whose directory holds a manifest is a project. The build
builds it for the host first, in the mode of the build that names it. It then
reads the library files under its `dist/`. Each build keeps the chain of the
projects whose builds wait for it, by their resolved directories. A project
that stands in the chain already closes a cycle, which is refused at any depth
with the packages named, as `com.example.app -> com.example.one ->
com.example.app`. That is R165 of "Rules of 2026-10-13".

## The symbols archive

A release binary carries no symbol data. The build links the program once,
with `-g`, by route (a) of Q1 of "Answers of 2026-11-07, fourth set", and
keeps that link as `<stem>.debug`, the twin. `driver_strip_debug` of
`src/antic/driver_link.c` writes the program from the twin with
`llvm-strip --strip-debug` on ELF. On Mach-O `dsymutil` writes
`<stem>.debug.dSYM` first and `llvm-strip -S` follows. A Windows program is the
link as it stands, whose PDB holds the debug information. The build writes
`<program>-symbols.zip` beside the binary in `dist/`.

The archive of a macOS program carries the DWARF file of the dSYM as
`<stem>.dwarf`, by Q1 of "Answers of 2026-11-07, sixth set". The map takes the
lines of its functions from it, and so does `anti symbols resolve`, so a frame
resolves without the LTO object of the build directory. The link names that
object in its debug map relative to the build directory, through
`-oso_prefix` of ld64.lld, by Q2 of the same set, and `dsymutil` finds it with
`--oso-prepend-path`. A macOS release program is then the same bytes in any
directory, its UUID and its signature included, which the tests
`symbols_same_bytes_<target>` check for both macOS targets. A host whose
package lacks `llvm-strip` or `dsymutil` refuses the build, by Q3 of the same
set. Linux and Windows stay without them until `23.1.1-anti.10`.

Under `--lto none` the link names the object of the program by its absolute
path below the build directory. It passes `-oso_prefix` as well, by the second
answer of "Answers of 2026-11-08". Since `f2c8d50f` such a program had shipped a
symbols archive without lines, T213.

`dsymutil` exits with 0 when it cannot open an object of the debug map, and
the dSYM then holds no line, T212. The build refuses both, by the first answer
of "Answers of 2026-11-08". It reads the standard error of `dsymutil` and
refuses a line `warning: (<arch>) <object> unable to open object file:
<reason>`, naming the object. It then reads the file and the line of
`anti.rt.main` from the dSYM through the debug map of the twin, with
`anti_rt_macho_object_line`. A dSYM that gives none is refused.
`src/rt/symbols.c` stands in `antic_core` for that. The tests
`anti_build_message_dsymutil_object_not_opened` and
`anti_build_message_dsym_without_lines` run a stand-in `dsymutil` for each
case. Neither check runs for ELF or COFF. `src/anti/zip.c` writes
the archive. Its entries are stored and never compressed, so the tool needs no
library. Every field that would carry a clock or a machine is fixed.

`src/anti/symmap.c` writes the map: one line per function with the range of
its addresses, its name and, where the debug information gives them, its file
and line. It reads the program with the readers of `src/rt/symbols.c`, the ones
`anti.lang.StackTrace.symbolize` reads a running program with. The map is
therefore what a trace of that program would name. Those readers looked up one
address at a time, and `anti_rt_elf_functions` and `anti_rt_macho_functions` walk a
whole symbol table for this.

The binary, the debug link and the map all carry one build id, which is what
ties a frame of a trace to this archive. The digest of an id leaves out what
`-g` added, so the twin and the stripped program carry one id. "Build ids" in
`docs/decisions.md` holds the rule and `src/antic/llvm_debug.c` records the
ranges. The program is the twin stripped, so every function stands at the same
address in both, and the tests `symbols_same_code_<target>` compare every
section the program loads on all six targets.

A Windows program carries no symbol table, because lld-link writes the symbols
to a PDB. The archive holds that PDB, and the map says so.
