# Review of the v2 specification

The review of `build/v2/anti-v2-spec.md` and `build/v2/feature-ledger.md`
against `docs/v2-decisions.md`, both sets of 2026-12-02 included. Each
finding names the rule, gives the program that shows it and the change.

## The decisions

Every entry of `docs/v2-decisions.md` has its rule. These rules bend one:

- Answer 3 of 2026-12-02 says the reader and the writer "cover every field
  kind of the core". `J-4` refuses a union, a `fn` field, `Regex`, `Match` and
  `Channel`, and an interface pointer without `own`. Answer 3 of the second
  set names `*T` alone. The `[spec choice]` row of `J-4` covers the first two,
  the rest are unmarked.
- Answer 4 of the second set confirms that a class with a `construct` is made
  by `T(args)` alone. The coordinator's settlement has the reader run no
  `construct`. `J-5` therefore makes `Circle` from field defaults, which `C-9`
  refuses to a program. A `Circle` read from `{"$type": "app.Circle", "r":
  -1}` holds the value its `construct` exists to refuse. The two decisions
  collide, and only Eddie can order them. Options: `json.read` refuses a class
  with a `construct` with parameters, or the reader runs `construct` when it
  takes none.
- Answer 5 has the compiler check "every argument handed to a worker". `K-2`
  hands a chunk `[]T` to a worker of `parallel`, and `K-1` makes no slice
  sendable. The exception is safe, since `parallel` waits and the chunks do
  not overlap. `K-1` should state it.
- Answer 2 of 2026-12-02 gives interfaces to classes. `C-14` gives them to
  structs. It is marked and listed, so Eddie sees it.

## Soundness and completeness

### M-14 lets a local reference escape

The last sentence of `M-14` says a pointer read from a field through a
parameter is not derived from it. `M-11` lets a caller pass a struct that holds a local reference, or a pointer
to a local that holds one, at a parameter without `keep`. Together they let a
frame pointer out:

```anti
struct Holder
{
	data: []int,
}

class Box
{
	pub data: []int = [],
}

fn stash(h: Holder, b: *Box)
{
	b.data = h.data;
}

fn fill(b: *Box)
{
	let arr: [4]int = [1, 2, 3, 4];
	stash(Holder { data: arr[0..4] }, b);
}
```

`h.data` is read from a field, so `stash` may store it. The caller passes a
local reference at a parameter without `keep`, which `M-11` allows. After
`fill` returns, `b.data` points into a dead frame, and no run-time check
covers frames. `fn stash(pp: **int, b: *Box) { b.p = *pp; }` called with
`&px`, where `px = &x`, escapes the same way.

Change: a local reference stands at a parameter without `keep` only as the
argument itself. One held inside an aggregate, or reached through a pointer
the argument points at, is refused there. That keeps the field-read rule that
class code needs, `self.list.push(self.current)`, and closes the hole.

### M-11 and ordinary code

The result rule holds for the cases the brief names:

- `let line = b.text();` of a local `Builder` is a local reference, and
  storing it is refused. That is right, since the view dies with `b`.
- `text.trim(s)` where `s` views a local `[64]byte` gives a local reference,
  and storing it is refused. That is right as well.
- `game.player().stats().hp` reads an `int`, and nothing is refused.
- `json.read<Level>(out.text(), &texts)` gives a local reference, so
  returning `back` is refused while `texts` is a local. That is right, since
  its texts live in `texts`.

Two costs follow from answer 1 and need a line in the specification:

- A getter gives a local reference while the field read does not.
  `list.push(lv.target_of())` is refused, and `list.push(lv.target)` passes.
  The specification should show the field read as the form for a pointer the
  object does not own.
- `keep` refuses every local reference, whatever outlives what. In `main`,
  `world.add(&player)` of a local `player` is refused, though both live until
  `main` ends. State that lives in `main` and is shared by pointer
  comes from `alloc`. The specification should say so where it shows the
  state of a game.

`M-12` refuses "a store by `=` into a field or an element", while `M-11` lets
a literal hold one. `let all: [2]*Drawable = [&c, &l];` passes, and
`all[0] = &c;` in the same block is refused. Change: refuse a store into a
place outside the scope of the reference, as for locals.

### G-7 across library files

The in-place flag is inferred from a body and read by clients from the
library file. Answer 1 of the second set refused inference across calls for
`keep`, for the reason that a body edit changes a contract the signature does
not show. The flag has the same property. Adding `pub fn get(self) -> T` to
`Locked<T>` drops the flag, and every client that passes a class breaks on
its next build. `M-16` makes a `keep` change rebuild the importers, and `P-6`
carries the flag, but no rule ties the flag to the digest.

