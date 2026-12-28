# Decisions of Anti v2

Eddie's decisions for the core of Anti v2, one entry per decision, newest
section last. The design document and the specification of v2 follow them.

## Answers of 2026-12-01

1. Branch `v2` starts from `main`. It keeps the pinned toolchain, the back
   end, the linker, the runtime, packaging, the installers and the test
   runners. The front end is cut down or rewritten to the new
   specification.
2. Regular expressions are literals that the compiler checks, `re"..."`.
   Graphics and audio are standard modules that every install carries.
   They need no setup and no manifest entry and build for every target.
3. The nice syntax of v1 stays.

## Answers of 2026-12-02

1. Memory is explicit: `alloc`, `delete` and `defer`, and `own` on a field
   decides what `delete` frees. The compile-time check `escaping-local`
   of v1 stays and refuses storing or returning a pointer to a local.
2. A class has at most one base, through `inherits`, at the start of the
   object. A class implements any number of interfaces. An interface
   holds functions alone, with no fields and no bodies. A pointer to an
   interface is two words, the object and a table, so no sub-object, thunk
   or offset exists. The same interfaces serve as generic constraints.
3. Save and load is JSON in the library. The writer writes `$type` and
   every field. The reader makes a new object with every field default.
   It then sets each field the text names. A text of an older shape so
   gives a valid current object, and no version number is written.
   `$type` checks the top object. It also picks the concrete class of a
   field whose type is a base or an interface. It picks among the classes
   that inherit or implement that type. The reader and the writer cover
   every field kind of the core, collections included.
   The coordinator made two choices that Eddie may change. A field of the
   text that the class lacks is skipped. A value of the wrong kind fails
   the read with an error that names the field.
4. `f"..."` is a format value that stands as an argument alone and writes
   into its target without allocating. An owned text is
   `text.format(f"...")`, which the program deletes.
5. Concurrency is the contextual word `worker` and the module
   `anti.thread` with `Atomic<T>`, `Locked<T>` and `Channel<T>`. The
   compiler checks that every argument handed to a worker can be sent. It
   makes no claim that every data race is refused.
6. `anti.audio` wraps the sound part of raylib, which is bound and linked
   already.
7. Variants go to the later list.
8. A module may declare variables, private unless `pub`. There are no
   singleton classes and no static fields.
9. `anti run` and `anti test` run with the memory checks on by default.
   `anti build --release` never has them.
10. Two levels of visibility: `pub`, and private to the module.

Settled from an earlier answer: the monitor and window size queries of
`anti.graphics`, "Answers of 2026-11-09" in `docs/decisions.md`, stay.

## Answers of 2026-12-02, second set

1. A pointer parameter that a function stores is marked `keep` in its
   signature. The compiler checks each body against its own signature and
   refuses `&local` at a `keep` parameter. Nothing is inferred across
   calls, and an interface function declares the mark as well.
2. A class may be a type argument where the generic holds it in place, as
   an inline field, or reaches it through `*T`. It is never copied or
   moved.
3. In save and load, a `?*T` field without `own` is written as `null` and
   reads back as `none`. A type with a `*T` field without `own` cannot be
   passed to the writer or the reader, and the compiler names the field.
4. Eddie confirmed eight choices of the designer. There are no `try { }`
   blocks. A class with a `construct` is made by `T(args)`, one without by
   `T { }`. The group names of a pattern literal are not checked in v2.0.
   A search at the match limit gives no match in every mode. Type names
   are identifiers, and the C types are `c.int` and its kin. There is no
   `do { } while` and no `fallthrough`. A worker body names no module
   variable. `fs.close` cannot fail.

Settled by the coordinator from answer 3 of 2026-12-02: the reader makes
the object from its field defaults alone and runs no `construct`.

## Answers of 2026-12-02, third set

1. `anti symbols` and `anti license` stay in v2.0 as they are.
2. Code that v2.0 does not need, the features of the later list
   included, is deleted from the v2 tree. Git history keeps it, and a
   feature that comes back is taken from there.

## Answers of 2026-12-02, fourth set

1. The JSON reader runs a `construct` that takes no parameters, then sets
   the fields the text names. A class whose `construct` takes parameters
   cannot be passed to the writer or the reader.
2. The flag of a type parameter that holds a class in place is inferred,
   and it is part of the digest of the library file.
3. A union field is written as a hex string of its bytes and read back
   byte for byte.
4. The shapes behind `anti.json` have no public name. v2.0 has no
   reflection.
5. The record of dev mode that reports two `Locked` values taken in
   opposite orders stays. It lives in the runtime alone.
6. The compiler of v2 is made by cutting the front end of v1 in place.
   Each step deletes or changes a feature and ends with a green suite.
7. The step that turns the memory checks on in `anti run` and `anti test`
   measures the suites first. Eddie sets the budget from the numbers.
8. Eddie confirmed the 34 choices of the specification writer as written.

Settled by the coordinator: the options that antic takes only from `anti`
stay as internal options, as in v1.

## Answers of 2026-12-02, fifth set

1. An example program of the specification prints its result, has a
   `text` block with that output and exits with 0, so the suite runs it.
   `M-3` and `G-12` get that form. `E-12`, which reads a file, and
   `LIB-26`, which opens a window, are built and not run.
2. Every "n/a" in the table of the definition of done gives its reason,
   as "n/a: <reason>". The guard `done_covered` refuses one without.

## Answers of 2026-12-03

1. The `host` suite finishes in under 20 minutes and each sanitizer suite
   in under 30 minutes with `ctest -j14`. This is the budget of answer 7
   of the fourth set of 2026-12-02, set from the times step M3 measured,
   and step M3 merges with it.

## Answers of 2026-12-22

Eddie said on the tests that run for a change, in this order:

```text
do not run those idiotic long testsuites everytime we change one
character of code

We can do multiple changes and features and run the suite only once in
a while

let's run only those tests that are applicable to the code we change. So
we must make the testsuite in such a way that it corresponds to the code
structure and then we only run partial testsuites that match with the
area's of code that we touched!!
```

1. The areas of the tests follow the structure of the code. A change runs
   the tests of the areas its files name, and no change selects the whole
   suite.
2. The full suites run once for a batch of steps.
3. This replaces the answers of v1 on which tests a change selects. They
   are answer 2 of "Answers of 2026-11-25" and both sets of answers of
   2026-11-28 in `docs/decisions.md`.

## Answers of 2026-12-23

The question was what antic does with a library file that damage changed.
Some damaged bytes still ended in an internal error of the IR or of the
back end. antic could verify the IR after the read, which covers the bodies
of the IR alone. The file could also carry a digest, which covers every
byte and changes the format. Eddie said on a checksum in every library file:

```text
yes
```

1. Every library file carries its length and a checksum of its bytes. antic
   checks both after the magic and the version and before it reads anything
   else. A file that fails either is refused as damaged. The checksum guards
   against damage and not against an attacker, so the verifier stays.

## Answers of 2026-12-23, second set

The question was when `return p` of a local struct reads `p`: before the
`defer` statements of its block run or after them. v1 read an `int` before
and a struct after. Eddie said:

```text
yes, read the value first, then run defer.
```

1. `return` reads its value in full first, a struct, an array, a tuple and a
   text as well as an `int`. The `defer` statements and the teardown run
   after that, and nothing they write changes the result.
2. This replaces the sentence "`return p` of a local struct reads the slot of
   `p` after the exit actions of its block run" in `docs/decisions.md`.

## Answers of 2026-12-23, third set

The question was how a slice is copied into a `mem.Arena`. `LIB-13` wrote it
as `arena.slice(xs)`, a function of a class with a type parameter of its own,
which `G-11` refuses. The recommendation was `mem.slice(&arena, xs)`, as the
library has it. Eddie said:

```text
okay let's merge and push
```

1. `slice` is a function of the module `anti.mem`, and `LIB-13` says so.
   `G-11` stays as it is.

## Answers of 2026-12-24

The questions were the six of `docs/reports/2026-12-23-v2-manual.md`. For the
first four the recommendation was yes. Eddie said:

```text
follow your recommendations. 5 v == 5 must also work when it can be empty.
When it is empty v == 5 will be false. 6. yes
```

1. antic refuses a literal in an `own` place of the type `str` where it sees
   the literal, as `M-10` says that such a place holds heap text alone.
2. antic refuses a write to the bytes of a `b"..."`, `br"..."` or `x"..."`
   literal where it sees the literal.
3. No part of a value behind a `thread.Locked` leaves the function that `with`
   runs, also when a call such as `v.items()` gave it. `M-14` gets the rule.
4. `anti.fs` makes and removes a directory, and `anti.graphics` gives the
   width of a text.
5. `==` and `!=` compare a `?T` with a `T` where `T` has `==`, on either side.
   A `none` is equal to no `T`, so `v == 5` is false and `v != 5` is true.
6. `anti build` takes C code of the user's own project into the program.
   Choice A was compiled objects alone. Choice B adds `.c` files, which a C
   compiler of the user compiles. Eddie said "yes build B".
   The compiler is one that the project names, and a project without `.c`
   files needs none.
7. The C header is one that C and C++ both read. A name that C23 or C++20
   reserves, such as `typeof` or `concept`, gets the trailing `_` that the older
   words get. Eddie said "Do what makes it compatible with c & c++. We don't
   need to compile c & c++ but we do want to link against any c & c++ object
   files", and then "Maybe we restrict it to C only not C++ if that causes
   problems".
   It does. An object of C++ links when it needs nothing of the C++ library. One
   with `new`, a virtual function or an exception needs that library, which antic
   does not link. Anti therefore links objects of C. The header stays one for both.

## Answers of 2026-12-24, second set

The first question was whether the package takes the dev objects of the standard
library for all six systems. The second was whether Anti refuses a search pattern
with `(*ANY)` or `(*ANYCRLF)`. The recommendation was yes for each. Eddie said:

```text
yes to both
```

1. The package holds the dev object of each module of the standard library for
   all six targets. `antic --dev` then links a program that imports a module, and
   a trap inside the library names its file and line.
2. Anti refuses a pattern with the setting `(*ANY)` or `(*ANYCRLF)`, since PCRE2
   then reads outside a text with bad UTF-8, T1601.

## Answers of 2026-12-25

The question was whether Anti refuses a pattern only when it combines `(*ACCEPT)` or
`(*THEN)` with a positive lookaround. PCRE2 gives a wrong match for some of them, T1671
and T1672. Eddie said:

```text
Yes, let's issue a warning so the programmer can test it
```

1. antic does not refuse such a pattern literal. It gives the warning `pattern-verb` at
   the verb. A release build refuses the warning, as it does each, and
   `allow(pattern-verb, "reason")` silences it once the programmer has tested the pattern.

## Answers of 2026-12-26

The question was whether Anti refuses a call that stores a borrowed parameter through
an object, unless that parameter is marked `keep`, T1101. Eddie asked how Rust and other
languages handle it, and whether a reference counter could serve. The recommendation was
the check without a counter. A counter keeps no local alive. Eddie said:

```text
yes let's do the keep check and also update the documentation and make examples for this.
```

1. antic refuses such a call: "`p` is not marked `keep`, so `store` cannot store it".
   Anti gets no reference counter.

## Answers of 2026-12-26, second set

Eddie asked whether three test suites are needed before a push, and said:

```text
Well we should do smart testing and not waste time on running tests that have already
run on the same codebase.
```

He then said "test suites that already passed can be skipped if the code is not changed
in the meantime".

1. The separate `asan` suite no longer runs. The preset `ubsan` compiles with
   `address,undefined`, so it holds the same checks.
2. Before a push the `host` suite runs once in full where the compiler, the runtime, the
   library or the tests changed. The `ubsan` suite runs the areas that changed.
3. A run that passed is not repeated on the same code. A push of text alone needs no
   suite.

The next questions had a recommendation each. Eddie said:

```text
yes to all, keep the version at 0.2.0
```

4. The facts of `M-14` ignore a write to a field that can hold no pointer, as
   `room.count += 1;`. Such a write takes no store of a pointer back.
5. The specification states what a thread sees of the writes of another.
6. A list of enum values prints the name of each, as `f"{e}"` does.
7. The release is a preview first. Its version is 0.2.0, and `v2` becomes `main` at the
   release.

Version 0.2.0 is the release of v1 of 2026-10-11, so the question came back. Eddie said:

```text
Yes 0.3.0 is fine. When we are really done with v2 we will call it v2.0.0
```

8. The preview is 0.3.0, in place of the number in 7. The finished v2 is 2.0.0.

## Answers of 2026-12-27

1. `anti.graphics` gets sprites. The ones read from an image file come first, and
   the image that a program draws itself comes after them.
2. An index of the palette of an image can be set as transparent. It is index 0
   unless the program names another one.
3. On 2026-12-28 Eddie said: "I hope we are using native raylib stuff for our sprite
   implementation right? We should not have any problem with misaligned sprites". So
   raylib draws a sprite, with the place and the part as the program gave them, and the
   library adjusts neither.

Eddie then said: "We have to be careful with shaders because they are different on each
platform (Linux, Mac, Windows)". On the two rules that follow he said:

```text
keep both shaders and write down those rules
```

4. `anti.graphics` has two shaders of its own, `INSIDE` and `CLAMP_TO_PART`, and gets no
   other. Each stays as close to the shader of raylib as it can. Where a display does not
   take one, raylib's own shader draws.
5. The pixel tests of `anti.graphics` pass on Linux and on Windows before a version for
   that system is released.

Of the Pythagoras tree, which had a repository of its own, Eddie said: "Make it part of
the examples in the lang project".

6. `examples/` holds complete programs for a reader, one project per directory. The first
   is `examples/pythagoras-tree/`. The test `example_<name>` runs `anti check`, `anti test`
   and `anti build` in each.

## Answers of 2026-12-28

1. Anti lives with the faults of PCRE2 that are left, for now. No report goes to the PCRE2
   project.
2. Graphics are part of Anti itself. That a program of `anti.graphics` cannot link a raylib
   of its own is intended and no defect. Eddie said: "Not including your own raylib is
   exactly the point of integrating the graphics in the language itself."

## Provisional

Decisions a step of v2 took where `docs/v2-spec.md` is silent, one line
each, until Eddie reviews them.

- `[provisional]` `M-14`: a pointer to a `Channel`, a `Locked` or an `Atomic`
  leaves the function that `with` runs when it was read out of the value, as in
  `c = v.get(1)` of a `Locked<Map<int, *Channel<int>>>`. Reason: the three guard
  themselves, and `K-1` sends such pointers between threads. `&v.chan` of a field
  stays refused, since it is the address of a part. So does what a call gives out
  of an object that holds one of the three itself. A pointer in a struct that was
  copied out of the value leaves as well, `c = v.peers[0].ch`.
- `[provisional]` `M-14`: a part of a locked value goes by `keep` into a collection
  of `anti.collection` alone, where the collection is a local of the function that
  `with` runs or a part of the value. The local then holds a part. Reason: the local
  ends before the lock does, and `seen.add(x)` is correct code. `keep` says that a
  function may store its argument and not where. A body may put it in a module
  variable, so a `construct`, a method and any other function with `keep` refuse
  the part. A mark for "stores it in `self` alone" would let more pass. It needs a
  pass over the bodies of a module and a field in the library file. Until then a
  private field of a class of another module has no way round the refusal: only
  a function of that module can set the field, and it takes the part by `keep`.
- `[provisional]` `M-14`: a `push` with a part passes where the local, the field or
  the `alloc` that the receiver leads to is a class of `anti.collection` itself. A
  class below `List` is refused, also one that replaces no function. Reason: the
  class may replace `push` by one that stores its argument anywhere, and the type
  `*List` does not show it.
