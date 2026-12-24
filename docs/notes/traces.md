# Stack traces and error origins

The choices inside the runtime of `anti.lang.StackTrace`, in `src/rt/trace.c`,
`src/rt/backtrace.c` and `src/rt/symbols.c`, and inside the lowering of `fail`. The
rules are in "Error origin and stack traces" of
`docs/anti-language-additions.md`, and the settled points are in
`docs/decisions.md` under "Error origins and stack traces".

## What `fail` writes

`fail` loads `at.line` of the error it gives. When the line is 0 it copies
the constant location of the statement into `at` and asks
`anti_rt_backtrace_on`. When that says yes it calls `StackTrace.capture(0)`
and stores the trace in `frames`. The checker resolves `Error`, its two
fields and `capture` once per statement, and lowering reads the fields by
name, so the order of the fields in `src/std/anti/lang.anti` is its own.

An error that has a position already costs a release build one load, one
compare and one branch. The first `fail` of an error adds one call of the
runtime.

## The default of the build

A library file is compiled once and serves dev builds and release builds, so
the `fail` in it cannot carry the mode. The pass over the whole program
writes `anti_rt_backtrace_default`, a struct of one `int64_t`. It does so in
a program that reaches `anti_rt_backtrace_on`, as it writes the shapes. The function
stands alone in `src/rt/backtrace.c`, so a program that captures a trace and
never fails links no reference to the default. `--anti.backtrace` of the
command line turns the backtraces on over the default.

## The walk

On Linux and macOS the walk follows the chain of frame records from its own
frame, which antic keeps in every function that calls another. A leaf keeps
none, and a leaf never stands above another frame. The walk stops at a record
outside the stack of the thread and at one that does not move up the stack.
It stops at a return address of 0 as well. The bounds of the stack come from
`pthread_get_stackaddr_np` on macOS and `pthread_getattr_np` on Linux. A C
frame without a record then ends the trace rather than the program.

Windows unwinds one frame at a time with `RtlVirtualUnwind`, over the unwind
data that antic writes for every function. Clang for the x64 convention of
Windows sets `rbp` at an offset into the frame, so there is no chain to follow
through C code. `RtlCaptureStackBackTrace` follows the chain of frame records
on ARM64 and loses the caller of every function that builds none.

## The frames of a trap

A trap may come from a handler of a signal, on a thread that holds a lock, and
after the program damaged its heap. `anti_rt_trace_write` of `src/rt/trace.c`
therefore writes the frames of a trap from the stack. It takes no memory of the
heap, no lock of the runtime and no text that a capture kept. A file that it
needs goes into pages of the system through `anti_rt_pages_read`. It holds the
stream of the standard error, which a thread may take again, and writes each
line at once.

A dev build names the frames of a trap and of an error that it prints. The
function follows the raw form, and then the file and line where the line table
names them. An error asks through `anti_rt_trace_named` and `anti_rt_trace_name`,
which `put_named` of `src/std/anti/lang.anti` calls.
The raw form stays the same, so
`anti symbols resolve` leaves such a line as it is. The symbols of a macOS
program come from its image in memory, and the lines from the object files that
its debug map names. A Linux program gives both from its file. The names follow
these rules:

- The functions of the runtime at the top of a trap go, told by their names. A function of
  Anti has a `.` in its name, and no C function has. Of the C functions before
  the first Anti one, all up to the last `anti_rt_` go.
- A program without the symbol of `anti_rt_trace_named` was stripped, and its
  frames stay raw. The few symbols it exports would name every function that
  follows them.
- With less than 64 KB of stack left the frames stay raw. The raw frames need
  about 6 KB, and with less than that the line of the trap stands alone.
- An object file that is gone leaves the function without its line, and so does
  one that a later build wrote again at its path. Each dev object of antic for
  macOS holds a symbol `anti.object.<digest>`, by `llvm_emit_object_id`. The digest
  is that of the LLVM text without the notice, so it covers the code and the lines. The
  linker copies the symbol into the debug map, where the program finds it.
  `anti_rt_macho_object_id` reads it, and a line needs the same symbol in the
  object. `StackTrace.symbolize()` does not compare them, so it can give
  a line of the new source after such a build. The code for it would stand in every
  release program that prints an error. The digest does not cover the version of the
  LLVM tools.
- An object of a C compiler has no such symbol. Its lines count where it is older
  than the file of the program and than the start of the process, by
  `anti_rt_older_than_program`. That does not see a copy of an old program that is
  newer than the object.
