---
title: "Generics"
description: "Generic functions and classes, constraints, one copy per use, what can be generic, classes as type arguments, generics of library files and the size of the code."
summary: "Generic functions and classes with their type parameters, constraints checked where the generic is written and at each use, one compiled copy per use, what can be generic, generics of library files, and the size of the code, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 100
tags: [compilers, programming-languages]
keywords: [generics, type parameters, constraints, monomorphization, templates, library files, code size]
---

The code that finds the largest of two numbers is the same as the code that finds the later of two dates. Only the type differs. A generic lets you write such code once and use it for many types. This chapter describes generic functions and types, and how to say what they need from a type.

Each section opens with "In short": what the feature is for, a small program and its cost. If you are learning the language, read the parts of [Generic functions and classes](#generic-functions-and-classes) and [Constraints](#constraints) first. The other four matter once you write generics of your own. The parts after them hold every rule, what the compiler makes of the feature and its exact cost.

| You want to | Section |
|---|---|
| write a function or a type once for many types | [Generic functions and classes](#generic-functions-and-classes) |
| compare, add or print a value of a type that you do not know | [Constraints](#constraints) |
| hold an object of a class inside a generic | [Classes as type arguments](#classes-as-type-arguments) |
| know how much code a generic adds | [Copies per use](#copies-per-use) |
| combine a generic with functions as values, errors or operators | [Generic declaration forms](#generic-declaration-forms) |
| offer a generic to other modules | [Generics of library files](#generics-of-library-files) |

Three rules hold in the whole chapter.

- A generic is checked once, where it is written, against the constraints of its type parameters.
- Each use with other types compiles a copy of its own, the code that you would have written by hand for those types. A copy has no boxing, no table of types and no test at run time.
- A release build merges copies whose code is identical.

## Generic functions and classes

### In short

A generic leaves a type open and gives it a name, usually `T`. `Undo<T>` below remembers the value before the last change, and it does not care what the value is. `Undo<int>` is that class for numbers and `Undo<str>` the one for texts.

```anti
//! name: undo
import anti.io;

class Undo<T>
{
	pub now: T,
	before: T,

	pub fn set(self, keep value: T)
	{
		self.before = self.now;
		self.now = value;
	}

	pub fn undo(self)
	{
		self.now = self.before;
	}
}

fn undo_from<T>(keep start: T) -> *Undo<T>
{
	return alloc Undo<T> { now: start, before: start };
}

fn main() -> int
{
	let volume = undo_from(5);
	defer delete(volume);
	volume.set(9);
	volume.undo();
	let title = undo_from("draft");
	defer delete(title);
	title.set("final");
	io.println(f"volume {volume.now}, title {title.now}");
	return 0;
}
```

```text output
volume 5, title final
```

`undo_from(5)` does not name the type, since the compiler reads it from the 5. After that, `volume.set("loud")` is refused, because `volume` is an `Undo<int>`.

Two rules of [chapter 9]({{% relref "09-classes" %}}) show here. An object is never copied, so a function that makes one gives a pointer from `alloc`, and the caller deletes the object. `T` may be a pointer or a text, so a function that stores a `T` marks it with `keep`, also when you use it for numbers.

Write a generic when the code is the same for each type. Write two functions when it is not. A list or a map of your own type needs no new code, since [`List` and `Map`]({{% relref "16-collections" %}}) are generics already.

Cost: one copy of the code for each set of types. A call is a direct call of that copy, and a value lies in a generic as it lies in a type written by hand.

### What you know

Java checks a generic against its bounds and erases the type parameters. One class serves every use, values are boxed, and a cast stands where a value is read. C++ compiles a template per set of arguments and checks its body at each use, so one template gives many functions. C writes the function once per type, or once with `void *` and a size, or as a macro.

### The feature

A function, a struct, a class and an interface take type parameters between `<` and `>` after the name.

- `fn largest<T: lt>(a: T, b: T) -> T` has one type parameter with a constraint, which the next section covers.
- `struct Pair<A, B> { first: A, second: B }` has two.
- `struct Ring<T> { items: [4]T, head: int }` holds an array of its parameter. The length is a constant of the program, since a type parameter takes a type alone.
- `class Cell<T>` and `interface Source<T>` follow the same form, and a class implements a generic interface as `class Countdown implements Source<int>`.

A use names its arguments, or the compiler infers them.

- A call infers the type arguments from its arguments: `largest(3, 7)` is `largest<int>`.
- A class argument gives them through its bases. With `class Countdown inherits Steps<int>`, `drain(&c)` for a parameter `*Steps<T>` is `drain<int>`. The walk follows `inherits` up the chain, which has one path, and the first copy of `Steps` decides. A class that names an interface `Source<int>` after `implements` gives no type argument, and the call writes it out, `total<int>(&c)`.
- A call writes them out where nothing gives them, `largest<f64>(2.5, 1.5)`.
- A literal number among the arguments takes the type that the others fix. `math.clamp(x, 0.1, 0.9)` with an `x: f32` is `clamp<f32>`.
- A type always writes them: `Pair<int, str>`, `Cell<f64> { value: 2.5 }`.
- A literal takes them from the type the context expects: `let p: Pair<int, str> = Pair { first: 1, second: "one" };`. After `alloc` the literal of a class writes them, `alloc Cell<int> { value: 1 }`.
- A literal of a generic struct infers them from its field values where the context gives none, as a call infers them from its arguments. `Pair { first: 1, second: "one" }` is a `Pair<int, str>`. Where the fields do not settle every argument, the literal writes them out. A field given `none` settles nothing.
- A literal of a generic class never infers them from its fields. `Cell { value: 3 }` is refused where the context gives no type, and `Cell<int> { value: 3 }` writes them out.

In an expression, `<` after a name opens type arguments when a list of types closed by `>` follows it. The token after that `>` must be `(`, `.` or `{`. So `m < 9 && 2 > 1` stays two comparisons. `>>` closes two lists.

A literal names each field without a default, as chapters 8 and 9 say. A field of type `T` in a generic class is the exception. It starts at the default of the type argument, so `Cell<int> { }` holds a 0. Where the argument has no default, as `*int` has none, the literal must name the field. A literal of a generic struct always names it.

Two uses with the same arguments are one type, in every module. A generic that nothing uses compiles to nothing.

A union takes no type parameters. A struct holds the generic field where a union would.

A value of a type parameter copies as its bytes, on `let`, `=`, `return` and at a call, as any value does. A class value never copies, by [chapter 11]({{% relref "11-ownership" %}}), so a generic over objects takes a pointer: `Pair<*Node, int>`. The section on classes as type arguments shows the generics that take the class itself.

```anti
//! name: gen
import anti.io;

fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

fn largest_int(a: int, b: int) -> int
{
	if a < b {
		return b;
	}
	return a;
}

fn first<T>(items: []T) -> T
{
	return items[0];
}

struct Pair<A, B> { first: A, second: B }

struct Ring<T> { items: [4]T, head: int }

class Cell<T>
{
	pub value: T,
	pub reads: int = 0,

	pub fn get(self) -> T
	{
		self.reads += 1;
		return self.value;
	}
}

interface Source<T>
{
	fn next(self) -> ?T;
}

class Countdown implements Source<int>
{
	pub left: int = 3,

	pub fn next(self) -> ?int
	{
		if self.left == 0 {
			return none;
		}
		self.left -= 1;
		return self.left;
	}
}

fn drain(s: *Source<int>) -> int
{
	let total = 0;
	let v = s.next();
	while v != none do {
		total += v;
		v = s.next();
	}
	return total;
}

fn main() -> int
{
	let p: Pair<int, str> = Pair { first: 1, second: "one" };
	let q = Pair<f32, f32> { first: 2.0, second: 3.0 };
	let at = Pair<int, int> { first: 4, second: 5 };
	let r = Ring<u8> { items: [1, 2, 3, 4], head: 0 };
	let c = Cell<f64> { value: 2.5 };
	let down = Countdown { };
	let m = largest(3, 7);
	let f = largest<f64>(2.5, 1.5);
	let less = m < 9 && 2 > 1;
	io.println(f"largest {m} {f} {largest_int(3, 7)}, first {first(r.items[0..4])}, pair {p.first} {p.second} {q.second} {at.second}, cell {c.get()}, drain {drain(&down)}, less {less}");
	io.println(f"sizes: Pair<int, str> {size_of(Pair<int, str>)}, Pair<f32, f32> {size_of(Pair<f32, f32>)}, Pair<u8, bool> {size_of(Pair<u8, bool>)}, Ring<u8> {size_of(Ring<u8>)}, Ring<int> {size_of(Ring<int>)}, Cell<f64> {size_of(Cell<f64>)}, Cell<u8> {size_of(Cell<u8>)}");
	return 0;
}
```
```text output
largest 7 2.5 7, first 1, pair 1 one 3 5, cell 2.5, drain 3, less true
sizes: Pair<int, str> 24, Pair<f32, f32> 8, Pair<u8, bool> 2, Ring<u8> 16, Ring<int> 40, Cell<f64> 24, Cell<u8> 24
```

Each copy of a type has the layout of its arguments. `Pair<u8, bool>` is 2 bytes and `Pair<int, str>` is 24. `Ring<u8>` holds four bytes inline, and `Ring<int>` holds 32.

Inference through the base classes follows `inherits` up the chain. `Longer` below inherits `Countdown`, which inherits `Steps<int>`, so `sum(&l, 0)` finds `T = int` two levels up. `Letters` implements `Source<char>`, which gives no type argument, and its call writes `count<char>(&w)`.

```anti
//! name: bases
import anti.io;

abstract class Steps<T>
{
	abstract fn next(self) -> ?T;
}

interface Source<T>
{
	fn next(self) -> ?T;
}

class Countdown inherits Steps<int>
{
	pub left: int = 3,

	concrete fn next(self) -> ?int
	{
		if self.left == 0 {
			return none;
		}
		self.left -= 1;
		return self.left;
	}
}

class Longer inherits Countdown { }

class Letters implements Source<char>
{
	pub left: int = 2,

	pub fn next(self) -> ?char
	{
		if self.left == 0 {
			return none;
		}
		self.left -= 1;
		return 'a';
	}
}

fn sum<T: add>(s: *Steps<T>, zero: T) -> T
{
	let total = zero;
	let v = s.next();
	while v != none do {
		total = total + v;
		v = s.next();
	}
	return total;
}

fn count<T>(s: *Source<T>) -> int
{
	let n = 0;
	while s.next() != none do {
		n += 1;
	}
	return n;
}

fn main() -> int
{
	let c = Countdown { };
	let l = Longer { left: 4 };
	let w = Letters { };
	io.println(f"sum {sum(&c, 0)} {sum(&l, 0)}, count {count<char>(&w)}");
	return 0;
}
```

```text output
sum 3 6, count 2
```

```ir excerpt=bases target=linux-x86_64 mode=release
fn bases.sum<int>(%0: ptr nonnull deref(size_of bases.Steps<int>), %1: i64) -> i64 {
...
fn bases.main.0(%0: agg interface pointer, %1: ptr) {
...
    %10 = call i64 @bases.sum<int>(%2, 0)
...
    %15 = call i64 @bases.sum<int>(%4, 0)
...
    store ptr %6, %24
    %25 = ptradd %24, offset_of interface pointer.table
    store ptr %23, %25
    %26 = call i64 @bases.count<char>(%24)
```

The two calls of `sum` reach one copy, `sum<int>`, with the address of each object. They stand in `main.0`, the function that writes the parts of the `f"..."`. A class that inherits `Steps<int>` holds it at offset 0, so the address needs no change. The call of `count` makes a pointer to the interface first: the object, and the table for `Source<char>` that the table of `Letters` names.

The checker refuses each of the following.

```anti refused
//! error: `s` of `count` takes `*Source<T>`, found `*Letters`
interface Source<T>
{
	fn next(self) -> ?T;
}

class Letters implements Source<char>
{
	pub fn next(self) -> ?char { return none; }
}

fn count<T>(s: *Source<T>) -> int
{
	return 0;
}

fn letters() -> int
{
	let w = Letters { };
	return count(&w);
}
```

```anti refused
//! error: `items` of `first` takes `[]T`, found `int`
fn first<T>(items: []T) -> T
{
	return items[0];
}

fn one(n: int) -> int
{
	return first(n);
}
```

```anti refused
//! error: a union takes no type parameters
union Bits<T> { whole: T, raw: u64 }
```

```anti refused
//! error: `type` declares no alias, write the type itself
pub type Point = Pair<int, int>;
```

```anti refused
//! error: nothing in the arguments gives `T` of `width`, so the call writes it out after the name
fn width<T>() -> int
{
	return size_of(T);
}

fn bytes() -> int
{
	return width();
}
```

```anti refused
//! error: `largest` takes 1 type argument, found 2
fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

fn pick() -> int
{
	return largest<int, int>(1, 2);
}
```

```anti refused
//! error: expected `int`, found a float literal
fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

fn pick() -> int
{
	return largest(1, 2.0);
}
```

```anti refused
//! error: `Pair` takes 2 type arguments
struct Pair<A, B> { first: A, second: B }

fn make() -> int
{
	let p: Pair = Pair { first: 1, second: 2 };
	return p.first;
}
```

```anti refused
//! error: `int` is no constraint, and a generic takes types alone
struct Ring<T, N: int> { items: [4]T, head: int }
```

### How antic builds it

At run time a generic does not exist. Each use with concrete arguments is a function or a type of its own, as if the program had written it out for those types. A call reaches it directly. No value carries a type at run time, nothing is boxed, and no table of types is passed. The checker makes each copy from the checked syntax tree of the generic, with the arguments in every type, and checks it as written code. The IR of antic and the LLVM module hold the copies alone, with no type parameter left.

```ir excerpt=gen target=linux-x86_64 mode=release
type gen.Cell<f64> = struct { super: anti.lang.Object, value: f64, reads: i64 }
...
type gen.Pair<int, str> = struct { first: i64, second: str }
...
type gen.Ring<byte> = struct { items: [4]byte, head: i64 }
...
fn gen.largest_int(%0: i64, %1: i64) -> i64 {
b0:
    %2 = slt i8 %0, %1
    branch %2, b1, b2
...
fn gen.largest<int>(%0: i64, %1: i64) -> i64 {
b0:
    %2 = slt i8 %0, %1
    branch %2, b1, b2
...
fn gen.largest<f64>(%0: f64, %1: f64) -> f64 {
b0:
    %2 = flt i8 %0, %1
```

- A copy is named after its generic and its arguments, `gen.Pair<int, str>`. The name spells an argument by its plain name, so `i64` reads `int` and `u8` reads `byte`.
- Each copy of a type is an ordinary struct or class of the IR. `Cell<f64>` has a table pointer and its own table, as any class has.
- `largest_int` is the function written by hand, and `largest<int>` is the copy. Their bodies are the same two instructions: `slt`, a signed compare of two `i64`, and the branch.
- `largest<f64>` is a second function. Its compare is `flt`, on two `f64` that travel in float registers.

The LLVM text writes the brackets of a name as escapes, since a symbol of an object file takes neither `<` nor `>`.

```llvm excerpt=gen target=linux-x86_64 mode=dev
  %v42 = call i64 (i64, i64) @gen.largest$3cint$3e(i64 3, i64 7)
...
define weak_odr hidden noundef i64 @gen.largest$3cint$3e(i64 noundef %p0, i64 noundef %p1) #0 {
```

`$3c` is `<` and `$3e` is `>`, each byte outside letters, digits, `_` and `.` as `$` and two hex digits. The symbol ends in a mark that the excerpts of this guide leave out, `$$` and 8 hex digits, as in `gen.largest$3cint$3e$$1f2e3d4c`. The digits come from the generic, so copies of two versions of it are two symbols. A debugger and a stack trace show the name as the program writes it, `gen.largest<int>`. The call is direct, to the one copy the arguments chose. `weak_odr` is the linkage of a copy in a dev object, which the section on copies explains.

A library file stores a `pub` generic as its checked syntax tree with the parameters open. A module that uses it makes its copies from that tree, under the path of the module that declares the generic. The section on library files at the end of this chapter shows it.

Where it lives: `sema_generic_call` and `sema_subst` of `src/antic/sema_generic.c` infer and substitute. `sema_compile_copies` of `src/antic/sema_copies.c` clones the tree of each copy. `types_symbol_name` of `src/antic/types.c` writes the name, and `target_mangle` of `src/antic/target.c` the escapes. `docs/notes/generics.md` holds the choices of the passes.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a copy of a type | the layout of its arguments: `Pair<u8, bool>` 2, `Pair<int, str>` 24 | the same |
| A call of a generic function | one direct call of its copy | the same, or inlined |
| The body of a copy | the instructions of the same function written by hand | the same |
| Boxing, casts, type tests | none | none |
| Heap allocations | 0 beyond what the body allocates | the same |
| Calls into the runtime | 0 beyond those of the body | the same |
| Code | one function per distinct set of arguments that the program uses | the same, less the merged copies |
| Read-only data per copy of a class | one table, one descriptor, and 48 bytes per type argument | the same |

The cost of a generic is its code size and nothing at run time. The section on copies counts the functions of a program.

The choice among the forms that serve more than one type:

- A generic makes one copy per distinct set of arguments, and each copy runs as the hand-written function: `largest<int>` is the two instructions of `largest_int`. Its cost is code, and a release build merges copies whose IR is the same.
- A function over an interface pointer, `*Source<int>` or `*Shape`, has one body for every class, and each call through it is an indirect call. It suits code that holds objects of more than one class at once, and code whose size matters more than the call.
- A function written once per type is what a generic writes for the program, with the same code. It is the form when the bodies differ, since a generic has one body and no specialisation.
- A `*byte` with a size in the style of C loses the type, and the checker no longer checks the body. No form of Anti needs it for a container.

### Pitfalls

For a Java programmer:

- `Cell<u8>` and `Cell<f64>` are two classes with two layouts and two tables. A `Cell<f64>` holds its `f64` inline, where `Cell<Double>` holds a reference to a box.
- A type argument is any type but a function type, `int` and a struct included. A class goes where the body copies no `T`.
- No raw type exists. `Pair` without arguments is refused wherever nothing gives them.

For a C programmer:

- The copy is typed. Nothing passes a `void *` and a size, and the checker knows the type of every value in the body.

For a C++ programmer:

- The body is checked where the generic is written, against its constraints. An error in it does not wait for an instantiation.
- No specialisation and no overloading by type argument exist. One generic has one body.
- A `T` is copied as its bytes. No copy constructor of a type argument runs, and none is moved.

## Constraints

### In short

Inside a generic nothing is known about `T`, so `a < b` on two values of type `T` is refused at first. A constraint after the name says what the type must offer. `T: lt` asks for `<`, and `T: add` asks for `+`.

```anti
//! name: over
import anti.io;

fn count_over<T: lt>(items: []T, limit: T) -> int
{
	let count = 0;
	for item in items {
		if limit < item {
			count += 1;
		}
	}
	return count;
}

fn main() -> int
{
	let scores = [120, 95, 150, 80];
	let degrees = [36.8, 38.4, 37.1];
	io.println(f"{count_over(scores[0..scores.len], 100)} scores above 100");
	io.println(f"{count_over(degrees[0..3], 38.0)} with a fever");
	return 0;
}
```

```text output
2 scores above 100
1 with a fever
```

A type of your own meets `lt` when it declares `operator fn lt`. The compiler refuses a type without one at the call, and the message names the type and the constraint.

An interface is a constraint as well. `S: Shape` takes every type that implements `Shape`. Ask for no more than the body uses, so that more types fit.

Cost: nothing at run time. The `<` above is one compare for an `int` and one for an `f64`. For a type of your own it is a direct call of its `lt`.

### What you know

Java bounds a type parameter with `T extends Comparable<T>`, and the body may call what the bound declares. C++ checked nothing about a template parameter before concepts: the body compiled or failed at each instantiation, with the error inside the template. C++20 concepts state the requirement in the signature. A C macro checks nothing.

### The feature

A constraint after `:` states what the generic needs from a type argument. The body may use exactly what the constraints give.

| Constraint | What the body may write | Met by |
|---|---|---|
| none | store, copy, pass on, `size_of(T)` | every type but a function type. A class where the body copies no `T` |
| `lt`, `eq` | `a < b` and its derived comparisons, `a == b` | a type with that operator, built in or by `operator fn` |
| `add`, `sub`, `mul`, `div`, `neg` | the operator | the same |
| `hash` | `x.hash()` | every type with a hash |
| `iter`, `next` | `for x in c` | a type with that hook |
| `index`, `set_index` | `c[i]`, `c[i] = v` | the same |
| an interface, `S: Shape` | the functions of the interface on an `S` | a class or a struct that implements it, and a pointer to one. A class itself goes where the body copies no `S`, see [Classes as type arguments](#classes-as-type-arguments) |
| `Float` | `+`, `-`, `*`, `/` and the sign `-a`, `a < b`, `a == b`, and `as` between a `T` and any number | `f32` and `f64` alone |
| `Text` | `f"{x}"`, without a format specification such as `{x:5}` | numbers, `bool`, `char`, `str`, enums, every `*C` of a class, and a struct that implements `Text` of `anti.lang` or a pointer to one |
| `Default` | `alloc [n]T`, `alloc T { }` and `alloc T()` | every type with a default value, which chapter 12 names |
| `A + B` | what both give | a type that meets both |

A set of constraints has no name. The parameter writes the sum, `T: add + lt`.

A number in the body is no `T` by itself. Over `T: Float` you write `a * (2.0 as T)`, and `a * 2.0` is refused.

A pointer to the interface, `*Shape`, does not meet the constraint `S: Shape`, since the copy would not know the type of the object. A function for a list of mixed shapes takes a `*Shape` and needs no generic.

The checker checks twice. The body is checked against the constraints where the generic is written. Each use is checked where it stands: the type argument must meet every constraint. So an error that a constraint catches names the code that made it, the body or the call. A few rules hold for one copy alone, as the refusals of the next sections show. Their message stands at the line of the generic that the copy breaks.

```anti
//! name: cons
import anti.io;

struct Money
{
	cents: int,

	operator fn lt(self, o: Money) -> bool
	{
		return self.cents < o.cents;
	}

	operator fn add(self, o: Money) -> Money
	{
		return Money { cents: self.cents + o.cents };
	}
}

interface Shape
{
	fn area(self) -> int;
}

class Square implements Shape
{
	pub side: int = 1,

	pub fn area(self) -> int
	{
		return self.side * self.side;
	}
}

fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

fn capped<T: add + lt>(a: T, b: T, top: T) -> T
{
	let sum = a + b;
	if top < sum {
		return top;
	}
	return sum;
}

fn mean<T: add + div>(a: T, b: T, two: T) -> T
{
	return (a + b) / two;
}

fn same<T: eq + lt>(a: T, b: T) -> bool
{
	return a == b || !(a < b) && !(b < a);
}

fn area_of<S: Shape>(s: S) -> int
{
	return s.area();
}

/// `n` default values of `T`, with `first` in front.
fn started<T: Default>(n: int, keep first: T) -> []T
{
	let all = alloc [n]T;
	all[0] = first;
	return all;
}

fn bytes<T>(a: T) -> int
{
	return size_of(T);
}

fn main() -> int
{
	let m = largest(Money { cents: 5 }, Money { cents: 9 });
	let c = capped(Money { cents: 40 }, Money { cents: 70 }, Money { cents: 100 });
	let sq = Square { side: 3 };
	let texts = same("a", "b");
	let words = bytes("text");
	io.println(f"largest {largest(3, 7)} {m.cents}, capped {capped(4, 5, 100)} {c.cents}, mean {mean(3.0, 4.0, 2.0)} {mean(7, 2, 2)}, same {same(2, 2)} {texts}, area {area_of(&sq)}, bytes {bytes(1 as u8)} {bytes(m)} {words}");
	let scores = started(3, 8);
	io.println(f"started {scores.len} {scores[0]} {scores[2]}");
	delete(scores);
	return 0;
}
```
```text output
largest 7 9, capped 9 100, mean 3.5 4, same true false, area 9, bytes 1 8 16
started 3 8 0
```

The checker refuses each of the following.

```anti refused
//! error: `largest` uses `<` on `T`, which its constraints do not give. Add `lt` to them
fn largest<T>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}
```

```anti refused
//! error: `Point` has no `lt`, which `largest` needs for `T`. A struct or a class has no default order and declares `operator fn lt`
fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

struct Point { x: int }

fn pick() -> int
{
	let p = largest(Point { x: 1 }, Point { x: 2 });
	return p.x;
}
```

```anti refused
//! error: `str` has no `add`, which `twice` needs for `T`
fn twice<T: add>(a: T) -> T
{
	return a + a;
}

fn doubled() -> str
{
	return twice("a");
}
```

```anti refused
//! error: `T` has no field `count`
fn count_of<T>(a: T) -> int
{
	return a.count;
}
```

```anti refused
//! error: `*Other` has no `Shape`, which `area_of` needs for `S`
interface Shape
{
	fn area(self) -> int;
}

class Square implements Shape
{
	pub fn area(self) -> int { return 4; }
}

class Other { pub x: int = 0, }

fn area_of<S: Shape>(s: S) -> int
{
	return s.area();
}

fn measure() -> int
{
	let o = Other { };
	return area_of(&o);
}
```

```anti refused
//! error: `missing` is no hook of the operator table, no interface and no constraint
fn first<K: eq + missing>(a: K, b: K) -> bool
{
	return a == b;
}
```

```anti refused
//! error: `Pair` uses `+` on `T`, which its constraints do not give. Add `add` to them
struct Pair<T>
{
	a: T,
	b: T,

	operator fn add(self, o: Pair<T>) -> Pair<T>
	{
		return Pair<T> { a: self.a + o.a, b: self.b + o.b };
	}
}
```

### How antic builds it

A constraint is a rule of the checker and leaves no code. In a copy, an operator on a value of the type argument is checked again with the concrete type. It becomes what that type gives it.

```ir excerpt=cons target=linux-x86_64 mode=release
fn cons.largest<cons.Money>(%0: agg cons.Money, %1: agg cons.Money) -> agg cons.Money {
b0:
    %2 = call i8 @cons.Money.lt(%0, %1)
    branch %2, b1, b2
...
fn cons.largest<int>(%0: i64, %1: i64) -> i64 {
b0:
    %2 = slt i8 %0, %1
    branch %2, b1, b2
...
fn cons.area_of<*cons.Square>(%0: ptr nonnull deref(size_of cons.Square)) -> i64 {
b0:
    %1 = load ptr %0 !table
    %2 = mul i64 4, size_of ptr
    %3 = ptradd %1, %2
    %4 = load ptr %3 !entry
    %5 = call i64 %4 via @cons.fn.0(%0) table @cons.Square.descriptor:written 4
```

- In `largest<cons.Money>` the `<` of the body is a direct call of `cons.Money.lt`, the `operator fn` of the struct. No table of operators is passed, and nothing is looked up at run time.
- In `largest<int>` the same `<` is the instruction `slt`.
- In `area_of<*cons.Square>` the constraint is an interface. The copy calls `area` of the type itself. A `*Square` may point at an object of a class below `Square`, so the call goes through the table of the class, as every call on a `*Square` does. A release build binds the call when no class below replaces the function. For a struct the call is direct.

The three constraint forms therefore cost a direct call, an instruction, or a dispatch, and the form of the type argument decides which.

Where it lives: `check_meets` of `src/antic/sema_generic.c` tests a type against each constraint. The copy checks an operator again through `sema_check_expr`, as `docs/notes/generics.md` describes.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A constraint | nothing at run time | nothing |
| An operator on a built-in type argument | one instruction, with its dev check where the operator has one | one instruction |
| An operator on a struct or class argument | one direct call of its `operator fn` | the same, or inlined |
| A function of an interface constraint | a direct call on a struct, one dispatch through the table of a class | the same, or a direct call when no class below replaces it |
| Heap allocations, calls into the runtime | 0 | 0 |
| Work of the checker | the body once, and each use once | the same |

The choice among the constraints:

- An operator constraint, `T: lt` or `T: add`, costs an instruction for a built-in type. For a struct or a class it costs a direct call of the `operator fn`, with no dispatch. It is the form for arithmetic and comparison over many types.
- An interface constraint, `S: Shape`, makes a copy per type that calls the function of that type, as `area_of<*cons.Square>` shows. A result or a second parameter of type `S` keeps the type as well, which a plain `*Shape` loses.
- No constraint at all gives a container that stores, copies and measures its values. Every collection of [chapter 16]({{% relref "16-collections" %}}) starts there and adds `eq`, `hash` or `lt` where an operation needs it.

### Pitfalls

For a Java programmer:

- A constraint names an operator, `T: lt`, where Java names an interface with a method. `a < b` is then written on values of `T`.
- An interface constraint, `S: Shape`, takes the type or a pointer to it as its type argument, `area_of<*Square>`. The class itself, `Box<Square>`, goes where the body copies no value. The copy calls the functions of that type, and makes no pointer to the interface.

For a C programmer:

- A missing operator is an error at the call that passes the type, with the name of the generic and of the type.

For a C++ programmer:

- A body may use only what its constraints give. A use that happens to work for today's arguments, without a constraint, is refused.
- A constraint is checked at each use by name. No substitution failure silently removes a candidate.
- A struct has no `<` unless its body declares `operator fn lt`, so a struct does not meet `eq + lt` by default.

## Classes as type arguments

### In short

An object of a class is never copied. A generic that copies its values, such as a `List`, therefore takes a pointer to the object and not the object itself. A generic that leaves the value where it is can hold the object inside.

`Tracked<T>` remembers whether the thing inside it was changed, so a program saves it only when it has to.

```anti
//! name: tracked
import anti.collection.{List};
import anti.io;

class Tracked<T>
{
	value: T,
	pub changed: bool = false,

	pub fn read(self) -> *T { return &self.value; }

	pub fn edit(self) -> *T
	{
		self.changed = true;
		return &self.value;
	}
}

fn save(tasks: *Tracked<List<str>>)
{
	if !tasks.changed {
		io.println("nothing to save");
		return;
	}
	io.println(f"saving {tasks.read().len()} tasks");
	tasks.changed = false;
}

fn main() -> int
{
	let tasks = Tracked<List<str>> { };
	tasks.edit().push("water the plants");
	tasks.edit().push("call ann");
	save(&tasks);
	save(&tasks);
	return 0;
}
```

```text output
saving 2 tasks
nothing to save
```

The list lies inside `tasks` and ends with it. `read` and `edit` give its address, `*T`, and never the list itself. A result of type `T` would be a copy, and then `Tracked<List<str>>` would be refused.

Hold the object inside when it lives as long as the thing around it. Use a pointer, `List<*Page>`, when objects come and go or when their classes differ.

Cost: the bytes of the object, inside the one around it. That saves a heap block and a pointer for each object.

### What you know

Java stores a reference in every container, so an object is never inside one. A container of C++ holds objects by value. Its body copies or moves them, and a type without a copy or a move fails inside the template.

### The feature

A generic takes a class as its argument when no value of `T` is copied in its body. Such a body holds a `T` in these ways:

| Way | Example |
|---|---|
| An inline field of a class. An abstract class is no argument there | `value: T` in `class Slot<T>` |
| A value behind a pointer | `*T`, `?*T`, `return &self.value;` |
| An object on the heap | `alloc T { }`, `alloc T()`, `delete(p)` |
| The argument of another generic that uses its own `T` in these ways | `spare: Slot<T>` |

It may use the value where it stands, which copies nothing: `&x`, a call `x.f()`, an operator such as `x == y`, `x.hash()` and a walk `for e in x`. `size_of(T)` reads no value.

```anti
//! name: in_place
import anti.io;

interface Shape
{
	fn area(self) -> int;
}

class Square implements Shape
{
	pub side: int = 2,

	pub fn area(self) -> int
	{
		return self.side * self.side;
	}

	operator fn eq(self, other: *Square) -> bool
	{
		return self.side == other.side;
	}
}

class Box<T: Shape>
{
	pub value: T,

	pub fn area(self) -> int
	{
		return self.value.area();
	}
}

class Two<T: eq>
{
	pub a: T,
	pub b: T,

	pub fn same(self) -> bool
	{
		return self.a == self.b;
	}
}

fn main() -> int
{
	let box = Box<Square> { };
	let two = Two<Square> { };
	two.b.side = 3;
	io.println(f"area {box.area()}, same {two.same()}");
	return 0;
}
```
```text output
area 4, same false
```

`Box<Square>` holds the square itself and calls its `area` there. `Two<Square>` compares its two squares by the `operator fn eq` of the class, which takes the addresses.

These uses copy: a parameter, a result, a local, an `=`, a `[]T`, and a `T` inside a struct, a tuple, an array or a `?T`. A view of its address as another pointer, such as `&self.value as *byte`, counts as a copy too. The two forms on the heap ask for the constraint `Default`. `alloc T { }` makes a struct or a class without a `construct`, and `alloc T()` a class whose `construct` takes nothing.

```anti
//! name: place
import anti.io;

class Meter
{
	pub n: int = 3,

	fn destruct(self)
	{
		io.println(f"meter {self.n} gone");
	}
}

class Slot<T>
{
	pub value: T,

	pub fn at(self) -> *T
	{
		return &self.value;
	}
}

class Station<T: Default>
{
	pub front: Slot<T>,
	pub spare: ?*T = none,

	pub fn stock(self) -> *T
	{
		let made = alloc T { };
		delete(self.spare);
		self.spare = made;
		return made;
	}

	fn destruct(self)
	{
		delete(self.spare);
	}
}

fn main() -> int
{
	let s = Station<Meter> { };
	s.front.at().n += 1;
	s.stock().n = 9;
	let plain = Slot<int> { value: 5 };
	io.println(f"front {s.front.value.n}, plain {plain.value}, bytes {size_of(Slot<Meter>)}");
	return 0;
}
```
```text output
front 4, plain 5, bytes 24
meter 9 gone
meter 4 gone
```

The generic stays open to every other type, as `Slot<int>` shows. The objects end with the object that holds them: the `destruct` of `Station` deletes the spare meter, and the meter inside `front` ends after it.

`thread.Locked<T>` of [chapter 13]({{% relref "13-threads" %}}) is such a generic, so a `Locked<List<int>>` holds the list itself. A `List<T>` copies what `push` takes, and refuses a class.

```anti refused
//! error: `List<T>` copies `T` in `push`, so `Meter` is no type argument of it
import anti.collection.{List};

class Meter { pub n: int = 0, }

fn meters() -> int
{
	let all = List<Meter> { };
	return all.len();
}
```

```anti refused
//! error: `keep<T>` copies `T`, so `Meter` is no type argument of it
class Meter { pub n: int = 0, }

fn keep<T>(a: T) -> T
{
	return a;
}

fn read() -> int
{
	let m = Meter { };
	return keep(m).n;
}
```

```anti refused
//! error: `made<T>` makes `T` with `T { }`, so `Ship` is no type argument of it
class Ship
{
	pub fuel: int,

	pub fn construct(self)
	{
		self.fuel = 9;
	}
}

fn made<T: Default>() -> *T
{
	return alloc T { };
}

fn ship() -> *Ship
{
	return made<Ship>();
}
```

### How antic builds it

The checker reads the body of each generic once and marks every type parameter whose value some use copies. A mark spreads: a generic that hands its `T` to one that copies it gets the mark as well. A use with a class argument is checked against the marks.

```ir excerpt=place target=linux-x86_64 mode=release
type place.Slot<place.Meter> = struct { super: anti.lang.Object, value: place.Meter }
```

The object stands inside the copy of the class, as an inline field of a class written by hand does. A library file carries the marks, and they are part of the digest of the generic. A change that makes a generic copy its `T` therefore compiles the modules that import it again, and each use with a class is refused there.

Where it lives: `sema_find_uses` of `src/antic/sema_place.c` finds the uses and spreads the marks.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| The check | nothing at run time | nothing |
| A `Slot<Meter>` | the table pointer and the 16 bytes of the `Meter` inside | the same |
| Heap allocations | one per `alloc T { }` or `alloc T()` | the same |
| The end of an inline object | the call of its `destruct` that a field written by hand has | the same |

A class in place saves the allocation and the pointer that a `Slot<*Meter>` needs. A `*Meter` stays the form for an object of a class below `Meter`, since an inline field holds a `Meter` alone.

### Pitfalls

For a Java programmer:

- `Slot<Meter>` holds the object and not a reference. `slot.value = other` is refused, and `slot.at().n = 4` changes the object inside.

For a C programmer:

- The refusal names the function that copies. A container of a library that refuses a class takes a pointer to it.

For a C++ programmer:

- No copy and no move of an object runs, so a container that would need one refuses the class. No type argument supplies it.
- One new use of `T` in a public generic, such as a parameter `v: T`, takes classes away from every caller.

## Copies per use

### In short

The compiler makes one copy of a generic for each set of types that a program uses. Two uses with the same types share a copy. Each new type makes the program larger, and each copy runs as code written by hand for that type.

```anti
//! name: two_copies
import anti.io;

fn sum<T: add>(items: []T, zero: T) -> T
{
	let total = zero;
	for item in items {
		total = total + item;
	}
	return total;
}

fn main() -> int
{
	let steps = [4200, 8100, 6700];
	let floors = [3, 12, 5];
	let km = [3.1, 6.0, 4.9];
	io.println(f"{sum(steps[0..3], 0)} steps, {sum(floors[0..3], 0)} floors, {sum(km[0..3], 0.0)} km");
	return 0;
}
```

```text output
19000 steps, 20 floors, 14 km
```

The program holds two copies, `sum<int>` and `sum<f64>`. The second use with an `int` adds nothing.

You need not think about this for a small function. For a large one that serves many types, keep the part that does not depend on `T` in an ordinary function and call it.

Cost: the code of one function per set of types. A class adds two small records to each copy, the list of its functions and its descriptor. A release build merges copies with the same code, such as those for two pointer types.

### What you know

A Java generic has one compiled body for every use, and its cost is the boxing and the casts. A C++ template is instantiated per set of arguments in every translation unit that uses it. The linker keeps one of the duplicates, and may fold functions whose machine code is identical. The size of the program grows with the number of distinct uses.

### The feature

Every use of a generic with concrete arguments has a compiled copy, and two uses with the same arguments share one.

- A copy of a function is one function, `pick<int>`.
- A copy of a class is its functions, the functions the compiler writes for every class, its table and its descriptor.
- A dev build compiles one module at a time. Each object carries the copies its module uses, and the linker keeps one of each name.
- A release build compiles the whole program, so each copy exists once. It then merges the copies whose code is identical and keeps the first.
- C sees no generic and no copy of one. `export` before a generic function, struct or class is refused.
- Every build checks every copy, `antic --front-end` and `anti check` included. An error that a copy alone shows stands in their output as in a build.
- A generic whose copies name ever deeper copies of it, as `deep<T>` calling `deep<Tag<T>>` or a field `?*G<(T, T)>` of `G<T>`, would make copies without end, and the checker refuses it.

```anti
//! name: copies
import anti.io;

export struct Person { age: int }

export struct Order { total: int }

fn pick<T>(items: []T, i: int) -> T
{
	return items[i];
}

class Slot<T>
{
	pub value: T,

	pub fn get(self) -> T
	{
		return self.value;
	}
}

fn oldest(people: []*Person) -> int
{
	return pick(people, 0).age;
}

fn largest(orders: []*Order) -> int
{
	return pick(orders, 0).total;
}

fn first(numbers: []int) -> int
{
	return pick(numbers, 0);
}

fn small(bytes: []u8) -> u8
{
	return pick(bytes, 0);
}

fn main() -> int
{
	let p = alloc Person { age: 30 };
	defer delete(p);
	let o = alloc Order { total: 12 };
	defer delete(o);
	let people = [p];
	let orders = [o];
	let numbers = [5];
	let bytes: [2]u8 = [7, 8];
	let sp = alloc Slot<*Person> { value: p };
	defer delete(sp);
	let so = alloc Slot<*Order> { value: o };
	defer delete(so);
	let si = alloc Slot<int> { value: 9 };
	defer delete(si);
	io.println(f"picked {oldest(people[0..1])} {largest(orders[0..1])} {first(numbers[0..1])} {small(bytes[0..2])}, slots {sp.get().age} {so.get().total} {si.get()}");
	return 0;
}
```
```text output
picked 30 12 5 7, slots 30 12 9
```

The program uses `pick` with four type arguments and `Slot` with three.

The checker refuses each of the following.

```anti refused
//! error: `export` takes a function, a struct, a union, an enum or a constant, and `id` is generic
export fn id<T>(a: T) -> T
{
	return a;
}
```

```anti refused
//! error: the copies of `deep` name ever deeper copies of it
struct Tag<T>
{
	v: T,
}

fn deep<T>(n: int) -> int
{
	return deep<Tag<T>>(n);
}

fn main() -> int
{
	return deep<int>(1);
}
```

### How antic builds it

A dev build keeps every copy. The dump of the IR after antic's own optimizer shows each call with the copy it reaches.

```opt excerpt=copies target=linux-x86_64 mode=dev
fn copies.oldest(%0: agg []*copies.Person) -> i64 {
b0:
    %1 = call ptr @copies.pick<*copies.Person>(%0, 0)
...
fn copies.largest(%0: agg []*copies.Order) -> i64 {
b0:
    %1 = call ptr @copies.pick<*copies.Order>(%0, 0)
...
fn copies.pick<*copies.Person>(%0: agg []*copies.Person, %1: i64) -> ptr {
...
    %9 = load ptr %8 !type ptr
    ret ptr %9
}
fn copies.pick<*copies.Order>(%0: agg []*copies.Order, %1: i64) -> ptr {
...
    %9 = load ptr %8 !type ptr
    ret ptr %9
}
fn copies.pick<int>(%0: agg []int, %1: i64) -> i64 {
```

`pick<*copies.Person>` and `pick<*copies.Order>` are two functions with the same instructions: both index a slice of pointers and load one pointer. `pick<int>` loads an `i64` and differs from them in the IR, and `pick<byte>` loads one byte.

```llvm excerpt=copies target=linux-x86_64 mode=dev
define weak_odr hidden noundef ptr @copies.pick$3c$2acopies.Person$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
...
define weak_odr hidden noundef ptr @copies.pick$3c$2acopies.Order$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
...
define weak_odr hidden noundef i64 @copies.pick$3cint$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
...
define weak_odr hidden noundef zeroext i8 @copies.pick$3cbyte$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
```

Each copy is `weak_odr` in a dev object. Two modules that both use `pick<int>` each compile it. The linker keeps one definition of the name, as it does for an inline function of C++. `$2a` is the `*` of the pointer type. The dev object of this program holds 15 functions with a type argument in their name. They are 4 copies of `pick` and 3 of `Slot.get`. For each of the 3 copies of `Slot` the compiler adds `destroy`, its teardown, and `init`, which sets the defaults. The last 2 are `drop` of the two copies over a pointer, whose `value` has no default. `anti.json` calls it for an object that it could not finish.

A release build runs `merge_copies` in the whole-program pass. It compares every pair of copies, instruction by instruction, and lets the earlier one serve the calls of the later one. It repeats until nothing changes, since a merge can make two callers identical.

```opt excerpt=copies target=linux-x86_64 mode=release
fn copies.oldest(%0: agg []*copies.Person) -> i64 {
b0:
    %1 = call ptr @copies.pick<*copies.Person>(%0, 0)
...
fn copies.largest(%0: agg []*copies.Order) -> i64 {
b0:
    %1 = call ptr @copies.pick<*copies.Person>(%0, 0)
...
fn copies.pick<*copies.Person>(%0: agg []*copies.Person, %1: i64) -> ptr {
...
fn copies.pick<int>(%0: agg []int, %1: i64) -> i64 {
...
    %50 = call ptr @copies.Slot<*copies.Person>.get(%49)
...
    %55 = call ptr @copies.Slot<*copies.Person>.get(%54)
...
    %60 = call i64 @copies.Slot<int>.get(%59)
```

- `largest` now calls `pick<*copies.Person>` with its slice of `*Order`. The copy over `*Order` is gone from the module.
- `so.get()` on a `Slot<*Order>` calls `Slot<*copies.Person>.get`. The table of `Slot<*Order>` points at the functions of `Slot<*Person>` as well.
- The copies over `int` and `byte` stay, because their IR differs in the type of the load.

```asm excerpt=copies target=linux-x86_64 mode=release
<copies.Slot$3c$2acopies.Person$3e.get>:
movq 0x8(%rdi), %rax
retq
...
<copies.Slot$3cint$3e.get>:
movq 0x8(%rdi), %rax
retq
```

The release object holds 3 functions with a type argument in their name, against 15 in the dev object. No copy of `pick` is among them: after the merge, `opt` inlined the three that were left into their callers. The functions of `Slot` stay, because the tables hold their addresses.

`Slot<*Person>.get` and `Slot<int>.get` are the same two machine instructions and stay two functions. The merge works on the IR of antic, where a pointer and an `i64` are two types. The link of lld runs with `--icf=safe`, or `/OPT:SAFEICF` for a Windows target, which folds identical machine code of functions whose address nothing compares. A link with `--linker platform` folds nothing.

Where it lives: `llvm_emit_linkage` of `src/antic/llvm_emit_call.c` writes `weak_odr`. `merge_copies` and `same_function` of `src/antic/whole.c` merge. `src/antic/linker.c` passes `--icf=safe` and `/OPT:SAFEICF`. `tests/dump/copies_merge.anti` pins the merge with the goldens `copies_merge.opt` and `copies_merge.dev.opt`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Copies of a generic function | one per distinct set of arguments, in every object that uses it | one per set in the program, less the merged ones |
| Functions per copy of a class | its own, `destroy` and `init`, and `drop` where a field has no default | the same, less what is merged or never reached |
| Read-only data per copy of a class | one table, one descriptor, and 48 bytes per type argument | the same |
| Copies in this program | 15 functions | 3 functions |
| Copies over two pointer types | two | one |
| Run-time cost of a merged copy | none | none, the calls are direct |
| Work of the build | every copy is checked and compiled | the same, and the pass over all pairs of copies |

A generic used with many value types of different layouts grows the program by one body per type. A generic used with many pointer types costs one body in a release build.

### Pitfalls

For a Java programmer:

- Each distinct type argument adds code. A collection of 20 struct types is 20 sets of functions, where Java has one.
- `Slot<*Person>` and `Slot<*Order>` stay two types to the checker, although a release build runs one body for both.

For a C programmer:

- The symbol of a copy escapes its brackets, as in `copies.pick$3cint$3e`. `anti symbols resolve` and a stack trace print `copies.pick<int>`.

For a C++ programmer:

- A dev build compiles a copy in every module that uses it, as C++ instantiates per translation unit. A release build compiles each once.
- No `extern template` and no explicit instantiation exist.
- The merge is by antic's IR. Two copies that differ only in a type of the same size, `i64` against a pointer, stay apart until the linker folds them.

## Generic declaration forms

### In short

Generics combine with the rest of the language. A generic function takes a function as an argument, it may fail, and a generic class has a `construct`, operators and an `iter` as any class has.

`first_where` finds the first value that passes a test of the caller.

```anti
//! name: first_where
import anti.io;

struct Order
{
	id: int,
	cents: int,
}

fn first_where<T>(items: []T, test: fn(T) -> bool) -> T may fail
{
	for item in items {
		if test(item) {
			return item;
		}
	}
	fail "nothing matches";
}

fn main() -> int
{
	let orders = [Order { id: 1, cents: 900 }, Order { id: 2, cents: 2500 }];
	for limit in [1000, 5000] {
		let found = first_where(orders[0..2], fn(o) { return o.cents > limit; }) catch e {
			io.println(f"above {limit}: {e.message}");
			continue;
		};
		io.println(f"above {limit}: order {found.id}");
	}
	return 0;
}
```

```text output
above 1000: order 2
above 5000: nothing matches
```

`T` is `Order`, which the compiler reads from `orders[0..2]`. So the parameter `o` of the short function is an `Order` too.

A function inside a class takes no type parameters of its own. Write a function of the module that takes the object first.

Cost: the same as for the forms without a type parameter. The call of `test` goes through the address of the function, and a failure allocates its error.

### What you know

Java and C++ allow a generic method inside a generic class. A C++ member template cannot be virtual. Java erases the parameters of a method as it erases those of a class.

### The feature

The generic forms combine with the other features of the language.

- A function of a generic class uses the parameters of the class, `pub fn top(self, fallback: T, f: fn(T) -> f64) -> f64`. It takes no type parameters of its own. A function of the module that takes the object first does, as `sort_by` of `anti.collection` shows.
- A `worker fn` takes no type parameters, by [chapter 13]({{% relref "13-threads" %}}). A generic function takes a worker as an argument, as `thread.parallel` does.
- A generic function may be `may fail`.
- A generic type declares operators and language hooks, so `for x in list` works for every copy of a list with `operator fn iter`.
- A function type is no type argument. A list of functions is a list of a struct that holds one, as `List<Step>` with `struct Step { run: fn(int) -> int }`.

```anti
//! name: forms
import anti.io;
import anti.lang;

struct Node<T> { value: T, next: ?*Node<T> }

class Stack<T>
{
	head: ?*Node<T> = none,
	pub count: int = 0,

	pub fn push(self, keep v: T)
	{
		self.head = alloc Node<T> { value: v, next: self.head };
		self.count += 1;
	}

	pub fn top(self, fallback: T, f: fn(T) -> f64) -> f64
	{
		let h = self.head else {
			return f(fallback);
		};
		return f(h.value);
	}

	fn destruct(self)
	{
		let at = self.head;
		while at != none do {
			let next = at.next;
			delete(at);
			at = next;
		}
	}
}

class Tally<T: add>
{
	total: T,

	fn construct(self, keep start: T)
	{
		self.total = start;
	}

	pub fn add(self, v: T)
	{
		self.total = self.total + v;
	}

	pub fn read(self) -> T
	{
		return self.total;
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

fn checked<T: lt>(v: T, low: T) -> T may fail
{
	if v < low {
		fail "below the lower bound";
	}
	return v;
}

fn half(n: int) -> f64
{
	return n as f64 / 2.0;
}

fn main() -> int
{
	let s = Stack<int> { };
	s.push(4);
	s.push(9);
	let empty = Stack<int> { };
	let t = Tally<int>(0);
	t.add(5);
	t.add(6);
	let numbers: [8]int = [1, 2, 3, 4, 5, 6, 7, 8];
	let first = total(numbers[0..4], 0);
	let second = total(numbers[4..8], 0);
	let ok = checked(3, 0) catch fatal;
	let low = checked(2.5, 4.0) catch e { yield -1.0; };
	io.println(f"count {s.count}, top {s.top(0, half)} {empty.top(-2, half)}, tally {t.read()}, halves {first} {second}, checked {ok} {low}");
	return 0;
}
```
```text output
count 2, top 4.5 -1, tally 11, halves 10 26, checked 3 -1
```

The checker refuses each of the following.

```anti refused
//! error: a function of a class takes no type parameters of its own
class Runner
{
	pub fn go<T>(self, t: *T) -> int { return 1; }
}
```

```anti refused
//! error: a `worker fn` takes no type parameters
worker fn count<T>(chunk: []T) -> int
{
	return chunk.len;
}
```

```anti refused
//! error: `checked` may fail and its error is not handled
fn checked<T: lt>(v: T, low: T) -> T may fail
{
	if v < low {
		fail "below the lower bound";
	}
	return v;
}

fn read() -> int
{
	return checked(3, 0);
}
```

### How antic builds it

Each form is a copy as the earlier sections describe, named by every argument that settles it.

```ir excerpt=forms target=linux-x86_64 mode=release
type forms.Stack<int> = struct { super: anti.lang.Object, head: ptr, count: i64 }
...
type forms.Tally<int> = struct { super: anti.lang.Object, total: i64 }
...
type forms.Node<int> = struct { value: i64, next: ptr }
...
fn forms.Stack<int>.top(%0: ptr nonnull deref(size_of forms.Stack<int>), %1: i64, %2: ptr, %3: ptr) -> f64 {
...
fn forms.checked<int>(%0: i64, %1: i64, %2: ptr nonnull deref(size_of i64)) -> ptr {
...
fn forms.checked<f64>(%0: f64, %1: f64, %2: ptr nonnull deref(size_of f64)) -> ptr {
...
    %30 = call f64 @forms.Stack<int>.top(%2, 0, %27, %29)
```

- `forms.Node<int>` is the copy of `Node` that `Stack<int>` names, with `value` an `i64`. A `Stack<str>` would name a `Node<str>` with a `str`.
- `top` is a function of the one copy of its class, `Stack<int>.top`. The call is direct.
- A `may fail` copy has the signature of any failing function: the result goes through the out pointer `%2`, and the function returns the error or null.

Where it lives: `sema_compile_copies` of `src/antic/sema_copies.c` makes the copies. `src/antic/antl_tree.c` writes the tree of a generic into the library file.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A function of a generic class | one per copy of the class | the same, less merged copies |
| A generic `may fail` function | the out pointer and the error result of [chapter 6]({{% relref "06-errors" %}}) | the same |
| Table entries | one per function with `self` of the class in each copy, private ones included | the same, for the copies something reaches |

The choice among the forms that add a type to a member:

- A generic function of the module that takes the object first is a direct call. It has one copy per set of arguments and no entry of a table. It suits a helper whose result type each caller chooses. A derived class cannot replace it.
- A `pub` function of the class with fixed types has one body and an entry of the table. A derived class replaces it, and a call may dispatch.

### Pitfalls

For a Java programmer:

- A function of a class takes no type parameters of its own, as `<U> U map(...)` of Java does. A generic function of the module takes the object first, and no derived class replaces it.

For a C++ programmer:

- No member template exists. A generic function of the module takes the object first.

## Generics of library files

### In short

A `pub` generic of a library works for the types of every program that imports the library. The library does not have to know them. `List`, `Map` and `math.clamp` of the standard library are such generics.

```anti
//! name: sliders
import anti.collection.{List};
import anti.io;
import anti.math;

struct Slider
{
	name: str,
	level: f32,
}

fn main() -> int
{
	let sliders = List<Slider> { };
	sliders.push(Slider { name: "bass", level: 1.75 });
	sliders.push(Slider { name: "treble", level: 0.5 });
	for s in sliders {
		io.println(f"{s.name} {math.clamp(s.level, 0.0, 1.0)}");
	}
	return 0;
}
```

```text output
bass 1
treble 0.5
```

`List` was compiled long before `Slider` existed. The compiler makes `List<Slider>` while it builds this program, from the checked form of `List` in the library file.

To offer a generic of your own, write `pub` before it. The compiler checks its body when you build the library, so a wrong operator shows there and not at the user.

Cost: the copies count in the program that uses them, and building them takes part of its build. At run time a generic of a library costs the same as one of your own.

### What you know

A C++ template ships as source in a header, and every translation unit that includes it compiles its instantiations. A Java generic ships in a `.class` file as one erased body. C ships a macro in a header, or a function over `void *` in a library.

### The feature

`antic -c` writes the library file of a module, `<module>.antl`, which [chapter 18]({{% relref "18-the-tool" %}}) describes. For every `pub` generic of the module, it carries the checked syntax tree with the type parameters open. That holds for functions, structs, classes and interfaces, and for the private generics that they use. It carries no source text.

- A module that imports the library makes its copies from that tree with its own arguments. A copy has the path of the module that declares the generic, `com.example.shelf.largest<int>`. Two modules that make one copy therefore make one type and one symbol.
- A copy reaches what the body of the generic reaches, the private functions and constants of the library module among them. `counted` below calls the private `clamp`.
- The library file carries every constant of a generic class that another module may name. Its type and its value keep the type parameters open, and a copy computes the constant with its own arguments. `shelf.Slot<u8>.BYTES` is 1 and `shelf.Slot<i32>.BYTES` is 4.
- A library file records each generic of another module that it copied, with a digest of its tree. When that generic has changed since, the two versions do not mix. The build of the program is refused, and the message names the module to compile again.

The library `com/example/shelf.anti`:

```anti
//! name: shelf
const LIMIT: int = 100;

fn clamp(n: int) -> int
{
	if n > LIMIT {
		return LIMIT;
	}
	return n;
}

pub fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

pub fn counted<T>(items: []T) -> int
{
	return clamp(items.len);
}

pub class Slot<T>
{
	pub const COUNT: int = 3;
	pub const BYTES: int = size_of(T);

	pub value: T,

	pub fn get(self) -> T
	{
		return self.value;
	}
}
```

A program `client.anti` beside it, which needs the library file to compile and so stands in a `text` block:

```text
import anti.io;
import anti.text;
import com.example.shelf;

fn main() -> int
{
	let s = shelf.Slot<u8> { value: 7 };
	let w = shelf.Slot<i32> { value: 9 };
	let items: [3]f64 = [1.0, 2.0, 3.0];
	io.println(f"largest {shelf.largest(3, 7)} {shelf.largest(2.5, 1.5)}, counted {shelf.counted(items[0..3])}, get {s.get()} {w.get()}, constants {shelf.Slot<u8>.COUNT} {shelf.Slot<u8>.BYTES} {shelf.Slot<i32>.BYTES}");
	return 0;
}
```

The library file goes under `out/`, and the program finds it there with `-I`:

```sh
antic -c -I . -o out/com/example/shelf.antl com/example/shelf.anti
antic -I out -o out/client client.anti out/com/example/shelf.antl
out/client
```

```text
largest 7 2.5, counted 3, get 7 9, constants 3 1 4
```

The tests `modules_generics_release`, `modules_generics_dev`, `modules_generic_constant_release` and `modules_generic_constant_dev` build the same forms in both modes.

### How antic builds it

A library file holds two kinds of code. Ordinary code is IR, ready to compile. A generic is its checked tree, since no single IR stands for an open body. `a < b` is a signed compare for an `int`, a float compare for an `f64` and a call for a struct. The module that uses a generic compiles its copy from the tree, as if the generic stood in its own source. It names the copy after the module of the generic.

`antic --dump-ir` of the release build of `client.anti`, cut to the lines that matter:

```text
type com.example.shelf.Slot<byte> = struct { super: anti.lang.Object, value: i8 }
type com.example.shelf.Slot<i32> = struct { super: anti.lang.Object, value: i32 }
...
fn com.example.shelf.clamp(%0: i64) -> i64 {
...
    %58 = copy i64 size_of i8
...
    %62 = copy i64 size_of i32
...
fn com.example.shelf.largest<int>(%0: i64, %1: i64) -> i64 {
...
fn com.example.shelf.counted<f64>(%0: agg []f64) -> i64 {
b0:
    %1 = ptradd inbounds %0, offset_of []f64.len
    %2 = load i64 %1 !type i64
    %3 = call i64 @com.example.shelf.clamp(%2)
```

- The two copies of `Slot` are classes of the program under the path of the library, each with the layout of its argument.
- `clamp` is the IR of the library file. A release build compiles the whole program in one call, so the library's own code joins the module of the program.
- `shelf.Slot<u8>.BYTES` is `size_of i8`, the constant `size_of(T)` with `u8` in place. The back end folds it to 1, and `Slot<i32>.BYTES` to 4. `COUNT` is the number 3.
- `counted<f64>` is the copy that the program made. Its call of the private `clamp` is a direct call of the library's function.

A dev build compiles each module to an object of its own. The object of the library defines `com.example.shelf.clamp` and no copy. The object of the program defines each copy as a weak symbol, `.weak com.example.shelf.largest$3cint$3e`, and calls `clamp` by its symbol. The link keeps one definition of each copy that more than one module made.

Where it lives: `src/antic/antl_tree.c` writes and reads the tree of a generic, and `antl_carried_value` of `src/antic/antl_write.c` picks the constants of a generic class. `sema_compile_copies` of `src/antic/sema_copies.c` makes the copies of a module. `sema_strip_generics` of `src/antic/sema_generic.c` takes the generics out of a module before lowering, so its IR holds copies alone.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a library file | the IR of the module and the trees of its generics: `shelf.antl` is 2,644 bytes | the same |
| Code of a copy | one copy per module that uses it, kept once by the link | one copy per program |
| Code of the library's own functions | once, in the object of the library | once, in the program |
| A constant of a generic class | a number in place | a number in place |
| A call from a copy into the library | a direct call | a direct call, or inlined |
| Work of the build | each module checks and compiles the copies it uses | the same, once for the program |
| Run-time cost | none beyond that of the code | none |

The choice among the forms of a library that serves many types:

- A generic in a library costs each user a copy and nothing at run time. It suits containers and algorithms whose speed depends on the type.
- A function of the library over an interface pointer is compiled once, into the library, and every user calls the same code through the table. It suits behaviour whose cost lies in the work and not in the call.
- A library for C exports functions over the types it chose, since C sees no generic.

### Pitfalls

For a Java programmer:

- A library file holds no compiled body for a generic. Each user compiles its copies, so the generic of a library adds to the build time of its users.

For a C programmer:

- A library ships its generics without a header and without source. The tree in the library file is checked and holds no text.

For a C++ programmer:

- An error in the body of a library generic was reported when the library was built. A user sees an argument that lacks a constraint at its own use.