- `[provisional]` `M-14`: an object that the function literal makes with `alloc`
  takes a part by `=`, and by `push` where it is a collection. From then on its
  local holds a part, so the object goes into the value and nowhere else. Reason:
  `c.at = s.best; s.best = c;` is the insert into a linked list. The store is
  refused once another place may hold the object: a second local, a `keep`
  parameter, the result of a call that got it, or a function literal that names
  it. It is refused too where a `=` gives the local another value.
- `[provisional]` `M-14`: the parameters of a function literal hold parts where the
  call that it stands in gets a part, as receiver or argument. Reason: `v.each(f)`
  hands its elements to `f`, and no signature says so. Such a literal may
  `return` a part, since the result of the call counts as one. `F-6` lets a
  literal stand as an argument alone, so none reaches a call through a local.
- `[provisional]` `G-7`: a generic that hands a `T` out of a lock is judged at each
  use, by a flag of the parameter beside those of a class argument. Reason: the
  body does not know whether `T` holds a pointer. The flag counts for the whole
  generic, so a class with one such function takes no `str`, whether the program
  calls that function or not.
- `[provisional]` `M-14`: antic misses a part of a locked value in eight forms. The
  first three are a named function given to `with`, a function that hands its own
  parameter on to `with`, and a function that gets the value and stores a part of
  it, in `self`, in another argument or in a module variable. Reason: each
  body is checked against its own signature, and no signature says any of the
  three. The fourth is a `push` through a `*List` that was read out of the value
  and is a class below `List` with a `push` of its own. Reason: the exact class is
  not known, and the usual program is correct. The fifth is a store through a
  pointer that is a part on one path and an object outside the lock on another,
  `p = far; if c { p = v.best; } p.at = v.best;`. The sixth is a local with parts
  of two locks, whose parts may go into the value of the inner one. Reason: the
  check notes one lock per value and not whether it is a part on every path. The
  seventh is a function literal in a call that gets a part and an object from
  outside the lock, `two(v, hp, fn(b, k) { k.p = b.best; })`. Reason: each of its
  parameters counts as a part, so `k` does too. The eighth is a new object that
  `h(c)` stores by way of a second call, `kept = id(c);`, before `c` takes a part.
  Reason: a parameter without `keep` derives nothing through a call. A
  function that gives new memory, `s = v.line()`, is refused, since its
  signature does not say that the memory is new.
- `[provisional]` `M-14`: a call hands on what a parameter lends for the function
  literal that `with` of a `thread.Locked` runs alone, and not for every parameter
  without `keep`. Reason: the general rule was built and measured on 2026-12-24.
  It refuses 12 places of 7 modules of the standard library, 5 places of 4 programs
  of `tests/` and none of the guide, all in correct code. Few of them have
  another form. `text.split` puts views of its text into a slice of `alloc`, and
  `keep` there would refuse `text.split(b.text(), ",")` of a local builder. The
  rule for `with` refuses no program of the three. It covers a pointer read from
  a field of the value too, since a loop over `v.items()` gives the same pointer.
- `[provisional]` `M-10`: an `own []byte` refuses `b"abc"` as an `own` text refuses
  a literal, and its default is `b""`. Reason: the answer of 2026-12-24 names
  `str`, and the teardown of the bytes is the same bad free.
- `[provisional]` `L-9`: antic sees a byte literal that stands in the assignment, in
  a constant, or in a local that its `let` gave it and that never changes. A slice
  in the place and the pointer of `for p in &b` count too. A write through a
  parameter, through a field, through a local that holds a slice of the literal or
  through `&b[0]` is not seen. Reason: the assignment shows the literal, and no
  value is followed further.
- `[provisional]` `M-10`: antic sees a literal in an `own` place that is written
  there, on either side of a `??`, in a constant, or in a local that its `let` gave
  it and that never changes. `delete` sees the first and the last alone. The
  empty text passes, since the runtime frees nothing for it. A default is always
  text of the source, so every default of an `own` text but `""` is refused.
  An element counts where the call names the `own` field itself, at a parameter
  with `keep`. Reason: the statement shows the literal, and no value is followed
  further.
- `[provisional]` `B-12`: `--anti.backtrace` takes no value, since the rule writes
  it without one and dev mode has backtraces on already. An option given twice
  takes its last value, the message of an unknown option names it up to its `=`,
  and every refusal ends the program with status 70, as in v1.
- `[provisional]` `T-14`, `T-17`: `==` and `!=` of a `?T` and another type take
  every conversion that a `?T` takes from that type, so a `??T` compares with a
  `?T` and with a `T`. Answer 5 of 2026-12-24 names a `?T` and a `T` alone.
  Reason: a generic that compares a `?T` with a `T` gets a `??int` and a `?int`
  where `T` is `?int`, and one rule serves both.
- `[provisional]` `TOOL-15`: `anti symbols inventory` and `check` take the directory
  of the deployment as an argument where `--conf` named the configuration file,
  `anti symbols inventory <dir>`. The file served to find that directory alone.
- `[provisional]` `TOOL-5`: a function of a `tests` block with a type parameter is
  refused at its name, with the message of the rule. The runner calls a test
  without arguments and has no type to give.
- `[provisional]` `B-7`: `anti run` and `anti test` take `--memory-checks`,
  which names their default in dev mode. `--memory-checks` with
  `--no-memory-checks` is refused in either order: "--memory-checks and
  --no-memory-checks exclude each other". `--no-memory-checks` with `--release`
  passes, since a release build has no memory checks. `anti build` and `anti
  license --project` take no `--no-memory-checks` and print their usage. Reason:
  `B-7` and `TOOL-6` name no other combination, each command keeps the options
  it has, and a run cannot obey the two.
- `[provisional]` `K-3`: a function literal in the body of a worker is part of that
  body, so it names no module variable either. The literal runs on the thread of
  the worker, as the body does.
- `[provisional]` `P-11`: an exported struct or enum writes each public function of
  its body into the C header as `<Type>_<fn>`, with `self` first as a pointer to
  the struct, or to the integer of the enum, and its signature follows the export
  rule of `P-10`. A function of the body takes no `export` of its own. Reason: the
  definition of done asks the header for the body functions of a struct and of an
  enum, and v1 named the functions of an export class the same way.
- `[provisional]` `T-7`: a call of a function with `self` on a value that is no place,
  no literal, no result of a call and no field, element or tuple part of one of these
  is refused with "calling `S.f` needs a place". That covers a module constant such as `geo.ORIGIN`, a value of an
  enum named through its type such as `Speed.Fast`, and the result of `as`, such as
  `(1 as Speed)`. Reason: `S-8` gives an address to a literal and to a call result
  alone, and their parts lie in the same memory. An enum that a call gives takes a slot
  of its own as a struct does.
- `[provisional]` `P-11`: a public function of an exported struct or enum whose C name
  `<Type>_<fn>` another C name of the program has is refused: "`V.sum` is `V_sum` in
  C, the name of export fn `V_sum`". The other name is an export
  item, a value of an exported enum or a function of another exported body, of the
  module itself. An export item of the module whose name a function of an exported
  body of a library file has, and a function whose `<Type>_<fn>` a library file
  exports, are refused the same way, across the library file. Reason: two such names
  declare one name twice in the header or define one symbol twice in the program,
  which C refuses, and the specification names neither.
- `[provisional]` `C-7`: a `concrete fn` written `pub` over a private function
  is refused: "`concrete fn secret` of `Square` keeps the level of
  `Shape.secret`, which is private, and takes no `pub`". Reason: C-7 gives it
  the level of the function it replaces, so the written `pub` could only be
  dropped in silence.
- `[provisional]` `C-4`, `LIB-14`: every field of a collection is private to
  `anti.collection`, so a program reads the number of elements through `len()`
  and writes neither that number nor the room. A class
  below `lang.Error` may replace `fatal`, since `C-5` puts every function with
  `self` in the table, and `e.fatal()` then runs the replacement, which never
  returns. `catch fatal` runs the body of `Error` by `E-6`. Reason: no member of
  the library may let a program break it, and v2 has no `final`.
- `[provisional]` `C-1`, `LIB-5`: a header may name the root, `inherits Object` or
  `inherits lang.Object`, which says the same as no `inherits`. Reason: `LIB-5` makes
  `Object` a public class of `anti.lang`, and `C-1` lets a class inherit one.
- `[provisional]` `LIB-5`: `missing` of `anti.lang` stays public, though the
  specification does not list it. `anti.collection` and `anti.regex` call it where a
  pointer they hold is `none`. Reason: a module of the library reaches another one through its
  public items alone, by `C-4`, and v2 has no level between public and private.
- `[provisional]` `LIB-2`, `LIB-5`: `anti.lang` has one public name that the
  specification does not list, `HandleKind`, through which a module of the
  library builds a type on handles. It has `open`, `get` and `take`, and a
  module keeps one per type in a private module variable. Reason: another module
  reaches `anti.lang` through its public items alone, by `C-4`. Every field of a
  struct is visible, so a program reaches the `Handle` of a sound. `Handle`
  itself therefore has no function, and a handle of another type is stale.
- `[provisional]` `LIB-2`, `B-2`: a stale handle in a dev build writes `trap:
  stale handle in` and the operation, then the frames, and no position, since the
  runtime knows none. A `send` on a closed channel has none either. A release
  build writes the same line with `anti:` in the place of `trap:`, and the frames
  under `--anti.backtrace` alone. Both abort, as
  `send` on a closed channel does, so the handles still open are not closed then.
- `[provisional]` `LIB-3`: the handles close at exit in the order opposite to
  the one they opened in, so a texture closes before its window. The report of
  dev mode is one line on the standard error per entry, which names its type:
  "anti: a `File` was never closed". It leaves the exit status as it is, since
  the runtime closes the entry and `B-7` gives the status 1 to the memory checks
  alone.
- `[provisional]` `LIB-3`, `E-6`, `K-10`: once the exit closes the handles, an
  operation on a stale handle on any other thread waits for the process to end
  and does not abort, one on a handle that was stale before the exit included.
  The thread that closes still aborts. Reason: the exit made the handle stale and
  not the program, and the process ends with the status it was given.
- `[provisional]` `P-9`: `anti.c` is a module without a library file. The checker
  gives its 14 types, and an import of it is no import of a library file.
  Reason: a source of Anti cannot name a type whose width follows the target.
- `[provisional]` `L-12`: a field, a parameter, a local and a member are
  declarations as well, so none of them takes a type name. Reason: the rule
  says a declaration, and one list of names is the smallest rule. A type
  name after `.` is no declaration.
- `[provisional]` `L-12`: `lang` names the module `anti.lang` where nothing else
  in the module has the name, without an import. Reason: the rule writes
  `lang.<Name>` for a hidden name and asks for no import.
- `[provisional]` `L-12`: a library file names `anti.lang` among its imports only
  when the module uses a name of it, and a program links it only then.
  Reason: a program without such a name keeps its size.
- `[provisional]` `L-11`: a class declares no member named `super`. Reason: its
  field 0, the base, has that name. A struct may have a field `super`.
- `[provisional]` `P-9`: `anti bind` writes `import anti.c;` into every binding
  and leaves out a function or a define named `c`. A record, an enum and a
  constant of an enum without a name take `c_`, at each place. Reason: one form of the
  file is simpler, and an import needs no use.
- `[provisional]` `G-11`, `C-21`: `List<T>`, `Map<K, V>`, `Set<T>` and the walks
  give no `eq` and no `hash`, so two collections compare by identity and none is
  a key. Reason: `G-11` gives every copy the hooks of its generic, and a body is
  checked against the constraints of its own type, by `G-2`. A `List<T>` with
  `eq` would therefore ask `eq` of every element type.
- `[provisional]` `T-17`: an enum and a function value have `==` and `hash`, by
  their value and by their code, and a slice has neither. A part of
  such a type counts the same way. Reason: `T-17` names numbers, `bool`, `char`,
  `str`, pointers and aggregates, and a slice is a view whose elements it does
  not own.
- `[provisional]` `T-17`: a struct that gives `operator fn eq` and no `operator
  fn hash` has no hash, and is no key of a map. Reason: "Two values equal by
  `==` hash alike", which a hash of every field would break.
- `[provisional]` `T-17`, `C-20`: `p.hash()` on a pointer calls the hook `hash` of
  the type it points to when that type gives one, as `p.f()` calls any function,
  and hashes the address otherwise. `(*p).hash()` takes the default hash of the
  struct. Reason: `T-17` hashes a pointer by its address, and `C-20` calls a hook
  by name. The parameter of a generic whose argument is a pointer hashes the
  address.
- `[provisional]` `G-11`: a function in the body of a struct or an enum takes no
  type parameters of its own either, and the message names the kind: "a function
  of a struct takes no type parameters of its own". Reason: `G-11` names a class
  alone, and `T-7` gives the bodies of the three one form.
- `[provisional]` `E-5`: a call that gives nothing, or a type its place cannot take, has
  that message alone. The value of a `yield` in its handler may have the type
  of the call or of the place. One that fits neither gets a message. Reason: one mistake
  gets one message, and antic cannot tell which of the two types is wrong.
- `[provisional]` `P-2`: an unknown module, and a name that a refused import would have
  declared, have one message in a file. An unknown type that no import names has one
  message in each signature, each body of a type and each function body. In a
  constant or a variable of the module it has one at each use. A name missing
  from a module that is found counts as a refused import, whose message stands at the
  import alone. Reason: a missing import is one mistake, and each declaration without
  its `<T>` is one.
- `[provisional]` `G-8`: a chain of copies that doubles its argument, `?*G<(T, T)>`, has
  the message of any other, "the copies of `G` name ever deeper copies of it". Where
  a signature or a body names the next copy, the name passes 65536 bytes first. The
  message is then "a copy of `G` has a name longer than 65536 bytes", alone. It adds
  ", since its copies name ever deeper copies of it" where `G` names a copy of itself
  with more around its own parameter. Two generics that grow through each other keep
  the short words. Reason: these are the two refusals of v1 for such a chain, and one
  mistake gets one message. A name can be long without a chain that grows, and antic
  gives the reason only where it is certain.
- `[provisional]` `P-11`: two libraries of the command line that clash get the message
  as `antic: <file>: <message>`, without a line. Reason: the source holds no place of
  it, and the driver writes its own messages about a file so.
- `[provisional]` `G-1`, `G-11`: a type parameter written `N: int` is refused with
  "`int` is no constraint, and a generic takes types alone", as is every other
  built-in type after the `:`, and a `worker fn` with a list of type parameters
  with "a `worker fn` takes no type parameters". An integer literal as an
  argument of a type gets "expected a type". After a name in an expression a `<`
  before a literal compares, so `gen<3>(4)` gets the message of a comparison.
  Reason: the rules refuse the forms and give no
  message.
- `[provisional]` `S-14`: a check does not narrow a local or a parameter that a closure
  of the function assigns, wherever the closure stands. Neither does it narrow one
  whose address the function takes. `if let` or a copy into another local reads the
  value. The name `q` of an `if let` may have its address taken outside a closure,
  where `&q` takes no `none`, unless an assignment to `q` stands in the block. Reason:
  the closure may run at any call, and a write through a pointer may run anywhere.
- `[provisional]` `S-14`: a condition does not narrow a name that a handler inside it
  assigns. A loop ends the narrowing of each name that its body or the condition of
  its `while` assigns, before the first turn. A `defer` reads a name with its declared
  type where a statement below the `defer` assigns it. Reason: the assignment runs
  between the check and the read in each.
