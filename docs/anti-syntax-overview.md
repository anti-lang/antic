# Anti syntax overview

Every feature of the language in one place, each with what it does and an example where one helps. `docs/v2-spec.md` states the rules, and this overview adds none. The [programmer's manual](site/developers-guide/index.md) teaches the same features one after the other.

The test `overview_examples` runs every `anti` block of this page through the front end of antic, so an example that stops compiling fails the suite. A block that declares `main` is built and run as well, and the `text` block after it holds what the program prints. A block that opens with `anti refused` shows a program that antic refuses, and its line `//! error:` holds the text of the message the test expects. A hidden block before an example declares the names the example uses without showing them. The names of `anti.lang` need no import, and a file imports `anti.c` before it names a C type.

Contents:

- [Program structure](#program-structure)
- [Modules](#modules)
- [Types](#types)
- [Literals](#literals)
- [Variables and constants](#variables-and-constants)
- [Operators](#operators)
- [Statements](#statements)
- [Loops](#loops)
- [Functions](#functions)
- [Anonymous functions and closures](#anonymous-functions-and-closures)
- [Tuples](#tuples)
- [Errors](#errors)
- [Structs](#structs)
- [Enums](#enums)
- [Classes](#classes)
- [Interfaces](#interfaces)
- [Generics](#generics)
- [Ownership](#ownership)
- [Pointers](#pointers)
- [Optional values](#optional-values)
- [Descriptors and JSON](#descriptors-and-json)
- [Operator hooks](#operator-hooks)
- [Default equality and hash](#default-equality-and-hash)
- [Threads](#threads)
- [Shared state](#shared-state)
- [Runtime options](#runtime-options)
- [Tests](#tests)
- [C interop](#c-interop)
- [Checks and debugging](#checks-and-debugging)
- [Processor levels](#processor-levels)
- [Warnings and safety checks](#warnings-and-safety-checks)
- [Regular expressions](#regular-expressions)
- [Collections](#collections)
- [Standard library](#standard-library)
- [Tools](#tools)
- [Reserved words](#reserved-words)

## Program structure

A program is a set of modules. One module is one file. `main` returns the process exit code.

```anti
import anti.io;

fn main() -> int
{
	io.println("hello");
	return 0;
}
```

```text
hello
```

`main` has one of three signatures: `fn main() -> int`, `fn main(args: []str) -> int`, `fn main(args: []str, env: []str) -> int`. Comments are `//` to the end of the line and `/* */`, which do not nest. `///` documents the next item and `//!` the module, and the block forms `/** */` and `/*! */` mean the same. `////`, `/**/` and a comment that opens with `/***` stay ordinary comments, and so do `//#` and `//#!`. A doc comment where no item follows it is ignored.

```anti
/*! The squares of the program. */

/// The area of a square of side `n`.
pub fn area(n: int) -> int { return n * n; }

/** The perimeter of a square of side `n`. */
pub fn perimeter(n: int) -> int { return 4 * n; }

// The side of the test square.
fn side() -> int { return 2; }

//// An ordinary comment.
```

Source is UTF-8, and a byte order mark at its start is skipped. Identifiers are ASCII letters, digits and `_`, and UTF-8 stands in literals and comments. A CR LF line end in the text of a literal reads as LF. Indentation is a tab. An item body opens `{` on its own line, a statement block opens `{` on the statement's line.

## Modules

A module path is dotted lowercase identifiers that mirror a directory tree. Items are private unless marked.

<!-- overview: context, docs-style:ignore
```anti
let a = "left";
let b = "right";
```
-->
```anti
import anti.text;
import anti.io as out;

pub fn area(w: f32, h: f32) -> f32 { return w * h; }
fn private_here() { }

let s = text.equal(a, b);
out.println("renamed");
```

An item and a member are `pub`, visible to every module, or private to their module. `protected` and `internal` are no levels and are refused. `import x as y` renames the local name. The `import` lines come first in a file, and an `allow` clause for the whole file stands before them or among them. Paths under `anti.` are the language's. Third parties use a root they own. A segment of a path is an identifier and never a keyword, so a module `app.switch` cannot be imported.

An import reads the library file that `antic -c` wrote for the module. `-I <dir>` names a search root, under which module `a.b` is `a/b.anti` and its library file `a/b.antl`, and the standard library is the last root. Two modules that import each other are refused, and the message names the cycle. A module is imported once in a file, so a second import of one module is refused, with an alias or with a list as well:

```anti refused
//! error: `anti.text` is imported on line 3 already
import anti.text;
import anti.text.{equal};
```

`import anti.collection.{List, Map};` makes the listed names of a module visible in the file without the module's name, so code writes `Map<str, int>` rather than `collection.Map<str, int>`. Each listed name is a public item of that module, and one that clashes with a name already visible in the file is refused, naming both. The module stays reachable by its name, as with a plain `import`. `anti fmt` keeps the list sorted.

```anti
import anti.collection.{Map};
import anti.io.{println};
import anti.text.{Builder, equal};

let ages = Map<str, int> { };
let seen = collection.Map<str, bool> { };
let b = Builder { };
b.add("one");
if equal(b.text(), "one") && text.equal("a", "a") {
	println(b.text());
}
```

One other line stands at module level. `link framework "CoreAudio";` names a framework of Apple's SDK, see [C interop](#c-interop).

## Types

Sized numbers `i8 i16 i32 i64 u8 u16 u32 u64 f32 f64`, with `int` for `i64` and `byte` for `u8`. `bool`. `char`, a 32-bit Unicode scalar. `str`, a read-only view of bytes, pointer plus length. The bytes are UTF-8 by convention, and a file name the system gives keeps its bytes where they are none, so it still opens the file. A literal and heap text of the library have a NUL after their length. `==` compares the text of two `str` values, `<` compares their bytes, which for UTF-8 is the order of the code points, and a `str` meets `eq`, `lt` and `hash`. Fixed arrays `[N]T`. Slices `[]T`, pointer plus length. Pointers `*T` and nullable pointers `?*T`. Optional values `?T` of any type but a class, and `??T` is a `?T` whose value is a `?T`. Function pointers `fn(i32) -> i32` and nullable ones `?fn(i32) -> i32`. Tuples `(int, str)`, anonymous structs with C layout. Structs, enums, classes. Numbers never convert implicitly. What converts by itself is `*T` to `?*T`, `T` to `?T`, a `str` to a `Format`, a class pointer to one of its base, a pointer to a struct or class to one of an interface it implements, and a named function to a function value.

A slice and a `str` have `.len`, an `int`, and `.ptr`, a `?*T` or a `?*byte`, both read-only. An array has `.len` alone. It is a constant for an array that a variable, a parameter or a field holds, and none for the array a call gives or an element at an index that is no constant. The length `N` of `[N]T` is a constant `int` of at least 1. A length computed from `size_of` stands in the type of a field or a local alone, and the `.len` of such an array is no constant. `s[i]` on a `str` is a `byte`, and `s[lo..hi]` is a `str` over the same bytes, with no NUL after it. A `for` walks no `str`: `text.chars(s)` gives the characters and `text.to_bytes(s)` the bytes. `a[lo..hi]` on an array or a slice is a `[]T`, and both bounds are required.

The compiler declares `Object` and the constraints `Float`, `Text` and `Default` in `anti.lang`, and the source of `anti.lang` declares the rest of the root. `Regex` and `Match` are names of `anti.lang` as well, whose declarations stand in `anti.regex`. The C types for bindings are the names of the module `anti.c`, which `import anti.c;` brings in as `c`: `c.char c.uchar c.short c.ushort c.int c.uint c.long c.ulong c.longlong c.ulonglong c.size_t c.float c.double c.wchar`. `c.long`, `c.ulong` and `c.wchar` take the width of the target. A `void *` and a `char *` of C are a `?*byte`.

A value that nothing names takes the **default** of its type. It fills each element of `alloc [n]T` and an inline class field without a default of its own. A field that a literal leaves out takes the default written in its declaration, and a field without one must be named. The constraint `Default` asks for one.

| Type | Default |
|---|---|
| numbers, `bool`, `char` | 0, `false`, U+0000 |
| `str`, `[]T` | the empty text, the empty slice |
| `?T`, `?*T`, `?fn` | `none` |
| `[N]T`, a tuple | the default of each element |
| an enum | its first value |
| a struct | the default of each field |
| a class | `T { }` without a `construct`, or `T()` where the `construct` takes no parameters and cannot fail |

`*T`, a pointer to an interface and `fn` have none. Neither has an enum without values, a struct with a field that has none, or any other class.

<!-- overview: context, docs-style:ignore
```anti
struct Rect { w: f32, h: f32 }
fn double(n: int) -> int { return 2 * n; }
let r = Rect { w: 8.0, h: 4.0 };
```
-->
```anti
let n: i32 = 5;
let xs: [4]int = [1, 2, 3, 4];
let s: []int = xs[1..3];
let p: *Rect = &r;
let f: fn(int) -> int = double;
let t: (int, str) = (1, "one");
let count = s.len;
let name = "tea";
let first = name[0];
let rest = name[1..3];
let again = []int { ptr: s.ptr, len: s.len };
let twice: ??int = none;
let word: [size_of(i64)]byte = [0; size_of(i64)];
```

## Literals

Integers in decimal and hex with `_` separators, and no `0b` or `0o` prefix. A decimal literal other than `0` does not start with `0`. Floats with digits on both sides of `.` and an optional exponent, `1.0e9`, so `1e9` is no literal. Characters `'q'` with the escapes of a string. Strings `"..."` with the escapes `\n \r \t \\ \" \' \0 \xHH \u{H}`, where `\u{}` takes one to six hex digits. In a `str` or a `char` `\xHH` stops at 7F and `\0` is refused, and a byte string takes both. `r"..."` raw, `b"..."` bytes, `br"..."` raw bytes. An assignment to a byte of a byte literal is refused, since the bytes are constant. Hash delimiters `#"..."#` on every form but `x"..."`, for quotes inside. Interpolation `f"..."` with format specifications, and `rf"..."` for interpolation without escapes. An `f"..."` is a `Format` of `anti.lang`, which stands as an argument at a parameter of that type and is written there with `f.write(out)`, so it allocates nothing. `text.format(f"...")` gives its text in memory of the C library, freed with `delete(s)`. Bytes in hex `x"00 AB CC"`. A pattern literal `re"..."`, see [Regular expressions](#regular-expressions). The prefixes are `r`, `b`, `br`, `f`, `rf`, `x` and `re`, one meaning each, and `fr"` is refused with a message that names `rf"`. Arrays `[1, 2, 3]` and the repeat `[v; n]`, which copies `v` into `n` elements. A class value is not copied, and `[T { }; n]` makes each element in its place. A slice from a pointer `[]T { ptr: p, len: n }`. `true`, `false`, `none`. Literals take their type from context, and without one an integer literal is an `int` and a float literal an `f64`.

<!-- overview: context, docs-style:ignore
```anti
import anti.text;
let name = "tea";
let price = 2.5;
```
-->
```anti
let a = 1_000_000;
let b = 0xFF_FF;
let c = 3.14;
let big = 1.0e9;
let q = 'q';
let nl = '\n';
let d = r#"a "quoted" string"#;
let e = b"\x00\x01";
let g = text.format(f"{name:>10} costs {price:8.2f}");
let h = text.format(rf"C:\tools\{name}");
let i = x"00 AB CC";
let j = br#"raw "bytes""#;
let x: i8 = -128;
let zeros = [0; 16];
let pair = [1, 2];
```

A format specification after a colon is `[align][0][width][.precision][kind]`, each part optional and in that order. A width and an alignment stand on a number or a `str` alone. The alignment is `<`, `>` or `^`, and a width without one puts a number on the right and a `str` on the left. A `0` pads a numeric value to its width with zeros and stands without an alignment. The kinds `x`, `X`, `b` and `o` write an integer in hex, in upper-case hex, in binary and in octal, and `e` and `f` a float with an exponent and without one, with 6 digits unless a precision is given. A precision takes a float alone. `{{` and `}}` write a brace. A value in `{expr}` is a number, a `bool`, a `char`, a `str`, an enum, which writes the name of its value, a class, or a struct that implements `Text` of `anti.lang`, or a `*T` of either. The last three write themselves through `to_text`. Every other type, a slice and a `?*T` among them, is refused with "`Spot` does not meet `Text`". An `f"..."` is no constant expression.

```anti
import anti.io;

fn main() -> int
{
	let n = 255;
	let x = 3.14159;
	let s = "ab";
	io.println(f"{n:x} {n:X} {n:b} {n:o} {n:08}");
	io.println(f"[{s:<5}] [{s:>5}] [{s:^6}]");
	io.println(f"{x:.2} {x:e} [{x:10.3f}] {{n}}");
	return 0;
}
```

```text
ff FF 11111111 377 00000255
[ab   ] [   ab] [  ab  ]
3.14 3.141590e+00 [     3.142] {n}
```

```anti refused
//! error: `fr"` is not a prefix, write `rf"`
let path = fr"C:\tools";
```

## Variables and constants

`let` declares a mutable local with mandatory initialisation. `const` declares a constant expression at module level, in a block and in a class body, where `Name.NAME` reaches it. `let name: T = value;` at module level declares a module variable, private unless `pub`, whose value is a constant expression or a named function, set before `main` runs. Importers read and write a `pub let` as `m.name`. A module variable holds no class value, a pointer type is `?*T` and starts as `none`, `export` takes none, and the body of a worker names none. A constant whose `+`, `-`, `*` or unary `-` leaves the range of its type is refused, and `+%` names a result outside it. A name declared again in the same block is refused, "`a` is already declared in this block", and an inner block may shadow it. `let (a, b) = e;` takes a tuple apart, see [Tuples](#tuples), and `let m = p else { }` binds a checked pointer, see [Pointers](#pointers).

```anti
class Limits
{
	pub const MAX: int = 64;
}

pub let calls: int = 0;

fn count() -> int
{
	calls += 1;
	return calls;
}

let x = 5;
let y: f32 = 1.0;
const STEP: int = 2;
let (lo, hi) = (1, 2);
let m = Limits.MAX;
```

## Operators

C precedence, with the differences below. Arithmetic `+ - * / %`, comparison `== != < <= > >=`, logic `&& || !`, bits `& | ^ ~ << >>`, unary `- ! ~`, address `&p` and dereference `*p`. Conversion `x as T`, which does nothing where `x` has the type `T` already, downcast `p as? *T`, which gives a `?*T` and whose `?` stands at `as`. Wrapping `+% -% *%`, which bind as the operator they extend. Coalescing `??` over `none`. Ranges `lo..hi`, half-open. Compound assignment `+=` and the rest, `+%=` among them, on numbers. A compound assignment calls no `operator fn`, as [Operator hooks](#operator-hooks) gives. No `++`, no `?:`.

| Binds | Operators |
|---|---|
| loosest | `\|\|` |
| | `&&` |
| | `\|` |
| | `^` |
| | `&` |
| | `== !=` |
| | `< <= > >=` |
| | `??`, from the right |
| | `<< >>` |
| | `+ - +% -%` |
| | `* / % *%` |
| | `as` and `as?` |
| tightest | `- ! ~ & *` before an operand |

`as` binds tighter than every binary operator and looser than the unary ones, so `-x as u8` is `(-x) as u8`, and `as?` binds as `as` does. `??` groups from the right, `a ?? b ?? c` is `a ?? (b ?? c)`.

<!-- overview: context, docs-style:ignore
```anti
struct Node { value: int, next: ?*Node }
let a = 7;
let b = 2;
let c = 'q';
let fallback = Node { value: 0, next: none };
let maybe: ?*Node = none;
```
-->
```anti
let q = a / b;
let neg = -a;
let w = a +% b;
let p = maybe ?? &fallback;
let addr = &a;
let back = *addr;
if c >= 'a' && c < 'z' { }
```

`/` on integers truncates toward zero, `%` takes the sign of the dividend, and `>>` is arithmetic on a signed type and logical on an unsigned one. `b as int` of a `bool` gives 1 or 0, and no number converts to `bool`, so a test writes `n != 0`. The operands of an operator and the arguments of a call run from left to right, and an assignment computes its place before its value.

```anti
import anti.io;
import anti.text;

fn side(name: str, v: int) -> int
{
	io.println(name);
	return v;
}

fn main() -> int
{
	let a = -7;
	io.println(f"{a / 2} {a % 2} {7 % -2} {a >> 1}");
	io.println(f"{true as int} {false as int}");
	let n = side("left", 1) + side("right", 2);
	let xs: [2]int = [0, 0];
	xs[side("place", 1)] = side("value", n);
	return 0;
}
```

```text
-3 -1 1 -4
1 0
left
right
place
value
```

## Statements

`if`, `else if`, `else`. `if let x = e { }` binds the value of a `?T`, and `else if let` continues a chain. An arm of a `switch` names one or more constant values, apart by commas, and an enum value with its type, `Kind.Circle`. A value named twice is refused, in one arm or in two, also where one is written as `size_of(i64)` and the other as `8`. An arm is a statement without its `;` or a block, and `let`, `const` and `defer` stand in a block alone. One `else` takes the rest. No arm goes on into the next one. Assignment is a statement, and `*p = f() catch e { }` handles the error of the call that fills a place. Blocks `{ }` are statements. `defer` holds one statement. A `defer` inside a `defer` is refused, at any depth. `assert(cond)` and `assert(cond, "message")`, whose message is a string literal. `yield v;` and `yield;` end the handler of a `catch`, see [Errors](#errors).

<!-- overview: context, docs-style:ignore
```anti
import anti.fs;
import anti.text;
enum Kind { Circle, Square, Rect }
fn draw_circle() { }
fn draw_box() { }
let x = 3;
let y = 0;
let n = 1;
let kind = Kind.Square;
let maybe: ?int = none;
let other: ?int = none;
let slot = &y;
let path = "out.txt";
let f = try fs.open(path, fs.Mode.Write);
```
-->
```anti
if x > 0 {
	y = 1;
} else if x < 0 {
	y = -1;
} else {
	y = 0;
}

if let v = maybe {
	y = v;
} else if let w = other {
	y = w;
}

switch kind {
	Kind.Circle => draw_circle(),
	Kind.Square, Kind.Rect => {
		draw_box();
	},
}

switch path {
	"", "-" => y = 1,
	else => y = 2,
}

defer f.close();
assert(n > 0, "n must be positive");
*slot = text.parse_int("7") catch { yield 0; };
f.flush() catch { yield; };

let (quotient, rest) = (x / n, x % n);
```

`switch` takes an enum, an integer, a `char` or a `str`, and a `bool` or a value of a type parameter is refused. A `switch` on a `char` takes `char` literals as its arms and compares them as integers. `switch` on an enum without `else` must cover every value, and the message names a missing one, "the `switch` misses `Kind.Rect`". `switch` on a `str` compares the bytes, arm by arm in order, and needs no import. A `switch` whose every arm and `else` end the path ends the path of its function. An arm ends it with `return`, `fail`, a call that never returns, or a `break` or `continue` of an outer loop. Without an `else` the `switch` is on an enum, where it names every value. A `while true` without a `break` of its own ends the path as well. The `else` of a `let` may end with any of them. `defer` runs at every exit of the block, the last `defer` first. The class values of the block stand on the same stack, so each is torn down in its turn between the defers, the last one made first. `return`, `break`, `continue`, `fail` and `try` inside a `defer` are refused, apart from a `break` or a `continue` of a loop inside the same statement. A `yield` inside a `defer` of its handler is refused. `assert` vanishes in release, and a call in the condition of an `assert` is the warning `assert-call`.

## Loops

`while cond do { }` is the one conditional loop. `for` over ranges and slices with an optional binding and a constant step, and over collections and iterators. Everything else is a `while`.

<!-- overview: context, docs-style:ignore
```anti
let i = 0;
let n = 4;
let items: [3]int = [1, 2, 3];
```
-->
```anti
while i < n do { i = i + 1; }

for i in 0..10 { }
for 0..3 { }
for i in 0..10 by 2 { }
for i in 0..10 by -1 { }
for x in items { }
for i, x in items { }
for p in &items { }
```

A literal bound takes the type of the other bound. `by` takes a constant expression. `by -k` visits the same values as `by k` in reverse order. `by 0` is refused, since it never advances. `by -1` works over an unsigned range too.

`for x in e` also walks a collection. The collection has `operator fn iter(self)`, which gives a new iterator on every call, and the iterator has `operator fn next(self) -> ?T`, whose `none` ends the walk. Nothing allocates, and nested loops each keep their own position. `for x in it` walks an iterator in its place. A program calls `next` by name when it needs the iterator after the loop.

<!-- overview: context, docs-style:ignore
```anti
struct Person { age: int, }
class People
{
	pub all: [2]Person = [Person { age: 0 }; 2],
	operator fn iter(self) -> PeopleIter { return PeopleIter { list: self, at: 0 }; }
}
struct PeopleIter
{
	list: *People,
	at: int,
	operator fn next(self) -> ?Person
	{
		if self.at == 2 { return none; }
		self.at += 1;
		return self.list.all[self.at - 1];
	}
}
let people = People { };
```
-->
```anti
for p in people { }

let it = people.iter();
for p in it {
	if p.age >= 65 {
		break;
	}
}
let after = it.next();       // a ?Person, the one behind the break
```

`for x in e` binds what `next` gives inside its `?`: a copy for a `?T` and a pointer for a `?*T`. The loop variable is read-only, so a change that would reach a copy alone is refused, and a change through a pointer reaches the element. `for x in &e` stands over an array or a slice alone and gives each element as a pointer. A collection gives copies, and `list.refs()` walks a `List<T>` by pointer. `for (k, v) in m` takes apart the tuple that `next` gives. A collection must not change its size or move its room while a loop walks it. A dev build traps when it does, naming the collection and both places.

<!-- overview: context, docs-style:ignore
```anti
import anti.collection.{List};
struct Person { age: int, }
let row = [Person { age: 0 }; 2];
let people = List<Person> { };
```
-->
```anti
for p in row { }          // p is a copy of each Person, read-only
for p in &row {
	p.age += 1;           // p is a *Person
}
for p in people.refs() {
	p.age += 1;           // p is a *Person as well
}
```

## Functions

`fn name(params) -> R { }`. `return;` in a function without a result. `-> never` for a function that ends the program on every path. Default parameter values. Function values. `c.area` without a call is refused, since a function of a value is no function value. `extern fn` declares a C function, takes `...` for a variadic one, and refuses `may fail` and `export`, see [C interop](#c-interop).

<!-- overview: context, docs-style:ignore
```anti
import anti.fs;
class Circle
{
	r: f32 = 1.0,

	pub fn area(self) -> f32 { return 3.14 * self.r * self.r; }
}
let c = Circle { };
```
-->
```anti
fn add(a: int, b: int) -> int { return a + b; }
fn scaled(n: int, by: int = 2) -> int { return n * by; }

let h = fs.open("x", fs.Mode.Write) catch fatal;
let k = scaled(4);
let f = add;
let a = c.area();
```

A call gives its arguments in the order of the parameters. No two functions share a name.

`-> never` refuses a reachable end and a `return` in the body, and no value has the type. Its call ends the path of the caller as `return` does.

```anti
import anti.c;

extern fn exit(status: c.int) -> never;

fn half(n: int) -> int
{
	if n % 2 == 0 { return n / 2; }
	exit(3);
}
```

Default values are a constant expression, over a module boundary as well. A parameter with a default stands after every parameter without one, and an `extern fn` takes no default, since C has none. A default belongs to the function and not to its type, so a call through a function value gives every argument:

```anti refused
//! error: the call takes 2 arguments, found 1
fn scaled(n: int, by: int = 2) -> int { return n * by; }

let f = scaled;
let k = f(4);
```

## Anonymous functions and closures

`fn(params) -> R { body }` is an anonymous function. It stands as an argument at a parameter of function type alone, and may leave out its types, which come from that parameter. One that uses a local of the enclosing function is a closure, and captures that local by reference.

```anti
fn each(items: []int, f: fn(int))
{
	for x in items {
		f(x);
	}
}

fn count_even(items: []int) -> int
{
	let hits = 0;
	each(items, fn(n) {
		if n % 2 == 0 {
			hits += 1;
		}
	});
	return hits;
}

fn map_sum(items: []int, f: fn(int) -> int) -> int { return 0; }
```

A call at module level takes no anonymous function. `break` and `continue` inside it reach a loop inside it alone, and never one around it. A captured `?*T` keeps its declared type inside the closure, since the closure may run after the test that narrowed it. The closure tests it again:

```anti refused
//! error: `p` may be `none`, check it or use `?*T`
struct Node { value: int }
fn each(f: fn()) { f(); }

let a = Node { value: 1 };
let p: ?*Node = &a;
if p != none {
	each(fn() { let v = p.value; });
}
```

A closure never outlives what it captures, since its place as an argument ends with the call. Creating one allocates nothing. A `worker fn` is a named function.

```anti refused
//! error: a function literal stands as an argument
fn scaled(k: int) -> int
{
	let f = fn(n: int) -> int { return n * k; };
	return f(2);
}
```

A parameter of function type is called, passed on as an argument, or captured by a literal that is itself an argument. Storing, returning or binding it is refused, and so is `&` of it. A field, a module variable, a local and a result hold a named function, or `none` in a `?fn`. A function type takes no `keep` on a parameter, and `keep` before a parameter of function type is refused, since no function may store one.

```anti refused
//! error: the function parameter `f` is called or passed on
class Button { pub on_click: ?fn(int) = none, }
fn listen(b: *Button, f: fn(int)) { b.on_click = f; }
```

A parameter of function type is two words, the code and a context pointer, and a function value anywhere else is one word. `==` between a value of two words and a plain one of one signature compares the code. A field of function type is not `own`, since a function value owns nothing.

In an `extern fn` and an `export fn` a function type is a C function pointer, and a named function alone passes there. One that may fail is refused. Where C needs state beside the function, the signature has a parameter for it, as `context: ?*byte`. A call of a callback of C gives each float argument the canonical NaN and takes the result as C gave it.

## Tuples

An anonymous struct with C layout, for a function with two answers and no name for the pair.

<!-- overview: context, docs-style:ignore
```anti
let items: [3]str = ["a", "b", "c"];
let pairs: [2](int, str) = [(1, "a"), (2, "b")];
```
-->
```anti
fn divmod(a: int, b: int) -> (int, int) { return (a / b, a % b); }

let t = divmod(7, 2);
let q = t.0;
let (d, r) = divmod(7, 2);
for i, x in items { }
for (n, name) in pairs { }
```

Elements are `t.0`, `t.1` and on. Destructuring is `let (a, b) = e;` and `for (a, b) in items`, which takes each element apart, and nowhere else: not in a parameter list, not in an assignment and not nested. `for i, x in items` binds the index beside the element. Two tuple types are the same when their element types are the same in order. A tuple of more than three elements, or one that crosses a module boundary, is a struct that has not been named yet.

## Errors

Mark a function that can fail with `may fail`. It leaves on one of two channels: `return v;` with the result, `fail e;` with a `*Error`. The forms at the call are `catch`, `try` to propagate, and `catch fatal` to stop. A handler that ends with `yield none;` counts a failure as `none`, where the result can be `none`. A bare failing call is a compile error.

<!-- overview: context, docs-style:ignore
```anti
import anti.fs;
import anti.io;
import anti.text;
struct Config { size: int }
fn parse(f: *fs.File) -> Config may fail { let size = try f.size(); return Config { size: size }; }
fn process(f: *fs.File) may fail { f.write(b"x"); try f.flush(); }
let s = "12";
let t = "7";
let path = "anti.toml";
```
-->
```anti
let n = text.parse_int(s) catch e {
	io.eprintln("a bad number");
	yield 0;
};

let m = text.parse_int(t) catch fatal;

fn load(path: str) -> Config may fail
{
	let f = try fs.open(path, fs.Mode.Read);
	defer f.close();
	let size = try f.size();
	if size == 0 { fail "empty configuration"; }
	return try parse(&f);
}

fn run(path: str) may fail
{
	let f = try fs.open(path, fs.Mode.Read);
	defer f.close();
	try process(&f);
}

run(path) catch e { e.print(); };
```

A handler ends with `yield v` or leaves the block. The name after `catch` is any identifier, scoped to the handler, and `catch { }` binds none. The error is deleted on every exit of the handler unless `fail e` hands it on, so `delete(e)` in the handler, and storing or returning `e`, are refused. An error that wraps another is a new one, made from the code and the message of the caught error: `e.code` and `{e.message}`. `{e}` shows or logs an error, with its code and in a dev build its frames. `fail "text"` is `fail alloc Error(0, "text")`. `fail` takes any other `str` and an `f"..."` as well. `try` forwards the error and is refused outside a function that may fail. A `yield` belongs to the innermost handler that holds it. A failing call stands in four places alone: as a statement, as the value of a `let` or an `if let`, on the right of `=` and after `return`. A `defer` runs on the `fail` path as on `return`, and a flag that its block tests tells the two apart. `Error` has `code`, an owned `message` that is a heap copy of the text it was made from, an owned `cause`, the origin `at` that `fail` fills, and the frames of a trace when backtraces are on. It lives in `anti.lang`, the root of the standard library, which imports nothing. `e.to_text(out)`, which `f"{e}"` calls, writes `error N: message`, or the message alone for code 0. Each cause follows on a line of its own, then the frames. `e.print()` writes that text to the standard error, and `e.fatal()` prints it and ends the program with `e.code` as its exit status, or 1 for code 0. `catch fatal` calls it, and in a worker it ends the whole program without running a `defer`. Libraries subclass it, with a `construct` that calls `self.super.construct(code, message)`, and callers test with `as?`. `anti.os` has `SystemError`, the error of a call that the system refuses, with `from_errno()`.

The ABI of a `may fail` function is `?*Error f(args, R *out)`, with the result through an out pointer. `fn(A) -> R may fail` is its type as a value, a call through it is handled as a direct call is, and the header writes the ABI form. The compiler supplies that pointer. No result is a class value, so nothing is torn down with the binding. `may fail` is the one failing form. A C binding returns its error as an ordinary value, and a `may fail` wrapper turns it into a `fail`.

A function fails by its `may fail` marking alone, and one that returns `*Error` or `?*Error` without it gives the error as a value. A `construct` that can fail is written `may fail`, and one written `-> ?*Error` is refused. The first `fail` of an error writes its origin `at` and, when backtraces are on, its frames. The text of the error names no position. `--anti.backtrace` turns the frames on in a release build. The checker warns where the name a `catch` binds shadows a variable in scope, `shadowed-catch`, and where a `may fail` function holds no `fail` and no `try`, `never-fails`. `destruct` cannot fail, since a teardown has no caller to hand an error to:

```anti refused
//! error: `destruct` cannot fail
class Log
{
	pub lines: int = 0,

	fn destruct(self) may fail { }
}
```

[The standard library](site/standard-library/index.md) marks each of its functions that may fail.

## Structs

Exactly the bytes C declares. Every field is visible, and a field takes a constant default, `x: f32 = 0.0`. The body declares functions and constants after the fields. A function with `self` takes a pointer to the value, and `r.area()` passes `&r`. A function without `self` is called as `Rect.unit()`, and a constant is `Rect.MAX`. A free function of the module is called as `f(&r)`, never as `r.f()`. Structs are nominal: two declarations are two types, and a literal of a struct of another module names it as `geo.Rect { }`.

```anti
struct Rect
{
	x: f32 = 0.0,
	y: f32 = 0.0,
	w: f32,
	h: f32,

	const MAX: f32 = 1000.0;

	fn area(self) -> f32 { return self.w * self.h; }

	fn unit() -> Rect { return Rect { w: 1.0, h: 1.0 }; }
}

packed struct Header
{
	kind: u8 : 4,
	flags: u8 : 4,
	_: u32 : 0,
	length: u32,
}

union Word
{
	whole: u64,
	halves: [2]u32,
}

let r = Rect { w: 8.0, h: 4.0 };
let a = r.area();       // Rect.area(&r)
let u = Rect.unit();
let h = Header { kind: 1, flags: 2, length: 3 };
let w = Word { whole: 1 };
let bytes = size_of(Rect);
let at = lang.SourceLocation { file: "a.anti", line: 1, column: 1, function: "main", module: "app" };
```

A literal of a struct names every field at most once. A field it leaves out takes its default, and a field without a default must be named:

```anti refused
//! error: the literal of `Point` misses the field `y`
struct Point { x: int = 0, y: int }

let p = Point { x: 1 };
```

`r.f()` on a struct with a field `f` of function type calls the field. A field and a function of one name are refused. A union holds fields alone, its fields take no default, and its functions are free functions called as `f(&u)`. A struct body takes no `construct`, `destruct`, `abstract` or `concrete`, which belong to a class.

`packed` before `struct` or `union` removes padding, and `align(N)` after the name of either raises its alignment. Any other type is refused: "`packed` stands on a `struct` or a `union`". N is a constant power of two up to 4096. `union` has C layout, and a literal of one names exactly one field. Bitfields `flags: u32 : 4`. A constant written to a bitfield fits its width, `+%=` wraps at that width, and a dev build stops any other value that does not fit. `_: T : 0` is a zero-width bitfield, a unit break as in C, and a union holds none. A trailing comma is allowed after the last field, value, parameter, argument, element of an array and type of a tuple. A tuple value, a list of type parameters or type arguments and the list of an import take none. `size_of(T)` is the size on the target.

## Enums

A named integer type with C layout, over `c.int` unless the declaration names the type. A value without `=` follows the one before it, and every value fits the underlying type. The expression after `=` names the values before it by their bare names, as numbers of the underlying type, `All = Read | Write`, and a later value is refused. `as` converts an enum to any numeric type and an integer to an enum, and a dev build checks a conversion to an enum. A float and a value of another enum convert to an enum through an integer. `==` and `!=` compare two values, and `switch` takes them with their type.

```anti
enum Kind { Circle, Square, Empty }
enum Mode: u8 { Read = 1, Write = 2 }

let k = Kind.Circle;
let n = k as int;
let m = 2 as Kind;
if k != m { }
```

An enum without values compiles, with the size of `c.int`. Two values may share a number, and a `switch` refuses two arms that name them both. An enum body takes functions and constants after its values. A function there takes `self` as a pointer to the enum, and `s.rank()` passes `&s`. A constant is `Speed.LIMIT`.

```anti
import anti.io;
import anti.text;

enum Empty { }
enum Code { Ok = 0, Success = 0, Failed = 1 }

enum Speed
{
	Fast,
	Slow,

	fn rank(self) -> int
	{
		if *self == Speed.Fast { return 1; }
		return 2;
	}

	const LIMIT: int = 3;
}

fn main() -> int
{
	let s = Speed.Slow;
	io.println(f"{size_of(Empty)} {Code.Ok == Code.Success} {s.rank()} {Speed.LIMIT}");
	return 0;
}
```

```text
4 true 2 3
```

## Classes

An object with behaviour. The first word is a pointer to the table of its class, which holds each function with `self`. The fields of the bases follow, then its own. C sees no class.

```anti
abstract class Shape
{
	pub x: f32 = 0.0,
	pub y: f32 = 0.0,
	const MAX: f32 = 1000.0;

	abstract fn area(self) -> f32;

	pub fn move(self, dx: f32, dy: f32)
	{
		self.x = self.x + dx;
		self.y = self.y + dy;
	}
}

class Circle inherits Shape
{
	r: f32,

	fn construct(self, r: f32) may fail
	{
		if r <= 0.0 { fail alloc lang.Error(1, "radius"); }
		self.r = r;
	}

	concrete fn area(self) -> f32 { return 3.14 * self.r * self.r; }

	fn destruct(self) { }
}

let c = alloc Circle(2.0) catch fatal;
defer delete(c);
let a = c.area();
c.move(1.0, 1.0);
```

- `class Name inherits Base` names the base in the header, after the name. One base, `anti.lang.Object` when absent, and `module.Class` for a base of another module. `implements Drawable, Named` after it names the interfaces. Neither is a member, so `inherits` in the body is refused. `self.super` is the base part and `self.super.f()` the base's function, which is refused when that function is abstract.
- `pub fn` is visible everywhere, `fn` in its module only. Each with `self` goes into the table, so a `concrete fn` of the module replaces a private one and stays private. A function without `self` is static: `Circle.new(...)`. A `const` of the body is reached by its bare name inside the class, in its fields, their defaults and its functions, and as `Shape.MAX` outside it. A local or a parameter of the same name wins. Every function of the module reaches the private fields and functions of its classes, and a function of another module does not: "`hp` is private to `game.units`".
- `abstract class` is required when any function has no body, and it holds at least one such function, its own or one its base leaves open. An abstract function takes `self`, and `construct` and `destruct` are never abstract. `final` is no mark and is refused.
- `concrete fn` replaces an entry of the base.
- Fields are private to the module unless `pub`, and no field is a bitfield. A literal outside the module names `pub` fields only, and names a class of another module as `shapes.Label { }`. Defaults fill the rest. The default of a field of a function type names a function declared at module level in the module of its class, and a function of another module, an `extern fn` and a function of a class body are refused. An inline class field without a default takes `T()` when `T` has a `construct` without parameters. It takes `T { }` when `T` has no `construct` and every field of `T` has a default. A field `[N]T` takes one such value per element, made first to last. Otherwise the literal must name it.
- A class with a `construct` is made by `T(args)` alone, `T()` included, and a class without one by `T { fields }` alone. The other form is refused: "`Circle` has a `construct`, write `Circle(...)`". `alloc` before either creates on the heap and returns `*T`. Without it the form makes a class value in a `let`, as an inline field of a class, or as an element of an array, and it stays there. It is never copied, passed or returned, and `&x` hands it on. A class has one `construct`, and every other maker is a static function. The defaults fill the fields, then `construct` runs. `destruct` runs in `delete` and in the teardown at the end of a block, so neither is called by name. A `construct` that can fail is written `may fail`, leaves with `fail` and succeeds at its end. Every path that succeeds assigns every field without a default, which the compiler checks. A `construct` without `pub` is private to its module as every member is, so another module writes no `T(args)` and inherits the class only with a `construct` that leaves the call out. `T(args)` carries the error of `construct` to the handler at the call, and a failed `alloc` frees the object.
- A class whose base has a `construct` with parameters has a `construct` that calls `self.super.construct(args)` as its first statement. "`Circle` must call the `construct` of `Shape`" refuses any other. `try` forwards a failure of the base, and no handler goes on after it. A `construct` over any other base may leave the call out. The fields of the base then keep their defaults, and it sets each field without one itself. A class without a `construct` runs the one of its base, which takes no parameters and cannot fail. A `construct` that fails tears down what was built before it, in reverse order: every field already set, then each base whose `construct` finished, with its `destruct`. Its own `destruct` does not run.
- `destruct` takes `self` alone, gives no result and cannot fail. `delete(p)` runs the teardown of the object, by the section "Ownership", and frees it. `delete(s)` of a slice tears its elements down last to first and frees the memory, and of a `str` it frees the bytes. `delete` of `none` does nothing. `free` is an ordinary name. A class value of a `let` is torn down at the end of its block, and so is each element of a local array of them, last to first.
- `=`, `let`, an argument and `return` of a class value are refused: "a class value cannot be copied, pass `&x`". No struct, tuple, union or `?T` holds one.
- `p as? *C` on a pointer to a class or to an interface gives a `?*C`: the object when its class is `C` or below it, and `none` otherwise, for a struct too. `as` goes to a base alone, and `p as *C` down a chain is refused with a message that names `as? *C`. `as?` to an interface, to a struct and to a class that cannot hold the object is refused. `==` on class pointers is object identity.

```anti refused
//! error: `Circle` has one `construct`, and every other maker is a static function
class Circle
{
	r: f32 = 1.0,

	fn construct(self) { }
	fn construct(self, r: f32) { self.r = r; }
}
```

## Interfaces

An interface holds functions alone, each with `self` and without a body. A class or a struct implements any number.

<!-- overview: context, docs-style:ignore
```anti
import anti.text;
class Shape
{
	pub x: f32 = 0.0,
}
```
-->
```anti
interface Writable
{
	fn write_to(self, out: *text.Builder);
}

interface Drawable
{
	fn draw(self);
}

class Circle inherits Shape implements Writable, Drawable
{
	pub fn write_to(self, out: *text.Builder) { }
	pub fn draw(self) { }
}

struct Dot implements Drawable
{
	at: int,
	pub fn draw(self) { }
}

let c = Circle { };
let b = text.Builder { };
let w: *Writable = &c;
w.write_to(&b);
```

The type gives each function of the interface as a `pub fn` of the same name and signature. A class implements what its base implements. Two interfaces that declare one name with two signatures are refused together. The functions of an interface are public, so none of them takes `pub`, and an interface holds no field and no constant.

`&c` converts to `*Writable` where one is expected. A pointer to an interface is two words, the object and a table. The table holds the functions of the interface for the type of the object, and a call through the pointer reads it there. `delete(w)` runs the teardown of the object and frees it. `==` on two pointers to one interface compares the objects, and `?*Writable` holds `none`. A pointer to an interface does not convert to one of another interface. The C header shows no interface.

## Generics

Functions, structs, classes and interfaces take type parameters between `<` and `>`. A constraint after `:` states what the generic needs from a type: a hook of the operator table such as `lt`, `add`, `iter` or `hash`, or an interface, combined with `+`. A set of constraints has no name of its own, and the parameter writes the sum, as `T: eq + lt`. The compiler checks the body against the constraints where the generic is written and every use where it is used, so an error lands in the code that made it. A parameter without constraints can be stored, copied, passed on and measured with `size_of`, which is what a container needs. A type parameter takes a type alone, never a constant. The compiler declares the constraint `Float`, which `f32` and `f64` meet and no other type. It gives the hooks `add`, `sub`, `mul`, `div`, `neg`, `lt` and `eq`, and a value of its parameter converts with `as` as an `f32` or an `f64` does. It declares `Default` too, which every type with a default value meets, see [Types](#types), and `alloc [n]T` over a type parameter needs it. `T: Text` takes every type that stands in the `{}` of an `f"..."`, and `f"{x}"` with an `x: T` needs it. Such a value takes no format specification and gives no call of `to_text`, since a number has none. `T: lang.Text` is the same constraint. `hash` is the constraint that `x.hash()` on a value of `T` needs.

<!-- overview: context, docs-style:ignore
```anti
import anti.collection.{List};

struct Person
{
	name: str,
}
```
-->
```anti
fn max<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

struct Pair<A, B> { first: A, second: B, }
struct Ring<T> { items: [8]T, head: int, }
interface Source<T> { fn next(self) -> ?T; }

let p: Pair<int, str> = Pair { first: 1, second: "one" };
let q = Pair<int, str> { first: 2, second: "two" };
let m = max(3, 7);                     // max<int>
let people = List<Person> { };
```

A generic interface is a constraint with its type arguments. A pointer to a class meets it when the class or a base of it implements the interface. A class is a type argument where the generic keeps its `T` in place: as a field of a class, behind `*T` or `?*T`, through `alloc T { }`, `alloc T()` and `delete`, and as the argument of another generic that keeps it in place. A generic that copies its `T` refuses one, so `List<Shape>` of a class `Shape` is an error that names `push`, and `List<*Shape>` holds pointers.

<!-- overview: context, docs-style:ignore
```anti
import anti.collection.{Map};
interface Source<T> { fn give(self) -> T; }
```
-->
```anti
fn count<C: iter>(c: C) -> int
{
	let n = 0;
	for x in c {
		n += 1;
	}
	return n;
}

fn total<C: Source<int>>(c: C) -> int
{
	return c.give() + c.give();
}

fn find<K: eq + hash, V>(m: *Map<K, V>, k: K) -> ?V
{
	return m.get(k);
}
```

Type arguments are inferred from the arguments of a call, and those of a literal of a generic struct from its field values, and written out where nothing gives them. A number literal takes the type the others fix, whatever its place, and `int` or `f64` where none does. Inference walks up the bases of an argument, and the first base that matches decides. `drain(&c)` with `Countdown inherits Steps<int>` gives `T = int` for a parameter `*Steps<T>`. In an expression, `<` after a name opens type arguments when a list of types closed by `>` follows and the token after it is `(`, `.` or `{`, so `a < b > c` stays two comparisons. `>>` closes two lists. Every use with concrete arguments gets its own compiled copy, with no boxing, and two uses with the same arguments are one type in every module. A generic that nothing uses compiles to nothing. A dev build marks a copy link-once, and the whole-program pass of a release build merges copies whose code is identical. A function of a body takes no type parameters of its own, and a `worker fn` takes none. A library file stores a generic as its checked syntax tree with its parameters open, and each use lowers that tree with its arguments. C sees no generic and no copy of one, so `export` before a generic function, struct or class is refused.

A generic type declares language hooks, so `for x in list` works for every copy of a `List<T>` with `operator fn iter`. A generic function may be `may fail`. A function type is no type argument, and a struct that holds a function is one.

```anti
struct Node<T> { value: T, next: ?*Node<T>, }

class Stack<T>
{
	head: ?*Node<T> = none,

	pub fn push(self, keep v: T)
	{
		self.head = alloc Node<T> { value: v, next: self.head };
	}

	pub fn top(self, fallback: T, f: fn(T) -> int) -> int
	{
		let h = self.head else {
			return f(fallback);
		};
		return f(h.value);
	}
}

fn total<T: add>(chunk: []T, zero: T) -> T
{
	let sum = zero;
	for x in chunk {
		sum = sum + x;
	}
	return sum;
}
```

## Ownership

`own` on a field of a class says that the object owns what the field holds. The field is a pointer, a pointer to an interface, a slice, a `str`, or a `List`, a `Map` or a `Set`. An `own` slice and an `own` collection delete each element that is a pointer, a slice or a `str` as well, and an `own` place holds text of the heap alone. The teardown, `destruct` and `anti.json` follow it. `own` anywhere else is refused: "`own` stands on a field of a class". Inline class fields belong to the object by definition. The compiler writes one teardown for every class, which `delete` and the end of the block of a `let` run. It runs `destruct`, deletes each `own` field, tears down each inline class field, in reverse order of declaration, and ends with the teardown of the base. An `own` slice of class values tears its elements down last to first, as a local array does. Every element of `alloc [n]T` of a class is built, with `construct` when the class has one without parameters. `delete` and the teardown trap on a zero table with the class name in every mode, and `as?` and a dispatch do in dev mode.

<!-- overview: context, docs-style:ignore
```anti
class Texture
{
	pub id: int = 0,
}
```
-->
```anti
class Buffer
{
	own data: []byte,
	name: str,
	shared: *Texture,
}
```

A class value stays where it is made. It is made in a `let`, as an inline field of a class, as an element of an array, or by `alloc`, and code reaches it through a `*T`. Every other value, a struct with a pointer in it among them, is copied as its bytes and has no teardown. `=` to an `own` field frees nothing, so a program deletes the old value first, and the memory checks report a value it loses. A program takes the object out of an `own ?*T` field by reading the field into a local and writing `none` into it. A plain pointer owns nothing, so a function that deletes what it receives says so in its text. `*alloc T { }` is refused, since nothing could free the new object.

<!-- overview: context, docs-style:ignore
```anti
class Person
{
	pub age: int = 0,
}

class Texture
{
	pub id: int = 0,
}
```
-->
```anti
fn read(t: *Texture) -> int { return t.id; }
fn grow(p: *Person) { p.age += 1; }
fn lend(f: fn(*Person)) { let one = Person { }; f(&one); }
fn total(xs: []int) -> int { return xs.len; }

let t = Texture { id: 7 };
let id = read(&t);
lend(fn(p) { p.age += 1; });
```

A list whose nodes own their successor pushes at its front by `=`, which frees nothing.

```anti
class Node
{
	pub value: int = 0,
	pub own next: ?*Node = none,
}

class Chain
{
	own head: ?*Node = none,

	pub fn push_front(self, value: int)
	{
		let n = alloc Node { value: value };
		n.next = self.head;
		self.head = n;
	}
}
```

`keep` before a parameter says that the function may store it. It stands on a parameter whose type holds a pointer or is a type parameter, `keep self` included, and is part of the signature. A function that stores a parameter without it is refused. So is a caller that passes the address of a local to a parameter with it. A named function that keeps a pointer is no function value.

```anti
import anti.collection.{List};

class Enemy
{
	pub hp: int = 10,
}

class Wave
{
	pub enemies: List<*Enemy>,

	pub fn add(self, keep e: *Enemy)
	{
		self.enemies.push(e);
	}
}

fn spawn(w: *Wave)
{
	w.add(alloc Enemy { hp: 3 });
}
```

```anti refused
//! error: `&n` refers to the local `n`, which ends at line
import anti.collection.{List};

fn count(all: *List<*int>)
{
	let n = 1;
	all.push(&n);
}
```

A parameter without `keep` stays lent inside a struct. A call that hands the struct to a function that surely stores the field is refused. A function that only reads the field takes it.

```anti refused
//! error: `p` is not marked `keep`, so `store` cannot store it [escaping-local]
struct Holder
{
	at: *int,
}

class Shelf
{
	pub at: ?*int = none,
}

fn store(s: *Shelf, h: *Holder)
{
	s.at = h.at;
}

fn lend(s: *Shelf, p: *int)
{
	let h = Holder { at: p };
	store(s, &h);
}
```

A local reference is passed alone. A struct that holds one, or a pointer to such a struct, goes to no function, and no function of it is called: "`h` holds the local reference `&c`, and `close` could keep it, make `c` with `alloc` and `defer delete(c)` before `h`, and store `c`".

A struct literal, a struct that a call gives and each part of one have an address until the end of the statement: `mk(x).v.size()`, `[a, b][i].hash()`. A pointer into one stays inside the statement, the block of a `for` or an `if let` included. `let p = mk(x).me();` is refused: "`mk(...)` ends with this statement, bind it with `let` first".

## Pointers

`none` is the pointer that points to no value. It is a concept of the language, and zero is today's encoding of it. `null` is refused with a message that names `none`. `*T` is never `none`. `?*T` may be `none` and must be checked before use. The check narrows the type in the block it guards and through `&&`. After `if n == none { return 1; }`, whose block leaves, `n` is a `*T` for the rest of the block around it.

<!-- overview: context, docs-style:ignore
```anti
struct Node { value: int }
let default_node = Node { value: 0 };
```
-->
```anti
fn find(name: str) -> ?*Node { return none; }

let n = find("root");
if n != none {
	n.value = 1;          // n is *Node here
}
let m = n else { return 1; };
let k = n ?? &default_node;
if n != none && n.value > 0 { }
if n == none { return 1; }
n.value = 2;              // n is *Node from here on
```

The check narrows a name alone, and an assignment to the name ends the narrowing. A loop ends it before its first turn for a name that its body assigns, and a `defer` reads a name that a later statement assigns as declared. A check does not narrow a name that a closure of the function assigns or whose address the function takes, so the code reads it through `if let`. A field such as `n.next` stays a `?*T` after its test, so the code binds it to a name first, with `let m = n.next else { }` or `if let`:

```anti refused
//! error: `n.next` may be `none`, check it or use `?*T`
struct Node { value: int, next: ?*Node }

let last = Node { value: 2, next: none };
let n = Node { value: 1, next: &last };
if n.next != none {
	let v = n.next.value;
}
```

`alloc T { }` returns `*T`, and `alloc [n]T` returns a `[]T` of `n` defaults at the alignment of `T`. A `T` without a default, see [Types](#types), is refused, and `alloc [n]?T` holds `none` in each element. Both end the program when memory runs out, and a negative `n` traps in dev mode. Every pointer in an `extern fn` is `?*T`. No pointer arithmetic beyond indexing. A function value follows the same rule: `fn(...)` never holds `none` and `?fn(...)` may.

`p as *U` between two pointer types is a view, the same address read as another type. Both types are plain data, so a view from or to an object or a pointer to an interface is refused. Bytes reach any memory, every pointer is one type and an integer meets its other sign. A struct holds its parts and an array its elements. Two structs of which neither holds the other keep apart. A view used where it stands reaches any memory, and a view passed on is a pointer of its own type. A release build orders loads and stores by these rules. [Slices and views](site/developers-guide/12-memory.md#slices-and-views) of the guide holds them.

## Optional values

`?T` is a `T` or `none`, for a value of any type but a class, and follows every rule of `?*T`. It compares with `none`, narrows after a test, and works with `if let`, `let ... else` and `??`, and it is used as a `T` only after a test proves it holds one. `==` and `!=` also compare a `?T` with a `T`, on either side, and `none` is equal to no `T`: `v == 5` is false for a `v` that is `none`, and `v` is still a `?int` after it. `none` means that nothing is there, which is normal, and a failure is `may fail`: `map.get(key)` gives `?V`, and `text.parse_int(s)` stays `may fail`. A `?T` of a value type is the value and one flag byte, padded to the type's alignment, and `?*T` and `?fn(...)` stay one pointer. `?Match` is a `?T` of `Match`. The C header writes `?T` as `struct anti_opt_<T>` with `value` and `has`, and a user type name stands after its length there, `anti_opt_4Spot`.

<!-- overview: context, docs-style:ignore
```anti
import anti.collection.{List, Map};

struct User { id: int, }
let ages = Map<str, int> { };
let queue = List<int> { };
```
-->
```anti
fn find_user(id: int) -> ?User { return none; }

let age = ages.get("Ann") ?? 0;
if let a = ages.get("Ann") { }
let first = queue.get(0) else { return 1; };
let is_thirty = ages.get("Ann") == 30;
```

## Descriptors and JSON

Every class has a descriptor: name with the module path, parent and size. `as?` and `type_name` read it. `anti.lang.Object` gives every class `type_name`, `to_text` and a `destruct` that does nothing. `type_name()` gives the name of the class with its module path, such as `app.Circle`, and `to_text(out)` writes that name into a `*Sink`.

`anti.json` saves and loads a value of any class or struct. `json.write(out, value)` takes a `*Sink` and a `*T` and writes one line, with the class of each object in `$type`. `json.read<T>(text, texts)` gives a new `*T` that the caller deletes, or fails with a `json.ReadError`, whose `path` names the place, such as `enemies[3].hp`.

```anti
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

class Enemy
{
	pub hp: int = 10,
}

class Level
{
	pub name: str = "start",
	pub own title: str = "",
	pub own enemies: []*Enemy,
}

fn save(level: *Level, out: *text.Builder)
{
	json.write(out, level);
}

fn load(s: str, texts: *mem.Arena) -> *Level may fail
{
	let level = try json.read<Level>(s, texts);
	io.println(level.name);
	return level;
}
```

- The text of an `own` field, here `title`, is memory of the object, and so is an `own` slice. `delete` of the object frees both. Every other text and slice stands in the `mem.Arena`, here `name`, and goes with it.
- A field that the text lacks keeps its default, or what `construct` gave it. A member that no field has is passed over. A member that stands twice fails the read.
- A text nests at most 200 levels, and a deeper one fails.
- A read that fails deletes what it made.
- The call is refused for a type with a field that has no text, such as a `*T` without `own`, a function or a `Regex`. The message has the way to the field. A type that keeps memory with a size beside it, a `text.Builder` or an `Arena`, is refused as well.
- A union holds integers and floats alone, since its bytes come from the text as they are.

A class or a struct with a form of its own implements `json.Custom`. A class that owns bytes by an `own` pointer and a count does so, or holds an `own []byte`. Every field of such a type has a default, since `read_json` may fail before it sets one.

```anti
import anti.json;

struct Celsius implements json.Custom
{
	degrees: f64 = 0.0,

	pub fn write_json(self, w: *json.Writer)
	{
		w.real(self.degrees);
	}

	pub fn read_json(self, r: *json.Reader) may fail
	{
		self.degrees = try r.real();
	}
}
```

## Operator hooks

`operator fn` with a fixed name, in the body of a struct or a class, maps an operator to a function. Only the left operand's type is looked up.

```anti
struct Vec2
{
	x: f32,
	y: f32,

	operator fn add(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x, y: self.y + o.y }; }
	operator fn lt(self, o: Vec2) -> bool { return self.x < o.x; }
}

let a = Vec2 { x: 1.0, y: 2.0 };
let b = Vec2 { x: 3.0, y: 4.0 };
let v = a + b;
if a == b || a < b { }
```

The twelve names, in a struct `T`:

| Hook | Signature | Operator |
|---|---|---|
| `eq` | `(self, o: T) -> bool` | `==` and `!=` |
| `lt` | `(self, o: T) -> bool` | `<`, `>`, `<=` and `>=` |
| `hash` | `(self) -> u64` | `x.hash()` |
| `add sub mul div` | `(self, o: T) -> T` | `+ - * /` |
| `neg` | `(self) -> T` | unary `-` |
| `index` | `(self, i: I) -> V` | `e[i]` |
| `set_index` | `(self, i: I, v: V)` | `e[i] = v` |
| `iter`, `next` | see [Loops](#loops) | `for x in e` |

In a class, `eq` and `lt` take `o: *T`, and `add sub mul div neg` are refused, since a class value is never returned. Another name is an error that lists the twelve, and a hook with a wrong signature is an error that gives the right one. A hook is `pub` and also an ordinary function, so `a.add(b)` is `a + b`. `f"..."` writes a class through `to_text`.

A compound assignment takes numbers alone, so `a += b` on a type with the hook `add` is refused and `a = a + b` is the form.

```anti refused
//! error: `+=` does not apply to `Money`
struct Money
{
	cents: int,

	operator fn add(self, o: Money) -> Money { return Money { cents: self.cents + o.cents }; }
}

let total = Money { cents: 100 };
let more = Money { cents: 50 };
total += more;
```

## Default equality and hash

A struct, a tuple, an array and a `?T` have a default `==` and a default `hash` when every part has them. Both take the parts in order: a `str` by its bytes, a pointer by its address, a nested struct by its own hook or its default. `x.hash()` gives a `u64`. A number hashes through the finalizer of MurmurHash3 with zero of either sign as one value. Two values equal by `==` hash alike, so a struct that gives `eq` and no `hash` has no hash. A union and a slice have no default `==`, and no type gets a default `<`.

A class compares by identity unless it gives `operator fn eq`, and has a hash only when it gives `operator fn hash`. `==` on two class pointers compares the addresses, and `*p == *q` compares the objects.

```anti
class Name
{
	pub text: str = "",

	operator fn eq(self, o: *Name) -> bool
	{
		return self.text == o.text;
	}

	operator fn hash(self) -> u64
	{
		return self.text.hash();
	}
}

let n = Name { text: "id" };
let m = Name { text: "id" };
let same = n == m && n.hash() == m.hash();
let other = &n == &m;
```

## Threads

`worker fn` at module level marks a function that runs on another thread. Its parameters and its result are of types that may be sent: a number, a `bool`, a `char`, an enum, a struct, tuple, array or `?T` of such types, and a pointer to an `Atomic`, a `Locked` or a `Channel` of `anti.thread`. A `Locked` may hold a `List`, a `Map` or a `Set` as well. A handle, such as a `fs.File`, cannot be sent, and neither can a type that holds one. It takes no type parameters, cannot fail and names no module variable.

`thread.parallel` cuts a slice into chunks of a size and runs a worker over each. Its worker takes one chunk, the one slice a worker takes. `thread.start` runs a worker as a job, whose `join` gives the result. The job keeps its argument, so a pointer to a local is refused there.

```anti
import anti.thread;

worker fn sum(chunk: []int) -> int
{
	let total = 0;
	for x in chunk { total += x; }
	return total;
}

worker fn count(hits: *thread.Atomic<int>) -> int
{
	for 0..500 { hits.add(1); }
	return 500;
}

fn run(data: []int)
{
	let parts = thread.parallel(data, 250, sum);
	let hits = alloc thread.Atomic<int> { };
	let job = thread.start(count, hits);
	let done = job.join();
	delete(hits);
	delete(parts);
}
```

```anti refused
//! error: `names: []str` cannot be sent to a worker
worker fn longest(names: []str) -> int { return names.len; }
```

## Shared state

Threads share the three types of `anti.thread`. `Atomic<T>` holds an integer that starts at 0, with `load store add sub swap compare_swap`, each sequentially consistent. `add`, `sub` and `swap` give the value before. `Locked<T>` holds a value behind a lock, which `with` holds for one call. No part of the value leaves the function literal given to `with`, and a number or a `text.copy` does. A pointer to one of the three types that the value holds leaves too. `Channel<T>` is a queue, whose `send` waits while it is full and keeps its value, and whose `recv` gives `none` once it is closed and empty.

```anti
import anti.collection.{List};
import anti.thread;

worker fn fill(ends: (*thread.Channel<int>, *thread.Locked<List<int>>)) -> int
{
	let (work, done) = ends;
	while true do {
		let n = work.recv() else { break; };
		done.with(fn(l) { l.push(n); });
	}
	return 0;
}
```

## Runtime options

The runtime takes three options from the command line of a program and removes them from `args`: `--anti.threads=<n>`, the size of the worker pool, `--anti.backtrace`, which turns the frames of an error on in a release build, and `--anti.hash_seed=<n>`, the seed of the hashing collections. An option given twice takes its last value. Another argument that starts with `--anti.` ends the program at start with status 70, and so does a value an option does not take.

## Tests

A module has at most one `tests` block, which holds its tests. A helper of the tests is a private function of the module. The block sees the module's private items and is compiled only by `anti test`.

<!-- overview: context, docs-style:ignore
```anti
class Stack
{
	pub top: int = 0,

	pub fn new(size: int) -> *Stack { return alloc Stack { }; }
	pub fn push(self, v: int) { self.top = v; }
}
```
-->
```anti
fn full_stack() -> *Stack
{
	let s = Stack.new(4);
	s.push(1);
	return s;
}

tests
{
	fn push_grows()
	{
		let s = full_stack();
		assert(s.top == 1);
	}
}
```

A function of a `tests` block takes no parameters and returns nothing:

```anti refused
//! error: a `tests` function takes no parameters and returns nothing
tests
{
	fn adds(n: int) { }
}
```

`anti test` compiles each module with `--tests`, writes a runner that calls its tests, links it and runs it. The dev run links an object of every module the one under test imports, so a module of the standard library carries a `tests` block too. It prints `ok <module>.<test>` for a test that returned, and a test that traps prints `FAIL <module>.<test>` and then the line of the trap and the frames. `anti test --release` runs the same tests with the checks and the assertions off. In a project, `anti test` without `-I` finds the library files of the modules of the project itself, as a build of `anti build` in the same mode writes them, and without a file it tests every module of `src/` that declares a test. `anti test --release` reads the release library files.

## C interop

C functions in, Anti functions out, structs shared without marshalling.

<!-- overview: context, docs-style:ignore
```anti
struct Vector2 { x: f32, y: f32 }
struct Color { r: u8, g: u8, b: u8, a: u8 }
```
-->
```anti
import anti.c;

extern fn printf(fmt: ?*byte, ...) -> c.int;
extern fn DrawCircleV(center: Vector2, radius: c.float, color: Color);

export fn dot(a: Vec2, b: Vec2) -> c.int { return a.x * b.x + a.y * b.y; }
export struct Vec2 { x: c.int, y: c.int }
export union Bits { whole: u32, parts: [4]u8 }
export const LIMIT: c.int = 8;
export enum Mode: u8 { Read, Write }

link framework "CoreAudio";
```

`extern fn` declares a C function. Every pointer of one is `?*T`, `...` declares a variadic one, whose arguments are integers of 32 or 64 bits, `c.long` and `c.ulong` among them, `f64` or pointers, and `may fail` and `export` are refused on it. Its signature takes C types alone: a `char`, a `str`, a slice, a tuple, an optional value, an array by value and an `own` parameter are refused, and so is a struct by value with such a field. One C function has one signature in a program, and a second `extern fn` of its name with another one is refused. `export` on `fn`, `struct`, `union`, `enum` and `const` implies `pub` and puts the item into the C header, a function under its unmangled name and an enum as a C enum. The signature of an `export fn` and the fields of an `export struct` or `export union` use sized integers, `int`, `f32`, `f64`, `bool`, the C types, pointers to such types, exported structs, unions and enums, and function pointers of such signatures. A `?T` of such a type passes as `struct anti_opt_<T>`. `char`, `str`, slices, tuples, arrays by value and non-exported structs are refused, and a field may be a fixed array of an allowed type. An `export const` has a numeric type, `bool` or `str`. An exported name that `<stdbool.h>`, `<stddef.h>` or `<stdint.h>` defines, as `SIZE_MAX`, is refused. Every `pub` function of an exported struct or enum is in the header as `<Type>_<fn>`. `export` before a class, an interface, a generic, a function of a class body and an `operator fn` is refused. `link framework "Name";` links a macOS program against a framework of Apple's SDK. A Linux program that reaches `anti.graphics`, `anti.audio` or `anti.raylib` links dynamically against glibc 2.35, and every other one statically against musl.

`anti bind raylib_api.json` and `anti bind --clang header.h` generate bindings. `anti build --lib static|shared` builds a library with a header. A name of the header that C or C++ reserves gets a trailing `_`, and an `export fn` with such a name is refused. The struct of a `?T` in the header writes the length before a user type name, `anti_opt_7my_type`.

## Checks and debugging

In dev mode every array, slice and `str` index is bounds-checked, signed arithmetic traps on overflow, the least value divided by minus one and unary `-` of it among it, a narrowing `as` checks its range, a float converted to an integer is checked against the range of the type, a value stored into a bitfield is checked against its width, a conversion to `char` or to an enum checks the value, division and shifts are checked, the count of `alloc [n]T` is checked, and `assert` is active. A collection that a loop changes while it walks it stops the program, and so does a `with` on a lock that the thread holds. `-g` writes line information. In release none of it is emitted, and every target gives the result of ARM64: a division or a remainder by zero gives 0, the least value divided by minus one gives itself, a shift takes its count modulo the width, and a float out of the range of its integer type saturates, with 0 for NaN. Where the operands are constants, the checker refuses what a dev build would stop, in every mode: a signed `+`, `-`, `*` or unary `-` out of range, a division by zero or of the least value by minus one, a shift count below zero or at or above the width, an `as` to an integer type that cannot hold the value, an `as` to `char` of a value that is no Unicode scalar value, an `as` to an enum without that value, a constant index or bound below zero, one past the end of a fixed array or of a constant `str`, a constant count below zero of `alloc [n]T`, and a constant that does not fit the width of the bitfield it is stored into. No option of antic changes which checks a mode has.

```anti refused
//! error: `100 + 100` does not fit `i8`
let x: i8 = 100 + 100;
```

`-g` writes the line of every statement and an entry per function, and the link keeps the debug sections, so lldb and gdb stop by file and line and print a backtrace of Anti function names. Every executable and shared library carries a build id in `anti_licenses`. A release binary carries no symbol data. The program is its one link with `-g`, stripped. `anti build --release` writes a symbols archive beside it, `<program>-symbols.zip`, with that link as it stands, the map of the program's functions and, on Windows, the PDB. On macOS the archive carries the DWARF of the dSYM, so a frame resolves without the build directory, and the program is the same bytes in any directory. `anti symbols inventory` and `check` read the build id of every program in a directory. With `resolve` they collect the archives of a deployment and turn a raw trace into names and lines. `resolve` names a frame from the debug link and fills what it lacks from the map. `StackTrace` has `capture`, `frames`, `text` and `symbolize`, which names the function of a frame in every build and its file and line in a `-g` build. `--anti.backtrace` turns the frames of an error on in a release build.

The memory checks, which `anti run` and `anti test` build with in dev mode and which `antic` and `anti build` add with `--memory-checks`, make a build find a use after free, a double free and a read or write outside a heap block while the program runs, and report the leaks at exit with where each block was allocated. The back end emits the checks of AddressSanitizer before every load, store and copy, that of an argument and of a result included, and the build links the runtime of AddressSanitizer from the runtime archive. `--no-memory-checks` turns them off in `anti run` and `anti test`, since the program runs slower with them. A release build of `anti` has none, and `--release` with `--memory-checks` is refused. windows-arm64 has no such runtime, and antic refuses the option there. `anti run` and `anti test` put the report through Anti's own symbolizer, so every frame reads as a name, a file and a line, and the leak report leaves out what the runtime keeps from start to exit on purpose. A pointer into a collection kept across a change of its size is a use after free, and the checks find it.

`anti build` writes the archive for a program alone. `resolve` leaves the frames of a Windows program raw. The memory checks of windows-x86_64 report no leaks.

## Processor levels

A level is a code-generation setting, not a target. `--cpu` takes `v1`, `v2` or `v3` on x86_64 and `armv8.0`, `armv8.2` or `armv8.5` on ARM64, and each target has a default.

```sh
antic --target linux-x86_64 --cpu v2 -o server server.anti
antic --cpu armv8.2 -o server server.anti
```

| Target | Default level |
|---|---|
| linux-x86_64, macos-x86_64, windows-x86_64 | `v3`, x86-64-v3 |
| macos-arm64 | `armv8.5` |
| windows-arm64 | `armv8.2` |
| linux-arm64 | `armv8.0` |

x86-64-v3 writes the VEX forms of the scalar float instructions, and an atomic operation is one instruction at `armv8.2` and above. The runtime archive holds one runtime per target and level in `lib/<target>/<level>/`, so a program below the default links a runtime of its own level. Every program checks the processor at start against the level of the runtime it linked, and refuses a machine below it. The native libraries are built for the default level alone, and a program below it that imports one is refused at link. They and the runtime compile with `-ffp-contract=off`, so they fuse no multiply and add, as antic does not. `antic --print-cpu-levels` prints the table.

## Warnings and safety checks

The compiler reports four kinds of problem. An error stops every build and nothing silences it. A warning prints and carries on in a dev build and stops a release build, and `allow(name, "reason")` silences it. A safety check stops every build and has a name, and nothing silences it. A run-time check of a dev build writes `trap: <check> at <file>:<line>:<column>` and the frames and aborts. It is not compiled in release.

```anti
import anti.text;

fn sum_all(lines: []str) -> int may fail
	allow(shadowed-catch, "the handler hands the error on")
{
	let e = 0;
	for l in lines {
		let n = text.parse_int(l) catch e {
			fail e;
		};
		e = e + n;
	}
	return e;
}
```

Every warning and every safety check has a stable name at the end of its message, as in `` `e` shadows the outer `e` [shadowed-catch] ``. `allow` stands before a statement, last in a declaration's header, or at the top of the file ending with `;`, before the imports or among them. It takes one name and a required reason, and is not part of a signature. One that silences nothing is the warning `unused-allow`. `antic --warnings-as-errors` gives the release behaviour in a dev build, and `anti check` uses it. `docs/notes/warnings.md` gives the fix of each.

| Warning | Meaning |
|---|---|
| `shadowed-catch` | The name a `catch` binds hides a variable of an outer scope. |
| `never-fails` | A `may fail` function holds no `fail` and no `try`. |
| `assert-call` | The condition of an `assert` calls a function, which a release build does not run. |
| `single-segment-path` | The module path of a library has one segment, which is for a program's own files. |
| `nothing-exported` | `--lib static` builds a module without an exported item. |
| `unused-allow` | An `allow` silences nothing. |
| `pattern-verb` | A pattern literal holds a verb such as `(*ACCEPT)`, `(*THEN)` or `(*PRUNE)` beside a lookaround, a repeat or a call where PCRE2 may give a wrong match. |

| Safety check | Meaning |
|---|---|
| `escaping-local` | A reference to a local or a parameter would outlive it, the end of a block would read a local that has ended, or a function would store a parameter it does not mark `keep`. |

## Regular expressions

A pattern literal `re"..."` is raw and has type `*Regex`. The compiler checks it with PCRE2 and refuses a malformed one at its byte. The program compiles it once before `main`. `Regex` and `Match` stand in `anti.lang`, so a literal needs no import. PCRE2 is linked only when a program uses a pattern.

<!-- overview: context, docs-style:ignore
```anti
import anti.io;
import anti.regex;
let line = "on 2026-09-23, 7, 8";
let input = r"\d+";
```
-->
```anti
let m = re"(?<year>\d{4})-(?<month>\d\d)".find(line) else {
	fail "no date";
};
io.println(m.group("year") ?? "");

for n in re"\d+".find_all(line) {
	io.println(n.text);
}
let parts = re",\s*".split(line);
defer delete(parts);
re"(?<y>\d{4})-(?<m>\d\d)".replace(io.out(), line, "${m}/${y}");

let r = regex.compile(input) catch fatal;
defer delete(r);
let first = r.find(line);
```

`find` gives the first match as a `?Match`. `find_all` gives the matches that do not overlap one by one to a `for`, and an empty match moves on by one character. `split` gives a heap `[]str` of the parts between the matches, each a view of the text. `replace` writes the text into a `*Sink` with each match replaced by a template. The template names groups as `$1`, `${1}` and `${name}`, and `$$` writes `$`. A group that the pattern lacks or that took no part writes nothing.

A `Match` has `text`, `start` and `end`, the last two as byte offsets into the searched text. `group(n)` and `group(name)` each give a `?str`. Group 0 is the whole match, and a group that does not exist or took no part gives `none`. The compiler does not check the names of groups. A match and a walk point into the text and at the pattern, so the text and the pattern have to outlive them. `m.text` is a view of the text. `m.group(n)` counts as a reference to `m`, so a function that returns a group of a local match returns a copy, `text.copy(g)`. A byte that is no UTF-8 matches nothing, and the text around it is searched.

A search that reaches the match limit of PCRE2 gives no match in every mode, with no message. `find` then gives `none`, `find_all` and `split` stop there, and `replace` writes the rest of the text as it is. `regex.compile(text)` gives a `*Regex` that the caller deletes. It may fail with `regex.BadPattern`, whose message names the byte. A pattern literal is no constant expression, and `delete` of one is refused.

Flags are PCRE2's inline flags, `(?i)`, and `\d`, `\w` and `\s` mean their ASCII sets, with `(*UCP)` for the Unicode ones. No match reads or writes anything global.

## Collections

The collections of `anti.collection` are generic classes: `List<T>`, `Map<K, V>` and `Set<T>`. A collection is made with a literal, `List<int> { }`, and stays where it is made, as every class value does. It owns its storage, stores its elements by value and gives its storage back at its teardown. What its elements point at stays with the program. Reading gives a copy, as a `?T` where nothing may be there.

```anti
import anti.collection.{List, Map};

struct Person
{
	name: str,
	age: int,
}

let people = List<Person> { };
people.push(Person { name: "Ann", age: 41 });
let first = people.get(0) ?? Person { name: "", age: 0 };
people.insert(0, Person { name: "Bob", age: 40 });
let gone = people.remove(1);
let count = people.len();
for p in people.refs() {
	p.age += 1;
}

let ages = Map<str, int> { };
ages.set("Ann", 41);
let age = ages.get("Ann") ?? 0;
for (k, v) in ages { }
for name in ages.keys() { }
```

`Map` walks in insertion order, the same on every run. A hashing collection mixes its hashes with a seed the runtime chooses at start from the random source of the system. `lang.hash_seed()` gives it, and `--anti.hash_seed=<n>` fixes it for a test. `sort` and `sort_by` are functions of `anti.collection` that take a slice, such as the one `items()` lends until the next change.

```anti
import anti.collection.{List, Set};

let scores = List<int> { };
scores.push(3);
scores.push(1);
collection.sort(scores.items());

let seen = Set<str> { };
let added = seen.add("Ann");
let known = seen.has("Ann");
```

A collection is a class without `eq` and without `hash`, so `==` on two of them is their identity.

`delete_all` of `anti.collection` empties a collection. It first deletes each element whose type is a pointer, a pointer to an interface, a slice or a `str`, last to first. Of a map it deletes each value and each key of such a type. The collection stays in use, and an `own` collection that `delete_all` emptied has nothing left for its teardown.

Each `str` it deletes must be heap text, made with `text.copy` for a literal. A literal in an `own` place is refused, `""` apart. A map with literals as keys needs no copy when a loop over `m.values()` deletes each value and `m.clear()` empties the map. `clear` deletes nothing.

```anti
import anti.collection.{List, delete_all};

class Enemy
{
	pub hp: int = 3,
}

let enemies = List<*Enemy> { };
enemies.push(alloc Enemy { });
delete_all(&enemies);
```

A class is no element, since a collection copies its elements. `List<Enemy>` is refused, and the message names `List<*Enemy>`.

`json.write` writes a `List` and a `Set` as an array, and a `Map` as an object for `str` keys and as an array of pairs for any other. `json.read` reads them back, and a key or an element that stands twice fails the read.

## Standard library

The modules under `anti.` ship with the compiler, and a program imports them without `-I`. `anti.lang` is the root and imports nothing.

```anti
import anti.io;
import anti.text;

let n = text.parse_int("42") catch fatal;
io.println(f"{n} items");
```

```anti
import anti.fs;

let f = fs.open("app.log", fs.Mode.Append) catch fatal;
f.write(b"started\n");
f.flush() catch fatal;
f.close();
```

A file, a job of `anti.thread`, a window, a texture, a font, a sound and a piece of music are **handles**. A handle is a struct that names an entry of a table of the runtime, so a copy names the same entry. An operation on a handle whose entry is closed, or on the empty one, ends the program in every mode, as with "stale handle in `Job.join`". At exit the runtime closes every open handle, and a dev build reports a file that is still open and a job that nothing joined.

[The standard library](site/standard-library/index.md) lists every module with its functions. Every function of `anti.math` gives the same bits on every target.

`anti.graphics` draws in units of the largest square that fits the window. `for f in w.frames()` draws one frame per turn, and `f.move`, `f.turn` and `f.scale` give a canvas of its own. Under `anti test` a window opens over a recorder and not on the screen, and `graphics.recorded()` gives the calls of its one frame.

```anti
import anti.graphics.{LIME, PINK, xy};

let w = graphics.open("Hello") catch fatal;
for f in w.frames() {
	f.clear(graphics.RAYWHITE);
	f.circle(xy(0.5, 0.5), 0.25, PINK);
	f.move(0.5, 0.5).turn(45.0).scale(0.1).square(LIME);
	f.text(xy(0.0, 0.0), 0.05, f"t = {w.time():.2f}", graphics.DARKGRAY);
}
```

`anti.audio` plays sounds, tones and music. The loop of `w.frames()` fills the music, and a program without a window calls `audio.update()`. Under `anti test` nothing is heard, and `audio.recorded()` gives the plays of the test.

```anti
import anti.audio;

let ping = audio.tone(880.0, 0.08);
ping.set_volume(0.5);
ping.play();
let song = audio.music("song.ogg") catch fatal;
song.play();
while song.playing() do {
	audio.update();
}
```

## Tools

`anti` builds, runs, tests, checks, formats and documents a project. [The build tool](site/build-tool/index.md) lists its commands, the options of antic and the keys of `anti.toml`.

## Reserved words

Keywords, 41 words: `abstract alloc as assert break catch class concrete const continue defer delete do else enum export extern fail false fn for if implements import in inherits interface let none pub return self size_of struct switch tests true try union while yield`. `null` is refused with a message that names `none`, and `++`, `--` and `?:` with the form to write.

Contextual words, each a word only where it stands: `align` after a struct or union name, `allow` before a statement or item, `by` in a `for` range, `fatal` after `catch`, `framework` after `link`, `keep` before a parameter, `link` at module level, `may` before `fail` after a signature, `never` after `->`, `operator` before `fn` in a body, `own` before a field, `packed` before `struct` or `union`, `super` after `self.`, and `worker` before `fn`. Elsewhere each is an identifier. A class holds its base as `super`, so no member of a class takes that name. `union` names a function of a class after `fn` and a member after `.`.

Type names: `bool byte char f32 f64 i8 i16 i32 i64 int str u8 u16 u32 u64` are identifiers that `anti.lang` declares. Every name of `anti.lang` is visible in every module without an import. A declaration that reuses a type name is refused. Any other name of `anti.lang`, such as `Match` or `Error`, may be declared again. The declaration hides it in its module, where `lang.Error` still reaches it. The C types are `char uchar short ushort int uint long ulong longlong ulonglong size_t float double wchar` of the module `anti.c`, as `c.int` after `import anti.c;`.

Tokens beside the operators of C: `=> -> .. ... ??`, `as?`, the wrapping forms `+% -% *%`, their compound assignments `+%= -%= *%=`, `<` and `>` around type parameters and type arguments with `>>` closing two lists, `?` before any type, and `.{` of a direct import.

String prefixes: `r b br f rf x re`. `fr"` is refused with a message that names `rf"`.