- A symbol names a function on macOS where no other function starts between the two, by
  the function starts that a strip keeps. So a static function of a stripped library stays
  raw. An image of the system cache takes the nearest symbol.
  A library linked with `-no_function_starts` has raw frames, although its symbols are
  there.
- On Linux the file of a module counts where its program headers are those in
  memory. The file of the module that holds the runtime needs the same build id as
  well.
- Windows names no frame. DbgHelp takes the heap and stands behind a lock.

The line of a trap comes after a flush of stdout. Another thread may hold that
stream, as one that writes to a full pipe does. `write_line` of `src/rt/assert.c`
tries its lock for a second and then writes the line without the flush. T1541
holds the case.

antic refuses an `export fn` with the name of a C function that the runtime calls.
`close` is a plain word, so the runtime closes a file that it read through `fdopen`
and `fclose`. That takes the heap, and a trap leaves its files open.

The tests `trap_names_<case>` hold these rules, and `check_trap_signal_names` a
trap inside the reader of the names.

A capture in a program that lives on keeps its texts under a lock, as below. A
handler of a signal that captures, as `fail` does in a dev build, may still wait
for that lock. An exit waits a second for the lock of the handles, by
`anti_rt_fail_lock`, and leaves them open then. T1540 of
`docs/audit/tests-findings.md` holds the case.

## The module of a frame

macOS asks `dladdr`, which gives the path and the header of the image.
Linux asks `dl_iterate_phdr`, which visits the program first. glibc names it
with an empty text and musl with `/proc/self/exe` in a static program, so the
path of the first module comes from `/proc/self/exe`. Windows
asks `GetModuleHandleExW` and `GetModuleFileNameW`. These calls, the walk and
DbgHelp stand in the platform layer of `src/rt/platform.h`, and the module they
give carries its format, by which `src/rt/trace.c` picks the reader of the
tables. The trace keeps the path and the build id of each module once for
the life of the program, so a frame still names a library after it is
unloaded. The name of a function that the symbol table of a Mach-O image
gives is kept as well, since it lies in `__LINKEDIT` of the image. No text
of a frame points into an image.

The build id comes from the notice of the module. macOS reads the symbol
`anti_licenses` from the symbol table of the image in memory and keeps the
answer per image. An image of the system cache is never read. Linux takes the
notice of its own image through a weak reference, and the one of another
image from the symbol table of its file. Windows takes its own through
`/alternatename`, which names an empty default when nothing defines the
notice, and the one of a library through `GetProcAddress`. A static library
for C has no notice, so none of the three references pulls the licence
object of the runtime into a C program.

## Symbols and lines

The lookup takes the byte before a return address, which lies in the call
and on its line.

- Mach-O. The function is the nearest symbol of the first section at or
  below the address. It is read from `__LINKEDIT` of the image in memory. The line
  comes from the debug map: the object that an `N_OSO` entry names, the
  function by its `N_FUN` entries, and the line table of the object at the
  same offset into the function. The object is read whole once and kept, and
  its relocations of `__debug_line` are resolved in place. The traces of a
  program keep every such file they read, the binaries of Linux among them,
  for the life of the program.
- ELF. The function is the nearest symbol of an executable section, and the
  line comes from `.debug_line`. Both are read from the file of the module.
  Every build keeps its symbol table there, and a `-g` build its line table.
- Windows. DbgHelp reads the PDB that every Windows link writes, under one
  lock, since it serves one thread at a time. The record of the program
  names the PDB by file name alone. The directory of each module therefore
  goes on the search path before the first lookup there. The symbol record of
  each function names it `stack_trace.inner`, as ELF and Mach-O do. A public
  symbol of the COFF form, `_A11stack_trace_inner`, reads as the same name. The
  names it gives are kept once each for the life of the program.

The line reader takes DWARF 2 to 5. The file of a row is the name that the
file table holds, which antic writes as the path under the search root.

A name under `anti.rt.` loses a tie at one address, so the entry of a
program is named `module.main` and not `anti.rt.main`.

## Tests

`trace_symbols_<target>` links a `-g` program for each ELF and Mach-O target
and looks its functions up with `symbols_probe`, which compiles
`src/rt/symbols.c` for the host. The readers of the Linux runtime therefore run
on a Mac. The `trace_*` tests run programs in release, in dev mode and with
`--anti.backtrace`, and match their output against patterns, because a trace
holds addresses.