- `[provisional]` `P-10`: a refused `export` names what it stands before after
  the text of the rule, ", and `Counter` is a class". `export` before an
  `operator fn` gets the message of its body, since a hook stands in no other
  place. `export` before an item of a class body gets "the body of a class
  takes no `export`, since no class is exported". `lang.Error` crosses to
  C behind a pointer alone. Reason: the rule gives one text for every form, and
  `lang.Error` was the one class with a C layout.
- `[provisional]` `K-2`: the mark of a worker is part of a function type. `worker fn(A) -> R`
  stands where a type stands, a worker converts to `fn(A) -> R`, and a plain
  function does not convert to the type of a worker. Such a type with `may fail`
  is refused with "a worker cannot fail". Reason: `thread.start` and
  `thread.parallel` take a function value, and the check of the declaration
  holds for the value through its type alone.
- `[provisional]` `K-2`, `K-6`, `K-8`: a result that may not be sent gives "the result
  `X` cannot be sent back from a worker". A type argument of `Atomic` or
  `Channel` that the rules refuse is refused where the type is written, as in
  "`f64` is no integer type, which `Atomic` holds" and "`str` cannot be sent to
  a worker, so `Channel` does not take it". Reason: the rules quote the message
  of a parameter alone, and the copy of a generic would name a place inside the
  library.
- `[provisional]` `K-4`, `K-5`: `thread.start` and `thread.parallel` take a worker with
  a result alone. A worker without one is called directly. Reason: both give the
  results of type `R`, and `void` is no type argument.
- `[provisional]` `K-4`: a constant `size` below 1 is refused with "a chunk of
  `parallel` holds 1 element or more, found 0". A release build takes any other
  size below 1 as 1. Reason: the rule names the trap of a dev build alone, and a
  release build must neither divide by zero nor give fewer results than chunks.
- `[provisional]` `K-7`, `K-11`: a dev build stops a `with` on a lock its thread holds with
  "the lock is held by this thread at <file>:<line>:<col>", the place of the
  `with` that would wait. A report names each lock as its `with` writes it, with
  the place of that `with`.
  Reason: the rule asks for both places, and a value has no name at run time.
- `[provisional]` `K-5`, `K-10`: a job that still runs when `main` returns is
  left running, and the exit never waits for it. The close of a `Job` frees what
  a finished job holds and leaves the rest to the thread. The pool keeps one
  thread for jobs under `--anti.threads=1`. Reason: the program ends when `main`
  does. The program may also send a job what it waits for before it joins it.
- `[provisional]` `C-3`: a field of a type parameter of a generic class that has no
  default of its own starts at the default of the type argument, so
  `thread.Locked<int> { }` starts at 0. A type argument without a default is
  refused where the literal stands. Reason: `Locked<T>` starts at the default of
  `T`, and no expression of the language names it.
- `[provisional]` `LIB-5`, `E-6`: `anti.error` is gone, with `on_fatal`, `check` and
  the hook that `fatal` ran. A handler that has work to do before the end writes it,
  `catch e { ...; e.fatal(); }`. Reason: the table of `LIB-5` has no such module, and
  `E-6` states what `fatal` does and names no hook.
- `[provisional]` `C-15`: a class table holds a slot for each interface that a
  level names, after the functions of that level. A class pointer that converts reads
  the table for the interface there. The rule names the conversion and no way to the
  table. A slot keeps one load for a base pointer and adds nothing to an object, so
  its C layout stays.
- `[provisional]` `C-15`, `T-13`: `p as *I` is allowed where `p` converts to `*I`
  without it, and `d as ?*I` for a `d: *I`, as `as` takes every conversion that is
  implicit. Any other `as` from
  or to an interface pointer is refused, since the two words come from the type
  alone.
- `[provisional]` `C-13`: `*i` and `i[n]` are refused on an interface
  pointer. No value has an interface as its type.
- `[provisional]` `G-2`, `G-4`: `T: lang.Text` is the constraint `Text` and no
  interface, so `x.to_text(out)` on `x: T` is refused under both spellings. Reason: the
  row `Text` of `G-4` takes numbers, which have no such function. One name with two
  meanings would turn on an import.
- `[provisional]` `G-12`: `f"{x:5}"` with `x: T` is refused, under `Float + Text` as
  well. `f"{x as f64:.2f}"` is the form for a `Float`. Reason: a generic is checked once, and
  a specification is read against the type of its value, which `T` leaves open.
- `[provisional]` `G-9`: a function literal that leaves the type of a parameter out is
  read after every other argument, since it takes that type from them. Reason: the rule
  names no order, and such a literal before the argument was refused.
- `[provisional]` `G-5`: a call of a constraint function on a `T` that is a class
  pointer goes through the table of the class, and every other one calls the function
  itself. The rule asks for no table, and that of the interface is gone. A direct call
  on `*Shape` would pass over the function of a `Circle` behind it, which `p.f()`
  outside a generic never does.
- `[provisional]` `C-17`: `as?` takes a pointer to an interface to every class,
  whether the class implements the interface or not, since a class below it may.
  On a class pointer it goes to a class above as well, where it always gives the
  object. `as? ?*C` is refused, since the rule writes `*C`. `as? *T` of a type
  parameter is refused in the generic as written, since `T` may be no class. Every
  refusal but the one of the rule names the type found: "`as?` takes a pointer to
  a class, as in `p as? *C`, found `*Named`".
- `[provisional]` `C-18`: `as` from a class pointer to a class below, or from an
  interface pointer to a class, is refused with "cannot convert `*Shape` to
  `*Circle` with `as`, write `as? *Circle`". `is` is an ordinary name by `L-10`,
  so `p is *Circle` gets the message of the parser for what stands after `p`.
- `[provisional]` `L-10`, `E-9`: `here` is an ordinary name. A module under `anti` alone,
  the package of the standard library, reads it as its position where nothing declares
  it. Reason: the ledger drops the word, and the collections take the place of a change
  as `at: lang.SourceLocation = here`. A program whose own file lies under `anti/` reads
  it so as well, since the path is what names the package.
- `[provisional]` `L-14`: a `?` that touches `as` belongs to it, so `p as?*C` is
  `p as? *C`. `p as ?*C` stays the conversion to a pointer that may be `none`.
- `[provisional]` `C-18`, `G-2`: `as` between a class pointer and a `*T` of a type
  parameter, or between the pointers of two parameters, is refused in the generic
  as written, with "cannot convert `*Base` to `*T`". `T` may be a class below, and
  the body is checked once. A conversion to a base is refused with it, since the
  body does not know its `T`. A pointer to a built-in type or to a struct still
  converts to `*T`, and the allocation of a container needs the first.
- `[provisional]` `T-12`, `T-13`: `as` from a pointer that may be `none` to one that
  may not is refused for every pointer, with "cannot convert `?*Derived` to `*Base`,
  since it may be `none`, take the pointer with `if let`". The rules name no
  conversion there, and `*T` never holds `none`.
- `[provisional]` `M-2`: the refusal of a type that would hold a class value
  reads "a struct holds no class value, and `Key` is one", with "a union", "a
  tuple" or "a `?T`" in the first place. Reason: the rules refuse the other forms
  and give no message for them.
- `[provisional]` `M-3`: `[v; n]` of a class evaluates `v` once per element,
  so a call in a field of the literal runs `n` times. Reason: each element is
  made in place, and one value cannot be copied into the others.
- `[provisional]` `S-18`: a literal bound takes the type of the other bound, and `by k`
  need not have the type of the range. Its size fits that type, and its sign gives the
  direction alone, so `by -3` walks a range of `u8` in reverse and a named step keeps the
  type of its constant. An expression such as `-1 - 2` is an `int`, as where no type is
  expected, and a literal alone takes the type of the range. So `by 1 << 63` over a `u64`
  walks in reverse, since that `int` is negative, and a named `u64` constant walks up.
  Else: "the step `300` does not fit `u8`". Reason: an unsigned type holds no negative
  `k`, and the rule leaves none out.
- `[provisional]` `S-18`: a step that `size_of` makes differ between the targets is
  refused: "the step of `by` has one value on every target". Reason: the direction and the
  size of a walk stand in the tree of a library file.
- `[provisional]` `S-19`: `for x in &e` over a collection or an iterator is
  refused, "`for x in &e` walks an array or a slice, and `W` gives its
  elements through `operator fn next`". Reason: the rule names an array and a
  slice alone, and a collection has a function such as `refs`.
- `[provisional]` `S-19`: a tuple pattern over an iterator that gives a
  pointer to a tuple is refused. Reason: the pattern takes apart a value, and
  the rule gives the pointer form to `&e` alone.
- `[provisional]` `S-20`: `operator fn iter` gives an iterator or a pointer to
  one. Reason: a type that is its own iterator gives `self`.
- `[provisional]` `E-7`: `delete(e)` of the error a `catch` binds is refused
  with "the handler deletes `e` itself". Reason: the handler deletes it at
  every exit, so a second `delete` would free it twice.
- `[provisional]` `E-8`: `lang.Error.wrap` is gone, and a program sets
  the `own` field `cause` of an error it makes. Reason: `wrap` took the error
  over through an `own` parameter, and the rule names no such function.
- `[provisional]` `C-20`: a plain function named `hash` of a body is reached
  by the call `x.hash()` before the default hash, T741. Reason: a call by name
  takes the member the program wrote.
- `[provisional]` `F-5`: a function value in a field, a local, a module variable
  and a result is one word, the code. A parameter alone has the second word.
  Reason: by `F-8` a stored function has an empty context, and the word would
  change the C layout of every struct that holds one.
- `[provisional]` `F-6`: a literal on the right of `??` stands as an argument
  where the whole `??` is one, as in `call(s.q ?? fn(n) { }, 3)`. Reason: the
  result goes to the parameter alone. Behind the `??` of a call,
  `(s.q ?? fn(n) { })(3)`, it is refused as a literal that is called at once is.
- `[provisional]` `F-6`: a literal at a parameter of a type `T`, or behind the
  `...` of C, is refused with the text of the rule. A literal that is an
  argument outside every body, as in the value of a module variable, keeps the
  text "an anonymous function stands in the body of a function". Reason: the
  second stands as an argument, so the text of the rule would be wrong there.
- `[provisional]` `F-10`: `?fn(A)`, `worker fn(A)` and `fn(A) may fail` are
  function types there, and the message writes the one it finds. A struct that
  holds a function is a type argument. Reason: the rule speaks of a function
  type, and each of the three is one with a mark.
- `[provisional]` `F-7`: a function that stores a function takes a pointer to a
  variable that holds it, `f: *fn()`, and copies it out.
  `lang.HandleKind.open` does. Reason: a parameter of
  function type is never stored, and `F-8` lets a variable hold a named
  function alone.
  Another form is open: a struct by value, `on(Hook { run: named })`.
- `[provisional]` `F-7`: an `f"..."` that names the parameter counts as a
  literal that is itself an argument. Reason: `W-1` makes it one, and the
  function it stands for runs during the call alone.
- `[provisional]` `F-7`: `&f` of the parameter is refused as storing it is.
  Reason: the pointer would lead a stored function to a context of the frame.
- `[provisional]` `F-7`: a comparison of the parameter, with `none` or with
  another function, passes. Reason: it reads the value and hands it to nobody.
- `[provisional]` `F-11`: a function value read from a field, a local or a
  pointer passes at a C function pointer as a named function does. Reason: by
  `F-8` it holds one.
- `[provisional]` `F-11`: a field `fn() may fail` of an exported struct is
  taken. Reason: `F-11` names the signature alone. The header writes the form
  of `E-10`, a function that returns the error, which C can call and give.
- `[provisional]` `F-11`: an exported function whose callback needs state takes
  it as a parameter of its own, as `context: ?*byte`. Reason: the header writes
  one C function pointer, without the `void *` of v1.
- `[provisional]` `F-11`: a message and the library file write `extern fn(A)`
  for a C function pointer inside a function type. Reason: the two words of a
  parameter and the pointer of C have one spelling in a program.
- `[provisional]` `M-13`: an anonymous function takes no `keep` on a parameter
  that is no function: "an anonymous function keeps no parameter, and only a
  named one takes `keep`". Reason: it is a function value alone, and `M-15`
  gives those no mark.
- `[provisional]` `M-13`: `keep` before a parameter of type `Format` is refused:
  "no function stores a `Format`, so `keep` does not stand on one". Reason: `W-2`
  lets no function store one, and the mark would promise it.
- `[provisional]` `M-11`: what a call gives for the address of a local holds that
  reference where a pointer in it can point into the local, by the types. A
  pointer, a slice and a `str` always hold it. A `*byte` and a `[]byte`, under `?T`
  and as a tuple part too, may point into any place. An interface pointer may
  hold any argument. What is read out of the object behind the result is a
  local reference where its type can hold one. Reason: `return mk(&x).p;`
  handed out a frame that had ended, T1104. The letter for a struct would refuse
  the position that `here` gives in a function of a local object.
- `[provisional]` `M-11`: what the result points at is judged by the signature as it
  is written. So what is read out of `m.get(k)` of a `Map<K, V>` is no reference to
  `m`, while the result itself is one by `M-19` and is stored nowhere. A generic that takes a function whose result names its `T` is judged by the
  types of the call, since that function may put the argument in the `T`. So is
  one that takes a class with an `abstract fn` of such a result. A function of a
  class counts as well where it takes a pointer, a slice or a `str`, since a class
  below may give the body.
- `[provisional]` `M-11`: an address gets out where no type shows it. A struct or an array
  that holds `p as *u32` or `p as *byte` of a `p: *int` is one, and a result of the
  type `*u32` over a value of the statement another. The checked `as?` is a cast too,
  so no unsafe cast is needed: `fn g(b: *Base) -> R { if let d = b as? *D { return R {
  p: &d.n }; } return R { p: none }; }` with a field `n` that `D` alone declares, where
  the caller gives it a `*Base` that leads to a local `D`.
- `[provisional]` `M-11`: `as?` to a class below judges the result of a call again, by the
  fields of that class, so `if let low = made(&x) as? *Low { return low.p; }` is
  refused. A function that the class of a local object gives by a `concrete fn` is
  judged by that class too, where the program calls it through a pointer to a class
  above. Reason: these two places name the class below, T1106. To count every class
  below at every call would refuse what is read out of any object with a class below.
  So a body of the class above that hands on what a `concrete fn` gives stays open.
- `[provisional]` `M-11`: what a call gives is a local reference itself where an
  argument is one, so it may be passed on alone, as an argument without `keep` or
  as a receiver: `w.player().move()`, `let n = parse(b.text()); show(n);`. An
  element of a slice, the value of a `?T` and a part of a tuple that the call
  gives count as the result, so `for p in w.all() { hit(p); }` passes. The result
  is refused in a `return`, a store, a `keep` argument and inside a value that the
  program writes. A pointer, a slice, a text or a function read back from such a
  value is the result again. A struct, a tuple or an array read from it is one that
  the program wrote, since the check cannot tell the two apart. A pointer read out
  of the object behind the result, at any depth, may be a receiver:
  `w.player().stats.bump()`. Where its own type may hold the reference it is no
  other argument. Reason: `M-11` lets a local reference stand as an argument
  alone, and these are the commonest forms of a program with objects. A function
  that takes the result and stores a part of it, `stash(mk(&x))`, is refused by
  the facts of `M-14`, T1105.
- `[provisional]` `M-11`: the address of a value that `S-8` gives until the end of its
  statement, and of a part of one, is a local reference whose scope is the statement.
  Where it outlives the statement it is refused with "`mk(...)` ends with this
  statement". That is a `let`, a `=`, a `return`, a `yield` and a `keep` argument. The
  message of a `let` goes on with "bind it with `let` first". At the others such a
  name would end in the same function, so they advise nothing. A name of a `for` or
  an `if let` reads the value again, so the value takes no reference to a local by a
  store: `h.p = &x;` is refused. The blocks of a `for`, a `switch`, a `while` and an `if let` belong
  to their statement, so a name in one may hold it. Inside the statement it is
  passed on as a reference to a local is: `show(mk(x).me())`. Reason: the pointer
  outlives the value, and no check at run time covers a frame.
