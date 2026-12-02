# Second review of the v2 core design

The review of version 2 of `build/v2/design-core.md`. It checks the draft
against `docs/v2-decisions.md`, follows each finding of
`build/v2/review-design.md`, attacks what the revision adds and answers the
eleven choices. The evidence is `docs/audit/tests-findings.md` and
`src/antic/sema_escape.c` at 9a576236.

## The decisions

Every answer of 2026-12-01 and 2026-12-02 is applied, and the monitor queries
of 2026-11-09 are back. Four places go beyond an answer or bend it:

- Answer 3 says the writer writes "every field" and the reader covers "every
  field kind of the core". The draft writes nothing for `?*T` without `own`
  and for function values. It refuses `*T` without `own` and `Channel`. Choice
  8 asks for this, so it is flagged, not hidden.
- Answer 3 says the reader "makes a new object with every field default". The
  draft also runs a `construct` without parameters and requires `Default`.
  That is a reasonable addition, but no answer covers it.
- Answer 2 gives interfaces to classes. The draft gives them to structs as
  well, and keeps operator hooks as constraints beside interfaces. Both extend
  the answer and belong in the choices.
- Answer 1 keeps "the check `escaping-local` of v1". v1 lends every argument of
  a call, by T193. The kept bit is a new analysis, choice 7, and the
  section below shows it is not finished.

## The earlier findings

Fixed: X1 to X4, X8, H2 apart from the type argument, and H3 to H8. Also
fixed: H10, H11, L1 to L8 and every point of the consistency list. X5 is fixed in
effect: `do { } while` goes and `do` stays for `while c do { }`. X7 is fixed by
the first option of the finding, a stated exception.

Not taken, with the reason checked:

| Finding | Reason given | Holds |
|---|---|---|
| X6, one hook | Two nested loops over one collection need two iterators | Yes |
| L9, package visibility | Answer 10 | Yes |
| Stack poisoning | Answer 1 keeps the static check | Yes, if the check is sound. It is not yet, see [The kept bit](#the-kept-bit) |
| Trap at the match limit | One result in every mode | Yes. The result is a silent "no match", and the specification must say so in the text of `find` |
| Group names checked | The 2,560 lines of R6 | Yes for v2.0. It is Eddie's must-have, so choice 4 stays a question |

Still open:

- H9, the hidden calls. The list of seven misses three. They are the close of
  the window at the end of `frames()`, the update of `Music` by that loop and
  the dev-mode trap on a change count. Add the three, or fold them into "the library loop".
- H2, a class as a type argument. Choice 3 keeps the refusal, and the draft's
  own save example breaks it, see [A class as a type argument](#a-class-as-a-type-argument).

## New hidden complexity

### The kept bit

v1's `escaping-local` took eight fixes, T193, T197, T198, T199, T237, T384,
T385 and T386. Its DESIGN comment ends: "The check refuses only what it
proves, and the run-time checks keep the rest". In v2 no run-time check covers
frames, so the bit must be sound. Five cases are not settled.

Returning is not storing. The draft marks a parameter kept when its function
"stores or returns it". `self` is a pointer parameter. Take this program:

```anti
class Counter
{
	v: int = 0,

	pub fn at(self) -> *int { return &self.v; }
}

fn bad() -> *int
{
	let c = Counter { };
	return c.at();
}

fn word(buf: []byte) -> str
{
	return text.trim(text.from_bytes(buf));
}
```

If a returned part marks `self` kept, then `c.at()` and every getter of a
local class value are refused. If it does not, `bad` returns a pointer into
its frame. The same split decides `text.trim(text.from_bytes(local[0..n]))`:
refused, or a view of the frame that escapes unseen. Change: two bits per
pointer parameter. "Stored" refuses a local reference. "Returned" makes the
result carry the reference of the argument, so the caller tracks it as v1's
`root_of` does.

Calls through a table. Every function with `self` of a class dispatches, and
an interface function has no body to infer from:

```anti
interface Registry
{
	fn add(self, e: *Enemy);
}

fn spawn(r: *Registry)
{
	let e = Enemy { };
	r.add(&e);
}
```

An implementation of `add` that stores `e` makes this an escape. If an
abstract or interface function counts as kept, `Sink.write(local[0..n])` is
refused, and the format values stop working. Change: an interface or
abstract function lends each pointer parameter. An implementation or a
`concrete fn` that keeps one where the replaced function lends it is refused.
A registry that stores is then a class, not an interface. Eddie should see
that cost.

Literals. `visit(fn(p) { saved = p; })` stores the parameter into a captured
local of the outer frame. Change: a literal that stores a pointer parameter
into a capture keeps it, so it is refused as a function value.

Recursion. Mutual recursion inside a module needs the least fixed point,
starting from "not kept". Change: write that in the rule.

Versions. The bit changes when a body changes, with no change of the
signature. A dependent built against the old bit then passes a frame pointer
to a function that now stores it. That is the case of T248 to T250. Change:
the reader of a library file compares the bits of every function it calls,
as it compares the signatures.

### Handles

An index and a generation fix stale handles and double joins. Two new points:

- A handle holds no pointer, so it is sendable. A worker can then call
  `ping.play()` or draw through a `Window`, and the runtime tables and raylib
  run on two threads. Change: a handle type of the standard library is not
  sendable, and the specification names the few that are.
- The first program never unloads `ping`. Dev mode "reports the handles open
  at exit", so `anti run` prints a report for the first program. Change: add
  `defer ping.unload();`, or say that sounds and music close at exit without
  a report.

### Interfaces and two-word pointers

The two-word pointer holds. Three rules are missing:

- `as?` from an interface pointer. `d as? *Circle` where `d: *Drawable` may
  point at a `Label` struct. The draft says `as?` "takes an interface pointer
  whose object is a class", which the compiler cannot know. Change: every
  table carries the type id of its type, and `as?` gives `none` for a struct.
- `as?` to another interface, `d as? *Text`. That needs a table per type and
  interface at run time, a smaller class registry. Change: build it in the
  whole-program pass and say so, or refuse `as?` to an interface.
- Constraints. A class is no type argument, so `fn draw_all<T: Drawable>(xs:
  []T)` takes structs alone, unless `*Circle` meets `Drawable`. Change: a
  pointer to a class meets the interfaces of its class.

### A class as a type argument

The rule breaks the draft's own code and the concurrency library:

- `json.read<Level>(...)` passes the class `Level` as a type argument.
- `Locked<List<int>>` and `Channel<List<Job>>` are refused. `Locked` can
  then guard plain data alone, and a shared work queue has no form.
- `Map<str, List<int>>` needs `*List<int>`.

A class value inline in a field of a class is allowed by rule 2. What a class
argument must avoid is a copy: by value, as a result, in a `?T` or in an array
that grows. Change: a type parameter that the generic reaches only in place,
as an inline field of a class or behind `*T`, takes a class. The checker
proves it on the generic body. `Locked<T>`, `json.read<T>` and `shape_of` meet
it, and `List<T>` and `Map<K, V>` do not.

### Format values

`Format`, `Sink` and `Text` hold. Two gaps:

- `{x:08}` on a value of `Text`. `to_text(self, out)` takes no specification.
  Change: a specification stands on numbers and `str` alone.
- `f"{try g()}"` is no place of a failing call. Change: say it is refused.

`Text` is met by numbers and by every class without `implements`, while a
struct must write it. That exception is fine and needs a line in the rules.

### Save and load

- The rule for `*T` without `own` refuses a whole class for one back pointer,
  `game: *Game`. No mark skips a field. Change: the message names the field and
  offers `?*T` or `json.Custom`. Refuse the type only where a copy of
  `json.write` or `json.read` reaches it.
- `own *T` reads a class that `$type` names. A class below the field type with
  a `construct` of parameters cannot be made. Change: the whole-program pass
  leaves it out of the classes the reader may make, and the read fails on
  its name.
- The shapes and the classes below a type are a scoped class registry, the
  machinery R5 removed. It is fine, and the ledger should say it returns.

### Owning collections of text

Rule 4 says `own` on a collection "frees the pointers and texts it holds".
Rule 1 tells a program to put texts in an `Arena`. Take one list:

```anti
names.push("Bob");
names.push(arena.copy(line));
names.push(text.format(f"player {n}"));
```

`delete` of the owner frees all three, a literal and memory of the `Arena`
among them.
Dev mode reports a bad free, and release crashes. Change: no text type says
"owned", so state the rule in the specification, and have `text.copy` of a
literal give heap text.

### Smaller points

- "A module variable of a pointer type starts as `none`" holds for `?*T`
  alone, since `*T` never holds `none`. Change: a module variable of pointer
  type is `?*T`.
- `Vec2 { x: 3.0 } + Vec2 { y: 4.0 }` passes `self` as a pointer to a
  temporary struct. Change: say a struct temporary has an address for the
  statement.
- `defer` and the end-of-block teardown of a class value need an order.
  Change: the defers run first, then the class values, last made first.

## The choices

| Choice | Answer | Reason |
|---|---|---|
| 1. No `try { }` | Agree | `try` keeps one meaning, and nothing uses the block |
| 2. `T(args)` or `T { }` | Agree | One way per class, and a literal cannot skip `construct` |
| 3. No class as a type argument | Disagree | It breaks `json.read<Level>` and `Locked<List<T>>`. Allow the in-place use |
| 4. Group names unchecked | Agree for v2.0 | The cost is measured. Eddie should confirm, since it narrows a must-have |
| 5. No match at the limit | Agree | One result. The text of `find` must name the silent case |
| 6. Type names as identifiers | Agree | Fewer words, and `c.int` cannot be mistaken for `int` |
| 7. The kept bit | Agree with changes | It needs the two bits, the table rule, the literal rule and the version check |
| 8. `*T` refused, `?*T` as nothing | Agree with a change | Refuse the type only where save and load reach it, with a message that offers `?*T` |
| 9. No `do { } while`, no `fallthrough` | Agree | One and zero uses |
| 10. A worker names no module variable | Agree | It is cheap. The specification must not present it as race freedom |
| 11. `fs.close` cannot fail | Agree | A write error then shows at `flush` alone, so the rule tells a writer to `try f.flush()` |

## The changes that still matter

1. Finish the kept bit. It needs two bits, stored and returned, and lending for
   table calls with a check of each implementation. It also needs the rule for
   literals that store into a capture, the fixed point and the version check.
2. Let a class be a type argument where the generic reaches it in place. That
   ends the contradiction with `json.read<Level>` and gives `Locked` a
   collection.
3. Make the handles of the standard library not sendable.
4. Give every interface table a type id, and settle `as?` to an interface and
   the constraint on `*Class`.
5. Settle the small rules. They are the first program's open sound, owning
   collections of text and `?*T` module variables. The others are format
   specifications on `Text`, the order of defers and teardown, and the three
   hidden calls.

The draft is ready for the specification writer once changes 1 and 2 are
decided. Each one changes a rule the specification must state. Changes 3 to 5
can be settled while the specification is written.
