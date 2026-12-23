# The fuzzer

`tools/fuzz/` holds a generator of random valid Anti programs after Csmith.
Beside it stand a runner that checks them in the three modes and a reducer
that shrinks a find. All are CMake scripts, as the other tools of the repository
are. This note gives the commands, the rules that keep a program defined,
the kinds of find and the tests of the suite.

## The commands

Each script runs from the root and takes the Debug build of `build/host`
unless `-DANTIC` and `-DRUNTIME` name others.

```bash
cmake -DSEED=7 -DOUT=build/fuzz/seven.anti -P tools/fuzz/generate.cmake
cmake -DFIRST=1 -DCOUNT=200 -P tools/fuzz/run.cmake
cmake -DFIND=build/fuzz/finds/1046 -P tools/fuzz/reduce.cmake
```

- `generate.cmake` writes the program of one seed. `-DSIZE` sets the count
  of functions, 6 by default, named `fun0` and on, since `f32` is a
  keyword. A seed has at most nine digits, and one seed gives the same
  program on every run and every host.
- `run.cmake` checks the seeds `FIRST` to `FIRST + COUNT - 1`, `JOBS` of
  them at once, 8 by default. A seed that shows nothing leaves an empty
  directory under `build/fuzz/work/`, and `-DKEEP=ON` keeps its program and
  outputs. The script fails when a seed shows a find and names each.
- `reduce.cmake` shrinks the program of a find and writes
  `reduced.anti` beside it after every step that shrank it, so a run that
  stops keeps what it reached.
- `statements.cmake` holds the statements over the types and the library of v2,
  one function `fuzz_statement_<kind>` each, with the declarations they use.
  `FUZZ_V2_KINDS` gives each kind its weight.
- `common.cmake` holds the names of every path, the time limits and the
  check of one program, which the runner and the reducer share.

A seed names a program of the generator of one commit. A change of the
generator gives a seed another program, so a find saves its program beside its
seed.

## What a program holds

A program imports `anti.lang`, `anti.text`, `anti.collection`, `anti.json`, `anti.mem`, `anti.regex` and `anti.thread`. It declares the same frame each time:
a module variable `sink_total`, one to three structs of scalar
fields and an array, the generic `Cell<T>`, an abstract
class `Shape` with a chain of classes below it, the interface
`Scaled`, resources whose `destruct` adds to the sink, the workers, and the declarations of
`statements.cmake`. Then come the functions `f0` to `fN`, and `main`
calls each with literal arguments and prints a checksum after each call and the
total of the sink last.

A function body draws its statements from the constructs of
`docs/notes/test-matrix.md`:

- locals of `int`, `i32`, `u32`, `u8` and `u64`, and every compound
  assignment of the wrapping and the bitwise operators
- `if`, `else if`, `for` over a range with and without `by`, `for` over an
  array with and without an index, `while`, `switch` with
  an arm of two values, `break`, `continue` and `return`
- calls of the functions written before, struct literals, copies and
  struct values passed and returned
- a pointer to a struct and a pointer to a local, arrays and module
  constants
- tuples taken apart with `let (a, b)`
- dispatch through `*Shape`, `self.super` and an interface pointer
- the generic `pick<T>`, `gsum<T: add>` and `Cell<T>`
- `?int` with `if let`, `??`, `let ... else` and a local that starts as
  `none`
- `may fail` with `catch e`, `catch`, a handler that yields `none`, `try` and
  `fail`
- ownership: an `own` field, `alloc` and `delete`, a function that deletes
  the object it is given and one that returns a new one
- a class value torn down on every exit of its block
- closures that read and change the locals they capture
- `defer` at the end of a block
- `thread.parallel` over a slice, `thread.start` over a tuple, and an
  `Atomic<int>` that two jobs add to at once

The statements of `statements.cmake` add these, by their kinds:

- `slice`: a slice of a local array and a slice of that, read and written by
  index, by `for x in s` and by `for p in &s`. A dev build checks the bounds
- `narrow`: `!= none` and `== none` on a `?int` and a `?*S`, with both
  branches, before `&&` and `||`, in a `while` and with an early exit, and a
  `??int`
- `keep`: an object lent to a class that keeps it, and deleted before it
- `gate`, `room`: a `construct` with parameters, one that fails after it took
  an object into an own field, and one that calls `self.super.construct`
- `generic`, `best`: the constraints `lt`, `eq`, `add` and `next`, over
  numbers, tuples, optionals and a struct with operators, and a class with a
  constraint