- `[provisional]` `M-11`: a call on such a value gives a reference to it where a
  pointer in the result can point into it, by the types of the call. A result that
  is a pointer, a slice or a `str` is judged so too, and `mk(x).title()` of a `str`
  field passes. Inside a generic a value of its `T` is no such pointer, unless the
  function takes one that makes a `T`. Reason: `M-19` gives the field read for a
  local that has a name, and this value has none. This costs a chain by
  value where the struct holds a pointer to a type of its own parts. Operators,
  `let c = a * b + d;`, and functions, `let q = query(cols).where("x").take(3);`, are
  refused there. A `let` for each step is the way out: `let t = a * b;`. A generic that makes a
  `T` of a place by a cast, `*(&p as *T)`, says so in its facts, so another generic
  that returns the `T` is refused, T1110.
- `[provisional]` `M-11`: a part whose type has no pointer holds nothing of the
  references beside it, so `sum(part(&w).items[0..2])` passes. Reason: an array of
  `int` leads nowhere.
- `[provisional]` `M-11`: a value that may refer to more than 16 locals and values of
  the statement is no argument: "`pick(...)` may hold references to more than 16
  locals, so it is no argument". Reason: a chain of `=` costs no list that grows
  with the function, and the message says that `pass it alone` would not help.
- `[provisional]` `M-11`: the refusal of a place or a receiver that holds a local
  names memory of `alloc` and its `delete`, T1580. Both stand "before `h`", since a
  `defer` below the holder would run before the `destruct` of the holder. A holder
  that is a parameter is a value and ends with the function. There the text has the
  `delete` too, and no place for it. A number and a parameter are "put in an object
  of `alloc`", which makes no single number. For a value written in the call the
  message says "let `read` take `&x` itself". A function of another module cannot
  change, and a function value names no function, so there it names `alloc`. Reason:
  "pass it alone" compiles for no holder, since a `*Holder` is no `*Count`.
- `[provisional]` `M-11`: a `return` that may refer to a local and to a value of the
  statement names the local. The refusal of a text names `text.copy`, but for the
  `copy` of a class below `Arena`. Reason: a `let` for the value would not help
  there, and heap text that such a `copy` gives would never be deleted.
- `[provisional]` `S-6`: `&` takes a field and an element of a value of the statement,
  and a slice takes an array in it. `&` before the whole literal or call stays refused
  with "unary `&` needs a place". Reason: `S-6` lists a field and an element and no
  call. `&l[0]` of a list would give a change of the element to a copy.
- `[provisional]` `M-11`: heap text of the functions that `M-10` lists,
  `fs.list` among them, is no local
  reference. The check knows them by name. Reason: `return text.copy(b.text());` of a local
  builder gives memory of its own.
- `[provisional]` `M-11`: the result of `Arena.copy`, and of a function of a class below
  that replaces it, is a local reference where the `Arena` is one, whatever the text is.
  So is that of `mem.slice` where the element type holds no pointer. Any other element
  still points where it did. The result then follows the elements of a part `xs[a..b]` of
  a local array, and otherwise the whole source. Elements that a parameter lends count as
  the source too. The check knows the two by name. Reason: they copy the source, so
  `return a.copy(b.text());` with an `Arena` of the caller and a local builder is their
  main use.
- `[provisional]` `M-12`: `mem.slice` into a local `Arena` takes a slice whose elements
  refer to that same `Arena`, such as names that `Arena.copy` gave. Reason: the copy ends
  with what its elements refer to, and the result follows both.
- `[provisional]` `M-14`: in a `concrete fn` that replaces `Arena.copy`, the text
  parameter counts as a reference to a local of the body, so the function returns it
  neither as it came nor through a call. Reason: a caller with a `*mem.Arena` cannot see
  which body runs. Refusing every `concrete fn copy` would take more from `C-7`.
- `[provisional]` `M-11`: `alloc T { p: &x }` gives a pointer that holds the
  reference, and `T(args)` and `alloc T(args)` give none, since `construct`
  cannot store what it does not keep. Reason: the literal shows the store.
- `[provisional]` `M-11`: an operator hook that a program reaches through its
  operator, and a call the compiler writes, take a value that holds a local
  reference. Reason: the program wrote no argument there that it could pass
  alone, and the letter would refuse `a == b` on structs that hold a slice.
  The hook reads a field of its operand, which `M-14` does not derive. By the facts of
  `M-14` it is refused where the hook surely stores that field: `w == v` with
  `v.p = &x`, whose `eq(self, b: V)` does `seen = b.p;`.
- `[provisional]` `M-11`: an element that a loop hook gives by value holds what the
  value looped over holds, by the types, and `&e` over a hook has the origin of the
  collection. Where `next` writes a type parameter of the iterator as its result, the
  element is not the reference that the iterator holds. It holds what the place
  behind it holds, so `for x in m.values() { g.all.push(x); }` passes for a local `m`.
  That holds for a struct as the iterator, looped over itself. It stays the reference
  where the iterator holds a `T` behind no pointer and where a function makes the `T`.
  It does as well where the local has a `concrete fn` that gives a pointer or stands
  below a generic class. The same holds where the type of the element may point into the
  collection, as an `*int` may into a `List<*int>` and a `[]byte` into a `Map`. In both
  cases `for (k, x) in m` over the local map itself passes. So `for i in *mk(&x) { return i.p; }` is refused, and a local list that
  holds no local reference gives free elements. Reason: `next` reads the value as an
  index does, and refusing more would refuse every loop that hands on the pointers of
  a local list. An `iter` that binds the `T` of its iterator to another type than a
  parameter of the collection may give the address of a place in it, as an iterator
  without a `T` may. The element is a reference to the collection there, where its type
  points at a part of it. Reason: `iter` is a call that got the address, and a walk over
  a `List` or a `Map` gives what the program put in. An address gets out where `next`
  gives a place of the iterator itself: `for p in it { seen = p; }` of a local `it`
  whose `next` returns `&self.n`. A collection that also stores a pointer of the type of
  the element is left out, since the walk may give that one. So a pool of inline nodes
  with a `first: ?*Node`, whose `iter` gives `&self.nodes[i]`, is open.
- `[provisional]` `M-11`: `fail` with a text takes the text of a local, as in
  `fail b.text();`. `fail` with an error object checks the object as a `return` does.
  Reason: the error that `fail` makes of a text owns a copy of the bytes, made before
  any teardown runs.
- `[provisional]` `M-11`: a value of a type parameter goes to a function with a
  local reference in it. Reason: the body knows no part of it that it could
  pass alone. The function that is called stores a value of that type only
  where it marks it `keep`.
- `[provisional]` `M-11`: a pointer that may lead to several places counts as
  leading to all of them. A store through it needs each of them to end with
  the reference or before it. A local that a `defer` or a function literal
  names holds what every `=` of the function gives it. Reason: the check
  proves no order between them.
- `[provisional]` `C-7`: a `construct` with `keep self` runs on an object of
  `alloc` alone: "`D.construct` keeps `self`, so `alloc` makes the object". A
  `destruct` takes no `keep self`: "`destruct` keeps no `self`, since the
  object ends with it". Reason: the object in place is a local, and the rule
  gives no text.
- `[provisional]` `M-12`: a read of an `own` field of a local object, of an inline part
  of one or of the error of a `catch` gives a reference to that object. An `=` that
  gives the same field another value takes the value out: what a read before it gave is
  no reference from there to the end of its block. A store passes as well where such an
  `=` follows it in its block and nothing between them leaves the block. The check
  follows a local, the fields after its name and the elements of an `own` slice at a
  constant index or at a name that keeps its value, so a move goes by the name of the
  local and not through a pointer to it. Where an `own` field gave a local a pointer,
  the name of that local does it as well: `if let n = h.next { let t = n.s; n.s = "";
  return t; }`. Reason: the teardown deletes what the field holds, and `M-19` offers the
  field read for a pointer that the object does not own. `all.push(g.hero);` of a local
  `g` that owns `hero` is refused with it, by the letter of `M-19` on `keep`. A struct,
  an array or an object that holds such a part goes to no function either, `c.target =
  g.hero; c.update();` included. A program that shares the part makes the object by `let
  g = alloc Game { };` with `defer delete(g);`. T1400 added the forms of the next two
  lines.
- `[provisional]` `M-12`: two more reads give a reference to the object that deletes the
  value. One is an `own` field behind another, `h.next.s`. The other is an element of an
  `own` slice or collection, `h.xs[0]` and the `x` of `for x in h.items`. Each is
  refused in a `return` and a `yield`, and in a store to a module variable, to a name of
  a block around the object, behind a parameter or into a list of a parameter. In every
  other place it passes, `g.all.push(x)` and `g.stage().add(x)` included. It is free
  after an `=` to a place of the same name, on any path, and after a call that gets a
  way to the object. For the `x` of `for i, x in r.xs` an `=` to any element, `r.xs[i] =
  none`, is one to that place. A store passes as well where a statement that may run
  after it, up to the end of the block of the object, holds an `=` to an `own` place or
  a call that gets a way to the object: `for x in g.items { out.push(x); }
  g.items.clear();`. A `return` looks at what stands before it alone, and a `defer` does
  not count for it: `defer g.items.clear(); for x in g.items { return x; }` stays
  refused, as `defer g.player = none; return g.player;` is. An object whose
  `destruct` may empty the place is left out. A value lent to a place outside, `current
  = x; show(); current = none;`, stays refused, as the read of a field is. Reason: each
  is a pointer to an object of `alloc`, which programs share beside its owner, and a
  correct program that is refused is worse than an open form.
- `[provisional]` `M-12`: `return t;` is refused where a statement before it in the same
  block gave `t` to an `own` place of a local object, by `=` or by a literal: "`h` owns
  `t` from line 4 and ends at line 6, make `h` with `alloc`". Between the two stands no
  call, no `=` to an `own` place, no store through a pointer and nothing that leaves the
  block. An object whose class has a `destruct`, or that a function literal or another
  local leads to, is left out, and so is a value that may be `none`. Reason: in such a
  block no other path and no other name has to be known.
- `[provisional]` `M-12`: these stay open, and each hands out what a local object
  deletes. `g.items.push(e); return e;` of an own list is the commonest. After `g.player
  = e;` the check looks at a plain `return e;` alone, so `out.push(e);`, `return e.s;`
  and `return (e, 1);` are open, and so is `return id(x);` of an element `x`. So are
  `h.set(t); return t;`, a swap, and a value given in another block or before a call. So
  are another name, `let u = t; h.s = t; return u;`, and a part read before, `let n =
  e.next; g.player = e; return n;`. An element of an own list that the `iter` of the
  program walks is one, and so is one that went through another list, `for x in g.items
  { g.all.push(x); }` and then `for y in g.all { out.push(y); }`. An element or a given
  value stored behind a pointer of a local is one too, and so is one in an object of
  `alloc` that is returned. The last is a store before a call that only seems to reach
  the object. The check takes any pointer or text in a local declared after the store
  for a way to it, as in `for x in g.items { o.push(x); } let s = "done";
  io.println(s);`. A call that reaches the object without emptying it counts as well,
  `return g.items.len();`. Reason: a function or a list between hides the owner.
- `[provisional]` `M-11`: two results of a call stay open past `as?`: a text of
  a local, `if let l = text_of(b.text()) as? *L { return l.t; }` of a `Builder` `b`, and a
  part of a tuple, `let (b, i) = pair(&x);` with `b as? *L`. Reason: the class of the
  result shows no text, and the name of the part has no call.
- `[provisional]` `M-7`: one name at two `own` fields of one literal is refused,
  "`player` owns `e`, so `boss` cannot own it". The second of `g.player = e; g.boss =
  e;` is refused in the block of a local `g`, where the rule of `return t;` finds the
  first. A later `=` to an `own` place, and a later call that gets a way to `g`, by its
  name or by a `p` of `let p = &g;`, end that check. A value that may be `none` and an
  object whose class has a `destruct` are left out in both. Reason: the teardown deletes
  the object twice, and a program may still empty one of the two fields.
- `[provisional]` `M-12`: a place that a pointer reaches lies outside the
  scope of every local, the memory of `alloc` in the same function included.
  Reason: the check cannot follow where that memory ends.
- `[provisional]` `M-12`: a pointer read from a local may lead outside every
  local where the program gives the address of that local or of a part of it:
  by `&`, a slice, the `self` of a call, the operand of a hook or `for x in
  &e`. The calls that no name in the source shows count as well: `to_text` of a
  format value, and the hook of a part that the default `==` or `hash` calls.
  So may one read from an object whose `construct` runs. A store of a
  local reference through that pointer is refused in the whole function.
  Reason: the function that has the address may put any pointer into the local,
  at the call or later, and its body is not read. One refusal is false: `for e
  in &t { (*e).q = &x; }` over an array of pointers to locals that outlive the
  store. `for e in t { e.q = &x; }` and `t[i].q = &x;` pass.
- `[provisional]` `M-12`: a reference to a later local of one block is refused
  only where the check sees the end of the block read it, T841. The reader is a
  `destruct` of the module that reads through the place, or a `defer` before the
  later local that does. The `defer` may give the place to a function of the module
  whose body surely reads through that parameter. Any statement
  that may run later and may give the place another value lets the store pass. A
  `return`, a `fail` or a `try` before the first such statement of the block is
  the exception, unless its condition asks for the place alone. Reason: a correct
  program that is refused costs more than a hole. These stay open:
  - A read under an `if` that asks for something else than the place, or after a
    way out under one, `if !self.owned { return; }`. The same holds for a
    `switch`, the body of a loop, a handler and the right side of `&&`, `||` and
    `??`. Only a comparison of the place with `none`, `if let` and `let` with
    `else` are followed. A guard on the length, `self.xs.len > 5`, is not.
  - A way out under a condition on the place that is taken all the same,
    `if h.xs.len == 2 { return; }`.
  - A `break` that leaves a loop before the `=` that gives the place another value.
  - A `defer` that gives the place to a function that hands it on or reads it
    under another condition. The same holds where the check does not have the body:
    a function of another module, a function value and a call through a table. The
    table is known where the place holds the address of a local of that class.
  - A `destruct` of another module, whose body the check does not have.
  - A `destruct` that gives `self` or the place to a function that reads it.
  - A chain, `h.p = &s; s.m = &c;`, where `s` stands before `h` or nothing reads
    through `h.p`.
  - A `defer` that reads the place through a pointer to the local,
    `let q = &h; defer show(q.m);`. `defer show(&h);` and `defer h.close();` are
    refused by `M-11` once `h` holds the reference, as any call is.
  - A local whose address another local or a function literal has, and a store
    through a pointer, `let q = &h; q.m = &c;`.
  - A reference that a call gives, a struct or a tuple that holds one, and an
    element at an index that is not constant.
  - A store that a later statement on another path replaces, such as
    `h.m = &c; if done { h.m = none; }`.
- `[provisional]` `M-12`: a `return` in a function literal is refused for a
  reference to a local of the function around it, as for one of its own. The
  rule speaks of the function of the local, which the literal does not leave.
  Reason: the literal returns to the function that calls it, which may hand the
  value on to any place, as `return pick(fn() -> *int { return &x; });` does.
  It refuses the harmless `return *f();` too, where `f` is such a literal and
  the function around it reads `x` alone.