Change: the flag is part of the digest of `G-10`, and `anti doc` prints it
beside the type parameter. The question for Eddie is whether it should be
declared on the parameter, as `keep` is.

A copy of a generic made in a client also copies the private functions its
body reaches, by `G-10`. A private function that writes a module variable
must reach the one variable of its module, never a copy. Change: state that
a module variable is never copied, and a copy names it by its symbol.

### C-14 and C-17

The rules hold for the cases the brief names. `as?` from an interface
pointer reads the type id at entry 1, gives `none` for a struct object, and
`as?` to a struct pointer is refused. Three gaps remain:

- `G-4` says `*C` meets the interfaces of a class `C`. It does not say
  whether `*S` meets those of a struct `S`. Change: the same for both.
- `G-2` calls `Float`, `Text` and `Default` interfaces. `C-13` says an
  interface holds functions, and `Float` and `Default` hold none. Change:
  name them built-in constraints.
- `W-5` refuses an enum in `{}`, and `C-14` gives no enum an `implements`.
  `J-3` writes an enum by its name, so the compiler holds the names. Change:
  an enum meets `Text` and writes the name of its value.

### K-1, K-2 and K-4

`K-4` makes one chunk per thread of the pool, and the pool defaults to the
number of cores. A float sum through `parallel` then gives other bits on
another machine:

```anti
worker fn add(chunk: []f64) -> f64
{
	let s: f64 = 0.0;
	for x in chunk { s += x; }
	return s;
}
```

The chunk sums group the additions differently for 8 and 14 chunks. That
breaks `B-9`, one source and one result. Change: `parallel(items, size,
work)` takes the size of a chunk, and the pool only schedules.

`K-2` says a worker of `parallel` "takes a first parameter `[]T`", while
`parallel` hands it nothing else. Change: "takes one parameter".

### J-4 and J-5

- A field `targets: List<*Enemy>` without `own` is no `*T` field, so `J-4`
  lets it pass. The writer writes each enemy as an object, and the reader
  makes new enemies that nothing owns. The memory checks then report each one
  as a leak, and two lists that shared an enemy hold two copies. Change: a
  collection without `own` whose elements hold a pointer is refused as a
  `*T` field is.
- `J-1` adds the classes below a field type in the whole-program pass. A
  class of another module with a `*T` field, below `Enemy`, makes
  `json.write(level)` refused. A dev build learns it at the link alone.
  Change: say the link refuses it and names both classes.
- `?*I` without `own` is not settled, while `J-4` refuses `*I` without `own`.
  Change: write it as `null`, as `?*T`.

### M-18, the hidden calls

The list misses three:

- `fail "text"` and `fail f"..."` allocate an `Error` and copy the message,
  by `E-1`. Principle 3 of the design says no hidden allocation.
- The checks of `B-1` and the memory checks of `B-7` call the runtime.
- `S-8` gives a struct temporary an address, which is no call but is a
  hidden slot.

Change: name the first, and say that `M-18` counts calls outside the checks.
"Each has its test" cannot test that a call is absent. Change: a test reads
the IR of a program that uses none of the ten and finds no call it did not
write.

### S-22, the order at the exit of a block

"Defers first, then the class values" breaks the order of appearance:

```anti
fn report()
{
	let buf = alloc [64]byte;
	defer delete(buf);
	let w = Writer { out: buf };
}
```

The `defer` frees `buf`, then the teardown of `w` flushes into it. Change: one
stack of defers and class values in the order the block makes them, the last
first. The example of `S-22` still prints `defer`, `b`, `a`.

### Smaller gaps

- `C-10` lets a `construct` leave out `self.super.construct(args)`. A base
  whose `construct` takes parameters then never runs it, and its fields
  without defaults stay unset. A class without a `construct` made by `T { }`
  skips its base's `construct` the same way. Change: a class whose base has a
  `construct` with parameters has a `construct` that calls it first.
- `L-12` refuses a declaration that reuses a name of `anti.lang`. `LIB-5`
  puts `Shape`, `Match`, `Text`, `Handle` and `Error` there, and the example
  of `C-21` declares `abstract class Shape`. Change: `L-12` covers the type
  names alone, and a declaration of a module hides any other name of
  `anti.lang`. Or rename `Shape` to `TypeShape`.
- `P-5` says "a pointer variable has the type `?*T`". `M-11` counts `str`
  and `[]T` as pointer types. Change: `P-5` names `*T` alone.