- `text`: an `f"..."` with format specifications in `text.format` and in a
  `text.Builder`, over numbers, an enum, a `bool` and a type with `to_text`
- `level`, `name`: an enum from an integer, a `switch` that names each of its
  values, one with two values in an arm and a statement as an arm, and a `switch`
  over a `str` and a `char`
- `owner`: a class whose `own` fields hold a text, two of `List`, a `Map` and a
  slice, torn down at the end of its block, on a way out of it or by `delete`
- `part`: `s[lo..hi]` of a `str` and a part of that, whose cut may fall inside a
  character, read by index and by length. It is an argument, stands on both sides of `==`
  and `<`, and is the value of a `switch`
- `length`: `.len` of a constant array in a type, in a repeated literal and as a value
  of an arm. `.len` of a local array stands in a type as well
- `view`: the bytes of a `u32` through `*[4]u8` or a slice made of its address, the bits
  of an `f32`, and a struct through a pointer to its first field
- `element`: `&` of an element of an array or a slice, a pointer to a whole array, and a
  slice made of a pointer
- `node`: a chain of nodes that a call makes of a local text and a local. Its texts and
  pointers are read at each depth and passed on, and a write through one changes the local
- `shown`: a generic over `Text` with a number, a `bool`, a `char`, a `str`, an enum, a
  struct, and a pointer to a struct or a class. Its output is that of the `f"..."`
  written where the value stands
- `clear`: `delete_all` of a `List`, a `Map` and a `Set`, over objects, optional
  pointers, objects of a class below, texts and slices. The collection is used again,
  and a `defer` empties it on every way out
- `json`: an object with a field of most kinds of `J-3`, written, read back and written
  again. The same with an object of a class below, and a read of a text that holds the
  `$type` alone. A read of a text cut short and one of another class fail
- `rack`: a class whose literal leaves out an array of a class and one of numbers. It
  stands in a local, on the heap and in place in a generic
- `pattern`: a pattern literal with `find`, `find_all`, `split` and `replace`, the same
  pattern through `regex.compile`, and a pattern that does not compile
- `list`, `map`, `set`: `List`, `Map` and `Set` with `sort` and `sort_by`
- `steps`, `many`, `cast`, `bits`, `float`, `shared`, `check`: an iterator of
  the program, `alloc [n]T` and an array of class values, `as?`, bitfields,
  exact floating point, `Locked` and `Channel` on one thread, `assert`, and a
  handler that hands its error on

## The rules that keep a program defined

The generator keeps each rule by the way it writes the code, so no program
needs a filter after it is written:

- Integer arithmetic uses the wrapping and the bitwise operators, whose
  results every mode defines. The checked operators `+ - * / %` take operands
  masked to 15 bits, 4 for a `u8`, so none overflows. A divisor is
  `(e & 15) +% 1` or a masked value plus 1, and a shift count is masked below the width of its type.
- A narrowing `as` takes a value masked into the range of its type first. A
  literal of a type other than `int` names its type, `(7 as u8)`, since an
  expression of literals alone is an `int`.
- A view reads the bytes of a number in the order of the target, which is little-endian
  on every one. It reads no byte of padding.
- An index is masked below the length of its array, a power of two. The low
  bound of a slice is at most 3 and the high one at least 4, and an index into
  it is taken modulo its length.
- A value of a float is a whole number of quarters below 2^20, so every
  operation is exact.
- A name that a test narrowed starts with `nq`, and no function literal
  captures one, since the literal sees the `?T` again.
- An object that a statement owns ends inside its block, on every path.
- A statement that knows two values are equal calls `agree`. It stops a dev build, and in
  a release build it changes the total of the sink.
- A map that is written as JSON holds one entry at most, since the order of a map
  differs from run to run.
- Every loop runs at most eight turns. A `while` counts its turn as the
  first statement of the body, so `continue` cannot skip it.
- A function calls only the functions written before it, so no call
  recurses. Each function carries an estimate of the statements it runs,
  and a call or a loop that would take it past 20000 is not written.
- Every local is written where it is declared.
- Nothing reads the time, the environment or a random source. The runtime
  chooses the seed of the default hash at start, so nothing depends on where an
  entry of a `Map` or a `Set` lies. A walk of a `Map` adds its entries up.

The generator steered around two findings of
`docs/audit/tests-findings.md`, each at the line that did so. T181 was a
snapshot of an `if let` binding. T182 was a statement that starts with `(`
after a loop that v2 does not have. The fix of each removed its workaround, so
the generator now steers around none.

## The kinds of find