- `[provisional]` `M-14`: a value derived from a parameter without `keep` may
  stand in a part of a local, which then counts as derived. A pointer read
  from a field of a struct parameter is not derived. Reason: the local ends
  with the call, and the rule derives through the parts it names alone. One
  way out stays open. `fn f(p: *int) { g(Pair { a: p, b: p }); }`, where `g`
  stores its `p.a`, lets `f(&x)` leak, since `M-11` refuses a reference to a
  local inside an argument and not a lent parameter there. `let g = same(p);`
  and a store of `g` is the other way out, since the rule derives nothing
  through a call.
- `[provisional]` `M-14`: antic finds two facts of each body, and the library file
  carries them. One says where in the result an argument lies, or a part of it, and the
  other which part of an argument the body stores, and in which parameter or in a
  module variable. A call is refused where a value of a call surely holds a local
  reference and the facts surely store it past the local, as `stash(hold(&x));` does.
  The message names the store: "`stash` stores `h.p`, which is `&x`, and `x` ends at
  line 12, put `x` in an object of `alloc`". An operator hook counts as any function.
  The signature stays the contract: `keep` is still what a function writes to store an
  argument itself, and these facts only find a program that is wrong for certain. So a
  fact names the fields, and `note(w.spawn("a"));` passes where `note` stores `a.name`
  alone.
- `[provisional]` `M-14`: a fact is what every run of the body does. A store counts as a
  plain statement of the body, outside a branch, a loop, a `defer` and a handler, with
  no way out before it. Every `return` that gives a value must show the same part. After
  a store, and after a value is made, everything takes it back but a short list. The
  list is: a read, a literal, an `alloc`, an operator on numbers, texts and pointers,
  and an `=` to a place whose type can hold no pointer, by the next entry. A text of
  `anti.io` made of plain values is on it, and so is a call of a function of the module
  that holds nothing else. A `destruct` of a local and a `defer` of anything else stand
  after every store. A name with an `=` gives no fact. Reason: a list of what takes a
  store back is never complete, and a correct program that is refused is worse than an
  open form that stands here. The list grows for no single program.
- `[provisional]` `M-14`: a loop over an iterator counts, T1105. A third fact says what
  each element holds. The `next` of a struct or a class has it where every `return` but
  a `none` shows the same part of the iterator, and where no run writes more than numbers
  in the iterator and in its own locals. A store in the loop then leaks where it is the
  one event of the whole loop. So each turn does the same store or none, and nothing after
  the last one takes it back. The iterator has to be the value of a call or a literal,
  since the program names no other holder of it. The `next` uses `self` as the object of a
  field that it reads or writes and for nothing else. Otherwise an element may hold the
  address of the iterator, and the body may put another reference in it for the next
  turn. The reference has to
  lie in that value with no pointer between, since a body may change what a pointer leads
  to. A loop that may run no turn is no way out, as a condition is none. Such a loop gives
  no fact of the function around it. Reason: a later turn may take the store of an earlier
  one back, so a store counts where every turn is the same.
- `[provisional]` `M-14`: answer 4 of "Answers of 2026-12-26, second set" holds for an
  `=` and a compound `=` to a name, a field and an element. Behind a pointer or a slice
  it holds for a field of a struct or a class alone. So `*p = 0;` and `xs[i] = 0;` of a
  slice take a store back, for every type. The place may be a part of a union that the
  function does not see. Five other writes take a store back as well. One is a part of a
  union that holds a pointer. One is a write of a `u8`, an `i8`, a `bool` or an enum of
  one of them, or of a value that holds one, since a load or store of these carries no
  type fact and may meet any memory. A field of a class is left out of it, as no view
  shows a class, so `room.open = true;` takes nothing back. One is an object that the
  module views as another type, also where the place starts at its name. One is a place
  in a struct behind a pointer to a type of such a view, to the type of a union part
  that the module reads, or to the plain data that a function of another module or a
  function value gives. The last is a place whose old value has a `destruct` to run. A
  name whose address the program never takes lies over nothing. A function of another
  module that gets such a pointer beside the two parameters of a store gives no fact of
  it. What the place and the value run, as a hook or a call, counts as before. Reason: a
  write through a pointer does not show another name of the object, and by the rules of
  a view two pointers of other types than bytes never meet. One kind of correct program
  is still refused. A second module leaves the address of a struct in a union in a field
  or a variable, or gives it to a function that the program hands it, and the write to a
  field of that struct takes the part back. A condition in the two functions needs no
  rule, since the `=` that undoes the store is one to a pointer. A number may also tell
  code outside the two functions to take the store back, as `w.on = true;` for the
  `destruct` of an object of the caller. That is no correct program. `x` has ended
  before the flag is read, so the pointer dangles in between.
- `[provisional]` `M-14`: a call through a table gives a fact where the object stands in a
  place of its own type. It also does where the class or the function is private and no
  class of the module replaces it. A function of more than 64 facts has none.
- `[provisional]` `M-14`: open are the forms that these rules leave out. First a list,
  `l.push(h.p);`, whether it is a parameter or in a field of `self`, a holder that lies
  in a list, `stash(l[0])`, and a function literal that stores. Then the element of a
  loop in every form but the one above. That is a walk of a slice, an array or a
  collection of the library, an iterator in a place, `let it = once(&x); for h in it`, or
  behind a pointer, and one that leads to the holder, as `repeat(2, hold(&x))` does. It is
  a `next` that changes a pointer, calls a function that does or gives a place of the
  iterator, and one that shows the reference in some elements alone. It is a `next` that
  uses `self` in another way than for a field, as `Entry { it: self, p: self.p }`,
  `&self.p`, a slice of an array in it and a call on a part of it do. It is an iterator
  that a function of another module makes of a struct, `repeat(2, held(&x))`, since that
  function may change what the struct leads to. It is a loop inside
  another one, with two stores or with another statement that may change a pointer. It is
  also a parameter without `keep` in the elements. Then a call after the store that
  antic does not know as harmless. Then a store under a condition, a value of a handler
  or of `as?`, a call through an interface or a function value, an `extern fn`, a public
  method called through a pointer, and a function that calls itself. Then a neighbour,
  `last = a.next;`, and a value behind more than four reads.
- `[provisional]` `M-14`: a parameter without `keep` in a part of an argument is refused
  by the same facts, T1101. So the forms above are open for it as well. More are open.
  First a part that a later `=` puts into the holder, as `h.at = p;`, and a holder of
  `alloc` that the function deletes. Then a store with another statement before or after
  it that may change a pointer, in either function. Then a copy of the whole holder,
  `s.h = *h;`, and a struct inside it that the callee hands on, `store(s, &o.h)`. Then
  an object that the holder itself leads to, `h.s.at = h.at;`, an address inside the
  parameter, `&p.q`, and a parameter stored in its own object.
  Reason: a correct program that is refused is worse than an open form that stands here.
- `[provisional]` `M-16`: the facts are the one part of the interface that depends on a
  body. `anti build` compiles an importer again where a body changes at all, by 15 of
  "Decisions of 2026-10-11", so a body that starts to store reaches each importer.
  `anti doc` and a C header show nothing of them. Reason: the check runs over the source
  of a caller, and an importer has no source of the callee.
- `[provisional]` `M-14`: the refusal of a store reads "`p` is not marked `keep`
  and cannot be stored". Reason: the rule gives the text for a `keep` parameter
  alone.
- `[provisional]` `E-7`: an argument at a `keep` parameter that is the error a
  `catch` binds is refused as a store of it is: "`e` outlives its `catch`".
  Reason: the rule refuses the store and gives no text.
- `[provisional]` `E-7`: `fail` hands on the error by its name alone. `fail e as
  *Error;` and `fail x;` of an `if let x = e as? *T` are refused with "`e`
  outlives its `catch`", and `delete` of either with "the handler deletes `e`
  itself". Reason: the rule names `fail e;`, and the handler deletes the object
  at every other exit.
- `[provisional]` `W-1`, `S-14`: inside an `f"..."` a name keeps the type that a
  test around the literal gave it, as `if p != none { io.println(f"{*p}"); }`
  needs. Reason: the literal reads the variable where its frame stands, and the
  use inside the literal stands under the same test. A test narrows no name that
  a closure assigns or whose address the function takes, by the line on `S-14`
  above. So nothing changes the name between the test and a write.
- `[provisional]` `W-1`, `F-2`: a parameter of type `Format` takes no default.
  Reason: `F-2` asks for a constant expression, and a `Format` reads its frame.
- `[provisional]` `W-6`: an enum value that has no name, as a cast makes one,
  writes its number. Of two names of one value the first is written.
  Reason: the rule names the value by its name alone.
- `[provisional]` `W-7`: `0` beside an alignment, and `0` without a width, stay
  refused. Reason: the rule keeps the form of v1, which refuses both.
- `[provisional]` `LIB-6`: the four functions that print collect up to 256 bytes
  of their text in their frame. A line that fits reaches the system in one
  call. A longer one takes a call for each 256 bytes. `io.out()` writes at each
  call. Reason: the rules allow no allocation and state no buffer.
- `[provisional]` `LIB-6`: `read_line` takes a `\n` or a `\r\n` off the end of
  the line and gives the bytes as they are, with no check that they are UTF-8.
  Reason: the rule gives a `str` and names no failure but that of the system.
- `[provisional]` `E-3`, `S-13`: the `e` of `if let v = e { }` is the value of a
  `let`, so a failing call stands there, as in `if let v = try next() { }`. The
  form is a `let` and an `if`, `e` runs once before the block, and the handler has
  no other part of a condition around it. The value of a `switch`, the bounds and
  the sequence of a `for`, `yield v;` and `fail e;` are none of the four places. A
  bare failing call there has the message of `E-3`, since `E-2` alone would name a
  form that is refused next.
- `[provisional]` `LIB-26`: a window under `anti test` runs one frame of 1/60 of a
  second with every key up. `recorded` gives the calls of the last frame, also
  after the window closed, and keeps the first 65536 of them. `count` counts all.
  Reason: a loop over `frames` has to end, the recorder of v1 ran one frame, and
  a frame allocates nothing by `LIB-25`.
- `[provisional]` `LIB-26`: the `size` of a `graphics.Call` is a `Vec2`: the width
  and height of a box, the radii of a round shape, the way from the start of a line
  to its end and the height of a text in `y`. `at` and `size` hold the frame of
  reference of the canvas. Reason: the rule names the fields and no type, and one
  number loses the height of a rectangle.
- `[provisional]` `LIB-17`: a flag that a program gave `SetConfigFlags` of
  `anti.raylib` before the window opens stays, and a window asked to be hidden stays
  hidden. Reason: raylib keeps those flags itself, and the suite opens no window on
  the screen.
- `[provisional]` `LIB-19`: the hidden window of a query belongs to the program. The
  next `start` opens it, also that of another `Window`, and fails with the name of
  the field where the flags differ. Reason: raylib holds one window and keeps the
  flags of the one before.
- `[provisional]` `LIB-24`, `LIB-2`: a texture and a font load on the main thread
  while a window is open, and fail otherwise. After that window closed a canvas takes
  them for stale, and `unload` still ends them. Reason: the graphics memory of
  a window ends with it, and `defer t.unload();` runs after the loop closed it.
- `[provisional]` `LIB-21`: `c.bounds` stays the visible `Rect` of the frame, in the
  units of the square of the window, after `move`, `turn` or `scale`. `c.pixel` is in
  the units of the canvas. Reason: a turned canvas sees no box of its own axes, and
  the rule names one `Rect`.
- `[provisional]` `LIB-22`: the next line of a text stands `size` below the one before,
  with no space between them. Reason: the rule names one size, and the two units that
  raylib adds are twice the height of the square.
- `[provisional]` `M-5`: in a release build a negative `n` of `alloc [n]T`,
  and an `n` whose size passes 64 bits in either mode, end the program with
  the message of memory that runs out, for 9223372036854775807 bytes.
  Reason: a release build has no checks, and no such size can be given.
- `[provisional]` `M-5`: a function value and a class value name `?fn` and
  `?*T` in the refusal of a `T` without a default. A type parameter reads
  "`T` has no default, constrain it with `Default`". Reason: `?T` of a class
  value is refused by `M-2`, and the constraint is what the program lacks.
- `[provisional]` `M-6`: `delete` of a value of another type reads "`delete`
  takes a pointer, a slice or a `str`, found `int`". Reason: the rule names
  the types and gives no message.
- `[provisional]` `M-8`: `""` of every module is one byte of the runtime, and
  `delete` of a `str` frees nothing for it. Reason: by `T-15` it is the default
  of a `str`, so an `own` field and the elements of `alloc [n]str` start with
  it, and `M-10` would make their teardown a bad free.
- `[provisional]` `M-12`, `M-14`: a value given to an `own` field, by `=` or in
  a literal, is checked as an argument at a `keep` parameter. A reference to a
  local is refused there though the object ends in the same block. So is a
  parameter without `keep` in a literal, which `M-14` lets a function return.
  Reason: the object deletes the value, which a local and a lent object do not
  survive.
  Two forms pass and end in a bad free: `let at = &h.item; *at = &x;`, a store
  through a local by `M-12`, and `h.cause = same(e);`, a lent value that comes
  through a call, which `M-14` does not derive. `h.cause = e.cause;` compiles as well
  and leaves two owners of one error, unless the program clears `e.cause`. The same
  values pass in a literal of a class without a `construct`.
- `[provisional]` `M-8`: a class that inherits `List`, `Map` or `Set`, an
  array of them and a `?str` take no `own`. Reason: the rule names the types,
  and these are none of them.
- `[provisional]` `M-7`: the `own` fields of a class go in reverse order of
  declaration. Reason: the rule gives an order for the inline class fields
  alone, and this is the order the compiler had.
- `[provisional]` `M-7`: a call in the `destruct` of a base reaches the
  functions of that base, on `self`, through a pointer and through an
  interface pointer that the `destruct` makes. `as?` and `type_name()` see the
  base there as well. An interface pointer made before the teardown carries the
  table of the class below, by `C-15`, and still reaches its functions. Reason:
  the fields of the class below are gone, and a function of that class would
  read deleted memory. It costs one store for each base with a `destruct`.
- `[provisional]` `M-7`: an abstract function that the `destruct` of its own
  class reaches ends the program with "abstract function called:
  `Shape.area` has no body", in every mode. Reason: the function has no body,
  and a call of address zero is no sure stop in release mode.
- `[provisional]` `M-8`: an `own` map deletes the value of an entry and then
  its key, the last entry first. Reason: the rule gives no order, and a slice
  goes last to first.
- `[provisional]` `LIB-14`: `lang.room_for<T>(n)` gives the collections room
  for values that may have no default. It allocates as many `?T` as cover
  them. Reason: `alloc [n]T` asks for a default, and a list of `*Enemy`
  writes each element before it reads it.
- `[provisional]` `W-5`, `C-15`: `*C` converts to `*Text` where the class or a base
  names `Text` after `implements`, as for every interface. A class that does not
  name it meets `Text` in `{}` alone. Reason: `C-14` names one way to implement an
  interface. A `Text` of `Object` would add a slot and a table to every class.
- `[provisional]` `W-5`: a `*S` of a struct that implements `Text` stands in `{}`, as
  `G-4` lets a pointer meet the interfaces of its type. A `*Text` does not, since the
  list of `W-5` has no interface pointer. Its text comes from `t.to_text(out)`.
- `[provisional]` `W-5`, `LIB-14`: `List`, `Map` and `Set` keep a `to_text` of their
  own, which writes `[1, 2]` and `{"a": 1}` into the sink. An element that is a
  class writes its own text and no other element does. A `List` of a struct that
  implements `Text` writes `[{"x": 1}]`, and one of enums the numbers, `[1]`. Reason: `C-19` lets a
  class replace the function, and `LIB-14` does not say that it goes.
