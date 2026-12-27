---
title: "Generics"
description: "How to write one function or type that works with many types, how to say what a type must be able to do, and how much code this adds to a program."
summary: "Generic functions and types with their type parameters. Constraints, which say what a type must be able to do. How the compiler makes a copy for each type, which types you can use, generics in libraries, and the size of the code. Each section explains how antic builds the feature and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 100
tags: [compilers, programming-languages]
keywords: [generics, type parameters, constraints, monomorphization, templates, library files, code size]
---

The code that finds the larger of two numbers looks the same as the code that finds the later of two dates. Only the type is different. With a generic you write such code once and use it for many types. This chapter explains how to write generic functions and types. It also explains how to say what a type must be able to do.

Each section starts with a part called "In short". It explains what the feature is for, shows a small program and tells you what the feature costs. If you are learning the language, first read those parts of [Generic functions and classes](#generic-functions-and-classes) and [Constraints](#constraints). You need the other four sections when you write your own generics. The other parts of a section contain all the rules, explain what the compiler makes of the feature, and give the exact cost.

| You want to | Section |
|---|---|
| write a function or a type once for many types | [Generic functions and classes](#generic-functions-and-classes) |
| compare, add or print a value whose type you do not know | [Constraints](#constraints) |
| store an object of a class inside a generic | [Classes as type arguments](#classes-as-type-arguments) |
| know how much code a generic adds to your program | [How many copies the compiler makes](#how-many-copies-the-compiler-makes) |
| combine a generic with function values, errors or operators | [Generics with other features](#generics-with-other-features) |
| write a generic that other modules can use | [Generics in libraries](#generics-in-libraries) |

Three rules are true for the whole chapter.

- The compiler checks the code of a generic once, at the place where you write it. It checks that the code only does what the constraints allow.
- For each type you use a generic with, the compiler makes a separate copy of the code. It is the code that you would have written by hand for that type. While the program runs, a copy does not have to find out which type it works with. Values are not wrapped in extra objects either.
- A release build merges copies whose code is the same.

## Generic functions and classes

### In short

In a generic you do not write a specific type. You write a name in its place, usually `T`. This name is called a type parameter. When you use the generic, you or the compiler fill in a real type.

In this example, `Undo<T>` remembers a value and the value that it had before the last change. It works for every kind of value. `Undo<int>` does this for numbers, and `Undo<str>` for texts.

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

In `undo_from(5)` you do not write the type. The compiler sees that 5 is an `int`, so `volume` points to an `Undo<int>`. After that, `volume.set("loud")` is a compiler error, because this object only accepts an `int`.

You see two rules of other chapters in this program.

- An object of a class is never copied, as [chapter 9]({{% relref "09-classes" %}}) explains. A function that makes one therefore returns a pointer from `alloc`. The caller deletes the object, here with `defer delete(volume)`.
- `keep` marks a parameter that a function stores for later use. It is needed for pointers and texts. `T` can be such a type, so you must write `keep` when a function stores a `T`. This is also true if you only use the generic with numbers.

Write a generic when the code is the same for every type. If the code is different, write two functions. You do not have to write a list or a map for your own types, because [`List` and `Map`]({{% relref "16-collections" %}}) are already generic.

Cost: the program contains one copy of the code for each set of types. A call goes directly to that copy. A value is stored in a generic in the same way as in a type that you write by hand.

### Compared with Java, C and C++

In Java the compiler checks a generic and then removes the type parameters. One class is used for all types. A number must be put into an object first, which is called boxing, and a cast is needed when you read a value.

In C++ the compiler makes a separate copy of a template for each set of types. It checks the code of the template again for each copy.

In C you write the function once for each type. You can also write one function with `void *` and a size, or a macro.

### All the rules

Functions, structs, classes and interfaces can have type parameters. You write them between `<` and `>` after the name.

- `fn largest<T: lt>(a: T, b: T) -> T` has one type parameter. The `lt` is a constraint, which the next section explains.
- `struct Pair<A, B> { first: A, second: B }` has two type parameters.
- `struct Ring<T> { items: [4]T, head: int }` contains an array of `T`. The length of the array must be a constant, because a type parameter can only stand for a type and not for a number.
- `class Cell<T>` and `interface Source<T>` are written in the same way. A class implements a generic interface for a specific type, as in `class Countdown implements Source<int>`.

The types that you fill in are called type arguments. Sometimes you write them, and sometimes the compiler finds them.

For a call, these rules apply:

- The compiler finds the type arguments from the arguments of the call. `largest(3, 7)` means `largest<int>(3, 7)`.
- For an object of a class, the compiler also looks at its base classes. Suppose `class Countdown inherits Steps<int>`, and `drain` has a parameter `*Steps<T>`. Then `drain(&c)` means `drain<int>(&c)`. The compiler follows `inherits` upwards and uses the first `Steps` it finds.
- The compiler does not look at interfaces. If a class implements `Source<int>`, you must write the type yourself, as in `total<int>(&c)`.
- You must also write the types when no argument contains them. You may write them at every other call, as in `largest<f64>(2.5, 1.5)`.
- A number that you write in the call gets the type that the other arguments decide. If `x` is an `f32`, then `math.clamp(x, 0.1, 0.9)` calls `clamp<f32>`.

For a type and for a literal, these rules apply:

- When you write a generic type, you always write its type arguments: `Pair<int, str>` or `Cell<f64> { value: 2.5 }`.
- A literal can take them from the type that is expected at that place: `let p: Pair<int, str> = Pair { first: 1, second: "one" };`. After `alloc`, the literal of a class must have them: `alloc Cell<int> { value: 1 }`.
- For a generic struct, the compiler can also find them from the values of the fields. `Pair { first: 1, second: "one" }` is a `Pair<int, str>`. If the fields do not decide every type, you must write the types. A field with the value `none`, for example, does not decide a type.
- For a generic class, the compiler never uses the values of the fields. If no type is expected, `Cell { value: 3 }` is a compiler error. Write `Cell<int> { value: 3 }`.

The characters `<` and `>` are also used for comparisons. The compiler reads `<` after a name as the start of type arguments only if two things are true. A list of types must follow that is closed by `>`, and after the `>` must come `(`, `.` or `{`. `m < 9 && 2 > 1` is therefore still two comparisons. `>>` can close two lists of type arguments.

A literal must name every field that has no default value, as chapters 8 and 9 explain. There is one exception. In a generic class, a field of type `T` starts with the default value of the type that you fill in. `Cell<int> { }` therefore contains a 0. Some types have no default value, for example `*int`. Then you must name the field in the literal. In a literal of a generic struct you must always name it.

If you use a generic twice with the same type arguments, you get the same type. This is true even in two different modules. If you never use a generic, it adds no code to the program.

A union cannot have type parameters. If a field must have a type `T`, use a generic struct instead.

A value of type `T` is copied byte by byte, like every other value. This happens with `let`, `=`, `return` and when you pass it to a function. An object of a class is never copied, as [chapter 11]({{% relref "11-ownership" %}}) explains. For objects you therefore normally use a pointer as the type argument, as in `Pair<*Node, int>`. The section [Classes as type arguments](#classes-as-type-arguments) shows generics that can contain the object itself.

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

Each copy of a type has the size that its type arguments need. A `Pair<u8, bool>` takes 2 bytes, and a `Pair<int, str>` takes 24. The array in a `Ring<u8>` takes 4 bytes, and the array in a `Ring<int>` takes 32.

The next example shows how the compiler finds `T` from the base classes. `Longer` inherits from `Countdown`, and `Countdown` inherits from `Steps<int>`. For `sum(&l, 0)` the compiler goes up two levels and finds that `T` is `int`. `Letters` implements the interface `Source<char>`. The compiler does not use interfaces for this, so the call must be written as `count<char>(&w)`.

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

This is a part of the IR of the program. IR is the form between source code and machine code that the compiler works with.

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

Both calls of `sum` go to the same copy, `sum<int>`. Each passes the address of its object. The calls are in `main.0`, a function that the compiler makes to write the parts of the `f"..."`. An object that inherits from `Steps<int>` starts with the part for `Steps<int>`, so the address does not change.

Before the call of `count`, the program makes a pointer to an interface. It consists of the address of the object and the address of a table with the functions of `Source<char>`. The program reads the second address from the table of the class `Letters`.

The compiler gives an error for each of the following programs.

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

### How the compiler implements it

When the program runs, generics no longer exist. For each set of type arguments the compiler has made a separate function or type, as if you had written it yourself. A call goes directly to the right function. Values do not contain information about their type, and no such information is passed to the function.

The compiler first checks your code and stores it as a tree, the syntax tree. To make a copy, it takes the tree of the generic and fills in the type arguments. It then checks the copy like ordinary code. The IR and the LLVM code contain only the copies, without type parameters.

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

- The name of a copy consists of the name of the generic and its type arguments, as in `gen.Pair<int, str>`. Inside such a name, `i64` is written as `int`, and `u8` as `byte`.
- Each copy of a type is an ordinary struct or class in the IR. `Cell<f64>` has a table pointer and its own table, like every other class.
- `largest_int` is the function that was written by hand, and `largest<int>` is the copy of the generic. Both have the same two instructions. `slt` compares two signed `i64` values, and `branch` jumps to one of two blocks.
- `largest<f64>` is a separate function. Its comparison is `flt`, for two `f64` values. These are passed in floating point registers. A register is a small storage place inside the processor.

The names in an object file, called symbols, cannot contain `<` or `>`. The LLVM text therefore writes these characters in another way.

```llvm excerpt=gen target=linux-x86_64 mode=dev
  %v42 = call i64 (i64, i64) @gen.largest$3cint$3e(i64 3, i64 7)
...
define weak_odr hidden noundef i64 @gen.largest$3cint$3e(i64 noundef %p0, i64 noundef %p1) #0 {
```

`$3c` stands for `<` and `$3e` for `>`. Every byte that is not a letter, a digit, `_` or `.` is written as `$` and two hexadecimal digits. The complete symbol has 8 more hexadecimal digits at the end, after `$$`, as in `gen.largest$3cint$3e$$1f2e3d4c`. The excerpts in this manual leave them out. The digits are calculated from the code of the generic. Copies of two different versions of a generic therefore have different symbols.

A debugger and a stack trace show the name as you write it, `gen.largest<int>`. The call goes directly to the copy for these type arguments. `weak_odr` is a mark for the linker, the program that combines the compiled modules into an executable. It says that more than one module may contain this copy. The section [How many copies the compiler makes](#how-many-copies-the-compiler-makes) explains this.

A library file contains the checked syntax tree of each `pub` generic, with the type parameters still open. A module that uses the generic makes its copies from that tree. The name of the copy starts with the module that declares the generic. The [last section](#generics-in-libraries) of this chapter shows this.

In the source of the compiler: `sema_generic_call` and `sema_subst` of `src/antic/sema_generic.c` find the type arguments and fill them in. `sema_compile_copies` of `src/antic/sema_copies.c` copies the tree. `types_symbol_name` of `src/antic/types.c` writes the name, and `target_mangle` of `src/antic/target.c` replaces the special characters. `docs/notes/generics.md` explains the choices.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Size of a copy of a type | what its type arguments need: `Pair<u8, bool>` 2 bytes, `Pair<int, str>` 24 bytes | the same |
| Calling a generic function | one direct call of its copy | the same, or the call is replaced by the code of the function |
| The code of a copy | the same instructions as in a function written by hand | the same |
| Boxing, casts and checks of the type | none | none |
| Heap memory | 0, apart from what the code itself reserves | the same |
| Calls of the runtime | 0, apart from those in the code itself | the same |
| Size of the code | one function for each different set of type arguments that the program uses | the same, minus the copies that are merged |
| Read-only data for each copy of a class | one table, one descriptor, and 48 bytes for each type argument | the same |

A generic makes the program larger, but it costs nothing extra while the program runs. The section about copies counts the functions of a program.

There are four ways to write code for more than one type.

- A generic has one copy for each different set of type arguments. Each copy is as fast as code written by hand: `largest<int>` has the same two instructions as `largest_int`. The cost is the extra code. A release build merges copies whose IR is the same.
- A function with a pointer to an interface, such as `*Source<int>` or `*Shape`, exists only once. Each call through the pointer first reads the address of the function from a table. Use this when your code works with objects of different classes at once. Use it also when a small program matters more than the speed of the call.
- You can write one function for each type yourself. The result is the same code as that of a generic. Do this when the functions are different, because a generic has the same code for all types.
- In C you would pass a `*byte` and a size. The type is then lost, and the compiler can no longer check the code. In Anti you do not need this for a container.

### What to watch out for

If you know Java:

- `Cell<u8>` and `Cell<f64>` are two different classes. Their objects are stored in different ways, and each class has its own table. A `Cell<f64>` contains the number itself. In Java a `Cell<Double>` contains a reference to another object.
- You can use every type as a type argument except a function type. This includes `int` and structs. You can use a class if the code does not copy a `T`.
- There are no raw types. If the compiler cannot find the type arguments, `Pair` without them is an error.

If you know C:

- The compiler knows the type of every value in a copy. You never pass a `void *` and a size.

If you know C++:

- The compiler checks the code of a generic at the place where you write it, using its constraints. You see an error in the code at once, even if nobody uses the generic yet.
- You cannot write a special version for one type, and you cannot overload by type argument. A generic has the same code for all types.
- A `T` is copied byte by byte. There are no copy constructors or move constructors, so none is called.

## Constraints

### In short

Inside a generic the compiler knows nothing about `T`. It therefore does not accept `a < b` for two values of type `T`. With a constraint you say what the type must be able to do. You write it after the name of the type parameter. `T: lt` means that the values can be compared with `<`. `T: add` means that they can be added with `+`.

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

The same function counts numbers of type `int` and of type `f64`, because both can be compared with `<`.

You can also use your own type here if it declares `operator fn lt`. If it does not, the compiler gives an error at the call. The message names the type and the constraint.

An interface can also be a constraint. `S: Shape` accepts every type that implements `Shape`. Only write the constraints that your code needs, so that you can use it with more types.

Cost: nothing while the program runs. In the example, `<` is one comparison for an `int` and one for an `f64`. For your own struct it is a direct call of its function `lt`.

### Compared with Java, C and C++

In Java you write `T extends Comparable<T>`. The code can then call the methods of that interface.

In C++ before C++20, a template said nothing about the types it needs. An error only appeared when you used the template, and the message pointed to code inside it. Since C++20 you can write the requirements as concepts. In C, a macro checks nothing.

### All the rules

You write a constraint after `:`. It says what the type argument must be able to do. Inside the generic you can use only what the constraints give you.

| Constraint | What you can write in the generic | Which types you can use |
|---|---|---|
| none | store, copy and pass on a value, `size_of(T)` | every type except a function type. A class only if the code does not copy a `T` |
| `lt`, `eq` | `a < b` and the comparisons derived from it, `a == b` | a type that has this operator, either built in or with `operator fn` |
| `add`, `sub`, `mul`, `div`, `neg` | the operator | a type that has this operator, either built in or with `operator fn` |
| `hash` | `x.hash()` | every type with a hash |
| `iter`, `next` | `for x in c` | a type that declares it with `operator fn` |
| `index`, `set_index` | `c[i]`, `c[i] = v` | a type that declares it with `operator fn` |
| an interface, `S: Shape` | call the functions of the interface on an `S` | a class or a struct that implements the interface, and a pointer to one. The class itself only if the code does not copy an `S`, see [Classes as type arguments](#classes-as-type-arguments) |
| `Float` | `+`, `-`, `*`, `/`, the sign `-a`, `a < b`, `a == b`, and `as` between a `T` and any number | only `f32` and `f64` |
| `Text` | `f"{x}"`, but not with a format such as `{x:5}` | numbers, `bool`, `char`, `str`, enums, every class and a pointer `*C` to one, and a struct that implements `Text` of `anti.lang` or a pointer to one. A class itself only if the code does not copy a `T`, and `f"{x}"` does copy it |
| `Default` | `alloc [n]T`, `alloc T { }` and `alloc T()` | every type with a default value. Chapter 12 lists them |
| `A + B` | what `A` and `B` allow | a type that fits both |

Because `f"{x}"` copies the value, a generic that prints a `T` accepts a pointer to an object, such as `*Meter`. It does not accept the class `Meter` itself.

You cannot give a name to a combination of constraints. Write the combination at the type parameter: `T: add + lt`.

A number that you write in a generic does not have the type `T`. If `a` is a `T` with `T: Float`, then `a * 2.0` is a compiler error. Write `a * (2.0 as T)`.

You cannot use a pointer to an interface, `*Shape`, as the type for the constraint `S: Shape`. The copy would not know the type of the object. If your function works with a list of different shapes, use the parameter type `*Shape`. You do not need a generic for that.

The compiler checks a generic at two moments.

1. At the place where you write the generic, it checks the code. The code may only do what the constraints allow.
2. At each use, it checks the type argument. The type must fit every constraint.

If a constraint is broken, the error therefore points to the code with the mistake: the generic or the call. A few rules can only be checked for one specific copy, as the next sections show. For these, the error points to the line in the generic that is wrong for that copy.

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

`Money` declares `lt` and `add`, so you can use it with `largest` and `capped`. `Square` implements `Shape`, so you can use a pointer to it with `area_of`. `started` reserves memory for three numbers and sets the first one to 8. The others have the default value of an `int`, which is 0.

The compiler gives an error for each of the following programs.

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

### How the compiler implements it

A constraint is only a rule for the compiler, so it adds no code. When the compiler makes a copy, it checks each operator again, now for the real type. The operator then becomes the instruction or the function call that belongs to that type.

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

- In `largest<cons.Money>`, the operator `<` is a direct call of `cons.Money.lt`. This is the `operator fn` of the struct. Nothing is looked up while the program runs.
- In `largest<int>`, the same `<` is the instruction `slt`.
- In `area_of<*cons.Square>`, the constraint is an interface. The copy calls the function `area` of `Square`. A `*Square` can point to an object of a class below `Square`. The program therefore looks up the function in the table of the object, as for every call on a `*Square`. The two `load` lines do this. A release build makes the call direct if no class below `Square` replaces the function. For a struct the call is always direct.

What the constraint costs therefore depends on the type argument. It is one instruction, a direct call, or a call through the table.

In the source of the compiler: `check_meets` of `src/antic/sema_generic.c` checks a type against each constraint. The compiler checks an operator in a copy again with `sema_check_expr`. `docs/notes/generics.md` describes this.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| A constraint | nothing while the program runs | nothing |
| An operator, if the type is built in | one instruction, with the check of the dev build if the operator has one | one instruction |
| An operator, if the type is a struct or a class | one direct call of its `operator fn`. For an object of a class behind a `*T`, the call goes through the table | the same, or a direct call if no class below replaces the function. The call can also be replaced by the code of the function |
| A function of an interface | a direct call for a struct, a call through the table for a class | the same, or a direct call if no class below replaces the function |
| Heap memory and calls of the runtime | 0 | 0 |
| Work for the compiler | it checks the code once, and each use once | the same |

This list helps you choose a constraint.

- Use an operator, such as `T: lt` or `T: add`, for calculations and comparisons with many types. It costs one instruction for a built-in type. For a struct it costs a direct call, without a lookup in a table. For a class this is also true, unless the generic reaches the object through a `*T`.
- Use an interface, such as `S: Shape`, when you need the functions of that interface. There is one copy for each type, and it calls the function of that type, as `area_of<*cons.Square>` shows. If the result or a second parameter also has the type `S`, the compiler still knows its exact type. With a plain `*Shape` it does not.
- Use no constraint for a container that only stores and copies values. The collections of [chapter 16]({{% relref "16-collections" %}}) start like this. They add `eq`, `hash` or `lt` where an operation needs it.

### What to watch out for

If you know Java:

- A constraint can name an operator, as in `T: lt`. Java names an interface with a method. In Anti you then write `a < b` for values of type `T`.
- For the constraint `S: Shape`, the type argument is a type that implements the interface or a pointer to it, as in `area_of<*Square>`. You can use the class itself, as in `Box<Square>`, if the code does not copy a value. The copy calls the functions of that type and makes no pointer to the interface.

If you know C:

- If a type does not have the operator, the compiler gives an error at the call. The message names the generic and the type.

If you know C++:

- You can use only what the constraints allow. Code without the right constraint is an error, even if it would work for all the types you use today.
- The compiler checks the constraints of a generic at each use. In C++ an unsuitable template can silently drop out of the choice. This does not happen in Anti.
- A struct has no `<` unless it declares `operator fn lt`. Without it, a struct does not fit the constraint `eq + lt`.

## Classes as type arguments

### In short

An object of a class is never copied. A `List` copies the values that you put into it. You therefore cannot make a list of objects, but you can make a list of pointers to objects. Some generics do not copy their values. They can contain the object itself.

In this example, `Tracked<T>` remembers whether the object inside it was changed. The program then saves the object only when that is necessary.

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

The `List<str>` is stored inside `tasks` and is destroyed together with it. `read` and `edit` return the address of the list, `*T`. They do not return the list itself, because a result of type `T` would be a copy. If you wrote such a function, the compiler would not accept `Tracked<List<str>>`.

The first call of `save` prints the number of tasks and sets `changed` to `false`. The second call has nothing to save.

Store the object inside when it exists as long as the object around it. Use a pointer, as in `List<*Page>`, when objects are made and destroyed at different times, or when they have different classes.

Cost: the bytes of the object, inside the object around it. Compared with a pointer, you save one block of heap memory and the 8 bytes of the pointer for each object.

### Compared with Java, C and C++

In Java every container stores references, so an object is never stored inside a container. In C++ a container can store the objects themselves. It copies or moves them. If a type cannot be copied or moved, you get an error inside the template.

### All the rules

You can use a class as a type argument if the generic never copies a value of type `T`. The generic can use `T` in these ways:

| How `T` is used | Example |
|---|---|
| As a field that contains the object, in a class. The type argument cannot be an abstract class | `value: T` in `class Slot<T>` |
| Behind a pointer | `*T`, `?*T`, `return &self.value;` |
| As an object on the heap | `alloc T { }`, `alloc T()`, `delete(p)` |
| As the type argument of another generic that only uses it in these ways | `spare: Slot<T>` |

The generic can also use the value at the place where it is stored, because that copies nothing. Examples are `&x`, a call `x.f()`, an operator such as `x == y`, `x.hash()` and a loop `for e in x`. `size_of(T)` does not read a value at all.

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

`Box<Square>` contains the square itself and calls its function `area`. `Two<Square>` contains two squares and compares them with the `operator fn eq` of the class. That function receives the address of the other square, so nothing is copied.

The following uses do copy a `T`:

- a parameter, a result or a local variable of type `T`
- an assignment with `=`
- a slice `[]T`
- a `T` inside a struct, a tuple, an array or a `?T`
- using the address of a `T` as another pointer type, such as `&self.value as *byte`. The compiler treats this as a copy too

To make a `T` on the heap, you need the constraint `Default`. `alloc T { }` works for a struct, and for a class without a `construct`. `alloc T()` works for a class whose `construct` has no parameters and cannot fail. For a type such as `int` neither of the two is allowed.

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

`Slot<Meter>` contains a `Meter`, and `Slot<int>` contains a number. The same generic works for a class and for a number.

At the end of `main`, the objects are destroyed. First the `destruct` of `Station` runs and deletes the spare meter, which has the number 9. After that, the meter inside `front` is destroyed, which has the number 4.

`thread.Locked<T>` of [chapter 13]({{% relref "13-threads" %}}) is also such a generic. A `Locked<List<int>>` contains the list itself. A `List<T>`, however, copies the value that you pass to `push`. It therefore does not accept a class.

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

### How the compiler implements it

The compiler reads the code of each generic once. It marks every type parameter whose value is copied somewhere. If a generic passes its `T` to another generic that copies it, the first one gets the mark too. When you use a class as a type argument, the compiler looks at these marks.

```ir excerpt=place target=linux-x86_64 mode=release
type place.Slot<place.Meter> = struct { super: anti.lang.Object, value: place.Meter }
```

This is the copy `Slot<Meter>` in the IR. The `Meter` is stored inside it, as in a class that you write by hand.

A library file contains the marks. They are also part of the digest of the generic, a short number calculated from its content. Suppose you change a generic so that it now copies its `T`. Then the digest changes, and the modules that import it are compiled again. The compiler gives an error for each use with a class.

In the source of the compiler: `sema_find_uses` of `src/antic/sema_place.c` finds the uses and sets the marks.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| The check of the marks | nothing while the program runs | nothing |
| A `Slot<Meter>` | the table pointer and the 16 bytes of the `Meter` inside it | the same |
| Heap memory | one block for each `alloc T { }` or `alloc T()` | the same |
| Destroying the object inside | a call of its `destruct`, as for a field that you write by hand | the same |

With `Slot<Meter>` you save the heap block and the pointer that a `Slot<*Meter>` needs. You still need a `*Meter` if the object can have a class below `Meter`. A field of type `Meter` can only contain a `Meter`.

### What to watch out for

If you know Java:

- `Slot<Meter>` contains the object and not a reference to it. `slot.value = other` is not allowed. `slot.at().n = 4` changes the object inside.

If you know C:

- The error message names the function that copies the value. If a container of a library does not accept a class, use a pointer to the class.

If you know C++:

- Objects are never copied or moved. A container that needs to copy does not accept a class, and you cannot add a copy function to change that.
- Be careful when you change a public generic. If you add one use that copies a `T`, such as a parameter `v: T`, nobody can use the generic with a class any more.

## How many copies the compiler makes

### In short

The compiler makes one copy of a generic for each different set of types that your program uses. If you use the generic twice with the same types, there is still one copy. Each new type makes the program larger. Each copy is as fast as code that you write by hand for that type.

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

The program calls `sum` three times but contains two copies: `sum<int>` and `sum<f64>`. The steps and the floors are both of type `int`, so they use the same copy.

For a small function you do not have to think about this. A large generic function that you use with many types is different. Move the part that does not depend on `T` to an ordinary function and call it from the generic. That part then exists only once.

Cost: the code of one function for each set of types. A copy of a class also needs two small records: the table with its functions and its descriptor, which contains its name and base classes. A release build merges copies with the same code, for example the copies for two pointer types.

### Compared with Java, C and C++

In Java a generic is compiled once for all types. You pay for that with boxing and casts.

In C++ each source file that uses a template compiles its own copies. The linker, which combines the compiled files into a program, keeps one of each. It may also merge functions whose machine code is the same. The program becomes larger with each different use.

### All the rules

Each use of a generic with specific types has a compiled copy. Two uses with the same types share a copy.

- A copy of a function is one function, such as `pick<int>`.
- A copy of a class consists of its functions, its table and its descriptor. It also contains the functions that the compiler writes for every class.
- A dev build compiles one module at a time. The result is an object file, which contains the copies that the module uses. If more than one object file contains the same copy, the linker keeps one.
- A release build compiles the whole program at once, so each copy exists only once. It then merges the copies whose code is the same, and keeps the first of them.
- C cannot use a generic or a copy of one. You can therefore not write `export` in front of a generic function, struct or class.
- Every build checks every copy. `antic --front-end` and `anti check` do that too. If an error is only visible in a copy, they report it in the same way as a build.
- A generic can use itself with a type that becomes larger each time. An example is `deep<T>` that calls `deep<Tag<T>>`. Another is a field `?*G<(T, T)>` in `G<T>`. The compiler would have to make copies without end, so it gives an error.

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

The program uses `pick` with four types: `*Person`, `*Order`, `int` and `u8`. It uses `Slot` with three: `*Person`, `*Order` and `int`.

The compiler gives an error for each of the following programs.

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

### How the compiler implements it

A dev build keeps every copy. The following excerpt is the IR of the program, after the first optimizations that antic does itself. You see which copy each call uses.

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

`oldest` calls `pick<*copies.Person>`, and `largest` calls `pick<*copies.Order>`. These are two functions with the same instructions. Both load one pointer from a slice of pointers. `pick<int>` loads an `i64`, so its IR is different. `pick<byte>` loads one byte.

This is how the same four copies start in the LLVM code of the dev build.

```llvm excerpt=copies target=linux-x86_64 mode=dev
define weak_odr hidden noundef ptr @copies.pick$3c$2acopies.Person$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
...
define weak_odr hidden noundef ptr @copies.pick$3c$2acopies.Order$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
...
define weak_odr hidden noundef i64 @copies.pick$3cint$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
...
define weak_odr hidden noundef zeroext i8 @copies.pick$3cbyte$3e(i64 %p0.0, i64 %p0.1, i64 noundef %p1) #0 {
```

Each copy is marked `weak_odr`. If two modules both use `pick<int>`, each of them compiles it. The mark tells the linker to keep one of the two, as it does for an inline function in C++. `$2a` stands for the `*` of the pointer type.

The dev build of this program contains 15 functions with a type argument in their name:

- 4 copies of `pick`.
- 3 copies of `Slot.get`.
- 3 functions `destroy`, one for each copy of `Slot`. They do the teardown, the work that is done when an object is destroyed.
- 3 functions `init`, one for each copy of `Slot`. They set the default values of the fields.
- 2 functions `drop`, for the two copies of `Slot` with a pointer type. In these copies the field `value` has no default value. `anti.json` calls `drop` for an object that it could not finish.

A release build has an extra step called `merge_copies`. It compares every pair of copies, instruction by instruction. If two are the same, all calls go to the first one. After a merge, two functions that call the merged copies can become the same too. The step therefore repeats until nothing changes.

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

- `largest` now calls `pick<*copies.Person>`, although its slice contains `*Order`. The copy for `*Order` is gone.
- `so.get()` on a `Slot<*Order>` calls `Slot<*copies.Person>.get`. The table of `Slot<*Order>` also contains the addresses of the functions of `Slot<*Person>`.
- The copies for `int` and `byte` stay, because they load a value of another type.

```asm excerpt=copies target=linux-x86_64 mode=release
<copies.Slot$3c$2acopies.Person$3e.get>:
movq 0x8(%rdi), %rax
retq
...
<copies.Slot$3cint$3e.get>:
movq 0x8(%rdi), %rax
retq
```

The release build contains 3 functions with a type argument in their name, and the dev build contains 15. There is no copy of `pick` left. After the merge there were three, and the optimizer of LLVM, `opt`, put their code in the place of the calls. This is called inlining. The functions of `Slot` stay, because the tables contain their addresses.

`Slot<*Person>.get` and `Slot<int>.get` have the same two machine instructions, but they are still two functions. `merge_copies` works on the IR of antic, where a pointer and an `i64` are different types. The linker does a second merge, on the machine code. antic runs the linker lld with the option `--icf=safe`, or `/OPT:SAFEICF` for Windows. It merges functions with the same machine code if no code compares their addresses. If you link with `--linker platform`, this second merge does not happen.

In the source of the compiler: `llvm_emit_linkage` of `src/antic/llvm_emit_call.c` writes `weak_odr`. `merge_copies` and `same_function` of `src/antic/whole.c` merge the copies. `src/antic/linker.c` passes `--icf=safe` and `/OPT:SAFEICF`. The test `tests/dump/copies_merge.anti` checks the merge. It compares the IR with the files `copies_merge.opt` and `copies_merge.dev.opt`.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Copies of a generic function | one for each different set of types, in every object file that uses it | one for each set in the program, minus the merged ones |
| Functions for each copy of a class | its own functions, `destroy` and `init`, and `drop` if a field has no default value | the same, minus what is merged or never used |
| Read-only data for each copy of a class | one table, one descriptor, and 48 bytes for each type argument | the same |
| Copies in this program | 15 functions | 3 functions |
| Copies for two pointer types | two | one |
| Extra time of a merged copy when the program runs | none | none, because the calls are direct |
| Work for the compiler | it checks and compiles every copy | the same, and it compares all pairs of copies |

If you use a generic with many value types that are stored differently, the program gets one function for each type. If you use it with many pointer types, a release build contains one function for all of them.

### What to watch out for

If you know Java:

- Each new type argument adds code. A collection that you use with 20 struct types gives 20 sets of functions. In Java there is one.
- `Slot<*Person>` and `Slot<*Order>` are still two different types for the compiler. This is true even though a release build uses the same code for both.

If you know C:

- The symbol of a copy contains escapes for the brackets, as in `copies.pick$3cint$3e`. `anti symbols resolve` and a stack trace show it as `copies.pick<int>`.

If you know C++:

- A dev build compiles a copy in each module that uses it, as C++ does for each source file. A release build compiles each copy once.
- There is no `extern template`, and you cannot ask for a copy explicitly.
- The merge compares the IR of antic. If two copies differ only in types of the same size, such as `i64` and a pointer, antic does not merge them. The linker may do that later.

## Generics with other features

### In short

You can combine generics with the other features of the language. A generic function can have a function as a parameter, and it can fail. A generic class can have a `construct`, operators and an `iter`, like every other class.

In this example, `first_where` finds the first value that passes a test. The caller decides what the test is.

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

The compiler sees from `orders[0..2]` that `T` is `Order`. The parameter `o` of the small function is therefore an `Order` too, and you do not have to write its type. For the limit 5000 no order passes the test, so `first_where` fails and `catch` prints the message.

A function inside a class cannot have its own type parameters. Write a function of the module instead, and make the object its first parameter.

Cost: the same as without a type parameter. `test` is called through its address. If `first_where` fails, it reserves memory for the error.

### Compared with Java, C and C++

Java and C++ accept a generic method inside a generic class. In C++ such a member template cannot be virtual. Java removes the type parameters of a method, as it does for a class.

### All the rules

These rules apply when you combine generics with other features.

- A function of a generic class can use the type parameters of the class, as in `pub fn top(self, fallback: T, f: fn(T) -> f64) -> f64`. It cannot have type parameters of its own. A function of the module can have them. `sort_by` of `anti.collection` is an example.
- A `worker fn`, which [chapter 13]({{% relref "13-threads" %}}) describes, cannot have type parameters. A generic function can have a worker as a parameter. `thread.parallel` does this.
- A generic function can be marked `may fail`.
- A generic type can declare operators and the other `operator fn` functions. If a list declares `operator fn iter`, then `for x in list` works for a list of any type.
- A function type cannot be a type argument. If you need a list of functions, put the function in a struct: `List<Step>` with `struct Step { run: fn(int) -> int }`.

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

`Stack<T>` stores its values in a chain of `Node<T>`. `s.top(0, half)` calls `half` for the last value 9 and returns 4.5. The second stack is empty, so its `top` uses the fallback value -2 and returns -1. `Tally<int>(0)` calls a `construct`. `checked` can fail, so each call has a `catch`.

The compiler gives an error for each of the following programs.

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

### How the compiler implements it

All of these are copies, as in the earlier sections. The name of each copy contains its type arguments.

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

- `Stack<int>` uses `Node<int>`, where `value` is an `i64`. A `Stack<str>` would use a `Node<str>`, where `value` is a `str`.
- `top` belongs to a copy of the class, so its name is `Stack<int>.top`. The call in the last line is direct.
- `checked<int>` and `checked<f64>` work like every function that can fail. The function returns the address of the error, or null if there is none. It stores the result at an address that the caller passes as the parameter `%2`.

In the source of the compiler: `sema_compile_copies` of `src/antic/sema_copies.c` makes the copies. `src/antic/antl_tree.c` writes the tree of a generic to the library file.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| A function of a generic class | one for each copy of the class | the same, minus the merged copies |
| A generic function that may fail | the address for the result and the returned error, as in [chapter 6]({{% relref "06-errors" %}}) | the same |
| Entries in the tables | one for each function with `self`, in each copy of the class, also for private functions | the same, for the copies that the program uses |

You can choose between two kinds of functions for a class.

- A generic function of the module, with the object as its first parameter. It is called directly and has no entry in a table. There is one copy for each set of types. Use it for a helper function if each caller chooses the type of the result. A derived class cannot replace it.
- A `pub` function of the class, with fixed types. It exists once and has an entry in the table. A derived class can replace it, so a call may have to look up the function in the table.

### What to watch out for

If you know Java:

- A function of a class cannot have its own type parameters, as `<U> U map(...)` has in Java. Write a generic function of the module that has the object as its first parameter. A derived class cannot replace that function.

If you know C++:

- There are no member templates. Write a generic function of the module that has the object as its first parameter.

## Generics in libraries

### In short

A program that imports a library can use each `pub` generic of the library with its own types. The library does not have to know these types. `List`, `Map` and `math.clamp` of the standard library are examples.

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

The library with `List` was compiled long before you wrote `Slider`. The library file contains `List` in a form that the compiler has already checked. When you build this program, the compiler makes `List<Slider>` from it.

To offer your own generic to other modules, write `pub` in front of it. The compiler checks its code when you build the library. You therefore see a mistake such as a wrong operator yourself, and not the people who use your library.

Cost: the copies are part of the program that uses them, and compiling them takes some of its build time. While the program runs, a generic of a library costs the same as one that you write yourself.

### Compared with Java, C and C++

In C++ a template is delivered as source code in a header. Each source file that includes it compiles its own copies. In Java a generic is delivered in a `.class` file, compiled once without the type parameters. In C you deliver a macro in a header, or a library function that uses `void *`.

### All the rules

`antic -c` writes the library file of a module, `<module>.antl`. [Chapter 18]({{% relref "18-the-tool" %}}) describes it. For each `pub` generic of the module, the file contains the checked syntax tree. This is the form in which the compiler stores your code. The type parameters in it are still open. The file contains functions, structs, classes and interfaces in this form, and also the private generics that they use. It does not contain source text.

- A module that imports the library makes its copies from this tree, with its own types. The name of a copy starts with the module that declares the generic, as in `com.example.shelf.largest<int>`. If two modules make the same copy, the result is one type and one symbol.
- A copy can use everything that the generic uses, including private functions and constants of the library. In the example below, `counted` calls the private function `clamp`.
- The library file contains each constant of a generic class that another module may use. The type and the value of the constant may depend on the type parameters. Each copy then calculates its own value: `shelf.Slot<u8>.BYTES` is 1 and `shelf.Slot<i32>.BYTES` is 4.
- A library can itself use generics of other modules. Its file then records which ones it copied. For each it stores a digest, a short number calculated from the tree of the generic. Suppose such a generic has changed since then. Two versions of it could then end up in one program. The compiler gives an error instead, and the message names the module that you must compile again.

This is a library, in the file `com/example/shelf.anti`:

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

This program, `client.anti`, uses the library. It is in the directory that contains `com`.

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

The first command writes the library file to the directory `out/`. The second command builds the program. With `-I out` you tell the compiler where to find the library file.

```sh
antic -c -I . -o out/com/example/shelf.antl com/example/shelf.anti
antic -I out -o out/client client.anti out/com/example/shelf.antl
out/client
```

```text
largest 7 2.5, counted 3, get 7 9, constants 3 1 4
```

The program uses `Slot` for `u8` and for `i32`. The constant `COUNT` is 3 for every type. `BYTES` depends on the type, so it is 1 for `u8` and 4 for `i32`.

The program needs the library file, so you cannot compile it on its own. The tests `modules_generics_release`, `modules_generics_dev`, `modules_generic_constant_release` and `modules_generic_constant_dev` build the same kind of code, as a dev build and as a release build.

### How the compiler implements it

A library file contains two kinds of code. Ordinary functions are stored as IR, ready to be compiled. A generic is stored as its checked tree, because the IR depends on the type. `a < b`, for example, is a signed comparison for an `int`, a floating point comparison for an `f64`, and a function call for a struct.

The module that uses the generic makes its copy from the tree, as if the generic was written in the module itself. The copy gets the name of the module that declares the generic.

These lines are from the output of `antic --dump-ir` for a release build of `client.anti`. Three dots mean that lines were left out.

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

- The two copies of `Slot` belong to the program, but their names start with the name of the library. The field `value` is an `i8` in one and an `i32` in the other.
- `clamp` is an ordinary function, so its IR comes from the library file. A release build compiles the whole program at once, including the functions of the library.
- `size_of i8` is the value of `shelf.Slot<u8>.BYTES`. It is the constant `size_of(T)` with `u8` in the place of `T`. A later step of the compiler replaces it by 1, and `Slot<i32>.BYTES` by 4. `COUNT` is the number 3.
- `counted<f64>` is a copy that the program made. It calls the private function `clamp` of the library directly.

A dev build compiles each module to its own object file. The object file of the library contains `com.example.shelf.clamp`, but no copies. The object file of the program contains the copies. It marks each as a weak symbol, for example `.weak com.example.shelf.largest$3cint$3e`, and it calls `clamp` by its symbol. If more than one module made the same copy, the linker keeps one.

In the source of the compiler: `src/antic/antl_tree.c` writes and reads the tree of a generic. `antl_carried_value` of `src/antic/antl_write.c` chooses which constants of a generic class are stored. `sema_compile_copies` of `src/antic/sema_copies.c` makes the copies of a module. `sema_strip_generics` of `src/antic/sema_generic.c` removes the generics before the IR is made, so the IR contains only copies.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Size of a library file | the IR of the module and the trees of its generics: `shelf.antl` is 2,672 bytes | the same |
| Code of a copy | each module that uses it compiles one, and the linker keeps one of them | one copy in the program |
| Code of the ordinary functions of the library | once, in the object file of the library | once, in the program |
| A constant of a generic class | a number in the code | a number in the code |
| A call from a copy to a function of the library | a direct call | a direct call, or it is replaced by the code of the function |
| Work for the compiler | each module checks and compiles the copies that it uses | the same, once for the program |
| Extra time when the program runs | none, apart from the code itself | none |

A library can offer code for many types in three ways.

- A generic adds a copy to each program that uses it and costs nothing extra while the program runs. Use it for containers and algorithms whose speed depends on the type.
- A function with a pointer to an interface is compiled once, in the library. All programs use the same code, and each call to the interface goes through a table. Use it when the work inside the function takes much more time than the call.
- A library for C must export functions for specific types that you choose, because C cannot use a generic.

### What to watch out for

If you know Java:

- A library file contains no compiled code for a generic. Each program that uses the generic compiles its own copies, which adds to its build time.

If you know C:

- You can deliver a library with generics without a header and without source code. The library file contains the checked tree and no source text.

If you know C++:

- The compiler reports an error in the code of a library generic when the library is built. The users of the library only see errors about their own calls, for example when a type does not fit a constraint.
