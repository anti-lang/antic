# Review of the v2 core design

The simplicity review of `build/v2/design-core.md`. It attacks the draft from
four sides, then checks its consistency. Each finding names the section of
the draft, the problem, the evidence and a change. The evidence comes from
`docs/audit/tests-findings.md`, the two reports of 2026-12-01,
`build/v2/anatomy-compiler.md` and the v1 sources at 9a576236.

Contents:

- [Verdict](#verdict)
- [Too much](#too-much)
- [Hidden complexity](#hidden-complexity)
- [Too little](#too-little)
- [The must-haves](#the-must-haves)
- [Internal consistency](#internal-consistency)
- [The five changes that matter most](#the-five-changes-that-matter-most)
- [Questions for Eddie](#questions-for-eddie)

## Verdict

The draft cuts in the right places. Four of its rules each remove a product
of contexts that v1 paid for in findings. They are values that own nothing,
class values that never move, closures as arguments alone and the four places
of a failing call. Three rules
are not finished, and each reopens a v1 chain in a new form:

- An `f"..."` that lives until the end of its statement dangles wherever a
  call stores its argument.
- Class values live in frames and are reached through `&x`. The memory checks
  of v1 do not check frames, so the main new risk of rule 2 goes unseen.
- A function type means a different thing in a parameter, a field and a type
  argument. `List<fn(int)>` and `thread.start` break the closure rule and the
  claim that the compiler refuses a data race.

The core also leaves out what a command-line tool and a text processor need
first: standard input, the text functions and a sort.

## Too much

Each row meets at least two of the four tests of the feature review.

| Id | Section | Problem | Evidence | Change |
|---|---|---|---|---|
| X1 | Errors | `try f()` forwards and `try { } catch` handles. One word carries two opposite meanings, and the block is a second way to write `catch` | D8 found no use of `try { }`. Tests 1 and 2 | Drop the block. A handler per call stays |
| X2 | Classes | `is`, a checked `as` and `as?` are three type tests. `as` is also the unchecked view of `p as *U` | The ledger keeps views. A pointer cast then has two safety levels under one spelling | Keep `as?` with `if let` as the one class test. `as` keeps numbers and views of non-class pointers. `is` leaves the reserved list |
| X3 | Classes | `T { fields }` and `T(args)` both make a class value. The draft does not say whether a literal runs `construct` | `Circle { r: -1.0 }` skips the check of `construct` in the draft's own example | A class with a `construct` is made by `T(args)` alone. A class without one is made by `T { }` alone |
| X4 | Functions | A field `?fn(int)` holds a named function with no context. With no module variables such a callback reaches no state | `Button.on_click` in the draft. R7 names an object of an abstract class as the replacement | Keep function fields for C and for tables of named functions. Write the abstract-class object as the form of a stored callback |
| X5 | Keywords | `do` keeps `do { } while`, a second loop form | The v1 overview: "Everything else is a while" | Drop `do { } while`. Keep `do` only if `while c do { }` needs it |
| X6 | Classes | `iter`, `next` and `value` are three hooks for one protocol | v1 `graphics.Window` needs `next` and `value` for one loop | One hook, `next(self) -> ?T`, and `?*T` for a lending loop |
| X7 | Values | `int` and `byte` stay as second names while `uint` and `float` go | Principle 2 | State the two exceptions in the specification, or drop them |
| X8 | Keywords | `fallthrough` is a second way to share an arm body, with no measured use | No count in the feature review | Drop it, or measure its uses in `src/std/` first |

## Hidden complexity

### Pointers into frames

The draft says dev mode traps "a pointer to a returned frame". v1 does not.
"Neither the frame of a function nor a global carries poisoned bytes," says
`src/antic/memcheck.c`. Rule 2 makes a pointer into a frame the normal way to
reach a class value. This program passes every check of dev mode:

```anti
class Enemy
{
	pub hp: int = 10,
}

fn spawn(list: *List<*Enemy>)
{
	let e = Enemy { };
	list.push(&e);
}
```

The list holds a pointer into a dead frame. The same holds for `thread.start`
with `&hits` and no `join` before the block ends. The memory checks are also
missing on one target and report no leaks on another.

Change: keep a static refusal of `&local` stored in a field, an element, a
result or a worker argument that outlives the block. v1 has one in
`sema_escape.c`, 1563 lines with 8 findings, already in the rewrite group. The
other option adds stack poisoning to the memory checks. It needs a
measurement first.

### The four memory rules

The rules settle bytes and teardown. They leave these cases open:

- A struct that holds heap text. `struct Item { name: str }` in a
  `List<Item>`, each name from `text.copy`. `delete(list)` frees no name, and
  no form lets a struct own. Every program writes the loop. Change: say so in
  the rules, and give `anti.mem.Arena` a `copy(s) -> str`, so a set of texts
  frees in one call.
- The types of an `own` field. `own name: str`, `own cells: []f32` and
  `own enemies: List<*Enemy>` are not settled. Change: `own` takes `*T`,
  `?*T`, `[]T` and `str`. A collection of pointers frees its elements through
  an explicit `delete_all`.
- An array of class values. `for s in scores` copies a class value, so it is
  refused, and `for s in &scores` is not designed. `alloc [n]Circle` with a
  `construct` that takes `r` or may fail is not settled. Change: an element of
  class type needs a `construct` without parameters that cannot fail.
- A temporary class value. `Score { }.add(5)` and `use(&Score { })` are not
  settled. Change: a class literal stands only in the three places of rule 2.
- A class as a type argument. `Map<str, List<int>>` is refused, since `List`
  is a class. Grouping then needs `Map<str, *List<int>>` and a delete per
  list. Change: none, but the specification shows the pattern.
- Assignment. `c = Circle(3.0)` to a class `let` is not settled. Change:
  refuse it.

### Function values

The draft does not say where the rule "a parameter of function type is never
stored" is checked. Three cases break it:

```anti
fn collect(handlers: *List<fn(int)>)
{
	let total = 0;
	handlers.push(fn(x) { total += x; });
}

fn race(job_count: int) -> int
{
	let total = 0;
	let job = thread.start(fn(n) { total += n; }, job_count);
	return total;
}
```

The first stores a closure through the body of a generic `push`, whose `T`
is not known to be a function. The second passes a literal that captures a
local by reference to another thread. `thread.start` itself must store its
function in the `Job`, which the rule forbids its own library.

A third gap: the draft has no `fn(A) -> R may fail`. A `try` inside the
literal of `each` or of `Locked<T>.with` has nowhere to go.

Change: a type argument is never a function type. `worker` is part of a
function type, `worker fn(A) -> R`, and `thread.start` and `thread.parallel`
take a named worker alone. Add `fn(A) -> R may fail`, as v1 had, or refuse a
failing call in a literal that has no handler.

### The text of an `f"..."`

Principle 4 promises a fixed set of places for an `f"..."`. The draft never
lists them. "Lives until the end of its statement" gives three use-after-free
bugs that no rule refuses:

```anti
fn label(names: *List<str>, n: int) -> str
{
	let s = f"{n} items";
	names.push(f"player {n}");
	return s;
}
```

`io.println(f"...")` and `names.push(f"...")` are both calls that take a
`str`. Without `keep`, which v2 drops, no type tells them apart. The rule also
allocates in every frame that draws a score, against the rule of
`docs/notes/graphics.md` that a frame allocates nothing.

Change: an `f"..."` is a capturing literal that writes into a
`text.Builder`. Its type is `text.Format`, which a `str` also converts to.
It stands where a function literal stands, as an argument, so the closure
rule covers it. `io.println`, `f.text` and `text.copy` take a `text.Format`.
`text.copy` gives the owned text. No hidden allocation remains, and `f.text`
writes into a buffer it reuses.

### Failing calls

- The draft's own `load` writes `defer f.close();`. In v1 `fs.close` is
  `may fail`, `src/std/anti/fs.anti:118`, and a defer is none of the four
  places. Change: a failing call in a `defer` takes `catch`, and `try` is
  refused there, as in v1.
- A `try { }` block "needs no mark of its own". If that lifts the four places
  inside the block, T186 to T450 return. Change: drop the block, X1.
- `total += try f();`, `yield try fallback();` and an arm of a `switch` are not
  listed. Change: list them, or refuse them.

### Data races

"The compiler refuses a data race" is not true of the draft. Beside the
literal of `thread.start` above, four cases pass the checks:

- `Channel<*Node>`: both ends write the same node.
- `Locked<T>.with(fn(v) { saved = v; })`: the pointer leaves the lock through
  a captured local.
- `thread.start(work, chunk)`: `main` keeps writing the slice while the job
  reads it. `parallel` waits, `start` does not.
- "Plain data" is undefined. A chunk of a struct that holds `*T` or `str`
  shares memory.

Change: define a sendable type as one that holds no pointer, slice, `str` or
function, or is one of the three types of `anti.thread`. A worker parameter,
`Channel<T>` and `Locked<T>` take a sendable `T`. `start` takes no slice. The
specification then claims what the compiler checks, worker arguments and
nothing more, and leaves "refuses a data race" out.

### Generics in library files

The draft keeps the v1 mechanism, copies made from checked trees, and adds
the private functions a generic reaches. It does not say what happens when
two library files carry two versions of one tree. T247 to T251, all severe,
are that case: the read passed and the program called the wrong code. A
copied private function also collides with the original in its module's
object, and a dev build marks both link-once.

Two more gaps:

- Literals in inference. T074, T176, T234 and T435 are one chain of literals
  beside a type parameter. The first program calls `math.clamp(x, 0.1, 0.9)`
  with `x: f32`. Change: a literal takes the type the other arguments fix. A
  call of literals alone takes `int` or `f64`.
- `f"{x}"` for `x: T`. No constraint gives `to_text`, so a generic container
  cannot print an element. Change: add the hook `text` as a constraint, or
  refuse it and say so.

Change for the versions: the symbol of every copy and of every copied private
function carries the digest of its tree. `anti build` refuses two library
files that name two digests of one generic.

### Handles in place of class values

A class value cannot be returned, so `graphics.open`, `audio.tone`, `fs.open`
and `thread.start` give struct handles. The library's resources never get a
`destruct`, and a handle copies as bytes:

```anti
let ping = audio.tone(880.0, 0.08);
let copy = ping;
copy.unload();
ping.play();
```

The sound's memory belongs to the C runtime, which the memory checks do not
instrument. A second `join` through a copy of a `Job` escapes its trap the
same way.

Change: every handle of the standard library is an index and a generation into
a table of the runtime. Dev mode traps a stale handle, and reports the handles
still open at exit beside the leaks. One rule covers the window, sounds,
files, textures and jobs.

### Smaller traps

- Principle 3 says "no hidden call". Yet operators, iteration hooks and the
  `destruct` at the end of a block are hidden calls. So are the delete of a
  handled error, the patterns compiled before `main` and the lazy audio device.
  Change: write the closed list, and let each entry have its test.
- `str` is "NUL-terminated outside its length". `s[2..5]` and `m.text` cannot
  be. Change: only literals and the texts of `text.copy` carry the NUL. C gets
  `text.to_c(s)`.
- "A module holds no variables", yet `anti.graphics`, `anti.audio` and the
  hash seed keep state for the whole program. Change: say that the state of
  the standard library lives in the runtime. Say how `graphics.open` sees
  `anti test`: a flag of the runtime that `anti test` sets.

## Too little

| Id | Need | Gap | Change |
|---|---|---|---|
| L1 | A filter reads standard input | `anti.io` has `print`, `println`, `eprint`, `eprintln` and `exit` alone, as v1 | Add `io.read_all` and a line reader, both `may fail` |
| L2 | A text processor splits and trims | v1 `anti.text` has `equal`, `slice`, `find_byte` and `parse_int`. The only split is a pattern | Add `find`, `split`, `trim`, `starts_with`, `ends_with`, `join`, `lower`, `upper` and a loop over chars |
| L3 | A tool sorts | No sort in the core | Add `sort<T: lt>(xs: []T)` and `sort_by(xs, less)` to `anti.collection` |
| L4 | A game saves its state | No serialize, and `anti.json` and `anti.toml` wait. v1 `anti.json` writes and finds one member, nothing more | Move into v2.0 a library writer and tree reader of JSON over the scanner of `src/rt/json.c`. No reflection, no language |
| L5 | A game holds its assets | Workable: a class value `Game` in `main` with `own` fields and `*Game` passed down | Write this pattern into the specification as the answer to "where does state live" |
| L6 | A game draws sprites and text | The table of `anti.graphics` names window, canvas, colours, input and the recorder. No textures, images or fonts | Add them from v1, as handles of [Handles](#handles-in-place-of-class-values) |
| L7 | A game finds its files | No directory of the program | Add `os.program_dir()` |
| L8 | Tests of a program with sound | No recorder for audio | Under `anti test` audio is silent and records `play` |
| L9 | A library of two files | `internal` goes, so a helper shared by two files becomes `pub` | A question for Eddie |

Saving through views of plain structs also fails today. The draft has
`p as *U` for pointers and no view of a slice as `[]byte`. With L4 that is
not needed.

## The must-haves

The syntax of v1 survives. The examples read as v1 programs, minus `?.` and
the method sugar.

Pattern literals: the draft checks the syntax alone and drops groups as
fields. `m.group("yaer")` then gives `none` at run time, so "literals the
compiler checks" means less than in v1. The match limit gives no match in
release and a trap in dev mode, a different result from one source. Both are
Eddie's call.

Graphics and audio: no setup holds, and the modules ship with every package.
Two points:

- `graphics.open(title, opts)` drops `w.start(title)` and the monitor queries
  before it. Q3 and Q4 of "Answers of 2026-11-09" let those in, and Q2 of the
  second set built on them. The draft reopens a settled answer without saying
  so. Change: keep `width`, `height` and a monitor query before the window
  opens, or ask Eddie.
- "Builds and runs on every target" is not checkable on the Mac. Change:
  "links for every target, and runs in the suite of the Mac".

The first program is correct against the rest of the draft, with three
conditions:

- `math.clamp(x, 0.1, 0.9)` needs the literal rule of
  [Generics in library files](#generics-in-library-files).
- `open`'s default `graphics.Options { }` must count as a constant expression.
- `audio.tone` and `play` cannot fail. On a machine without a device the
  sound is silent, and the specification must say so.

## Internal consistency

- Concurrency calls `worker` "one contextual word". The keyword list makes it
  reserved.
- Values allows "a constant default" for a field. Generics writes
  `items: List<T> = List<T> { }`.
- Errors writes `defer f.close();`, a failing call outside the four places.
- `for i, x in xs` and `for (a, b) in xs` stand side by side.
  `for i, (a, b) in pairs` is not settled.
- The ledger marks these core, and the draft designs none of them: `switch`
  with `fallthrough` and on `str`, `for x in &e`, `Changes` and `Watch`,
  `allow`, `assert`, `size_of`, `by`, the views `p as *U` and the lines of
  `-g`. Principle 6 needs each before the specification.
- The ledger row of channels reads "library, later". The library table puts
  `Channel<T>` in the core. Write "Channel core, select later".

## The five changes that matter most

1. Make an `f"..."` a writer literal of type `text.Format` that stands as an
   argument alone. It removes the dangling text and the hidden allocation.
2. Refuse `&local` that outlives its block, with the escape check of v1. Rule 2
   makes such pointers normal, and dev mode does not see them.
3. Give function types one meaning. No function type as a type argument,
   `worker fn(A) -> R` as the type `thread.start` takes, and
   `fn(A) -> R may fail`. Narrow the race claim to sendable worker arguments.
4. Make every handle of the standard library an index and a generation, checked
   in dev mode and reported at exit.
5. Fill the library for ordinary programs: standard input, the text functions,
   sort, textures and fonts, and a JSON writer and reader.

## Questions for Eddie

These are new, or change a question of the draft.

1. An `f"..."` as a `text.Format` argument, in place of a text that lives
   until the end of its statement. Changes Q10.
2. A static refusal of a pointer to a local that outlives its block, or the
   gap accepted, or stack poisoning at a measured cost. Adds to Q1 and Q2.
3. The race claim narrowed to sendable worker arguments, or an analysis
   designed for the full claim. Adds to Q8.
4. Pattern literals: the syntax alone, or the group names checked too.
5. The window: keep the monitor queries and the size fields of "Answers of
   2026-11-09", which the draft drops. Changes Q9.
6. Save and load in v2.0: a JSON writer and reader in the core library, or
   the later list.
7. `try { }` blocks dropped, so `try` keeps one meaning.
8. `T { }` for a class without `construct`, and `T(args)` for one with it.
9. A class refused as a type argument, so `Map<str, *List<int>>` with a delete
   per list. Accept the cost, or design an exception.
10. A visibility for the files of one package, or `pub` and the module alone.