`fuzz_check` of `common.cmake` builds a program in dev mode, in release mode
and with `--memory-checks`, runs each and gives one kind:

| Kind | What happened |
|---|---|
| `refused` | the checker refused the program, a fault of the generator or of antic |
| `crash` | antic ended through a signal, an assertion or a report of a sanitizer |
| `backend` | antic failed after the checker, in LLVM or in the link |
| `timeout` | antic ran past 60 s or a program past 20 s |
| `memory` | the run with `--memory-checks` wrote a report to its standard error |
| `differs` | two modes printed other bytes or ended with other statuses |
| `status` | the three modes agree and end with a status other than 0 |

The dev build links the dev objects of the modules in `FUZZ_STD_MODULES`, which
`fuzz_std_object` writes once into the work directory. The file
`anti_lang_dev.key` beside the first holds the SHA-256 of antic and of
`lang.antl`, and an object without that key, or with another one, is
written again. Before T214 the object stayed whatever antic ran, so a
change of the symbols of a class failed every dev build of `fuzz_smoke`.

A find is saved under `build/fuzz/finds/<seed>/` with the program, the
files `seed`, `kind` and `detail.txt`, and what antic and each program
wrote. A find of a defect of antic gets a row of
`docs/audit/tests-findings.md` and a test of its own, written from the
reduced program.

## The reducer

The reducer removes whole units of lines. A unit is a statement, or a
block from the line that opens it to the line that closes it. The header
of an item joins the body on the line after it. The reducer removes the
halves of the units of one depth first, then the quarters, down to one
unit. It takes the depths in turn and starts again until a pass removes
nothing.

A candidate shows the find when its check gives the same kind. A refusal
must give the same messages without their positions. A crash or a failure
of the back end must give the same first line. A find of a program that runs
must end each mode as the original does. It must give the same line of an
assertion or a sanitizer as well, without its numbers. Two defects that end
alike look the same to the reducer, so read the reduced program beside the
original. A refusal, a crash and a failure of the back end build in the one mode that showed them. A report of `--memory-checks`
builds in that mode, and a difference builds all three.

A program that runs keeps the rules of the generator while it shrinks. A `delete`, a
`delete_all`, a call that deletes its argument and a `json.write` go with the `let` of
their value and never alone. A block that calls `agree` goes whole, and so do the
functions that it compares. A line less there would make a fault of the reducer's own.

## The tests

- `fuzz_smoke` checks the seeds 1 to 20 at the default size, ten at once.
  It took 13 s on the development Mac on 2026-10-22. A find fails it, and
  the find stays under `build/host/tests/fuzz/finds/`, or the same
  directory of the tree that ran it.
- `fuzz_reduce` writes the program of seed 7 with two functions, adds a
  line the checker refuses and saves the two as a find. The reducer must
  shrink it to at most 10 lines that keep the line and give its one
  message.
- `fuzz_reduce_differs` saves a program whose dev build stops at a failed `agree`,
  beside an object with its `delete`. The reducer must keep the call with its block and
  take the object whole. `tests/runners/run_fuzz_reduce.cmake` holds both.
- `fuzz_lang_object_without_key`, `fuzz_lang_object_other_key` and
  `fuzz_lang_object_same_key` put a file in the place of the dev object
  of `anti.lang`. The fuzzer must write it again when no key or another
  key stands beside it, and keep it under its own key.
  `tests/runners/run_fuzz_lang_object.cmake` holds them.

## The campaigns of 2026-10-22

While it was written, the generator ran the seeds 1 to 200, 1000 to 1299,
2000 to 2499 and 3000 to 3299. Each range ran the generator of that
moment. The finds were the three defects T180, T181 and T182 and faults
of the generator itself. The generator fixed each of them: a variant
captured by a snapshot, a function that never failed and a name that was
a type. Literals were read as `int`.

## The campaign of the step fuzz-campaign

On 2026-10-22 the generator of commit `cf4fc31a` ran 5840 seeds at the
default size, 10001 to 15840, and 3200 at size 16, 20001 to 23200, in
116 minutes. None showed a find. 150 seeds at size 40 were all refused
at `fn f16`, a keyword. The step fuzz-fix named the functions `fun0` and
on, which lifted that limit.

## The campaign of the step fuzz-fix

On 2026-10-22 the generator of commit `679d68d2` ran again, after the
fixes of T180, T181 and T182 and the names `fun0` and on. It ran the 150
seeds 30001 to 30150 at size 40 and the seeds 1, 5 and 3122 of the three
findings. It ran 1000 new seeds as well, 40001 to 41000, at the default
size. None showed a find.