- `[provisional]` `E-1`, `E-8`: `fail "text"` and `fail f"..."` call two private
  functions of `anti.lang.Error`, `of_copy` and `of_format`. The second hands over the
  text that the literal wrote, without a second copy. Reason: the message is a heap copy
  either way, and the compiler finds both by their names in the library file.
- `[provisional]` `E-8`: a cause gives its code and its message to the text of the error
  above it, and no frames. Reason: "then the frames" stands once, after the causes.
- `[provisional]` `C-6`, `C-19`: `[]Shape` of an abstract class and `[]Object` are
  refused wherever a program writes the type: "`[]Shape` holds no complete values,
  use `[]*Shape`". Reason: no program makes an element of one, and a class below
  the abstract one may be larger, so a walk would read other memory.
- `[provisional]` `C-19`: a copy of a generic class is named with the paths of its
  arguments, as `anti.collection.List<app.Spot>`, and `json.write` writes that name in
  `$type`. The rule shows a class without arguments alone. Reason: the symbols of the copy
  carry that name already, and `List` of the `Spot` of two modules stays apart.
- `[provisional]` `C-19`: the trap of an object without a table prints that name as well,
  `table not set: the object is no app.Shape`. The example in `docs/decisions.md` shows the
  bare name. Reason: the program then holds one text per class, which the trap reads.
- `[provisional]` `LIB-7`: `lower` and `upper` change the letters of ASCII alone, and
  `trim` cuts the space and the characters from tab to carriage return. Reason: the
  rule names no table of Unicode, and none ships.
- `[provisional]` `LIB-7`: `split` with an empty `sep` gives the whole text as its one
  part, and `find` of an empty part gives 0. Reason: neither function may fail, and
  every text starts with the empty one.
- `[provisional]` `LIB-7`: `parse_float` reads decimal digits with a sign, a point and an
  exponent, each of which may be absent, and refuses `nan` and `inf`. A number too small
  for an `f64` gives zero. Reason: the two are no number, and zero is the nearest `f64`.
- `[provisional]` `LIB-5`, `LIB-7`: `anti.text` has one public name that the table lacks,
  `Chars`, the iterator that `chars` gives. Reason: a program that keeps the walk in a
  field needs the name of its type.
- `[provisional]` `T-4`: a bound of `s[lo..hi]` may stand inside a character, and nothing
  checks it. Reason: the rule counts bytes, `==` and `<` compare bytes, and a check would
  read the text at every cut.
- `[provisional]` `S-10`, `T-5`: the `.len` of a fixed array is a constant for an array that
  stands in memory: a variable, a field, what a pointer leads to and an element at a
  constant index. The array a call gives is no constant there. Reason: the call would never
  run.
- `[provisional]` `LIB-13`: a text that `Arena.copy` gives carries a NUL after it, and a
  block of an `Arena` holds 4096 bytes or one larger request. Reason: `T-4` gives the
  texts of the readers of the library a NUL, and an `Arena` of a few texts stays small.
- `[provisional]` `R-1`: only a missing parenthesis has the words of the rule, "the
  pattern misses a closing parenthesis at byte 4". Any other malformed pattern gives
  `malformed pattern:`, the text of PCRE2 and `at byte N`. Reason: the rule quotes
  one message, and PCRE2 has a text for each error.
- `[provisional]` `LIB-31`: `audio.recorded()` holds the plays of sounds of the test
  that runs, up to 65536, with the volume, pitch and pan as raylib takes them. Music
  leaves no record. Reason: the rule gives a play a sound, and the tests of a
  module share one process.
- `[provisional]` `LIB-30`, `LIB-31`: a silent sound and silent music never play, so
  `playing()` is false. `load` and `music` read the file all the same and fail where it
  does not load. Reason: a loop that waits for an end that never comes hangs, and a
  file that is missing is no lack of a device.
- `[provisional]` `LIB-29`: music begins again at its end until `stop()`. A WAV of
  other than 16, 24 or 32 bits fails in `audio.music`. Reason: that is the default of
  raylib, which plays the wrong samples for the others.
- `[provisional]` `LIB-28`: a tone is the bare sine wave at full height, with no fade
  at its ends. It lasts ten minutes at most, and one of no length is silent. Reason:
  the rule names a sine wave, and raylib counts the bytes of a sound in 32 bits.
- `[provisional]` `LIB-30`: the end of the program closes the device after the last
  sound, unless the program opened it through `anti.raylib`. Reason: `LIB-3` closes
  what the library opened.
- `[provisional]` `LIB-28`, `LIB-29`: a volume, a pitch or a pan that is no finite
  number changes nothing, and a tone whose `hz` is none is silent. A volume is 100.0 at
  most, in both directions. Reason: raylib mixes what it is given, and one such
  value silences every other sound.
- `[provisional]` The identifier of raylib in a notice is `Zlib AND MIT`, and its text
  names the libraries inside raylib whose notice travels with a binary. This replaces
  the `Zlib` of the entry on `notice_component_license` in `docs/decisions.md`. Reason:
  a program that links raylib links their code, and the MIT licence asks for the notice
  in every copy.
- `[provisional]` `M-3`: the `T { }` of an element of an array literal or a
  repeat may name fields, `[Enemy { hp: 3 }; 8]`, and must name a field without
  a default. Reason: `S-8` and `C-9` write a class literal so, and an element is
  one of its four places.
- `[provisional]` `S-10`: a constant expression holds the `.len` of a fixed
  array as well, of a local, a parameter or a field as of a `const`. Reason:
  `T-5` says that `a.len` is a constant, and the list of `S-10` leaves it out.
- `[provisional]` `P-10`: an exported signature and an exported field take a
  `?T` as well, as `struct anti_opt_<T>`. Reason: `T-12` gives `?T` that form in
  the header, and it is the specific rule where the list of `P-10` leaves the
  type out.
- `[provisional]` `B-6`: a release program carries no debug information. The
  names of its functions stay on macOS and Linux. A program for Windows keeps
  none, and `<program>-symbols.zip` holds them. Reason: a stack trace of a
  release program reads the names, and the zip adds the file and the line.
- `[provisional]` `LIB-11`: `now()` and `wall()` give an `int` of nanoseconds, and
  `Duration.between(a, b)` is the time from the reading `a` to the reading `b`. The one
  field of a `Duration` is `count`. Reason: the rule gives neither type nor order, v1 has
  the `int`, and a field and a function of one struct share no name.
- `[provisional]` `LIB-12`: `between` with a `high` below `low` gives `low`, and `below(0)`
  gives 0. Reason: neither may fail, and v1 gives the same.
- `[provisional]` `LIB-10`: `program_dir()` gives heap text, as the three user directories
  do, and `""` where the system names no file. `args()` and `env(name)` give views that no
  program deletes. Reason: the rule names no owner. The arguments and the environment
  stay for the whole run, and the four directories then follow one rule.
- `[provisional]` `LIB-10`: `os.SystemError(code, subject)` writes the text of the system
  after `subject` and a colon, and the error owns the message. `SystemError.from_errno`
  stays as its one other function, with `subject` as an optional argument. Reason: `LIB-8`
  wants the path in the message, and an `extern fn` cannot name `errno`, a macro of C.
- `[provisional]` `LIB-8`: every `flush` after a failed write reports the first one again.
  Reason: the file lacks those bytes for good, and a second `flush` that succeeds would say
  otherwise.
- `[provisional]` `LIB-8`: the message of a failed `rename` names both paths, as in "a.txt
  to b.txt: No such file or directory". Reason: the system does not say which of the two
  it refused.
- `[provisional]` `LIB-8`: `read_file` reads to the end and does not ask for the size, so
  its block holds up to twice the bytes it gives. Reason: a file may grow under the read,
  and a pipe or a device has no size.
- `[provisional]` `TOOL-2`: an input that changes while a build reads it ends the build with
  1 and "`src/part.anti` changed while the build read it, build again". An edit that is
  undone during the compile counts as a change. `anti run`, `anti test` and `anti check` do
  the same. Reason: an output of one text under the key of another stays wrong in every
  later build, and a second try could meet the next edit.
- `[provisional]` `LIB-10`: `env` gives `none` for an empty name and for one with a `=` or
  a NUL. Reason: the C library ends the name there and answers for another variable.
- `[provisional]` `M-18`: every other call the compiler writes stands for something the
  source shows, for a check or for the start. The report of step N7 of 2026-12-23 holds
  the table of the runtime functions, row by row.
  An operator on two texts and `hash` call the runtime for the loop over the bytes. A
  struct with a text field and a `Regex` do so as well. A `switch` on a text calls
  `anti_rt_same_bytes` once for each text it compares. `alloc` calls `malloc` or
  `anti_rt_alloc_aligned`, and
  `anti_rt_out_of_memory` ends the program where the memory runs out, by `M-5`. `delete`
  calls `free`, and so does the failure of a `construct` for the memory of its `alloc`.
  `delete` of a `str` calls `anti_rt_delete_text`, which frees every text but `""`.
  The `T { }` or `T()` that makes a class calls the function that sets its defaults.
  The functions of `Format` that write a text, a number, a `bool` or a `char` belong to
  place 6, since those types meet `Text` built in. `anti_rt_backtrace_on` and
  `StackTrace.capture` at each `fail` belong to place 7, the `Error` with its frames of
  `E-9`.
  `anti_rt_lock_place` is part of the check of `K-11` in dev mode. `anti_rt_table_unset`
  is a check beside those of `B-1`. It stands before a dispatch and an `as?` in dev mode,
  and before the teardown of a class value in release mode as well, as v1 decided. It is
  called only to end the program. `anti_rt_init` is the start of a shared library, as
  the start of a program before `main` is. Reason: the reader sees the operator, the
  `alloc` or the `fail` that does the work.
- `[provisional]` `B-7`: a program of the memory checks links eight files of `src/rt/` a
  second time, compiled with the checks, before the glue of `anti.regex` and
  the runtime library. These are `object.c`, `json_write.c`, `json.c`, `json_read.c`,
  `hash.c`, `text.c`, `utf.c` and `patterns.c`. All but the first stand in a library of their own, which the linker opens
  for a program that needs them. Every other program links the bytes it linked before.
  Reason: these files read the objects and the text they are handed in loops of their
  own, and the last hands them to PCRE2, which carries no check. A check in the runtime
  library would cost every program a call.
- `[provisional]` `B-7`, `M-10`: under the memory checks each `free` of the program first
  asks AddressSanitizer whose address it gets. An address outside the heap, as that of a
  literal or a module variable, is reported as a bad free with the frames of the
  `delete`, and the program ends with status 1. An empty part of a literal is such an
  address too. `""` itself owns no memory, and its `delete` stays silent. Reason: `free`
  of AddressSanitizer writes before the address, and the report of a literal named that
  write. The runtime asks before the teardown of an object too, so a `delete` of a class
  value inside an object is a bad free.
- `[provisional]` `M-6`, `M-10`: `b""` and the bytes of `""` are the empty text, which owns
  no memory. A `delete` of a `[]byte` or a `*byte` that holds it frees nothing, by hand
  and under `own`, as for a `str`. Reason: a right program holds one, as the default of an
  `own` field does, and `free` ended it.
- `[provisional]` `T-7`: the line on a receiver that is no place holds in the body of a
  generic too. `hash`, an index and a function of an interface on a `T` refuse such a
  receiver there: "calling `T.hash` needs a place". Reason: the copy for a struct is
  refused, and its message would name an expression that the caller never wrote.
- `[provisional]` `T-7`: an operator on values of a `T`, one of `+ - * /` and the unary
  `-`, is a receiver in the body of a generic, as the result of a call is. Reason: it
  is a call of its hook by `C-20` in the copy for a struct, which takes it.
- `[provisional]` `S-15`: an arm takes every statement but `let`, `const` and `defer`. The
  comma or the `}` that ends the arm takes the place of the `;`. Reason: those three act
  on the statements after them, and an arm has none. A block holds them.
- `[provisional]` `S-15`: a value that one arm names twice is refused at the second with
  "this arm names the value twice". A value of two arms keeps "this value already has an
  arm". Reason: the second message would send the reader to another arm.
- `[provisional]` `S-15`: the message on missing values names each with its enum, apart by
  commas: "the `switch` misses `Dir.Up`, `Dir.Down`". Reason: the rule shows one value
  alone, and one message per `switch` was the form before.
- `[provisional]` `G-7`: `&x`, `x.f()`, an operator, `x.hash()` and a walk on a value
  of `T` that stands in a place copy nothing, and `size_of(T)` is no use of a value.
  Reason: `G-5` passes `&x` for the first two, and the others read the value there.
- `[provisional]` `G-7`: a field `[N]T` of a class copies, as the rule says of a `T`
  inside an array, though a class may hold `[N]Enemy`. Reason: the rule lists it.
- `[provisional]` `G-7`: the message names the generic with its parameters, and after
  "in" the function that copies, or the field where a field does. A generic function
  that copies in its own body has no "in". Reason: the rule gives the text for a
  function of a class alone.
- `[provisional]` `G-7`, `C-9`: a generic that writes `alloc T { }` takes no class with
  a `construct`, and one that writes `alloc T()` takes no other type. The message is
  "`Pool<T>` makes `T` with `T { }` in `fill`, so `Ship` is no type argument of it".
  Both forms need `T: Default`. Reason: each form makes one kind of class, and
  a copy has no check of its own.
- `[provisional]` `G-7`: an abstract class is no argument where the generic holds an
  inline field of it. Reason: an abstract
  class has no complete value.
- `[provisional]` `G-7`, `T-15`: a `construct` need not set a field of a `T` that has
  `Default`, and the field holds that default before the body runs. Reason: no body can
  set a field in place to a class value, and `T-15` gives every argument there a default.
  A field `[N]T` of the generic follows, with one default per element.
- `[provisional]` `T-13`, `G-7`: a view of a pointer to a type parameter counts as a use
  that copies, so a class is no type argument of that generic. A type argument that holds
  an interface pointer is one. Reason: `room_for` of `anti.lang` and the atomics of
  `anti.thread` read the bytes of a `T`, and a `List` moves the interface pointers it holds.
- `[provisional]` `S-19`: `&` of the variable of a `for`, of a field or an element in it and
  a part of an array in it are refused as an assignment is. So is `for p in &x` over an
  array in it. A call `x.f()` stays, although `f` gets `&x` as `self`. The error of a `catch` follows the same rule. Reason: each gives
  a way to write the copy, and refusing the call would close every function of a struct.
- `[provisional]` `B-4`: a constant bound of a part, a constant index into a constant `str`
  or `b"..."` and a constant count of `alloc [n]T` below zero are refused as well. Reason: `B-1` checks
  each in dev mode, and the first sentence of `B-4` covers what dev mode would stop.
- `[provisional]` `C-10`: a `construct` that leaves out the call of its base is refused
  with "must call the `construct` of" where a path leaves a field of the base without a
  default unset, and where a class above that base takes parameters. Reason: every path
  assigns every field without a default, and the base would call the one with parameters.
- `[provisional]` `C-10`: a class without a `construct` runs the one of its base after its
  literal. The literal still names each field of the base without a default. Reason: the
  rule speaks of a `construct` alone, and `T { }` checks its fields before any code runs.
- `[provisional]` `C-10`: a class without a `construct` over one that may fail is refused
  with the same words. Reason: a literal has no handler for the error.
- `[provisional]` `C-10`: a handler of `self.super.construct` that goes on or returns is
  refused, "`construct` of `Circle` succeeds after the `construct` of its base failed".
  Reason: the base that failed tore its part down, and the rule leaves no base half made.
- `[provisional]` `C-6`: an `abstract class` that declares no `abstract fn` is taken where
  it leaves one of its base open. Reason: a class that is not abstract fills every one it
  inherits, so such a class has no other form.
