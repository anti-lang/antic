# Anti v2 core design

The second version of the design of the core of Anti v2. It applies Eddie's
decisions of `docs/v2-decisions.md` and the findings of
`build/v2/review-design.md` that the designer accepts. A decision of
`docs/v2-decisions.md` binds this document wherever the two differ. The
specification writer turns it into rules.

The numbers come from `docs/reports/2026-12-01-feature-review.md`,
`docs/audit/tests-findings.md` at 9a576236 and the two anatomies in
`build/v2/`.

Contents:

- [Purpose and principles](#purpose-and-principles)
- [Values and types](#values-and-types)
- [Memory and ownership](#memory-and-ownership)
- [Functions and function values](#functions-and-function-values)
- [Classes, interfaces and the object model](#classes-interfaces-and-the-object-model)
- [Statements](#statements)
- [Errors](#errors)
- [Text and format values](#text-and-format-values)
- [Generics](#generics)
- [Save and load](#save-and-load)
- [Concurrency](#concurrency)
- [Modules, library files and C](#modules-library-files-and-c)
- [Regular expressions](#regular-expressions)
- [Graphics and audio](#graphics-and-audio)
- [Standard library of the core](#standard-library-of-the-core)
- [Tooling](#tooling)
- [Keywords](#keywords)
- [The v1 features](#the-v1-features)
- [The later list](#the-later-list)
- [Review findings not taken](#review-findings-not-taken)
- [Choices for Eddie to confirm](#choices-for-eddie-to-confirm)

## Purpose and principles

Anti v2 is a compiled language with C layout for a small team that writes
games, tools and simulations. One install builds one source for every target
antic supports, with graphics, audio and regular expressions in the box and no
setup. It gives the control and speed of C in a language that fits in one head.

The seven principles:

1. Library before language. The core holds at most 45 reserved words and 15
   contextual words, and a new word needs Eddie's decision.
2. One way to write each thing. `int` for `i64` and `byte` for `u8` are the
   one stated exception, since programs write them most.
3. C layout, and no hidden allocation. The compiler adds a call in seven
   places alone, each with its test: an operator hook, an iteration hook, a
   `destruct` at the end of a block or in `delete`, the delete of a handled
   error, the patterns compiled before `main`, `to_text` inside an `f"..."`,
   and the audio device opened at the first sound.
4. Special forms stand in fixed places. A failing call stands in the four
   places of [Errors](#errors). A function literal and an `f"..."` stand as
   arguments alone. A class value is made in the three places of
   [Memory and ownership](#memory-and-ownership).
5. Dev mode checks what the runtime can see, and release runs without the
   checks. `anti run` and `anti test` add the memory checks, and
   `anti build --release` never has them.
6. A feature is complete or absent. It works across library files, in
   generics, in dev and release, in the C header and in save and load where
   those apply.
7. One source gives one result on every target: one NaN, one libm, the
   integer results of ARM64 in release, the same graphics units.

Prior art: from Zig, `defer`, explicit allocation and `try` at the call. From
Odin, graphics and audio that ship with the compiler. From C3, C syntax kept
with a failing result marked at the call. From Go, type names as identifiers,
one formatter and interfaces met by a two-word pointer. From Swift, `?T`,
`if let`, `let ... else` and `??`. From Rust, monomorphized generics whose
constraints are interfaces. From Jai, games first with data in plain structs.
The borrow checker of Rust is left. v1 built a smaller one, and its cost is
measured under [Memory and ownership](#memory-and-ownership).

## Values and types

- Integers `i8 i16 i32 i64 u8 u16 u32 u64`, with `int` and `byte`. Floats
  `f32 f64`. `bool`. `char`, a 32-bit Unicode scalar.
- `str` is a read-only view of UTF-8, a pointer and a length. A literal and a
  text of `text.format` or `text.copy` carry a NUL after their length. A part
  `s[2..5]` carries none, and C gets `text.to_c(s)`.
- Fixed arrays `[N]T` with a constant `N`. Slices `[]T`, a pointer and a
  length. `a[lo..hi]` with both bounds.
- `struct` with C layout. A field takes a constant default. A struct body
  declares functions, whose `self` is a pointer to the value.
- `union` with C layout. `packed`, `align(N)` and bitfields stand on `struct`
  and `union` alone.
- `enum` over `c.int` or a named integer type, with functions and constants.
- Tuples `(int, str)`, made as `(a, b)`, read as `t.0`, taken apart by
  `let (a, b) = e;` and `for (a, b) in xs`.
- `*T` never holds `none`. `?*T` may and stays one pointer. `?T` of a value
  type is the value and a flag byte. Narrowing, `if let`, `let ... else` and
  `??` work on both.
- Function types, see [Functions and function values](#functions-and-function-values).
- No implicit conversion between numbers. `x as T` converts a number, and
  `p as *U` views a pointer to plain data as another. Dev mode traps an
  overflow of `+ - *`. `+% -% *%` wrap in every mode.
- The type names are identifiers that `anti.lang` declares. The C types live
  in `anti.c` as `c.int`, `c.long` and `c.size_t`.
- Variants are on the later list.

```anti
import anti.io;
import anti.math;

struct Vec2
{
	x: f32 = 0.0,
	y: f32 = 0.0,

	operator fn add(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x, y: self.y + o.y }; }

	pub fn length(self) -> f32 { return math.sqrt(self.x * self.x + self.y * self.y); }
}

fn find(xs: []int, v: int) -> ?int
{
	for i, x in xs {
		if x == v { return i; }
	}
	return none;
}

fn main() -> int
{
	let xs: [4]int = [3, 5, 7, 9];
	let at = find(xs[0..4], 7) ?? -1;
	let i = find(xs[0..4], 5) else { return 1; };
	let v = Vec2 { x: 3.0 } + Vec2 { y: 4.0 };
	io.println(f"{at} {i} {v.length()}");
	return 0;
}
```

A literal beside a type parameter takes the type the other arguments fix, so
`math.clamp(x, 0.1, 0.9)` with `x: f32` is a call of `clamp<f32>`. A call of
literals alone takes `int` or `f64`. That rule ends the chain T074, T176,
T234 and T435.

## Memory and ownership

Memory is explicit, by answer 1 of 2026-12-02. Five rules hold it:

1. Values own nothing. Numbers, structs, tuples, arrays, slices, `str`, `*T`,
   interface pointers and `?T` copy as bytes. The compiler never frees one. A
   struct that points at heap text frees nothing, so a set of texts goes into
   an `anti.mem.Arena` with `arena.copy(s)` and ends with it.
2. A class value stays where it is made. It is made in three places: a `let`,
   a field of a class and an element of an array or of an `alloc`. It is
   never copied, moved, returned or assigned, and `Score { }.add(5)` is
   refused. Code reaches it through `*T`, and `x.f()` passes `&x`. Its
   `destruct` runs at the end of its block or when its holder ends. A struct,
   a tuple, a `?T` and a type argument never hold a class value. An element
   of class type needs a class whose `construct` takes no parameters and
   cannot fail.
3. The heap is `alloc` and `delete`. `alloc T { }` and `alloc T(args)` give a
   `*T`, `alloc [n]T` gives a `[]T` of default elements, and `delete(p)` runs
   the teardown and frees. `defer` runs a statement at every exit of a block.
4. `own` on a field of a class decides what `delete` of the object frees. It
   stands on `*T`, `?*T`, an interface pointer, `[]T`, `str` and a collection.
   On a slice or a collection it frees the pointers and texts it holds as
   well. The compiler writes one teardown per class: its `destruct`, then its
   `own` fields, then its inline class fields, then its base.
5. The check `escaping-local` refuses a pointer to a local that outlives it,
   by answer 1 of 2026-12-02. A local reference is `&x` of a local or a
   parameter, of a part of one, and a slice of a local array.

The fifth rule refuses a local reference that is returned. It refuses one
stored into a field, an element or a module variable, or bound to a local of
an outer block. A local reference passed to a call goes on to the parameter it lands
in. The compiler marks a pointer parameter as kept when its function stores
or returns it, or passes it to a kept parameter. A library file carries the
mark, one bit per parameter, and each generic copy computes its own. A local
reference at a kept parameter is refused:

```anti
import anti.collection.{List};

class Enemy
{
	pub hp: int = 10,
}

fn spawn(list: *List<*Enemy>)
{
	let e = Enemy { };
	list.push(&e);
	list.push(alloc Enemy { });
}
```

antic refuses the first `push`, since `push` keeps its argument and `e` ends
at the brace after it. The second `push` passes a heap object, which the
list's owner frees through `own`.

A function whose pointer parameter is kept is no function value, so a call
through a function value never keeps a local reference. The memory checks of
dev mode cover the heap: use after free, double free, access outside a block
and every leak at exit. The escape check covers frames, which the memory
checks of v1 leave unpoisoned.

State that lives as long as the program is a class value in `main`, such as
`let game = Game { };` with `own` fields, passed down as `*Game`, or a module
variable. A map of lists is `Map<str, *List<int>>` under `own`, since a class
is no type argument.

The reason for the model: at least 33 of the 117 severe findings of v1 name
an owning value torn down twice or never. It stood in a tuple, behind `??`,
as a temporary, in a `dispatch` or in a generic copy. Rules 1 and 2 remove that
product. The compiler inserts a teardown in two places alone.

Drops: `own` on parameters and locals, the move checker, `dup`, `take`,
`destroy`, `lent`, `keep`, `transient`, `Shared<T>`, `free`, `alloc(T, n)`,
allocator arguments, and the delete that `=` into an `own` field did.

## Functions and function values

- `fn name(a: T, b: T = 2) -> R { }`. A default is a constant expression. No
  overloading, no named arguments. `-> never` marks a function that does not
  return.
- A function type is `fn(A) -> R`, `fn(A) -> R may fail` or
  `worker fn(A) -> R`. A value of the first two is two words, the code and a
  context. A named function has an empty context.
- A function literal `fn(x) { }` takes its types from its parameter and
  captures the locals it names by reference. It stands as an argument alone.
- A parameter of function type is called or passed on as an argument. It is
  never stored, returned or captured by a literal that is stored.
- A field, a module variable and a result of function type hold a named
  function, or `none` in a `?fn`. They serve tables of functions and C
  callbacks. A callback that keeps state is an object of a class that
  implements an interface.
- A value of type `worker fn` is always a named worker, so a library may
  store it. A function literal is never a worker.
- A function type is no type argument, so `List<fn(int)>` is refused.
- In an `extern fn` or an `export fn` a function type is a C function
  pointer, and a named function alone passes there.

```anti
fn each(xs: []int, f: fn(int) may fail) may fail
{
	for x in xs { try f(x); }
}

fn check_all(xs: []int) -> int may fail
{
	let hits = 0;
	try each(xs, fn(n) may fail {
		if n < 0 { fail "a negative entry"; }
		hits += 1;
	});
	return hits;
}
```

These rules close the five gaps the review found. `List<fn(int)>` cannot
hold a closure, `thread.start` takes a named worker, the library may store a
worker, a `try` inside a literal has a failing type to forward through, and
an `f"..."` is an argument as a literal is.

## Classes, interfaces and the object model

By answer 2 of 2026-12-02:

- `class Name inherits Base implements I, J`. One base at the start of the
  object, `anti.lang.Object` when absent, and any number of interfaces.
- `interface Name { fn f(self) -> R; }` holds functions alone, with no field
  and no body. A struct or a class implements it with `pub fn` of the same
  name and signature.
- A pointer to an interface is two words, the object and the table of its
  type for that interface. No sub-object, thunk or offset exists. The module
  of the type writes each table, and entry 0 is the teardown of the type, so
  `delete` through an interface pointer works.
- `abstract class` holds an `abstract fn`. `concrete fn` replaces an
  inherited function and keeps its visibility. Every function with `self` of
  a class stands in its table, and release devirtualizes where one body
  exists.
- Two visibility levels: `pub`, and private to the module.
- A class with a `construct` is made by `T(args)` alone, `T()` included. A
  class without one is made by `T { fields }` alone, which names its `pub`
  fields. An inline class field without a default takes `T { }` or `T()`.
- `construct` may fail, and `destruct` cannot. `self.super.construct(args)`
  is the first statement of a `construct` that needs its base.
- `p as? *T` is the one type test. It takes a class pointer or an interface
  pointer whose object is a class, and gives `?*T`. A conversion to a base or
  to an implemented interface is implicit. `==` on pointers is identity.
- `operator fn` gives `eq`, `lt`, `hash`, `add`, `sub`, `mul`, `div`, `neg`,
  `index`, `set_index`, and the two iteration hooks of
  [Statements](#statements).

`Object` gives four members, each complete for every class:

| Member | What it gives |
|---|---|
| `type_name()` | The name of the class with its module path |
| the type test | `as?` to any class or interface |
| the teardown | rule 4 of memory, run by `delete` and the end of a block |
| `to_text(out)` | writes the type name into a `*Sink`. A class replaces it |

Save and load live in `anti.json` and cover every type, so they need no
member of `Object`. Default `==` and `hash` stay on structs, tuples, arrays
and `?T`, which hold plain data. A class compares by identity unless it
gives `operator fn eq`.

```anti
import anti.io;

interface Drawable
{
	fn draw(self);
}

abstract class Shape
{
	pub x: f32 = 0.0,

	pub abstract fn area(self) -> f32;

	pub fn move(self, dx: f32) { self.x += dx; }
}

class Circle inherits Shape implements Drawable
{
	r: f32 = 1.0,

	fn construct(self, r: f32) may fail
	{
		if r <= 0.0 { fail "the radius must be positive"; }
		self.r = r;
	}

	concrete fn area(self) -> f32 { return 3.14159 * self.r * self.r; }

	pub fn draw(self) { io.println(f"circle at {self.x}"); }
}

struct Label implements Drawable
{
	text: str = "",

	pub fn draw(self) { io.println(self.text); }
}

fn main() -> int
{
	let c = Circle(2.0) catch fatal;
	let l = Label { text: "score" };
	c.move(1.0);
	let all: [2]*Drawable = [&c, &l];
	for d in all { d.draw(); }
	let s: *Shape = &c;
	if let k = s as? *Circle { io.println(f"{k.area()}"); }
	return 0;
}
```

Drops: `is`, the checked `as` of a class, `use`, `final`, `protected`,
`internal`, singletons, `static` and `mutable` fields, nested types, hooks
and tracing, reflection, the class registry, injection and plugins.

## Statements

- `if`, `else if`, `else`, and `if let v = opt { }`. `if p != none` narrows a
  name for its block.
- `switch` takes an integer, an enum, a `char` or a `str`. An arm names one or
  more values, `Dir.Left, Dir.Up => turn(),`, and `else` takes the rest. An
  arm is a statement or a block. A `switch` on an enum without `else` names
  every value. A `switch` on a `str` is a chain of comparisons.
- `while cond do { }` is the one conditional loop. `break` and `continue`
  reach the innermost loop.
- `for i in 0..n`, `for i in 0..n by 2` with a constant step that is not 0,
  and `for 0..n` without a name.
- `for x in e` gives a copy of each element, and `for i, x in e` the index as
  well, over a slice or an array. `for p in &e` gives a `*T` over a slice or
  an array. `for (a, b) in e` takes each tuple apart, and a nested form is
  refused.
- Two iteration hooks. A collection gives `operator fn iter(self) -> I`, a
  fresh iterator per loop. An iterator gives `operator fn next(self) -> ?T`.
  An iterator whose `next` gives `?*T` lends each element. A collection
  counts its changes, and dev mode traps when a loop sees the count change.
- `defer statement;` runs at every exit of its block, last first.
- `assert(cond)` and `assert(cond, "text")` vanish in release.
- `size_of(T)` is a constant of the target.
- `allow(name, "reason")` before a statement or an item silences one warning.
  A release build refuses every other warning.
- `-g` writes the line of every statement and an entry per function.

Drops: `do { } while`, with one use in `src/std/`, `fallthrough`, with none,
labels, `select`, `undo` and `unchecked`.

## Errors

- `may fail` after a signature. `fail e;` leaves with a `*Error`, and
  `fail "text";` with an error of code 0.
- A failing call carries `try`, which forwards, or `catch`, which handles. It
  stands in four places alone: as a statement, as the value of a `let`, as
  the right side of `=`, and after `return`. An arm of a `switch` is a
  statement. `total += try f();` and `yield try g();` are refused.
- Inside a `defer`, a failing call is a statement with `catch`.
- `catch e { }` ends with `yield v;` or leaves the block. `catch fatal` ends
  the program with the text of the error.
- `try` has one meaning. The block `try { } catch` goes.
- `Error` has `code`, `message`, an owned `cause`, the place `at` that `fail`
  writes, and the frames of a trace in dev mode. Libraries subclass it, and a
  handler tests with `as?`.
- The handler deletes the error it binds at every exit, unless `fail e;`
  hands it on.
- Absence is `?T` and `none`, never a failure.

```anti
import anti.fs;
import anti.io;
import anti.text;

struct Config
{
	size: int = 0,
}

fn load(path: str) -> Config may fail
{
	let f = try fs.open(path);
	defer f.close();
	let size = try f.size();
	if size == 0 { fail "empty configuration"; }
	return Config { size: size };
}

fn main() -> int
{
	let n = text.parse_int("12x") catch e {
		io.eprintln(f"bad number: {e.message}");
		yield 0;
	};
	let c = load("app.conf") catch fatal;
	io.println(f"{n + c.size}");
	return 0;
}
```

The ABI stays `?*Error f(args, R *out)`. Drops: `undo`, `catch none`,
`try { }` blocks and a failing call inside an operand.

## Text and format values

By answer 4 of 2026-12-02, an `f"..."` is a format value. Its type is
`anti.lang.Format`, two words like a function value. It stands as an
argument alone and writes into its target without allocating:

- `anti.lang` declares `interface Sink { fn write(self, b: []byte); }`.
  `text.Builder`, the standard output and the text buffer of a frame of
  `anti.graphics` implement it.
- A parameter of type `Format` takes an `f"..."` or a `str`. It is passed on
  or written into a `*Sink`, and never stored.
- `{x}` takes a value whose type meets the interface `Text` of `anti.lang`,
  `fn to_text(self, out: *Sink)`. Numbers, `bool`, `char` and `str` meet it,
  every class meets it through `Object`, and a struct implements it.
  A generic writes `f"{x}"` for `x: T` under `T: Text`.
- The format specifications of v1 stay, `{n:08}` and `{x:.2f}`.
- An owned text is `text.format(f"...")`, which the program deletes.

```anti
import anti.collection.{List};
import anti.io;
import anti.text;

fn record(best: int, names: *List<str>)
{
	io.println(f"best {best}");
	names.push(text.format(f"player {best}"));
}
```

`let s = f"...";` is refused. The list frees the text when its owner frees
it through `own`.

## Generics

- Type parameters on functions, structs, classes and interfaces, between `<`
  and `>`, with the expression rule of v1 and `>>` closing two lists.
- A constraint is an interface or an operator hook, combined with `+`:
  `T: Drawable`, `K: eq + hash`, `T: Text`. `anti.lang` declares `Float`,
  which `f32` and `f64` meet. A copy calls the functions of an interface
  constraint directly, with no table.
- A type argument is any type but a class value and a function type.
- Each use with concrete arguments compiles a copy. Dev builds mark copies
  link-once, and release merges identical ones.
- A library file carries the checked tree of every generic and of every
  private function its body reaches. The symbol of each copy and of each
  copied private function carries the digest of its tree, so two versions
  never merge. `anti build` refuses two library files that name two digests
  of one generic, the case of T247 to T251.
- The test of every generic of the standard library runs from a library file
  from the first commit.

```anti
import anti.collection.{List};

fn max<T: lt>(a: T, b: T) -> T
{
	if a < b { return b; }
	return a;
}

class Stack<T>
{
	items: List<T>,

	pub fn push(self, v: T) { self.items.push(v); }

	pub fn pop(self) -> ?T { return self.items.pop(); }
}

fn main() -> int
{
	let s = Stack<int> { };
	s.push(4);
	let top = s.pop() ?? 0;
	return max(top, 3);
}
```

Drops: `N: int`, functions of a class with type parameters of their own,
types nested in a generic, named `constraint` sets, `Number`, `type` aliases
and `export type`.

## Save and load

By answer 3 of 2026-12-02, `anti.json` saves and loads every type of the
core. The compiler writes one shape per struct and class that a copy of
`json.write` or `json.read` reaches: the name, the size, each field with its
name, offset, kind and type, and whether it is `own`. `anti.lang.shape_of(T)`
gives it. The whole-program pass adds to the shape of a class or an
interface the classes below it that a reader can make.

| Field kind | Written as | Read as |
|---|---|---|
| integers | a number | a number in range, or the read fails |
| `f32`, `f64` | a number, or `"nan"`, `"inf"`, `"-inf"` | the same |
| `bool` | `true` or `false` | the same |
| `char` | a text of one scalar | the same |
| enum | the name of the value | a name of the type, or the read fails |
| `str` | a text | new text, on the heap under `own`, in the `Arena` of the read otherwise |
| `[N]T` | an array of `N` elements | an array of at most `N`, the rest default |
| `[]T` | an array | new memory, placed as `str` is |
| struct, tuple | an object by field names, an array for a tuple | field by field |
| `?T`, `?*T` | `null` or the value | the same |
| inline class field | an object with `$type` | the class the field names |
| `own *T`, `own` interface pointer | an object with `$type` | a new object of the class `$type` names |
| `?*T` without `own` | nothing | `none` |
| `*T` without `own` | the type is refused at compile time, naming the field | |
| function value | nothing | its default |
| `List`, `Set` | an array | through `json.Custom` |
| `Map` | an object for `str` keys, an array of pairs otherwise | through `json.Custom` |
| a library handle, `Atomic`, `Locked` | `null`, the value, the value under its lock | an empty handle, the value |
| `Channel` | the type is refused at compile time, naming the field | |

A type gives its own form by implementing `json.Custom`, with
`fn write_json(self, w: *json.Writer)` and
`fn read_json(self, r: *json.Reader) may fail`. The three collections use it.

The reader, `json.read<T>(text, texts: *mem.Arena) -> *T may fail`:

1. It reads `$type` of the top object, which must name `T` or a class below
   it. `T` meets `Default`: it has no `construct`, or one without
   parameters.
2. It makes a new object with every field at its default, and runs its
   `construct` without parameters.
3. It sets each field the text names. A field the class lacks is skipped. A
   field the text lacks keeps its default.
4. The read fails on a value of the wrong kind, an integer out of range or
   an unknown enum name. It fails on a `$type` that is no class below the
   type of the field. The
   error names the path, such as `level.enemies[3].hp`.
5. On a failure it deletes what it made and returns the error.

A text of an older shape so gives a valid current object, and no version
number is written.

```anti
import anti.collection.{List};
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

class Enemy
{
	pub hp: int = 10,
	pub x: f32 = 0.0,
}

class Level
{
	pub name: str = "start",
	pub own enemies: List<*Enemy>,
}

fn main() -> int
{
	let level = alloc Level { };
	defer delete(level);
	level.enemies.push(alloc Enemy { hp: 3 });
	let out = text.Builder { };
	json.write(&out, level);
	io.println(out.text());
	let texts = mem.Arena { };
	let back = json.read<Level>(out.text(), &texts) catch fatal;
	defer delete(back);
	return 0;
}
```

```text
{"$type": "app.Level", "name": "start", "enemies": [{"$type": "app.Enemy", "hp": 3, "x": 0.0}]}
```

## Concurrency

By answer 5 of 2026-12-02, concurrency is the contextual word `worker` and
the module `anti.thread`.

A type is sendable when it holds no pointer, slice, `str`, function value or
interface pointer. Numbers, `bool`, `char`, enums, and structs, tuples,
arrays and `?T` of sendable types are sendable. `*Atomic<T>`, `*Locked<T>`
and `*Channel<T>` with a sendable `T` are sendable as well.

- `worker fn` marks a function that runs on another thread. Its parameters
  and its result are sendable. A worker of `thread.parallel` takes a chunk
  `[]T` of a sendable `T` beside them.
- `thread.parallel(items, work)` runs `work` on chunks of `items` and returns
  a `[]R` once every chunk is done.
- `thread.start(work, arg)` gives a `Job<R>` handle, and `job.join()` its
  result. Its argument is kept, so a local reference is refused there.
- `Atomic<T>` has `load`, `store`, `add`, `sub`, `swap` and `compare_swap`.
  `Locked<T>.with(fn(v) { })` holds the lock for the call. `Channel<T>` has
  `send`, `recv`, which gives `none` once closed and empty, and `close`.
- The body of a worker names no module variable.

The compiler checks every argument handed to a worker and every value sent
on a channel. It makes no claim beyond that. A function a worker calls may
still touch a module variable, and a pointer that `with` lends may leave
through a captured local.

```anti
import anti.io;
import anti.thread;

worker fn sum(chunk: []int) -> int
{
	let total = 0;
	for x in chunk { total += x; }
	return total;
}

worker fn count(hits: *thread.Atomic<int>)
{
	for 0..500 { hits.add(1); }
}

fn main() -> int
{
	let data = alloc [1000]int;
	defer delete(data);
	let parts = thread.parallel(data, sum);
	defer delete(parts);
	let hits = alloc thread.Atomic<int> { };
	defer delete(hits);
	let job = thread.start(count, hits);
	job.join();
	io.println(f"{parts.len} {hits.load()}");
	return 0;
}
```

Drops: `parallel`, `dispatch`, `join`, `sync`, `chan`, `send`, `recv` and
`select` as words, atomic locals, `concurrent class`, `synchronized class`
and the compile-time lock-order checks.

## Modules, library files and C

- One file is one module. `import a.b;`, `import a.b as c;` and
  `import a.b.{X, y};`. A cycle of imports is refused with its modules named.
- A module declares constants and variables, by answer 8 of 2026-12-02.
  `let score: int = 0;` at module level is private, `pub let` is visible to
  importers. Its first value is a constant expression, and it holds no class
  value. A module variable of a pointer type starts as `none`.
- The state of the standard library, the window, the audio device and the
  hash seed, lives in the runtime. `anti test` sets a flag of the runtime
  that `anti.graphics` and `anti.audio` read.
- `antic -c` writes one library file per module. It holds the public
  declarations, the layouts, the constants and the kept bit of every pointer
  parameter. It holds the shapes and the checked trees of the generics too. Its format version stands in
  its first bytes, and the specification gives the encoding of each construct
  before it is built.
- `extern fn` declares a C function with the types of `anti.c`, `?*T` for
  every pointer and `...` for a variadic one. A pointer an `extern fn` takes
  is lent.
- `export` before `fn`, `struct`, `union`, `enum` and `const` puts the item
  into the C header. `anti build --lib static|shared` writes it.
- `link framework "Name";` links a framework of Apple's SDK.

```anti
import anti.c;

extern fn getpid() -> c.int;

let calls: int = 0;

export struct Point
{
	x: c.int,
	y: c.int,
}

export fn dot(a: Point, b: Point) -> c.int
{
	calls += 1;
	return a.x * b.x + a.y * b.y;
}

link framework "CoreAudio";
```

Drops: `export class`, `export variant`, `export type`, plugins and
`internal`.

## Regular expressions

The language part is the literal alone, by answer 2 of 2026-12-01:

- `re"..."` is a raw literal of type `*Regex`. antic links PCRE2 and compiles
  every literal at compile time. A malformed one is an error at the byte
  PCRE2 names.
- The program compiles each literal once, before `main`. A literal never
  fails at run time.
- `Regex` and `Match` stand in `anti.lang`, so a literal needs no import.

The library part is the rest:

- `r.find(s)` gives `?Match`, `r.find_all(s)` an iterator, `r.split(s)` a
  `[]str`, and `r.replace(out, s, template)` writes into a `*Sink`.
- `m.text`, `m.start`, `m.end`, `m.group(n)` and `m.group(name)` read a
  match. A group that does not exist or took no part gives `none`.
- `regex.compile(text)` may fail with `regex.BadPattern` and gives a
  `*Regex` that the caller deletes.
- A search that reaches the match limit of PCRE2 gives no match, in every
  mode.

```anti
import anti.io;
import anti.regex;

fn main() -> int
{
	let line = "on 2026-09-23, at 7";
	let m = re"(?<year>\d{4})-(?<month>\d\d)".find(line) else {
		return 1;
	};
	io.println(m.group("year") ?? "");
	for n in re"\d+".find_all(line) {
		io.println(n.text);
	}
	let r = regex.compile(r"\s+") catch fatal;
	defer delete(r);
	let parts = r.split(line);
	defer delete(parts);
	return 0;
}
```

Drops: groups as fields, the methods on `str`, the check
`exponential-pattern`, `ByteRegex`, `patch` and `limit`.

## Graphics and audio

"No setup" means four things. The program writes `import anti.graphics;` or
`import anti.audio;` and nothing else. No manifest entry, option or download
is needed, since every package carries raylib for every target. The build
links it when the import closure holds the module. No call sets anything up.

```anti
import anti.audio;
import anti.graphics;
import anti.math;

fn main() -> int
{
	let w = graphics.open("Bounce") catch fatal;
	let ping = audio.tone(880.0, 0.08);
	let x: f32 = 0.5;
	let speed: f32 = 0.6;
	for f in w.frames() {
		x += speed * w.frame_time();
		if x < 0.1 || x > 0.9 {
			x = math.clamp(x, 0.1, 0.9);
			speed = -speed;
			ping.play();
		}
		f.clear(graphics.RAYWHITE);
		f.circle(graphics.xy(x, 0.5), 0.1, graphics.PINK);
	}
	return 0;
}
```

`anti.graphics` keeps `docs/notes/graphics.md`: the unit square, raylib's
names without their prefix, `for f in w.frames()`, the canvas transforms,
textures, fonts, input, and no allocation in a frame. It keeps the window
answers of 2026-11-09 as well:

```anti
import anti.graphics;

fn half() may fail
{
	let w = graphics.Window { };
	w.width = w.monitor_width() / 2;
	w.height = w.monitor_height() / 2;
	try w.start("Half");
	for f in w.frames() {
		f.clear(graphics.RAYWHITE);
	}
}
```

- `graphics.Window` is a struct of the flags and sizes, with constant
  defaults, and a handle. `w.monitor_width()`, `w.monitor_height()`,
  `w.screen_width()` and `w.screen_height()` keep their rules, and a flag
  changed after a monitor query makes `start` fail. `graphics.open(title)`
  is `Window { }` and `start`.
- The end of the loop of `frames()` closes the window. After a `break`,
  `w.close()` or the end of the program closes it.
- Every handle of the standard library is an index and a generation into a
  table of the runtime. Graphics windows, textures, fonts, sounds, music, files and
  jobs are handles. Dev mode traps a stale handle and reports the handles open at exit
  beside the leaks.
- `anti.audio` wraps the sound part of raylib, by answer 6 of 2026-12-02.
  `audio.load(path)` may fail and gives a `Sound`. `audio.tone(hz, seconds)`
  makes one from a wave in memory. A sound has `play`, `stop`, `set_volume`,
  `set_pitch`, `set_pan` and `unload`. `audio.music(path)` may fail and gives
  a `Music` stream, which the loop of `frames()` updates, or `audio.update()`
  in a program without a window.
- The audio device opens at the first sound. Without a device every sound is
  silent, and no call fails for it.
- Under `anti test`, `graphics.open` opens over the recorder, and
  `graphics.recorded()` gives the calls. Audio is silent there, and
  `audio.recorded()` gives the plays.
- Both modules link for every target, and their examples run in the suite on
  the Mac. The modules leave out any function that one target cannot give.
  `anti.raylib` stays the full binding.

## Standard library of the core

| Module | Contents |
|---|---|
| `anti.lang` | type names, `Object`, `Error`, `StackTrace`, `Sink`, `Text`, `Format`, `Default`, `Float`, `Regex`, `Match`, `shape_of` |
| `anti.c` | the C types |
| `anti.io` | `print`, `println`, `eprint`, `eprintln`, `exit`, `read_line`, `read_all` |
| `anti.text` | `Builder`, `format`, `copy`, `to_c`, `equal`, `find`, `split`, `trim`, `starts_with`, `ends_with`, `join`, `lower`, `upper`, `chars`, `parse_int`, `parse_float` |
| `anti.fs` | `open`, `File` with `read`, `write`, `flush`, `size`, `close`, `read_file`, `write_file`, `list`, `remove`, `rename` |
| `anti.os` | the arguments, the environment, `program_dir`, the user directories, `SystemError` |
| `anti.time` | `Duration`, `now`, `wall`, `sleep` |
| `anti.math` | the functions of v1 over `Float`, on the libm of musl |
| `anti.random` | `Random` with an explicit seed |
| `anti.collection` | `List<T>`, `Map<K, V>`, `Set<T>`, `sort`, `sort_by`, `delete_all` |
| `anti.thread` | `parallel`, `start`, `Job<R>`, `Atomic<T>`, `Locked<T>`, `Channel<T>` |
| `anti.json` | `write`, `read`, `Writer`, `Reader`, `Custom` |
| `anti.regex` | `compile`, `BadPattern` |
| `anti.mem` | `Arena` with `copy` and `slice` |
| `anti.args` | the parser of a command line |
| `anti.graphics` | window, canvas, colours, textures, fonts, input, recorder |
| `anti.audio` | `Sound`, `Music`, `tone`, `load`, `music`, `update` |
| `anti.raylib` | the binding the build writes |

`fs.close` cannot fail, and `flush` reports a write that failed. Dropped:
`anti.reflect`, `anti.trace`, `anti.plugin`, `anti.runtime`, `anti.simd`,
`anti.error`, `anti.debug` and `anti.license`.

## Tooling

| Command | v2.0 |
|---|---|
| `anti new` | a starter project |
| `anti build` | `--release`, `--target`, `--cpu`, `--lib static\|shared`, `--memory-checks`, `NOTICE.txt`, the symbols archive |
| `anti run` | dev mode with the memory checks, then runs |
| `anti test` | the `tests` blocks, dev mode with the memory checks, `--release` |
| `anti fmt` | the canonical form, `--check` |
| `anti check` | the front end on every source and the formatting, `--targets all` |
| `anti doc` | one page per module from the library files |
| `anti bind` | a binding module from a C header |
| `anti sdk` | export and import of Apple's SDK stubs |

`tests { }` holds the tests of a module, and a helper is a private function.
`anti build` resolves path and `https` dependencies into `anti.lock`. The
runtime keeps `--anti.threads` and `--anti.backtrace`. Later: `anti symbols`,
`anti license`, the profile options and `--bundle-runtime`.

## Keywords

The 41 reserved words:

```text
abstract alloc as assert break catch class concrete const continue defer
delete do else enum export extern fail false fn for if implements import
in inherits interface let none pub return self size_of struct switch tests
true try union while yield
```

The 13 contextual words: `align`, `allow`, `by`, `fatal`, `framework`,
`link`, `may`, `never`, `operator`, `own`, `packed`, `super`, `worker`.

That is 54 words against the 93 of v1, and the 33 type names of v1 leave
the list as well. Against the first draft, `interface` and `implements`
come in, by answer 2 of 2026-12-02. `is` and `fallthrough` go, and `own` and
`worker` become contextual.

## The v1 features

| v1 feature | v2 | Reason |
|---|---|---|
| Plugins, injection, hooks, tracing, reflection | dropped | R1 to R4 |
| `serialize`, `deserialize`, registry | library | `anti.json` over shapes, answer 3 |
| Pattern literals | core, smaller | answer 2 of 2026-12-01, syntax check |
| `snapshot fn`, `own fn`, `keep` | dropped | R7 |
| `synchronized`, `concurrent` classes, Sync collections | dropped | R8, S4 |
| Nested types, `f16`, `N: int`, class type parameters | dropped | R9 to R12 |
| `export type`, `export class` | later | the header of a class |
| `Flags`, saturating operators, `mul_high` | dropped | R13 |
| `+% -% *%` | core | hashing and random numbers |
| `undo`, `catch none`, `x in lo..hi` | dropped | R14 |
| Field defaults that name a function | dropped | R15 |
| Closures | core, smaller | arguments alone |
| `fn(A) -> R may fail` | core | a `try` in a literal |
| Errors | core, smaller | four places, one `try` |
| `try { }`, `?.` | dropped | no use |
| `worker fn` | core | contextual, sendable check |
| `parallel`, `dispatch`, `join`, `Mutex`, `sync`, atomics | library | `anti.thread` |
| Channels | core library | `Channel<T>` |
| `select` | later | |
| Lock-order checks C4, C5 | dropped | D5 |
| `escaping-local` E1 | core | answer 1, with the kept bit |
| Checks C1, C2 | dropped | S5 |
| Interface constraints | core | answer 2 |
| `Number`, named constraints, `type` | dropped | `+` writes the same |
| Default `==` and hash | plain data alone | S7 |
| `packed`, `align`, bitfields | struct and union | S8 |
| Runtime configuration file | dropped | S9 |
| Named arguments | dropped | S10 |
| Variants | later | answer 7 |
| Simd structs | later | D2 |
| `implements` | changed | interfaces of functions alone, two-word pointers |
| `use`, `final`, `protected`, `internal` | dropped | answer 10 |
| Classes, `inherits`, abstract classes | core | |
| Singletons, static fields | dropped | answer 8 |
| Module variables | core, new | answer 8 |
| `is`, checked `as` of a class | dropped | `as?` alone |
| `construct`, `destruct` | core | one each |
| `own` | fields alone | answer 1 |
| `dup`, moves, `take`, `destroy`, `lent`, `transient` | dropped | values own nothing |
| `alloc`, `delete` | core | `alloc [n]T` |
| Allocators, `Shared<T>` | `Arena` alone | |
| Three iteration hooks, `for x in &e` | two hooks | `&e` over slices and arrays |
| `Changes`, `Watch` | library | a change count per collection |
| `f"..."` | changed | a format value, answer 4 |
| `switch` on `str`, direct imports, defaults | core | |
| `fallthrough`, `do { } while`, labels | dropped, labels later | |
| `here`, `fixtures`, `unchecked` | dropped | |
| `tests { }`, `allow`, `assert`, `defer` | core | |
| C interop, fixed arrays, views | core | |
| `--memory-checks` | core | default of `run` and `test`, answer 9 |
| `?*T`, `?T`, `??`, `-> never`, tuples | core | |
| Struct and enum functions in the body | core | replaces method sugar |
| `-g`, levels, one NaN, musl libm | core | machinery |
| `anti.math`, `anti.graphics`, `anti.raylib` | core | |
| `anti.audio` | core, new | answer 6 |
| `List`, `Map`, `Set`, sort | core | |
| Other collections | later | |
| `anti.toml`, `config`, `log` | later | |
| Tools new to sdk, without symbols and license | core | |
| Wire formats, script mode, `embed`, `target.os`, `show` | dropped | never started |

## The later list

1. Variants, with their constant forms designed first.
2. `export class` and `export type`.
3. `select` over `Channel<T>`.
4. The sorted collections, `Pool<T>`, `Deque`, `Ring`, `Grid`.
5. `ConcurrentMap` and `SpscRing`.
6. `anti.toml` and `anti.log`.
7. Simd structs, if `operator fn` on structs proves too slow in a measured
   game.
8. The check of group names of a pattern literal, and `ByteRegex`.
9. Labels on loops.
10. Text that a worker can receive.
11. The variables of `-g`, `anti symbols`, `anti license`.
12. 3D, cameras and shaders in `anti.graphics`.
13. The modules over SQLite, Mbed TLS and the network.

## Review findings not taken

- X7, drop `int` and `byte`. Programs write them most, so principle 2 states
  them as its one exception.
- X6 in full, one iteration hook. A collection must give a fresh iterator for
  each of two nested loops, so `iter` stays beside `next`.
- X5 kept `do` only for `while c do { }`. That is the v1 syntax Eddie keeps,
  so `do` stays reserved.
- L9, a visibility for a package. Answer 10 of 2026-12-02 settles two levels.
- Stack poisoning for pointers into frames. Answer 1 of 2026-12-02 keeps the
  static check, and the kept bit carries it across calls.
- The trap at the match limit in dev mode. One source gives one result, so a
  search gives no match in every mode.
- The group names of a literal checked in v2.0. The check needs a type per
  literal, the groups-as-fields design that R6 measured at 2,560 lines, so it
  goes to the later list.

## Choices for Eddie to confirm

Each is the designer's choice, and the document builds on it until Eddie
answers.

1. `try { }` blocks go, so `try` only forwards. No use in `src/std/`.
2. A class with a `construct` is made by `T(args)` alone, and one without by
   `T { }` alone.
3. A class is no type argument. A map of lists is `Map<str, *List<int>>`
   under `own`.
4. The group names of a pattern literal are not checked in v2.0.
5. A search at the match limit gives no match in every mode.
6. Type names are identifiers, and the C types are `c.int` and its kin.
7. `escaping-local` follows a local reference into a call through a kept bit
   per pointer parameter, which the compiler infers and the library file
   carries.
8. In save and load, a `*T` field without `own` makes its type refused, and
   a `?*T` without `own` is written as nothing and read as `none`.
9. `do { } while` and `fallthrough` go, with one and no use in `src/std/`.
10. The body of a worker names no module variable.
11. `fs.close` cannot fail, so a `defer` closes a file without a handler.
    A write that failed shows at `flush`, which may fail.