- `B-5` lists the warning `single-segment-path`, which no rule defines.
- `S-5` refuses `+=` on a type with `operator fn add`, so `pos += vel` in a
  game is `pos = pos + vel`. It is a choice with no `[spec choice]` mark. So
  are `C-10`, `R-3` with its ASCII classes, and `K-8` with release ending at a
  closed channel.

## Too much

- `TOOL-12` keeps `--package-name` and `--package-version`, which served the
  interface versions of R1. It keeps `--checks`, `--no-checks`, `--asserts`
  and `--no-asserts`, a second way to choose what the mode chooses. No
  decision and no line of the design asks for them. Change: drop the six, or
  give each a user.
- `lang.shape_of<T>()` is public in every module, a reflection API with field
  names, offsets and kinds. R4 removed reflection for its asymmetries. Change:
  keep shapes as the compiler's input to `anti.json`, with no public name, or
  ask Eddie.
- `TOOL-12` keeps `--framework <name>` beside `link framework`. That is a
  second way for the same link, kept for `anti`. It should say so.

## The spec choices

| Rule | Answer | Reason |
|---|---|---|
| `L-3` | Agree | `anti doc --dev` is later |
| `L-12` | Disagree | It refuses `Shape`, `Match`, `Text` and `Error` in programs, and the spec's own example. Limit it to the type names |
| `T-15` | Agree | It matches zeroed C memory |
| `M-13` | Agree | Equal marks keep one signature rule |
| `F-12` | Agree | A bound function is a closure that leaves its statement |
| `C-4` | Agree | No class outside can fill the function |
| `C-14` | Agree | `Text` and value types need it. Eddie names classes alone, so he confirms |
| `C-17` | Agree | The run-time table can wait for the later list |
| `G-4` | Agree | Extend it to `*S` of a struct |
| `G-7` | Agree with a change | The fixed point holds in a module. Tie the flag to the digest |
| `P-5` | Agree | `pub` means visible, and a read-only variable is a function |
| `K-1` Locked | Agree | A queue of work needs it |
| `K-1` handles | Agree | raylib and the runtime tables stay on one thread |
| `K-2` | Agree | `join` has no handler |
| `K-4` | Disagree | Results follow the number of cores, against `B-9` |
| `K-5` | Agree | A struct carries more than one value |
| `K-7` | Agree | The trap names the deadlock |
| `R-4` | Agree | Follows from unchecked group names |
| `R-6` | Agree | The limit of v1 |
| `W-3` | Agree | A value with side effects shows it, and `text.format` writes once |
| `J-4` | Agree for `fn` fields | The union is a core field kind of answer 3, so Eddie decides |
| `J-5` | Agree | Nothing else sets the field |
| `B-7` | Agree | Answer 9 needs an off switch |
| `LIB-2` | Agree | A stale handle must not reach another entry |
| `LIB-3` | Agree | The first program stays without a `defer` |
| `LIB-18` | Agree | raylib holds one window |

## The ledger

The counts match the rows: 98 core, 29 library, 22 later and 54 dropped.
Four rows disagree with the specification:

- "Developer notes `//#`" reads dropped. The later list holds `anti doc
  --dev`, so the notes are later with it.
- "One descriptor per class and per struct" reads library. The compiler
  writes the shapes by `J-1`, so it is core.
- "Lock order checked at compile time and in dev mode" reads dropped. D5
  leaned to keep the dev-mode record, and the first design put it on the
  later list. No rule or later item names it now. Eddie should see the drop.
- "`for x in e`, `for x in &e`" reads "Unchanged". `S-19` limits `&e` to
  slices and arrays, and v1 lent through iterators too. "Changed" is right.

## The changes that matter

1. Close the hole of `M-14`: a local reference stands at a lent parameter only
   as the argument itself.
2. Make the exit of a block one stack of defers and class values, in the
   order they appear.
3. Make the chunks of `parallel` independent of the pool.
4. Ask Eddie to order the reader without `construct` against `T(args)`.
5. Tie the `G-7` flag to the digest, and state that a copy never copies a
   module variable.
6. Narrow `L-12`, so `Shape` and the spec's own example stand.
7. Settle the smaller gaps: `C-10`, `M-12` for literals, the non-owning
   collection in JSON, an enum in `{}`, `?*I`, `P-5`, `M-18` and the unmarked
   choices.
8. Drop the six options of `TOOL-12` and the public `shape_of`, or give each a
   reason.

The specification is ready for Eddie's review once changes 1 to 3 are made.
Each is a rule edit. Change 4 is a question for Eddie, and the rest can go to
him as notes beside the review.