- `[provisional]` `C-12`: `destruct` with a result, `-> never` among them, is refused with
  the words for a parameter, "`destruct` takes `self` alone and gives no result". Reason:
  nothing takes the result of a teardown.
- `[provisional]` `J-4`: a class whose `construct` may fail is refused as one whose
  `construct` takes parameters is, "`Circle` has a `construct` that may fail, which the
  reader cannot call". Reason: the init of such a class leaves the call to its maker,
  so the reader would give an object whose `construct` never ran.
- `[provisional]` `J-5`: `json.read` runs a `construct` that is private to another module.
  Reason: step 2 names no visibility, the `Boss` of its example has a private one, and
  the reader writes private fields as well. A module that wants another way implements
  `json.Custom`.
- `[provisional]` `J-5`, `C-11`: a read that fails tears an object down as a `construct`
  that fails does. The levels up to the last one that lacks a field lose their fields
  alone, and each base above them runs its `destruct`. Reason: such a base is finished.
- `[provisional]` `E-8`, `J-5`: the `message` of a `json.ReadError` whose `cause` is the
  error of a `read_json` is the place and "`read_json` failed". Reason: the text of an error
  prints each cause on a line of its own, so the reason would stand there twice.
- `[provisional]` `C-4`, `T-15`: `T()` is no default where the `construct` of `T` is private
  to another module. A literal then names the field, and `alloc [n]T` and `Locked<T>` are
  refused. The module that wrote the type or the argument of a generic must reach the
  `construct`, through fields, arrays and a base. A class that its own module gives a field
  or a base with a private `construct` is offered to every module, as `a.M { }` for `pub
  class M inherits H { }`, and a class of another module below `M` is refused. A class below
  with a `construct` of its own may still leave the call out, by `C-10`, since the private
  one does not run.
- `[provisional]` `C-4`, `G-7`: a class with a private `construct` does not meet `Default`
  as an argument that another module writes. The refusal stands at the argument, "`H` has
  a `construct` private to `a`". Reason: the body of the generic then needs no check.
- `[provisional]` `C-3`: the reasons after "needs a value" are "with parameters", "that may
  fail" and "private to `m`" of a `construct`, and "has a field `x` without a default" of
  a class without one. A field of any other type keeps "misses the field". Reason: the
  rule shows one reason alone.
- `[provisional]` `C-5`: a private function of a class of another module keeps its entry
  of the table. A function of its name in a class here takes one of its own. Reason:
  `C-4` hides the private one. A new private function of a library would otherwise refuse
  or change a class below it.
- `[provisional]` `LIB-14`: `delete_all` takes a pointer to `Collection`, the private
  base of `List`, `Map` and `Set`, which adds no field and no public name. Reason: one
  function takes the three, and Anti has no two functions of one name.
- `[provisional]` `LIB-14`, `M-8`: `delete_all` and the teardown of an `own` collection
  take each element out before they delete it, last to first, and of a map the value
  before the key. Reason: a `destruct` may read or change the collection, and it then
  meets no element that is gone.
- `[provisional]` `LIB-14`: the types that `iter`, `refs`, `keys` and `values` give, such
  as `ListWalk<T>`, stay public with private fields. Reason: a program that keeps a walk
  in a field needs the name of its type.
- `[provisional]` `LIB-14`: `sort_by` with a function that is no order ends and keeps
  every element of the slice, in an order that nothing promises. Reason: a check of the
  function costs more than the sort.
- `[provisional]` `G-7`: the message for a generic type ends with the form that holds
  pointers, "write `List<*Enemy>`", where `*Enemy` meets the constraints. Reason:
  `List<Enemy>` is the first form a reader tries.
- `[provisional]` `J-6`: `List`, `Map`, `Set`, `Atomic` and `Locked` implement
  `json.Custom` without `pub`, so `l.write_json(w)` and a `*json.Custom` of one are
  refused. The two functions take no entry of the table, whatever `C-5` gives a private
  one. Reason: every program with a `List` would then carry the reader and the writer
  without a call of `anti.json`.
- `[provisional]` `J-6`: `json.Writer` has `begin_object`, `end_object`, `begin_array`,
  `end_array`, `name`, `text`, `whole`, `natural`, `real`, `truth` and `nothing`.
  `json.Reader` has the same but `end_object` and `end_array`, for which `more` stands,
  and `skip`. Reason: the rule names the two types and no function.
- `[provisional]` `J-6`: a class with `json.Custom` behind an `own *T` is written in its
  own form alone, without `$type`, and read as the class the field names. Reason: the
  form is the type's, and it may be no object that could hold a `$type`.
- `[provisional]` `J-4`, `J-6`: a type with `json.Custom` that may stand behind an
  interface, or behind a base without such a form, is refused in the pass over the whole
  program. Reason: its text names no class, so nothing could read it back.
- `[provisional]` `J-6`: every field of a type with `json.Custom` has a default, those of
  its base too. Reason: `read_json` may fail or leave a field alone, and nothing tells
  the reader which fields it set.
- `[provisional]` `J-3`: an inline class field may lack `$type`. Reason: the field gives
  the type, and a text by hand then needs no name for it.
- `[provisional]` `J-5`: a member that stands twice fails the read, and so do an element of
  a `Set` and a key of a `Map` that stand twice. Reason: one of the two values would be
  lost without a word.
- `[provisional]` `J-5`: a text nests at most 200 levels, and the next one fails. Reason:
  the text comes from outside, and the limit must not depend on the stack.
- `[provisional]` `J-3`: a float past the range of its field fails the read, as an integer
  does. Reason: an infinity has a text of its own, `"inf"`.
- `[provisional]` `J-3`, `J-4`: a union that JSON reaches holds integers and floats alone,
  also inside its structs, tuples and arrays. The message names the member. Reason: a
  union is read byte for byte. An enum, a `bool`, a `char`, a `?T` or a pointer
  could then hold bytes that no program makes.
- `[provisional]` `J-4`: a slice without `own` of class values that need a teardown is
  refused. Reason: the slice stands in the `mem.Arena`, whose end tears nothing down, as
  nothing deletes the elements of a `List` without `own`.
- `[provisional]` `J-4`: a class below `List`, `Map`, `Set`, `Atomic` or `Locked` is
  refused unless it implements `json.Custom` itself. Reason: the form of the base is
  written for the type arguments of the base, and it would leave the fields of the
  class out.
- `[provisional]` `J-4`: an `own` pointer to `Object` is refused, and so is a call with an
  `*Object`. Reason: every class of the library stands below `Object`, and most have no
  text. The pass over the whole program refused each such program already, for a class
  that the program never wrote.
- `[provisional]` `J-4`: a type of the library with a bare pointer to no class is refused,
  such as `text.Builder` and `mem.Arena`. Reason: its count stands beside the pointer,
  and a text could name any count.
- `[provisional]` `J-3`: `json.write` writes U+FFFD for each byte of a `str` that is no
  valid UTF-8 and for a NUL. Reason: `T-4` lets a `str` hold a cut character, and the
  line must stay a JSON text that `json.read` takes.
- `[provisional]` `J-3`: a `char` that is U+0000 is written as `"\u0000"` and reads back.
  Reason: it is the default of `T-15`, and the rule that a text holds no NUL is one of `str`.
- `[provisional]` `J-3`: a `\u` escape of a surrogate pair reads as its one character, and
  one half alone fails the read. Reason: other writers of JSON escape so, and a half is
  no scalar value.
- `[provisional]` `LIB-14`: the text of an element that is a tuple is `[1, a]`, that of an
  absent `?T` is `none`, and an infinity reads `inf`. Reason: `W-6` gives these forms, and
  the writer of JSON that the collections borrowed is gone.
- `[provisional]` `P-8`: an `extern fn` still takes an enum by value, as v1 does. The rule
  neither lists nor refuses one. An array by value is refused, since C has none, and the
  fields of a struct behind a pointer are not checked. Reason: refusing an enum breaks
  programs that no sentence of the rule names.
- `[provisional]` `P-10`: an exported signature and field take a `?T` whose `T` they
  take. The list of the rule leaves it out. Reason: `T-12` gives it a C layout and the
  struct `anti_opt_<T>` in the header, which only an exported item can put there.
- `[provisional]` `G-10`: the digest of a generic covers the trees of the private
  functions its body reaches, in turn. It ends at a function another module can name.
  A private function that is no generic has one body in the object of its module, and
  every copy calls it. The library file therefore carries the digest of its tree and not
  the tree. Reason: a copy behaves by such a function, and two copies of one symbol
  must behave alike.
- `[provisional]` `G-10`: the digest of a generic covers the definition of each type it
  names, in turn. A definition is the fields with their defaults and marks, the alignment
  and the values of an enum. It is also the signature of each `construct`, `destruct`,
  operator hook, `abstract fn` and `concrete fn`. Reason: a copy is compiled with them, and
  an old copy would otherwise run unnoticed beside the new type.
- `[provisional]` `P-7`: a library file records each type of another module that it
  names or has a value of, with the digest of its definition. A program that holds
  another definition refuses the file and names the module to compile again. Reason: the
  code of the file holds the defaults, the enum values and the field order of the old one.
  The same holds for each constant of another module that it names and for each default of
  a parameter that one of its calls takes. A change of any other constant or default of
  that module refuses nothing.
- `[provisional]` `R-3`: the names `Regex` and `Match` of `anti.lang` stand for a class
  and a struct that `anti.regex` declares. `type_name` gives `anti.regex.Regex`. A module
  that uses a name or a literal reads `anti.regex` as if it imported it. Reason:
  `anti.lang` stands in every program, and PCRE2 links only where a pattern is used.
- `[provisional]` `R-4`, `R-6`: `find_all` gives the struct `Matches` of `anti.regex`.
  `replace` writes the rest of the text unchanged where a search reaches the match limit,
  as it does after the last match. Reason: `R-6` names `find`, `find_all` and `split`
  alone, and a text cut short would lose what the program gave.
- `[provisional]` `R-1`, `R-2`: `Regex.literal` is a `pub` function of the library that
  antic calls for each literal, and a program that names it is refused, as for a private
  one. `BadPattern` takes a code and a message, as `E-1` writes it. Reason: the call
  stands in the module of the literal, which reaches `pub` items alone.
- `[provisional]` `R-1`: antic and `compile` refuse `\C`, which matches one byte. Reason:
  its match would end inside a character, and a `str` holds whole ones.
- `[provisional]` `R-2`, `R-6`: a search gives no match as well where a group calls itself
  without moving on, and where a `\K` that a call reaches in a lookaround moves the start of
  the match out of its text. Reason: PCRE2 finds the two in the search alone, and `R-2`
  lets no literal fail at run time.
- `[provisional]` `R-1`, `B-5`: the warning `pattern-verb` looks at what else the pattern
  holds. A `(*THEN)` gets it beside a positive lookaround, a scan of a substring, a call of
  a group, or a repeated group together with a `|`. An `(*ACCEPT)` gets it beside the first
  two. A `(*PRUNE)`, a `(*SKIP)` and a `(*COMMIT)` get it beside a call of a group. A
  literal gets one warning, at the first such verb. Reason: PCRE2 may give a wrong match in
  each of these, T1671, T1672, T1700 and T1702. antic does not look how the groups nest,
  which takes much code for rare verbs, so most warnings are needless.
- `[provisional]` `R-4`: a pattern compiles without the speed-up of PCRE2 that makes a
  repeat possessive when it holds one of these: `(?>...)`, a `?+` or `{n,m}+`, a scan of a
  substring, a script run, `(*NUL)`, `\R`, `\p`, `\P`, `\S` together with `\h` or `\v`, or
  `(*UCP)` together with `\w`.
  Reason: the speed-up loses matches there, T1703, T1753 and T1754, and PCRE2 is not
  patched. Without it a walk over a log file takes 1.0 to 3.4 times as long, so every other
  pattern keeps it. The runtime looks for the letters, so quoted text may cost a pattern
  the speed-up.
- `[provisional]` `R-4`: PCRE2 tries a pattern that starts with `.*` at the start of each
  line alone. A pattern keeps that speed-up only when it surely needs no other start. It
  loses it for a `(*` that is no known setting, for what may be a possessive group or a
  group that repeats zero times, and for a condition that is a lookaround. Reason: the speed-up
  loses matches there, T1701, T1755 and T1757. A pattern with one of these and a `.*` at the
  start then tries each place. That takes the square of the length of a line without a
  match, 45 times as long over a log file. `.*x`, `.* +x`, `(..)+`,
  `x{2,5}`, `x++` and `x{0,}` keep the speed-up.
- `[provisional]` `R-4`: a pattern compiles without the study of its first byte and its
  shortest match when it holds a repeat of zero times, a condition that is a lookaround, an
  `(*ACCEPT)` or a back reference that may repeat zero times. One with a `(*COMMIT)` keeps
  it. Reason: the study is wrong there, T1757 and T1759. With a `(*COMMIT)` it decides where
  the search starts, and perl does the same.
- `[provisional]` `R-1`: a long literal gets no warning `pattern-verb`. Reason: antic
  finds the verbs in a second compile, whose callouts take the pattern past the size limit
  of PCRE2. A literal of 8,000 letters gets the warning, and one of 9,500 does not.
- `[provisional]` `R-2`, `R-6`: a search of a text with bad UTF-8 stops no program. A bad
  byte matches nothing, and the text around it is searched, as PCRE2 does it with
  `PCRE2_MATCH_INVALID_UTF`. The pattern compiles again with that option when the first
  such text comes. Reason: `io.read_line` and a cut text may give one, and the option makes
  each search check the rest of the text. A long run of valid UTF-8 in such a text is
  searched with the first form, which gives the same matches.
- `[provisional]` `R-4`, `R-6`: the search after an empty match looks at its own place
  alone and ends at the next bad byte. A match limit past that byte ends the walk when the
  walk comes there, and the matches before it stand. Reason: a valid text gives the same.
- `[provisional]` `R-1`, `R-6`, `R-7`: a pattern with the setting `(*ANY)` or `(*ANYCRLF)`
  is refused, by antic and by `compile`, whose code is 1 or 2. The message names `\R` or
  `(?:\r\n|\n|\r)`, which match the same line ends. Reason: in a text with bad UTF-8
  PCRE2 10.48 then read outside it and 10.50 misses the start of a line, and its sources are
  not patched.
- `[provisional]` `B-2`: the values of a check stand before its place, as in
  `trap: index out of bounds: index 4, length 2 at f.anti:3:9`. The place is the
  start of the expression that fails, the index of an index and the `for` of a
  walk. Reason: a diagnostic of antic stands at the same place.
- `[provisional]` `B-2`: a zero table that `delete` or a teardown finds ends every
  build with `anti: table not set:` and the class, without place or frames.
  Reason: `src/rt/object.c`, which every program with a class links, makes that
  check, and the frames would bring the walk of the stack into every release
  build. The check of a dispatch and of `as?` in a dev build is a trap.
- `[provisional]` `B-2`, `M-7`: an abstract function without a body that a `destruct`
  reaches is a trap of a dev build without a place. A release build writes the text with
  `anti:` and no frames. Reason: one entry of the table serves every call, and the frames
  name the call. The two stops of the writer of JSON have `anti:` in every build, since
  they show a defect of antic and no check of a program.
- `[provisional]` `TOOL-6`, `B-2`: the line `FAIL <module>.<test>` comes before
  every trap of a test and not before an assertion alone. Reason: a trap ends the
  runner, and the name says which test it ended.
