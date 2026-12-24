# The names of C, owned values and traces

This batch follows `2026-12-24-v2-c-code.md`. It holds three branches, each
accepted by an expert before its merge.

## Names of C

- LLVM no longer takes an exported function for the C function of its name (T1460).
  Before, `pow(2.0, x)` became a call of the program's own `exp2`. Each function now
  carries `no-builtin-<name>` for the names that the program defines. Four
  measured programs run as fast as before.
- raylib, miniaudio and PCRE2 have sections in `lib/c-names.txt`. An `export fn`
  with a name that one of them calls is refused where the program links the
  library.
- A compile counts the modules that it reaches by its imports (T1500). The last
  push refused correct projects: `anti build` names every module of the project,
  and the checks read them all.

## Owned values

- T1106, T1113 and T1400 are mended for their plain forms. The check of T1400
  says nothing where the path or the place is unsure. A correct program that is
  refused is worse than a form that stays open.
- One name at two `own` fields of one object is refused.
- Two correct forms are newly refused. One lends an element to a place outside
  for a moment. The other empties the place in a `defer` before a `return`.
- Chapter 11 of the guide and the provisional lines name the forms that stay open.
  `g.items.push(e); return e;` is the commonest.

## Traces and crashes

- A trap takes no heap and waits for no lock without end (T1540, T1541). Before, 7
  of 400 runs hung where a signal came during a capture. Now all 400 end.
- A dev build names the function, the file and the line of each frame of a trap
  and of a printed error. A release build prints raw frames as before.
- A line is left out where the object is not that of the running program.
- A release program that ends in a fatal error grows by 224 bytes with LTO. Its
  code grows by 760 bytes. A program without errors keeps its size.
- A program named `lib` or `obj` builds (T1426).
- `[c]` refuses a dep flag that stands after `-Xlinker`, and sees a new header in an
  include directory after it.

## Suites

On `fc4913bd3` the `host` suite passed all 7629 tests in 365 s, and `asan` all
7627 in 915 s. `ubsan` passed 7626 of 7627 in 1098 s. The one failure was
`trap_names_thread`, whose program could run its job on the main thread. The test
is mended, and the tests of traces pass in the three trees.

## Open

- A trap waits where text of stdout goes to a full pipe that nobody reads.
- A `fail` in a signal handler can wait for the lock of the capture.
- `StackTrace.symbolize()` can give a line of a newer build.
- The names that mimalloc calls are free.
- The known failures are T841, T921, T1064, T1101, T1105 and T1110, and T138.

## Questions

1. May the package carry the dev objects of the library for all six systems?
   `antic --dev` on a program that imports a module does not link without them.
   They add an estimated 1 to 2 MB to about 157 MB. Recommended: yes.
2. T1101: a mend would refuse 16 sound places of `anti.regex`. Leave it open, or
   change the module first?