- `[provisional]` `LIB-8`: `remove_dir` of a directory that holds an entry fails with
  the code 17, whose text is "File exists". Reason: the number of `ENOTEMPTY` is 66 on
  macOS, 39 on Linux and 41 on Windows, and `B-9` asks for one. POSIX lets `rmdir`
  give `EEXIST` in its place, which is 17 on all three.
- `[provisional]` `LIB-8`: `remove` of a directory fails with the code 21, the number
  of `EISDIR`, and asks for the kind of the entry before the call. Reason: 21 is the
  number that `read_file` of a directory gives, and it is one on every target, where
  `unlink` gives 1 on macOS and 21 on Linux and Windows gives 13.
- `[provisional]` `LIB-22`, `LIB-26`: the width of a text leaves out the space after
  the last character of a line, as `MeasureTextEx` of raylib does. Under `anti test`
  each character is half as wide as the text is high, in every font. Reason: a
  recorder reads no font, as it reads no image and takes each for a square. A fixed
  width gives a test one number that it can compute.
- `[provisional]` `LIB-22`: the radius of 0.0 or less draws nothing for `circle`,
  `circle_gradient`, `circle_lines`, `ellipse` and `poly`, and the recorder holds the
  call. Reason: raylib gives the circle alone the radius 0.1 there, and draws the
  others of a negative radius as if it were positive. One rule covers the five, and
  the record holds the calls, as it does for a rectangle without a width.
- `[provisional]` `LIB-8`: `remove_dir` of the root of the file system fails with the
  code 16, the number of `EBUSY`. Reason: Linux gives it, and macOS gives 21, whose
  text "Is a directory" names no reason.
- `[provisional]` `TOOL-17`: the C code of a project stands in the table `[c]` with
  `sources`, `compiler`, `flags` and `objects`, and `[c.<target>]` replaces the last
  three for one target. Reason: answer 6 of 2026-12-24 asks for a compiler that the
  project names, and a table per target keeps two compilers apart.
- `[provisional]` `TOOL-17`: `flags` of `[c]` serve every target, and `compiler` and
  `objects` of `[c]` serve the host alone. `objects = []` in `[c.<target>]` says that
  a target needs none. Reason: `-O2` names no machine. An object of the host in the
  link of another target fails late, with a message of the linker.
- `[provisional]` `TOOL-17`: an unknown key of `[c]` and a `[c.<name>]` that names no
  target are refused, where other tables of the manifest ignore an unknown key.
  Reason: `flag` in place of `flags` would compile without the flags and say nothing.
- `[provisional]` `TOOL-17`: a source that `sources` names twice, a source that does
  not end in `.c` and a path or a flag with a control byte are refused. Reason: a
  source named twice, also as `./c/f.c` and `c//f.c`, defines each symbol twice. The
  other two follow the rules of a dependency, and each stands on a line of a key.
- `[provisional]` `TOOL-17`: the path of the compiler and the size, the time of change
  and the identity of its file stand for the compiler in the key. Reason: that costs
  one call, where a digest reads 126 MB at every build and `--version` starts the
  compiler. A wrapper that keeps its file while the compiler behind it changes goes
  unseen until the build directory is removed.
- `[provisional]` `TOOL-17`: for a target of macOS anti sets
  `MACOSX_DEPLOYMENT_TARGET` of the compiler to the least version of the program, and
  a value of the user stays. The value goes into the key of each object. Reason: the
  program says that it runs on 11.0, and clang alone builds C for the macOS of the
  machine. It is no flag, so the flags stay those of the manifest.
- `[provisional]` `TOOL-17`: the key of an object names each file that an include could
  have taken instead of the one it took. It looks in the directories of the include
  flags of clang, in those of the including files and in the directory of the project
  for `-include` and `-imacros`. Reason: a new header before the old one changes no
  byte that the compile read. The order of the directories is that of the compiler, so
  a new file in a later one compiles once too often. A file that `__has_include` looked
  for and did not find stays unseen. So does a new header in a directory of `-F` or its
  forms, in one that starts from a sysroot, and in one of `CPATH` or of the compiler
  itself. The same holds for what `-ivfsoverlay`, `-fmodules`, `--config` and a
  precompiled header hide. A file of `-fprofile-use` and one of `.incbin` stand in no
  dep file, so a change of one compiles nothing.
- `[provisional]` `TOOL-17`: a flag that asks for a dep file or changes it is refused:
  each that starts with `-M`, its long names and `-dependency-file`, also behind
  `-Wp,`, `-Xclang`, `-Xpreprocessor` and `-Xarch_<arch>`. Reason: `-MMD` leaves the
  headers of `-isystem` out of the dep file, and a later `-MD` does not undo it.
  `-MJ` passes, since it writes a piece of `compile_commands.json`. The
  word after `-Xlinker` passes unless clang has a dep flag of that name, since
  `-I -Xlinker -MMD` gives `-Xlinker` to `-I`.
- `[provisional]` `TOOL-17`: a flag that starts with `@` and a thin archive in `objects`
  are refused. Reason: the file behind the flag stands in no dep file, and the bytes
  of a thin archive do not change with its objects.
- `[provisional]` `TOOL-17`: a compile that leaves no dep file that anti can read links
  its object, stores no key and says so in one line. Reason: the object is right, and
  a build that starts the compiler every time without a word looks like a defect.
- `[provisional]` `TOOL-17`: an object gets no key when a header it read changed after
  the compile started, and the next build compiles the source again. Reason: anti
  learns which headers a source reads from the compile, so it has no digest from
  before it.
- `[provisional]` `TOOL-17`: any path dependency with a table `[c]` is refused, and so
  is a plain build of a library project with one. Reason: a compiler that a
  dependency names must never run, and a library file holds no C code. A library that
  dropped its C code without a word would fail at the link of its user.
- `[provisional]` `TOOL-17`: `--lib static` puts the members of an archive of `objects`
  into the library one by one, with `L` of llvm-ar. Reason: a linker does not look into
  an archive that stands inside another one.
- `[provisional]` `P-11`: an `extern fn` and an `export fn` or a public function of an
  exported type with its C name are one function, and a call through the `extern fn`
  runs the definition. Signatures that differ as C passes them are refused in every
  build, called or not. The comparison is the one of `R127` with the fields of each
  struct, the sign of a value of 8 or 16 bits and `never`. It takes each `extern fn`
  as its module wrote it. C sees no difference between `u8` and `bool`, between `*T`
  and `?*T` or between `i32` and `u32`, so a wrong pair of these is not found.
  `--front-end` stops before the check, as it does for `R127`. Reason: a C library
  declares functions that its user defines, and `anti bind` writes them as
  `extern fn`. A program whose two signatures differ is wrong in C.
- `[provisional]` `P-11`: a name of C that a module of the standard library in the
  program declares as `extern fn` is taken. An `export fn` or a public function of an
  exported type with that name is refused, whatever its signature. `anti.raylib`
  counts as such a module. `--front-end` stops before this check too. Reason: the
  calls of the library would run the function of the user without a word.
- `[provisional]` `P-11`: a type `module` gets a trailing `_` in the header, and a
  function, a field, a parameter and a value of that name keep it. Reason: no
  standard reserves the word, but C++20 reads a line that starts with it as a module
  declaration, and the header starts a function with the type of its result.
- `[provisional]` `P-11`: no `export fn` and no public function of an exported type has
  the name of a C function that the runtime or the back end calls. One list,
  `lib/c-names.txt` of the runtime archive, serves all targets, and the build reads it
  from the finished libraries of the runtime. The names that the back end calls by
  itself stand by hand in `tools/c-names.cmake`. A runtime archive without the list
  stops the build of a module that exports a function or imports one that does. A
  build checks its imports as well, since `antic -c` checks nothing without a runtime
  archive. Reason: the calls of the runtime
  would run the function of the user without a word, and a program that builds for one
  target builds for each.
- `[provisional]` `P-11`: the names of C that raylib, miniaudio or PCRE2 calls are taken
  where the build loads the module that links the library, `anti.raylib` or
  `anti.regex`, also through another module. They stand in sections of their own in
  `lib/c-names.txt`, for all targets as well. Reason: `read`, `time` and `log` are among
  them, plain words that a program without the library may export.
- `[provisional]` `P-11`: a module that a program does not import counts for the names of
  C where it has an exported function or a pattern. Reason: `anti build` links every
  module of the project. C may call each exported function, and the start of the program
  compiles each pattern, so antic keeps both. An `export fn read` that nothing imports
  took the calls of raylib. No other code of such a module can run, so what it calls
  does not count. Two `extern fn` of one name with different signatures are refused in
  any two files of the command line, by the rule of one signature in a program.
- `[provisional]` `P-11`: the names that mimalloc calls are not taken. Every program for
  Linux links it, so they would be taken in every program or in none. Beyond the names
  of the runtime they are `access`, `clock`, `close`, `getrusage`, `madvise`, `mmap`,
  `mprotect`, `munmap`, `open`, `pathconf`, `prctl`, `read`, `realpath`, `sleep`,
  `sysinfo` and four of `pthread`. Reason: programs and the guide export `read`, and
  mimalloc calls it, `open`, `close` and `access` on linux-arm64 alone. An `export fn
  mmap` of a program for Linux therefore takes the calls of the allocator.
- [provisional] A program that defines functions with C names writes `no-builtin-<name>`
  for each on every function of its LLVM text, and for a name that starts with `_`
  the name without it as well. Reason: LLVM made `pow(2.0, x)` a call of an exported
  `exp2`, and computed `floor(2.5)` where the program has a `floor` of its own. The
  attribute stops both for that name alone, and needs no list of the names that LLVM
  knows. A program without such a function keeps its bytes. One whose names LLVM does
  not know keeps its code, and its build id changes, since that digests the text.
- `[provisional]` `TOOL-3`: a program with the name `lib` or `obj`, in any case, links in
  `.program/` below the build directory of its mode. Every other program stays where it
  was, and `dist/` is the same for all. Reason: the build directory holds directories of
  those two names. A program cannot have the name `.program`, since a name that starts
  with a dot is refused.
- `[provisional]` `B-2`, `E-6`: a program that ends takes no lock of the runtime that its
  own thread may hold. A trap reads its frames without one, and an exit waits a second for
  the lock of the handles and then leaves them open. Reason: a handler of a signal may trap
  or call `fatal` inside a call of the runtime, which waited for itself without end. For that the
  runtime calls `openat`, `pread`, `fdopen`, `fstatat`, `mmap`, `munmap`,
  `ftrylockfile`, `proc_pidinfo` and `pthread_mutex_trylock`. A program exports none of
  these names. The runtime does not call `close`, a plain word: a trap leaves its files
  open.
- `[provisional]` `B-2`: a trap waits a second for the lock of stdout and then writes its
  line without the flush of stdout before it. Reason: a thread that writes to a full pipe
  holds that lock as long as nobody reads, and the trap never came.
- `[provisional]` `TOOL-15`, `B-6`: the file of a frame is its path under the search root, as
  `com/example/app.anti:6`, in `anti symbols resolve`, in the map of a symbols archive and
  in `StackTrace.symbolize()`. They gave `app.anti:6` before. A directory that the line
  table names from the root of a file system is left out. Reason: a trap line names the
  file so, and a frame names no path of the machine that built the program.
- `[provisional]` `B-2`, `B-6`, `E-8`: a dev build puts the function of each frame of a
  trap, and of an error that it writes, after the raw form of the frame, and its place as
  `<file>:<line>`. A release build writes the raw form alone, and so does
  `StackTrace.text()` in every build. A trap leaves out the functions of the runtime at
  its top. A frame stays raw
  where it has no name, in a stripped program, with little stack left and on Windows,
  whose DbgHelp takes the heap and stands behind a lock. So does a function of a
  stripped library. A frame has no place where a later build wrote the object of its
  module again. Reason: the one who runs a dev build stands beside it and had only
  addresses to read, and a wrong line is worse than none.
- `[provisional]` `B-2`, `B-6`: a dev object for macOS holds a symbol with the digest of its
  text. Reason: a program names its objects by path alone. That symbol tells it
  whether the file there is still the one it was linked with. An object of a C compiler
  has none, so the times of the files decide there.
- `[provisional]` `TOOL-12`: antic says that the package lacks a dev object after the link
  failed, and not before it. Reason: a program that uses the constants or the generics of
  a module alone needs no object of it, and it links today. The message is a condition,
  since antic does not read the text of the linker.
- `[provisional]` `LIB-34`: `Texture.load_indexed` tells a PNG, a BMP and a GIF by their
  first bytes, and `load_keyed` reads what `load` reads, by the end of the name. Reason:
  the module has to find the palette in the bytes anyway, and raylib itself looks at
  the end of the name.
- `[provisional]` `LIB-34`: a PNG that holds colours has no palette, also where it
  suggests one. A BMP has as many entries as stand before its pixels, whatever its header
  counts. Reason: the pixels of the first name no index, and raylib reads the second so.
- `[provisional]` `LIB-35`: a cell outside the grid, or a grid without columns or rows,
  fails an `assert` in a dev build and gives a sprite that draws nothing in a release
  build. Reason: it is a mistake of the program, as an index outside a slice is, and
  `frame` does not fail.
- `[provisional]` `LIB-35`: a cell holds whole pixels, and those left over stand in no
  cell. A `Sprite` has the public fields `texture`, `x`, `y`, `width`, `height`,
  `flipped_x` and `flipped_y`. A part that reaches past the image is no mistake and shows
  the image again. Reason: that is what raylib draws, and a part names its texture
  without a look at it.
- `[provisional]` `LIB-36`, `LIB-26`: `graphics.painted()` gives the calls of every `paint`
  since the window opened, in one list for all images. Reason: a program often paints
  before its first frame, which starts the record of the frame afresh. `recorded` and
  `count` keep their meaning, and a test that paints one image needs no more.
- `[provisional]` `LIB-36`: a painted image mixes its pixels when it is turned or scaled, and
  an image of a file shows the nearest one. Reason: it holds round shapes and texts,
  whose edges would be jagged. The mix ends at the edge of the part that is drawn, so a
  cell shows nothing of the one beside it.
- `[provisional]` `LIB-36`: in a window whose field `msaa` is on, a painted image holds 2 by 2
  pixels for each one, and takes four times the memory. Where the display does not take
  as many it holds one, and its edges are not smooth. Reason: `msaa` is on by default,
  and raylib makes no image with more than one sample for each pixel, so a painted circle
  stood jagged beside a smooth one.
- `[provisional]` `LIB-36`: `paint` works inside the `paint` of another image. An image that is
  being painted is neither painted, drawn nor unloaded, also where another `paint` runs
  in between, and no frame starts. The canvas around a `paint` waits for its end.
  Each of them stops every build. Reason: raylib keeps one target, and the display
  promises nothing for an image that is read while it is written.
- `[provisional]` `LIB-26`: the thickness and the second colour of a `graphics.Call` are `thick`
  and `second`. Reason: `thick` is the name of the parameter of `line`, and a gradient of a
  rectangle and one of a circle name their second colour differently.
- `[provisional]` `LIB-35`: a window whose field `msaa` is on draws each frame with a shader of
  the module, which reads an image inside the shape alone. Reason: a turned cell of 64
  pixels showed 46 pixels of its neighbour on average and shows none now, and 1000 sprites
  stay one draw call. raylib's default font changes between whole pixels, and is closer to
  the mean of 8 by 8 pixels in four of five texts. A shader for sprites alone would take
  the place of one that the program set.
- `[provisional]` `LIB-17`: a window has the flags of its fields and those that the
  program gave raylib before it opened, whatever a window before it had. libraylib is
  built from `src/rt/raylib_core.c`, which includes `rcore.c` as released and adds
  the one function that takes flags away. Reason: raylib has no such function, and a
  copy of the layout of its state could be wrong after a new release without a message.
