---
title: "Functions"
description: "Declaration, parameters, defaults, never, the calling convention, inlining, closures and function values."
summary: "Declaration and parameters, default values, `never`, the calling convention, inlining, anonymous functions and closures with their captures, and function values with their layout, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 50
tags: [compilers, programming-languages]
keywords: [functions, parameters, calling convention, inlining, closures, function values, noreturn]
---

A function gives a name to a piece of work, so you write it once and use it in many places. This chapter describes how to declare and call functions, how to hand one function to another, and what a call costs.

Each section opens with "In short": what the feature is for, a small program and its cost. If you are learning the language, read the parts of these four sections first: [Declaration and parameters](#declaration-and-parameters), [Defaults](#defaults), [Anonymous functions and closures](#anonymous-functions-and-closures) and [Function values](#function-values). The other three can wait until you need them. The parts after "In short" hold every rule, what the compiler makes of the feature and its exact cost. Come back to them when a program needs them.

| You want to | Section |
|---|---|
| write a function and give it values | [Declaration and parameters](#declaration-and-parameters) |
| leave out an argument that is mostly the same | [Defaults](#defaults) |
| write a function that ends the program | [never](#never) |
| know how a value travels into a function, or call C | [The calling convention](#the-calling-convention) |
| know what a small function costs | [Inlining](#inlining) |
| write a function at the place that uses it | [Anonymous functions and closures](#anonymous-functions-and-closures) |
| keep a function in a variable or a table | [Function values](#function-values) |

Three rules hold in the whole chapter. Two functions of a module cannot have the same name, also when their parameters differ. An argument is a copy, and a function changes a value of its caller through a pointer. A call allocates nothing, and no function value owns heap memory.

A function of Anti is a C function. A debugger, a profiler and a C program therefore read it as they read C. [The calling convention](#the-calling-convention) says what that means.

## Declaration and parameters

### In short

`fn` declares a function. You write the type of each parameter and, after `->`, the type of the result. A function without `->` gives no result. A function receives a copy of each argument. To let it change something of the caller, pass a pointer with `&`.

```anti
//! name: account
import anti.io;

struct Account
{
	owner: str,
	cents: int,
}

fn interest(cents: int, percent: int) -> int
{
	return cents * percent / 100;
}

fn deposit(account: *Account, cents: int)
{
	account.cents += cents;
}

fn show(account: Account)
{
	io.println(f"{account.owner} has {account.cents} cents");
}

fn main() -> int
{
	let mine = Account { owner: "ann", cents: 20000 };
	deposit(&mine, 5000);
	deposit(&mine, interest(mine.cents, 2));
	show(mine);
	return 0;
}
```

```text output
ann has 25500 cents
```

`deposit` takes a `*Account`, so it changes `mine` itself. The `&` at the call shows you that it may. `show` takes an `Account`, which is a copy, and a change there would not reach `mine`.

Pass a small struct by value. Pass a pointer when the function changes the value or when the struct is large. An object of a class always goes by pointer.

Cost: one call instruction, and usually one register for each number or pointer. A struct above 16 bytes is copied whole for most calls, where a pointer to it takes 8 bytes. `Account` has 24.

### What you know

A C function has one name and one signature, and its arguments are copied into its parameters. C++ adds overloading, references and default arguments. Java passes primitives by value and objects by reference, and overloads by the types of the parameters. In C a function is visible to the linker unless it is `static`. Java and C++ write the visibility on the member.

### The feature

`fn name(params) -> R { }` declares a function. A parameter is a name, a colon and a type. A function without a result has no `->` and leaves with `return;` or at its closing brace. A function with a result ends every path in `return v;`.

An argument is copied into its parameter. A parameter is a variable of the function, and the body may assign it. A struct, a tuple and an array are copied whole, so a change in the callee does not reach the caller. A function changes a value of its caller through a pointer, `*T`. A slice and a `str` are two words that are copied, and the elements they point to are shared.

A name has one function. Anti has no overloading by signature. The functions of a file may stand in any order and may call themselves. A named function stands at module level or in the body of a type, never inside another function. The form inside a body is the anonymous function of a later section.

A call gives every parameter without a default one argument, by position. An argument carries no name, so `area(w: 3, h: 4)` is refused. The result of a call may be dropped, unless the function may fail, which [chapter 6]({{% relref "06-errors" %}}) describes.

The word before `fn` sets who may call it.

| Marking | Visible to |
|---|---|
| none | the module |
| `pub` | every module |
| `export` | every module, and C: the function stands in the header under its plain name |

One word marks a parameter. `keep` says that the function may store its argument in something that outlives the call. A parameter without it is lent: the function reads it, writes through it and returns it, and stores it nowhere. The mark stands on a type that holds a pointer, on a type parameter and on `self`.

```anti
//! name: wave
import anti.collection.{List};
import anti.io;

class Enemy
{
	pub hp: int = 10,
}

class Wave
{
	own enemies: List<*Enemy>,

	pub fn add(self, keep e: *Enemy)
	{
		self.enemies.push(e);
	}

	pub fn weaken(self, e: *Enemy)
	{
		e.hp -= 1;
	}
}

fn main() -> int
{
	let w = Wave { };
	let e = alloc Enemy { };
	w.weaken(e);
	w.add(e);
	io.println(f"hp {e.hp}");
	return 0;
}
```

```text output
hp 9
```

`add` puts the enemy into the list, so its parameter carries the mark. `weaken` stores nothing. `add` without the mark is refused:

```anti refused
//! error: `e` is not marked `keep`, so `push` cannot store it
import anti.collection.{List};

class Enemy { pub hp: int = 10, }

class Wave
{
	own enemies: List<*Enemy>,

	pub fn add(self, e: *Enemy) { self.enemies.push(e); }
}
```

The signature therefore tells the caller whether a pointer stays behind. A reference to a local is refused at a `keep` parameter, by the check `escaping-local` of [chapter 11]({{% relref "11-ownership" %}}).

`main` is `fn main() -> int`, `fn main(args: []str) -> int` or `fn main(args: []str, env: []str) -> int`. Its result is the exit status of the program.

```anti
//! name: decl
import anti.io;

struct Point { x: int, y: int }

struct Box { low: Point, high: Point, tag: int }

pub fn area(w: int, h: int) -> int
{
	return w * h;
}

fn clamp(n: int, low: int, high: int) -> int
{
	if n < low {
		n = low;
	}
	if n > high {
		n = high;
	}
	return n;
}

fn moved(p: Point) -> Point
{
	p.x += 10;
	return p;
}

fn widen(b: *Box)
{
	b.high.x += 1;
}

fn width(b: Box) -> int
{
	return b.high.x - b.low.x;
}

fn first(items: []int) -> int
{
	return items[0];
}

fn consume(p: *Point) -> int
{
	let x = p.x;
	delete(p);
	return x;
}

export fn twice(n: int) -> int
{
	return clamp(n, 0, 100) * 2;
}

fn main() -> int
{
	let p = Point { x: 1, y: 2 };
	let q = moved(p);
	let b = Box { low: p, high: q, tag: 0 };
	widen(&b);
	let items = [7, 8, 9];
	let heap = alloc Point { x: 5, y: 6 };
	io.println(f"area {area(3, 4)}, clamp {clamp(120, 0, 100)}, p.x {p.x}, q.x {q.x}, width {width(b)}");
	let eaten = consume(heap);
	io.println(f"first {first(items[0..3])}, consume {eaten}, twice {twice(30)}");
	io.println(f"sizes: Point {size_of(Point)}, Box {size_of(Box)}, []int {size_of([]int)}");
	return 0;
}
```

```text output
area 12, clamp 100, p.x 1, q.x 11, width 11
first 7, consume 5, twice 60
sizes: Point 16, Box 40, []int 16
```

`moved` adds 10 to its copy, and `p.x` of the caller stays 1. `widen` takes a pointer and changes the `Box` of the caller. `alloc Point { x: 5, y: 6 }` puts a `Point` on the heap and gives a pointer to it, and `delete(p)` gives the memory back, as [chapter 12]({{% relref "12-memory" %}}) describes.

The checker refuses each of the following.

```anti refused
//! error: `add` is already declared
fn add(a: int, b: int) -> int { return a + b; }
fn add(a: f64, b: f64) -> f64 { return a + b; }
```

```anti refused
//! error: `add` takes 2 arguments, found 1
fn add(a: int, b: int) -> int { return a + b; }

fn caller() -> int
{
	return add(1);
}
```

```anti refused
//! error: expected `int`, found a float literal
fn add(a: int, b: int) -> int { return a + b; }

fn caller() -> int
{
	return add(1, 2.5);
}
```

```anti refused
//! error: `log` returns no value
fn log(n: int) { }

fn caller()
{
	let x = log(1);
}
```

```anti refused
//! error: `return` needs a value of type `int`
fn count() -> int
{
	return;
}
```

```anti refused
//! error: unknown type `void`
fn log(n: int) -> void { }
```

```anti refused
//! error: `keep` stands on a parameter that holds a pointer
fn read(keep n: int) -> int
{
	return n;
}
```

```anti refused
//! error: `main` must be fn main() -> int, fn main(args: []str) -> int or fn main(args: []str, env: []str) -> int
fn main(n: int) -> int
{
	return 0;
}
```

### How antic builds it

Each function is one function of the LLVM module. Its name is the module path, a dot and the name, and an `export fn` keeps its plain name. A dev build compiles each module into an object of its own and writes every function `hidden`. Such a function is visible to the other objects of the program and not outside it.

```llvm excerpt=decl target=linux-x86_64 mode=dev
define hidden noundef i64 @decl.area(i64 noundef %p0, i64 noundef %p1) #0 {
...
define hidden { i64, i64 } @decl.moved(i64 %p0.0, i64 %p0.1) #0 {
...
define hidden void @decl.widen(ptr noundef nonnull dereferenceable(40) %p0) #0 {
...
define hidden noundef i64 @decl.width(ptr byval([40 x i8]) align 8 %p0) #0 {
...
define hidden noundef i64 @decl.first(i64 %p0.0, i64 %p0.1) #0 {
...
define hidden noundef i64 @decl.consume(ptr noundef nonnull dereferenceable(16) %p0) #0 {
...
define internal noundef i64 @twice(i64 noundef %p0) #0 {
...
define hidden noundef i64 @decl.main() noinline #0 {
```

- `area` takes two `i64`. `noundef` says that an `int` is always a defined value.
- `moved` takes its `Point` of 16 bytes as two `i64` and returns two.
- `widen` takes a pointer. A `*Box` is never `none` and points at 40 bytes, which `nonnull dereferenceable(40)` tells the optimizer.
- `width` takes a `Box` by value. `byval([40 x i8])` is a copy of 40 bytes that the caller puts on the stack.
- `first` takes its slice as two words, the pointer and the length.
- `consume` takes a pointer and frees it. The parameter carries the same facts as a `*Box`, since the type does not say who frees the object.
- `twice` is the `export fn`, under its plain name. A program of Linux that links musl statically and no object of C makes the symbol `internal`, kept by `llvm.used`, so that it takes the place of no function of the C library.
- `main` is `noinline`, so that the runtime finds it as a function.

`#0` is one set of attributes for every function. It holds `nounwind`, since no Anti function throws, and `"frame-pointer"="non-leaf"`.

A release build compiles the whole program into one module, and every function that is not exported is `internal`.

```llvm excerpt=decl target=linux-x86_64 mode=release
define internal noundef range(i64 0, 201) i64 @twice(i64 noundef %p0) #1 {
...
define internal noundef i64 @decl.main() #2 {
```

Only two functions of the example are left. `opt` inlined `area`, `clamp`, `moved`, `widen`, `width`, `first` and `consume` into `main` and removed them, which `internal` allows. `twice` stays, since C may call it. `opt` also found that its result lies between 0 and 200, the `range` on its result.

On the two Windows targets a function has no `hidden` marking, since COFF has none. Its symbol holds no dot: `_A`, the length and the text of each segment of the module path, `_` and the name, so `decl.area` is `_A4decl_area`. `target_mangle` of `src/antic/target.c` writes it.

Where it lives: `parser_item.c` and `parser_decl.c` of `src/antic/` parse a function, and `sema_check_main` and the `return` rules of `src/antic/sema_stmt.c` check it. `lower_function` of `src/antic/lower_function.c` writes its IR. `llvm_emit_linkage` and `param_facts` of `src/antic/llvm_emit_call.c` write the line of the module.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A call | one call instruction, and one store of each parameter into the frame of the callee | one call, or none when `opt` inlines |
| A scalar argument | one register | one register |
| A struct of up to 16 bytes | two registers on System V and AAPCS64 | the same |
| A larger struct by value | one copy of its bytes by the caller | the same, unless inlined |
| A pointer, `*T` | one register | one register |
| A slice or a `str` | two registers on System V and AAPCS64 | the same |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks inserted | none | none |

The sizes that decide the row are those the example prints: a `Point` is 16 bytes, a `Box` 40 and a slice 16. `width(b)` copies 40 bytes per call, and a `width` that takes `*Box` copies 8.

Code that nothing calls costs nothing in a release program, since the whole-program build removes it. A dev build keeps every function of every module it compiles.

How a parameter takes its argument decides the cost of a call:

| Parameter | Copies at the call | The caller after the call |
|---|---|---|
| `p: Point`, a value of up to 16 bytes | two registers, or a copy and a pointer on windows-x86_64 | keeps its value, unchanged |
| `b: Box`, a value above 16 bytes | the whole value, 40 bytes for a `Box` | keeps its value, unchanged |
| `b: *Box` | one pointer | sees every change of the callee |

A small struct is cheapest by value, and the callee cannot change the caller's copy. A struct above 16 bytes that the callee only reads is cheaper behind a pointer, 8 bytes in place of its size.

### Pitfalls

For a Java programmer:

- A struct passed as a parameter is copied, not shared, and a class value is refused there. A function that reads or changes an object takes a pointer.
- Two functions cannot share a name. `add_int` and `add_float` are two names.
- A missing `pub` makes a function private to its file, not to its package.

For a C programmer:

- A parameter list of `()` means no parameters. `void` is no type.
- A function without `->` returns nothing, and its call cannot stand in an expression.
- A function is used before its declaration without a prototype.
- A struct of 40 bytes passed by value is copied, as in C. The pointer is written at the call, `&b`.

For a C++ programmer:

- Anti has no reference parameters. `*T` is the form, and it cannot be `none`.
- No overloading and no templates by overload. A generic function of [chapter 10]({{% relref "10-generics" %}}) takes the place of an overload set.
- No parameter takes ownership in its type, as a `std::unique_ptr<T>` does. A function that frees what it receives says so in its text.

## Defaults

### In short

A parameter may have a default, which the call uses when you leave the argument out. Give one to a parameter that nearly every call would fill with the same value.

```anti
//! name: receipt
import anti.io;
import anti.text;

fn rule(width: int = 16, mark: str = "-")
{
	let line = text.Builder { };
	for 0..width {
		line.add(mark);
	}
	io.println(line.text());
}

fn main() -> int
{
	rule(16, "=");
	io.println("bread       2.40");
	io.println("milk        1.15");
	rule();
	io.println("total       3.55");
	rule(4);
	return 0;
}
```

```text output
================
bread       2.40
milk        1.15
----------------
total       3.55
----
```

`for 0..width` counts without a name, since the body needs no counter. `rule()` uses both defaults, and `rule(4)` the last one. Arguments go by position, so you cannot give `mark` and leave out `width`. Put the parameter that changes most often first.

A default is a constant. A value that has to be worked out goes into the function itself.

Cost: none beyond the argument. The compiler writes the default into the call, as if you had typed it.

### What you know

C++ gives a parameter a default argument, which is an expression evaluated at each call. Java has no defaults and writes one overload per shorter list. C has none.

### The feature

`name: T = value` gives a parameter a default. A call may leave out the arguments of the last parameters that have one. The default is a constant expression: a literal, a `const`, an enum value, `none`, or an operation on those. It cannot name another parameter and cannot call a function. A parameter of type `Format`, which takes an `f"..."`, has no default. One of a function type may have the default `none` alone, as `f: ?fn(int) = none`. Every parameter after one with a default has a default too.

A default travels with the function. A call from another module fills it as a call inside the module does.

A default belongs to the function and not to its type. A call through a function value gives every argument, and a function with defaults fits the function type of its full parameter list alone. An `extern fn` takes no default, since it declares what C declares.

```anti
//! name: dflt
import anti.io;

const BASE: int = 10;

fn scaled(n: int, by: int = 2, plus: int = BASE * 2) -> int
{
	return n * by + plus;
}

export fn caller(n: int) -> int
{
	return scaled(n) +% scaled(n, 3) +% scaled(n, 3, 4);
}

fn main() -> int
{
	io.println(f"scaled {scaled(4)} {scaled(4, 3)} {scaled(4, 3, 1)}");
	return 0;
}
```

```text output
scaled 28 32 13
```

The checker refuses each of the following.

```anti refused
//! error: `b` has no default and follows `a`, which has one
fn sum(a: int = 2, b: int) -> int
{
	return a + b;
}
```

```anti refused
//! error: unknown name `a`
fn sum(a: int, b: int = a) -> int
{
	return a + b;
}
```

```anti refused
//! error: a call is not a constant expression
fn start() -> int { return 1; }

fn next(a: int = start()) -> int
{
	return a + 1;
}
```

```anti refused
//! error: `next` takes at most 1 argument, found 2
fn next(a: int = 1) -> int { return a + 1; }

fn caller() -> int
{
	return next(1, 2);
}
```

```anti refused
//! error: the call takes 2 arguments, found 1
fn scaled(n: int, by: int = 2) -> int
{
	return n * by;
}

fn caller() -> int
{
	let f = scaled;
	return f(3);
}
```

```anti refused
//! error: an `extern fn` declares what C declares, and C has no default values
import anti.c;

extern fn put_n(s: ?*byte, n: c.int = 1) -> c.int;
```

### How antic builds it

A default is not part of the function. The checker writes the missing arguments into each call, and lowering sees a call with every argument.

```ir excerpt=dflt target=linux-x86_64 mode=dev
export fn dflt.caller(%0: i64) -> i64 {
b0:
    %1 = call i64 @dflt.scaled(%0, 2, 20)
    %2 = call i64 @dflt.scaled(%0, 3, 20)
    %3 = add i64 %1, %2
    %4 = call i64 @dflt.scaled(%0, 3, 4)
```

The first call passes 2 for `by` and 20 for `plus`, which is `BASE * 2` already computed. The callee `scaled` has three parameters and no code for a missing one.

Where it lives: `check_defaults` of `src/antic/sema_declare.c` checks a default, with `sema_eval_const` of `src/antic/sema_const.c` for the constant. `default_argument` of `src/antic/sema_call.c` fills a call.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A default that is a number | one constant argument at the call | the same, or nothing after inlining |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks inserted | none | none |

### Pitfalls

For a Java programmer:

- A default takes the place of the overloads `f(a)` and `f(a, b)`. The function exists once.

For a C programmer:

- A call may be shorter than the parameter list of the declaration. The compiler writes the rest.

For a C++ programmer:

- A default is a constant, fixed at compile time. It is not an expression that runs at each call, so it cannot call a function or read a variable.
- A default cannot name an earlier parameter.
- A changed default reaches a caller in another module when that module is compiled again.

## never

### In short

`-> never` marks a function that does not come back to its caller. It ends the program or loops for ever. The compiler then knows that nothing follows the call, so the path needs no `return`.

```anti
//! name: port
import anti.io;
import anti.text;

fn stop(why: str) -> never
{
	io.eprintln(why);
	io.exit(2);
}

fn port_of(setting: str) -> int
{
	let port = text.parse_int(setting) catch {
		stop("the port is not a number");
	};
	if port > 0 && port < 65536 {
		return port;
	}
	stop("the port is out of range");
}

fn main() -> int
{
	let port = port_of("8080");
	io.println(f"listening on {port}");
	return 0;
}
```

```text output
listening on 8080
```

`catch` stands here without a name, since the handler does not read the error. `port_of` ends in the call of `stop` and compiles without a `return` there. With the setting `80x` the program prints `the port is not a number` and ends with status 2.

Use `never` for a mistake that the program cannot go on with, such as a wrong setting at the start. A function that a caller could recover from says `may fail`, as [chapter 6]({{% relref "06-errors" %}}) describes. `io.exit` runs no `defer`.

Cost: one call. The compiler writes no code after it.

### What you know

C marks a function that does not return with `_Noreturn` or `[[noreturn]]`, and C++ with `[[noreturn]]`. Both are hints: a function that returns anyway has undefined behaviour. Java has no such marking, and a method that always throws still needs a `return` or a `throw` after its call for the compiler.

### The feature

`-> never` is the result of a function that does not return. It ends the program or loops on every path. The checker enforces it: the body holds no `return`, and its end is not reachable.

A call of such a function ends the path it stands on, as a `return` does. The checker of missing returns counts it, so a function may end in the call. A function type may return `never` as well, `fn(int) -> never`, and a call through a value of it ends the path in the same way.

`never` is a result alone. No variable, parameter or field has the type, and a function that returns `never` cannot be marked `may fail`.

`Error.fatal` is such a function. `e.fatal()` prints the error and ends the program with the code of the error, or with 1 when the code is 0. `catch fatal` calls it.

```anti
//! name: nev
import anti.c;
import anti.io;

extern fn exit(status: c.int) -> never;

fn stop(why: str) -> never
{
	io.eprintln(why);
	exit(3);
}

export fn half(n: int) -> int
{
	if (n & 1) == 0 {
		return n >> 1;
	}
	stop("odd");
}

fn main() -> int
{
	io.println(f"half {half(8)}");
	return 0;
}
```

```text output
half 4
```

`half` ends in the call of `stop` and needs no `return` after it.

The checker refuses each of the following.

```anti refused
//! error: `stop` returns `never` and can reach its end
fn stop(n: int) -> never
{
}
```

```anti refused
//! error: `stop` returns `never` and holds no `return`
fn stop() -> never
{
	return;
}
```

```anti refused
//! error: `never` is the result of a function that does not return, and no value has it
import anti.c;

extern fn exit(status: c.int) -> never;

fn caller() -> int
{
	let x: never = exit(1);
	return 1;
}
```

### How antic builds it

Lowering ends the block after the call with the instruction `unreachable`. No jump and no return follows.

```ir excerpt=nev target=linux-x86_64 mode=dev
fn nev.stop(%0: agg str) -> never {
b0:
...
    call void @anti.io.eprintln(%3)
    call void @exit(3)
    unreachable
```

```ir excerpt=nev target=linux-x86_64 mode=dev
    call void @nev.stop(%7)
    unreachable
```

The first excerpt is `stop`, which ends in the call of `exit`. The second is the end of `half`. The block has no `ret`, and the function has no code after the call.

```llvm excerpt=nev target=linux-x86_64 mode=dev
define hidden void @nev.stop(i64 %p0.0, i64 %p0.1) noreturn cold #0 {
...
declare void @exit(i32 noundef) noreturn cold #1
```

The LLVM module marks the function and the declaration `noreturn cold`. `noreturn` lets `opt` drop everything after the call. `cold` tells it that the path is rare. The block is moved out of the hot code, and the branch that leads to it is predicted not taken.

The runtime functions behind the checks, `anti_rt_check_failed` and `anti_rt_assert_failed`, carry the same two attributes.

Where it lives: the `never` rules of `check_stmt` and of the function check in `src/antic/sema_stmt.c`. `lower_calls_never` of `src/antic/lower_stmt.c` ends the block with `IR_UNREACHABLE`. `llvm_emit_definition` of `src/antic/llvm_emit_function.c` and `declaration` of `src/antic/llvm_emit.c` write `noreturn cold` for a function whose `never_returns` is set.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A call of a `never` function | one call, and no instruction after it | the same |
| The code after the call | none is written | none |
| The path to the call | one branch | one branch, laid out as the unlikely side |
| Heap allocations | 0 | 0 |
| Checks inserted | none | none |

The marking makes the caller smaller, since the code that would join the two paths is not written.

The forms that leave a function on a path that cannot go on:

- A `never` function, such as `io.exit` or one of the program, ends the program. No caller can handle it, and no `defer` of the frames above it runs.
- `e.fatal()` and `catch fatal` print an error before they end the program, by the `never` function `Error.fatal`.
- A `may fail` function hands the error to its caller, which decides. It costs a test of the error after each call, which [chapter 6]({{% relref "06-errors" %}}) counts, and it is the form wherever a caller may recover.

### Pitfalls

For a Java programmer:

- No `return` or `throw` is needed after a call of a `never` function. The checker knows that the path ends.
- `e.fatal()` ends the program without running the `defer` statements of the frames above it.

For a C programmer:

- `never` is checked. A function marked so that could return does not compile.
- `exit` declared as `extern fn exit(status: c.int) -> never;` gives the checker the same fact for a C function. There the marking is a promise the declaration makes.

For a C++ programmer:

- `never` is a result, not an attribute, so it is part of the type of a function value.
- No value has the type. It does not convert to any other type, as the type of a `throw` expression does.

## The calling convention

### In short

A calling convention says where the arguments and the result of a call are. That is in registers, the places inside the processor, or on the stack in memory. Anti uses the one of C on every machine. So a C library is one call away, and C code can call your functions.

You need this section to call C, or to choose the shape of the parameters of a function that runs often.

```anti
//! name: minutes
import anti.c;
import anti.io;

struct Division
{
	quot: c.int,
	rem: c.int,
}

extern fn div(n: c.int, by: c.int) -> Division;

fn main() -> int
{
	let film = div(134, 60);
	io.println(f"{film.quot} h {film.rem} min");
	io.println(f"a Division has {size_of(Division)} bytes");
	return 0;
}
```

```text output
2 h 14 min
a Division has 8 bytes
```

`div` is a function of the C library that returns a struct. `Division` has the fields of that struct in the same order, so nothing is converted. `extern fn` declares a function that C defines.

Cost: a number or a pointer takes one register while there are registers left. A struct of up to 16 bytes travels in registers too, on every target but windows-x86_64. Most larger ones are copied at each call, so a function that runs often takes a pointer to them.

### What you know

Each platform has one C calling convention: System V on x86-64 Linux and macOS, AAPCS64 on arm64, and the Microsoft convention on x86-64 Windows. It fixes the registers of the arguments and of the result, and how a struct travels. C follows it. C++ follows it for `extern "C"` and adds rules of its own for `this`, references and exceptions. Java hides it behind the JVM and reaches it through JNI.

### The feature

Every Anti function uses the C convention of its target, exported or not, and no marking selects another.

| Value | How it travels |
|---|---|
| An integer, a `bool`, a `char`, a float, a pointer | one register |
| A struct, a tuple, a `?T` | as the C struct of the same layout |
| A slice, a `str` | as a struct of a pointer and a length |
| `self` | a pointer, as the first argument |
| An object of a class | never by value. A function takes and gives a pointer to it |
| A parameter of function type | two pointers: the code and a context |
| A result of function type | one pointer to the code |
| The result of a function that may fail | the error in the result register, and the value through a pointer that is the last argument |

The three conventions differ in how a struct travels.

| Struct | System V, x86-64 | AAPCS64, arm64 | Microsoft, x86-64 |
|---|---|---|---|
| Up to 16 bytes | up to two registers, integer or vector by its fields | up to two integer registers | one register when its size is 1, 2, 4 or 8 bytes, otherwise a pointer to a copy |
| Up to four fields, all of one float type, 32 bytes at most | as its size says | one vector register per field | as its size says |
| Larger | a copy on the stack | a pointer to a copy | a pointer to a copy |
| As a result, larger than the registers | through a pointer the caller passes | the same | the same |

```anti
//! name: conv
import anti.io;

export struct Point { x: int, y: int }

struct Vec2 { x: f64, y: f64 }

struct Box { low: Point, high: Point, tag: int }

class Counter
{
	pub n: int = 0,

	pub fn add(self, k: int) -> int
	{
		self.n += k;
		return self.n;
	}
}

export fn flip(p: Point) -> Point
{
	return Point { x: p.y, y: p.x };
}

fn dot(a: Vec2, b: Vec2) -> f64
{
	return a.x * b.x + a.y * b.y;
}

fn grow(b: Box, by: int) -> Box
{
	b.high.x += by;
	return b;
}

fn count(items: []int, name: str) -> int
{
	return items.len + name.len;
}

fn half(n: int) -> int may fail
{
	if (n & 1) != 0 {
		fail "odd";
	}
	return n >> 1;
}

fn apply(n: int, f: fn(int) -> int) -> int
{
	return f(n);
}

fn double(n: int) -> int
{
	return n * 2;
}

fn main() -> int
{
	let p = flip(Point { x: 1, y: 2 });
	let d = dot(Vec2 { x: 1.0, y: 2.0 }, Vec2 { x: 3.0, y: 4.0 });
	let b = grow(Box { low: p, high: p, tag: 7 }, 5);
	let items = [1, 2, 3];
	let c = Counter { };
	let h = half(8) catch { yield -1; };
	let n = count(items[0..3], "ab");
	io.println(f"flip {p.x} {p.y}, dot {d}, grow {b.high.x}, count {n}, add {c.add(4)}, half {h}, apply {apply(21, double)}");
	io.println(f"sizes: Point {size_of(Point)}, Vec2 {size_of(Vec2)}, Box {size_of(Box)}, Counter {size_of(Counter)}, str {size_of(str)}");
	return 0;
}
```

```text output
flip 2 1, dot 11, grow 7, count 5, add 4, half 4, apply 42
sizes: Point 16, Vec2 16, Box 40, Counter 16, str 16
```

`half` may fail, and its handler `catch { yield -1; }` gives -1 in place of the result when it does. [Chapter 6]({{% relref "06-errors" %}}) describes handlers, and [chapter 9]({{% relref "09-classes" %}}) the class `Counter` with its `self`.

### How antic builds it

antic classifies every parameter and every result itself and writes the outcome into the signature of the LLVM function. The signature therefore shows the convention.

```llvm excerpt=conv target=linux-x86_64 mode=dev
define hidden noundef i64 @conv.Counter.add(ptr noundef nonnull dereferenceable(16) %p0, i64 noundef %p1) #0 {
...
define internal { i64, i64 } @flip(i64 %p0.0, i64 %p0.1) #0 {
...
define hidden noundef double @conv.dot(double %p0.0, double %p0.1, double %p1.0, double %p1.1) #0 {
...
define hidden void @conv.grow(ptr sret([40 x i8]) align 8 %sret, ptr byval([40 x i8]) align 8 %p0, i64 noundef %p1) #0 {
...
define hidden noundef i64 @conv.count(i64 %p0.0, i64 %p0.1, i64 %p1.0, i64 %p1.1) #0 {
...
define hidden noundef ptr @conv.half(i64 noundef %p0, ptr noundef nonnull dereferenceable(8) %p1) #0 {
...
define hidden noundef i64 @conv.apply(i64 noundef %p0, ptr noundef %p1, ptr noundef %p2) #0 {
```

This is System V.

- `add` takes `self` as `%p0`, a pointer to the 16 bytes of a `Counter`, and `k` as `%p1`.
- `flip` takes a `Point` as two `i64`, in `rdi` and `rsi`, and returns one in `rax` and `rdx`.
- `dot` takes each `Vec2` as two `double`, in `xmm0` to `xmm3`.
- `grow` returns a `Box` of 40 bytes through `%sret`, a pointer in `rdi`. Its `Box` parameter is a copy on the stack, and `by` is in `rsi`.
- `count` takes the slice and the `str` as two `i64` each, four registers.
- `half` returns a pointer, the error or null. Its result goes through `%p1`, a pointer to 8 bytes.
- `apply` takes its function as `%p1`, the code, and `%p2`, the context.

```asm excerpt=conv target=linux-x86_64 mode=release
<flip>:
movq %rsi, %rax
movq %rdi, %rdx
retq
```

`flip` is two register moves. `p.x` arrives in `rdi` and leaves in `rdx`, the second word of the result.

```llvm excerpt=conv target=linux-arm64 mode=dev
define internal [2 x i64] @flip([2 x i64] %p0.0) #0 {
...
define hidden noundef double @conv.dot([2 x double] %p0.0, [2 x double] %p1.0) #0 {
...
define hidden void @conv.grow(ptr sret([40 x i8]) align 8 %sret, ptr %p0, i64 noundef %p1) #0 {
...
define hidden noundef i64 @conv.count([2 x i64] %p0.0, [2 x i64] %p1.0) #0 {
```

On arm64 a `Point` is one array of two `i64`, in `x0` and `x1`. A `Vec2` is an array of two `double`, in `d0` and `d1`, because both fields are one float type. The large `Box` is a plain pointer, `%p0`, to a copy that the caller made.

```llvm excerpt=conv target=windows-x86_64 mode=dev
define dso_local void @flip(ptr sret([16 x i8]) align 8 %sret, ptr %p0) #0
...
define noundef double @_A4conv_dot(ptr %p0, ptr %p1) #0
...
define noundef i64 @_A4conv_count(ptr %p0, ptr %p1) #0
```

On windows-x86_64 a struct of 16 bytes fits no register. `flip` takes a pointer to a copy of its `Point` and returns through `%sret`. `dot` and `count` take two pointers each. A function that takes many small structs therefore costs more memory traffic on this target than on the other five.

Where it lives: `src/antic/abi.c` holds the three classifications, `sysv`, `aapcs64` and `windows_x64`, and `abi_classify` chooses by the target. `src/antic/layout.c` gives the sizes they read. `param_facts` and the signature code of `src/antic/llvm_emit_call.c` write what they decide.

### What it costs

| Cost | linux-x86_64, macos-x86_64 | the three arm64 targets | windows-x86_64 |
|---|---|---|---|
| A scalar argument | one of 6 integer or 8 vector registers, then the stack | one of 8 integer or 8 vector registers, then the stack | one of 4 registers, then the stack |
| A `Point`, 16 bytes | 2 registers | 2 registers | a copy of 16 bytes and a pointer |
| A `Box`, 40 bytes | a copy of 40 bytes on the stack | a copy of 40 bytes and a pointer | a copy of 40 bytes and a pointer |
| A slice or a `str` | 2 registers | 2 registers | a copy of 16 bytes and a pointer |
| A result of 40 bytes | a hidden pointer, written by the callee | the same | the same |
| The result of a function that may fail | one more pointer argument, one store through it | the same | the same |
| A parameter of function type | 2 registers | 2 registers | 2 registers |

The convention is the same in dev and in release. A release build removes the cost of a call that `opt` inlines. It keeps the cost of a call through a pointer, of a call from C and of a call `opt` chose not to inline.

No call takes a lock, an atomic operation or heap memory, and no check is inserted for one.

The convention is fixed, and the choice is the shape of the values a hot function takes:

- Up to 16 bytes travel in registers on five targets. Two scalar parameters cost the same as one struct of both.
- A struct above 16 bytes is copied at every call. A `*T` parameter passes 8 bytes in its place. The arm64 targets pass one of three or four `f64` in vector registers, with no copy in memory.
- A result above 16 bytes is written through the hidden pointer into a slot of the caller, except the one of three or four `f64` on arm64, which comes back in vector registers. `let b = grow(...)` then copies the slot into `b`, a `memcopy` of the IR, which `opt` may remove in a release build. A pointer parameter that the callee fills makes no such copy.
- A function that may fail takes one pointer more and stores its value through it. [Chapter 6]({{% relref "06-errors" %}}) gives the rest of that cost.

### Pitfalls

For a Java programmer:

- A struct argument has a cost by its size. Past 16 bytes it is copied at every call, apart from three or four `f64` on arm64, and a pointer avoids the copy.
- `self` is an ordinary first argument, a pointer to the object. [Chapter 9]({{% relref "09-classes" %}}) describes when a call goes through the table of the class.

For a C programmer:

- An Anti function is called from C with the prototype the header gives. No wrapper stands between.
- A slice is a struct of two words. The C side receives a pointer and a length in the order the header writes.
- A function that may fail returns the error. Its value comes through the last pointer, which the C caller provides.

For a C++ programmer:

- No hidden `this` adjustment and no exception tables exist. A function is `nounwind`.
- A struct with a destructor in C++ travels by pointer. An Anti struct travels by its layout alone, since a struct owns nothing.
- A result above the register size is written through the hidden pointer into a slot of the caller. A copy into the variable follows, which `opt` may remove in a release build.

## Inlining

### In short

Inlining puts the body of a function in the place of a call, so the call itself disappears. You do not ask for it. A release build does it for small functions, and a dev build never does, so that a debugger can step into each one.

```anti
//! name: target
import anti.io;

struct Point { x: int, y: int }

fn square(n: int) -> int
{
	return n * n;
}

fn hits(p: Point, radius: int) -> bool
{
	return square(p.x) + square(p.y) <= square(radius);
}

fn main() -> int
{
	let shots = [
		Point { x: 3, y: 4 },
		Point { x: -6, y: 1 },
		Point { x: 0, y: -2 },
	];
	let count = 0;
	for shot in shots {
		if hits(shot, 5) {
			count += 1;
		}
	}
	io.println(f"{count} of {shots.len} shots hit");
	return 0;
}
```

```text output
2 of 3 shots hit
```

`square` and `hits` make the program readable. Split your code into functions like these where it helps the reader, and do not copy a body by hand to save a call.

Cost: a dev build pays each call. In a release build a small function costs the instructions of its body and no call. The body then stands in the program once for each place that uses it.

### What you know

`inline` in C and C++ is a hint and a linkage rule, and the optimizer decides. A C++ function in a header is inlined across files, and one in another translation unit only under link-time optimization. The JIT of Java inlines at run time by the counts it measures.

### The feature

Anti has no `inline` word and no attribute for it. The build mode decides.

A dev build inlines nothing. Every call in the source is a call in the object, so a debugger steps into each function and a stack trace names each frame.

A release build compiles the whole program as one LLVM module and runs `opt` over it. The pipeline is `lto-pre-link<O3>`, or `default<O3>` under `--lto none`, and the inline threshold is 225. `opt` weighs each call by the size of the callee and inlines below the threshold. A function that is `internal` and inlined into every caller is removed. The modules of the standard library are part of that module, so a small library function is inlined as one of the program is.

The link of a release program is a full LTO link by default. The linker lld applies the same threshold to the program and the bitcode of the runtime. A small function of the runtime is therefore inlined too. `--lto none` links objects and leaves every call into the runtime a call.

Three kinds of function are never inlined.

- `main`, which the runtime calls by name.
- `StackTrace.capture`, which records the calls that led to it, and a function that calls it with a `skip` other than 0. The `skip` leaves out that many frames, so each needs a frame of its own to count.
- A function reached only through a pointer or a table at a call that `opt` cannot resolve.

```anti
//! name: inl
import anti.io;

fn square(n: int) -> int
{
	return n *% n;
}

export fn hyp2(a: int, b: int) -> int
{
	return square(a) +% square(b);
}

fn main() -> int
{
	io.println(f"hyp2 {hyp2(3, 4)}");
	return 0;
}
```

```text output
hyp2 25
```

### How antic builds it

A dev build writes the two calls as they stand.

```llvm excerpt=inl target=linux-x86_64 mode=dev
define internal noundef i64 @hyp2(i64 noundef %p0, i64 noundef %p1) #0 {
...
  %v1 = call i64 (i64) @inl.square(i64 %v0)
...
  %v3 = call i64 (i64) @inl.square(i64 %v2)
```

```asm excerpt=inl target=linux-x86_64 mode=dev
<hyp2>:
pushq %rbp
movq %rsp, %rbp
subq $0x30, %rsp
movq %rdi, -0x28(%rbp)
movq %rsi, -0x10(%rbp)
callq 0x15 <hyp2+0x15>
movq %rax, -0x8(%rbp)
movq -0x10(%rbp), %rdi
callq 0x22 <hyp2+0x22>
movq %rax, -0x20(%rbp)
addq -0x8(%rbp), %rax
movq %rax, -0x18(%rbp)
addq $0x30, %rsp
popq %rbp
retq
```

`hyp2` builds a frame of 48 bytes, stores its two parameters there and calls `square` twice. The target of each `callq` is filled in by the linker. Each result goes through a slot of the frame before the `addq`.

```llvm excerpt=inl target=linux-x86_64 mode=release
define internal noundef i64 @hyp2(i64 noundef %p0, i64 noundef %p1) #0 {
b0:
  %v2.i = mul i64 %p0, %p0
  %v2.i1 = mul i64 %p1, %p1
  %v6 = add i64 %v2.i1, %v2.i
  ret i64 %v6
}
```

In the release module the body of `square` stands twice in `hyp2`, as the two `mul` lines. Their names end in `.i`, the mark of an inlined instruction. The module holds no function `inl.square`.

```asm excerpt=inl target=linux-x86_64 mode=release
<hyp2>:
imulq %rdi, %rdi
imulq %rsi, %rsi
leaq (%rsi,%rdi), %rax
retq
```

The function is four instructions and has no frame.

Under `-g` a release build records an inlined call in the debug information, so a debugger still names `square` in a frame marked `[inlined]`. The lldb session of [chapter 20]({{% relref "20-targets" %}}) shows such a frame.

Where it lives: `run_lto` and `run_opt` of `src/antic/llvm_run.c` hold the two pipelines, and `LLVM_INLINE_THRESHOLD` of `src/antic/llvm_run.h` the threshold. `src/antic/linker.c` passes the same threshold to the LTO link. `llvm_emit_frames_kept` of `src/antic/llvm_emit_facts.c` and `main_kept` of `src/antic/llvm_emit.c` mark the functions that stay.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A call of a small function | one call, one return, one frame | none: the body stands in the caller |
| A call of a large function | the same | one call |
| Code size | one copy of each function | one copy per call site of an inlined function, and no copy of a function inlined everywhere |
| A call into the runtime | one call | one call under `--lto none`, and inlined where lld chooses under the default full LTO |
| Compile time | no optimizer runs | `opt` and the LTO link run |

The threshold is a cost in the units of `opt`, not a count of source lines. No option of antic changes it.

No form of the language asks for inlining, so the choice is between the kinds of call:

- A direct call of a function of the program is inlined in a release build when the callee is small. A small helper costs nothing there, and the dev build keeps it visible to a debugger.
- A call through a function value or a table is inlined only when `opt` proves the target, as for `each` in the next section. A generic function of [chapter 10]({{% relref "10-generics" %}}) gets a copy per type, whose calls are direct.
- A call into the runtime can be inlined by an LTO link alone, and `--lto full` is the default. `--lto none` keeps every call.

### Pitfalls

For a Java programmer:

- Inlining is fixed when the program is built. No run-time profile changes it.
- A dev build inlines no call and keeps every local in memory, as the excerpt of `hyp2` shows.

For a C programmer:

- No header and no `static inline` is needed. A release build sees every function of the program and the library.
- A function pointer taken from a function keeps that function in the program, even when every direct call was inlined.

For a C++ programmer:

- No `inline`, `always_inline` or `noinline` exists in the language.
- Inlining across modules needs no LTO, since a release build compiles the modules together. LTO adds the runtime, which is C.
- A stack trace of a release build without `-g` lacks the frames of inlined functions.

## Anonymous functions and closures

### In short

An anonymous function is a function without a name, written at the place that uses it. You hand it to another function, which calls it. When it uses variables of the function around it, it is called a closure. It reads and changes those variables themselves, not copies.

```anti
//! name: nearest
import anti.collection.{List};
import anti.io;

fn distance(a: int, b: int) -> int
{
	if a > b {
		return a - b;
	}
	return b - a;
}

fn main() -> int
{
	let stops = List<int> { };
	stops.push(2);
	stops.push(19);
	stops.push(11);
	let home = 12;
	let asked = 0;
	collection.sort_by(stops.items(), fn(a, b) {
		asked += 1;
		return distance(a, home) < distance(b, home);
	});
	for stop in stops {
		io.println(f"stop at km {stop}, {distance(stop, home)} km away");
	}
	io.println(f"sorting compared at least twice: {asked >= 2}");
	return 0;
}
```

```text output
stop at km 11, 1 km away
stop at km 19, 7 km away
stop at km 2, 10 km away
sorting compared at least twice: true
```

`sort_by` calls the closure to ask which of two stops comes first. The closure reads `home` and counts in `asked`. The types of `a` and `b` come from `sort_by`, so you leave them out.

An anonymous function stands as an argument of a call and nowhere else, so `let f = fn(x: int) { };` is refused. You cannot store or return a closure, since the variables it uses end with their function. The rule is the same for an anonymous function that uses none. Use a named function or an object for a callback that is kept.

Cost: 16 bytes of the stack, and 8 more for each variable it uses. No heap block. Each call goes through a pointer, unless a release build inlines the function that takes the closure.

### What you know

A C function pointer carries code and nothing else, so a callback takes a `void *` beside it. A C++ lambda is an object that holds its captures, by copy or by reference as its list says. One that captures by reference may outlive what it refers to. A Java lambda captures effectively final variables by value and is an object on the heap.

### The feature

`fn(params) -> R { body }` is an anonymous function, also called a function literal. It stands as an argument at a parameter of function type and nowhere else. It may leave out the types of its parameters and its result, which come from that parameter.

An anonymous function that names a local of the function around it is a closure. It captures that local by reference: it reads the current value and may assign it, and the enclosing function sees the change.

A closure never outlives what it captures. Its place as an argument ends with the call, and the frame that holds the variables lasts longer. A local, a field, an element, a module variable and a result hold a named function, or `none` in a `?fn`.

The result of `??` is an argument where the whole is one, so `each(s, handler ?? fn(n) { })` passes the stored function or the literal.

A parameter of function type may hold a closure. The function calls it, passes it on as an argument, or names it in an anonymous function that is itself an argument. It may compare it with `==`, and test a `?fn` with `f != none`. `if let g = f` would bind it to a new name and is refused. Storing it, returning it, binding it to a local and taking `&` of it are refused.

Storing goes through a pointer to a variable that holds the function, `f: *fn(int)`. The callee copies the function out of it. A variable holds a named function alone, so no closure comes in that way. The caller puts the function into a local first and passes `&g`. The name of a function is no place in memory, so `&shown` is refused.

```anti
//! name: stored
import anti.io;

struct Button
{
	click: fn(int),

	fn on_click(self, f: *fn(int))
	{
		self.click = *f;
	}
}

fn nothing(n: int)
{
}

fn shown(n: int)
{
	io.println(f"clicked {n}");
}

fn main() -> int
{
	let b = Button { click: nothing };
	let g: fn(int) = shown;
	b.on_click(&g);
	b.click(3);
	return 0;
}
```

```text output
clicked 3
```

A function type carries no `keep`, so a call through a function value stores no argument. A named function with a `keep` parameter is therefore no function value. A parameter of function type takes no `keep` either, since the function never stores it.

```anti refused
//! error: `add` keeps a parameter, so it is no function value
fn add(keep p: *int) { }

fn main() -> int
{
	let f = add;
	return 0;
}
```

A `worker fn` takes no function. [Chapter 13]({{% relref "13-threads" %}}) describes that rule.

An anonymous function stands in the body of a function. A call in the value of a module variable takes none. Its body is a function of its own: `return` leaves the anonymous function, and a `break` or a `continue` in it reaches no loop around it.

An anonymous function at a parameter whose type may fail may use `fail` and `try`. The error goes to the function that called it, and from there to the handler.

```anti
//! name: checks
import anti.io;

fn each(items: []int, f: fn(int) may fail) may fail
{
	for x in items {
		try f(x);
	}
}

fn sum(items: []int) -> int may fail
{
	let total = 0;
	try each(items, fn(n) {
		if n < 0 {
			fail f"a negative entry, {n}";
		}
		total += n;
	});
	return total;
}

fn main() -> int
{
	let good = [1, 2, 3];
	let bad = [1, -2, 3];
	for items in [good[0..3], bad[0..3]] {
		let n = sum(items) catch e {
			io.println(e.message);
			continue;
		};
		io.println(f"sum {n}");
	}
	return 0;
}
```

```text output
sum 6
a negative entry, -2
```

A captured `?*T` or `?fn` keeps its declared type in the body, since the closure may run after the variable changed. A test of `none` in the function around it does not narrow it there, and the body tests it again. The name that an `if let` binds is the one exception. A closure in the block of the `if let` reads it as the value without `none` when nothing in the block assigns the name or takes `&` of it, closures included.

```anti
//! name: clo
import anti.io;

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
		if (n & 1) == 0 {
			hits +%= 1;
		}
	});
	return hits;
}

fn fold(items: []int, start: int, f: fn(int, int) -> int) -> int
{
	let acc = start;
	for x in items {
		acc = f(acc, x);
	}
	return acc;
}

fn show(n: int)
{
	io.println(f"item {n}");
}

fn main() -> int
{
	let items = [3, 4, 6, 7];
	let s = items[0..4];
	each(s[0..2], show);
	let limit = 5;
	let above = 0;
	each(s, fn(n) {
		if n > limit {
			above += 1;
		}
	});
	let sum = fold(s, 0, fn(a, b) -> int { return a + b; });
	io.println(f"even {count_even(s)}, above {above}, sum {sum}");
	return 0;
}
```

```text output
item 3
item 4
even 2, above 2, sum 20
```

`each` takes a named function, `show`, and two closures. The closure in `count_even` changes `hits`, and the one in `main` reads `limit` and changes `above`. The function passed to `fold` captures nothing.

The checker refuses each of the following.

```anti refused
//! error: a function literal stands as an argument
fn scale_by() -> fn(int) -> int
{
	let k = 2;
	return fn(n: int) -> int { return n * k; };
}
```

```anti refused
//! error: a function literal stands as an argument
class Button { pub on_click: ?fn(int) = none, }

fn caller(b: *Button)
{
	let total = 0;
	b.on_click = fn(n: int) { total += n; };
}
```

```anti refused
//! error: the function parameter `f` is called or passed on
class Button { pub on_click: ?fn(int) = none, }

fn listen(b: *Button, f: fn(int))
{
	b.on_click = f;
}
```

```anti refused
//! error: a function literal stands as an argument
fn caller()
{
	let f = fn(n: int) { };
	f(1);
}
```

```anti refused
//! error: `n` needs a type, which an anonymous function takes from a parameter of function type
fn untyped<T>(f: fn(T)) { }

fn caller()
{
	untyped(fn(n) { });
}
```

```anti refused
//! error: the anonymous function takes 2 parameters, and `fn(int)` gives 1
fn each(f: fn(int)) { f(1); }

fn caller()
{
	each(fn(a, b) { });
}
```

```anti refused
//! error: a function literal stands as an argument
class Button
{
	on_click: fn(int) = fn(n: int) { },
}
```

```anti refused
//! error: `break` outside a loop
fn each(items: []int, f: fn(int))
{
	for x in items {
		f(x);
	}
}

fn first_big(items: []int)
{
	for x in items {
		each(items, fn(n) {
			if n > 2 {
				break;
			}
		});
	}
}
```

```anti refused
//! error: `p` may be `none`, check it or use `?*T`
fn run(f: fn())
{
	f();
}

fn read(p: ?*int) -> int
{
	let r = 0;
	if p != none {
		run(fn() { r = *p; });
	}
	return r;
}
```

```anti refused
//! error: `q` may be `none`, test it before reading it
fn run(f: fn())
{
	f();
}

fn get(n: int) -> ?int
{
	if n > 0 {
		return n;
	}
	return none;
}

fn read() -> int
{
	let r = 0;
	if let q = get(3) {
		run(fn() { r = q * 2; });
		q = 5;
	}
	return r;
}
```

### How antic builds it

An anonymous function becomes a function of the module, named after the function around it and a number: `clo.count_even.0`. A closure takes one more parameter, the last: a pointer to its context.

The context is a record in the frame of the enclosing function with one pointer per captured variable. A function value at a parameter is two words, the address of the code and the address of the context.

```ir excerpt=clo target=linux-x86_64 mode=dev
fn clo.count_even(%0: agg []int) -> i64 {
b0:
    %1 = slot i64
    %3 = slot count_even.0.context
    %4 = slot fn(...)
    lifestart %1
    store i64 0, %1
    %2 = addr @clo.count_even.0
    store ptr %1, %3
    store ptr %2, %4
    %5 = ptradd %4, offset_of fn(...).context
    store ptr %3, %5
    %6 = load ptr %4
    %7 = ptradd %4, offset_of fn(...).context
    %8 = load ptr %7
    call void @clo.each(%0, %6, %8)
    %9 = load i64 %1 !type i64
    ret i64 %9
}
```

`%1` is `hits`, which has a slot in the frame because the closure takes its address. `%3` is the context: `store ptr %1, %3` puts the address of `hits` into it. `%4` is the pair. The code, `@clo.count_even.0`, goes into its first word and the address of the context into its second. The call of `each` passes the slice and the two words of the pair as three arguments. After the call the function loads `hits` from its slot, where the closure wrote it.

```ir excerpt=clo target=linux-x86_64 mode=dev
fn clo.each(%0: agg []int, %1: ptr, %2: ptr) {
b0:
    %3 = slot fn(...)
    store ptr %1, %3
    %4 = ptradd %3, offset_of fn(...).context
    store ptr %2, %4
...
    %13 = load ptr %3
    %14 = ptradd %3, offset_of fn(...).context
    %15 = load ptr %14
    call void %13 via @clo.fn.0(%12, %15)
```

`each` receives the code as `%1` and the context as `%2`. The call in the loop is indirect, through `%13`, and passes the element and then the context.

```ir excerpt=clo target=linux-x86_64 mode=dev
fn clo.count_even.0(%0: i64, %1: ptr) {
b0:
    %2 = load ptr %1
```

The closure loads the address of `hits` from its context once, at its entry. Every read and write of `hits` in its body then goes through `%2`.

A named function such as `show` is passed with a context of null. The callee passes that null as one more argument, which `show` does not read. The C conventions of all six targets allow a caller to pass an argument the callee ignores.

A release build often removes all of it. The release module of this example holds one function of the program, `clo.main`. `opt` inlined `each`, `count_even`, `fold`, `show` and the three anonymous functions into it, which leaves no indirect call and no context.

```llvm excerpt=clo target=linux-x86_64 mode=release
define internal noundef i64 @clo.main() #1 {
...
  call fastcc void @anti.lang.Format.whole(i64 %0, i64 ptrtoint (ptr @"anti.io.Line.anti.lang.Sink.table$3awritten" to i64), i64 3)
...
  call fastcc void @anti.lang.Format.whole(i64 %0, i64 ptrtoint (ptr @"anti.io.Line.anti.lang.Sink.table$3awritten" to i64), i64 4)
```

The two calls of `Format.whole`, which writes a number, are `each(s[0..2], show)`. The loop of `each` and the call through the function value are gone. Each call of `show` stands in `main` with its element as a constant, 3 and then 4. The first two arguments are the sink, a `Line` and its table for `Sink`.

Where it lives: `sema_check_anonymous` and `sema_capture` of `src/antic/sema_closure.c` check a closure. `lower_closure` and `lower_anonymous_function` of `src/antic/lower_function.c` write the context and the function. `lower_add_param` of `src/antic/lower.c` splits a function parameter into its two words.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Making a closure | one store per captured variable, two stores for the pair | the same, or nothing when the callee is inlined |
| Bytes in the frame | 8 per captured variable, and 16 for the pair | the same, or none |
| A captured variable | lives in memory, not in a register | the same, unless the closure is inlined |
| Calling through a function parameter | one indirect call, with one more argument | the same, or a direct or inlined call when `opt` knows the target |
| Entry of a closure | one load per captured variable | the same |
| Heap allocations | 0 | 0 |
| Locks and atomic operations | 0 | 0 |
| Checks inserted | none | none |

A closure costs no allocation in either mode, because its context is part of a frame that outlives every use of it. That is what the rules of the checker buy.

The forms of a callback with state:

| Form | Where the state lives | Cost per call of the callback | May be stored |
|---|---|---|---|
| closure | the variables of the caller, reached through the context | one indirect call, one load per variable at entry | no |
| named function and a pointer parameter | a struct the caller passes | one indirect call | the function, as one word |
| interface of [chapter 9]({{% relref "09-classes" %}}) | the fields of an object | a call through the table of its type | yes |

A closure is the cheaper form where the callee calls the function before it returns and keeps nothing. A loop body and a comparison passed to a sort are such callbacks. Code that keeps the callback for later takes a named function or an object.

### Pitfalls

For a Java programmer:

- A closure changes the locals it captures. They need not be effectively final.
- A closure cannot be stored or returned. A value that outlives the call is a named function or an object.
- A closure is no object. It has no identity and no class.

For a C programmer:

- The `void *` beside a callback is built in between functions of Anti: a function parameter is the code and the context together.
- A function type of an `extern fn` or an `export fn` is one C pointer. A named function passes there, and so does a function value that a field, a local or a pointer holds. An anonymous function does not.

For a C++ programmer:

- Every capture is by reference, as `[&]`. No capture list exists, and no capture is by copy.
- A dangling capture is a compile error, not undefined behaviour.
- A closure does not convert to a plain function pointer, and neither does a literal that captures nothing. Code that needs one names the function.

## Function values

### In short

The name of a function is a value, which a field or a variable can hold. That lets a program choose at run time what to call, from a table for instance.

```anti
//! name: checkout
import anti.io;

struct Step
{
	name: str,
	run: fn(int) -> int,
}

fn member_discount(cents: int) -> int { return cents - cents / 10; }
fn shipping(cents: int) -> int { return cents + 495; }
fn round_down(cents: int) -> int { return cents / 5 * 5; }

fn main() -> int
{
	let steps = [
		Step { name: "discount", run: member_discount },
		Step { name: "shipping", run: shipping },
		Step { name: "rounding", run: round_down },
	];
	let cents = 4990;
	for step in steps {
		cents = step.run(cents);
		io.println(f"after {step.name}: {cents}");
	}
	return 0;
}
```

```text output
after discount: 4491
after shipping: 4986
after rounding: 4985
```

`fn(int) -> int` is the type of a function that takes an `int` and gives one. A new step is one line in the table, and the loop stays as it is.

Use a `switch` when the choices are few and fixed. Use an interface of [chapter 9]({{% relref "09-classes" %}}) when each choice has data of its own.

Cost: 8 bytes in a field. A call goes to the address in the field. A release build inlines it only where it can prove which function that is.

### What you know

A C function pointer is one address, called through `(*f)(x)` or `f(x)`. `std::function` of C++ is an object larger than one pointer that may own heap memory, and a lambda has a type of its own. Java has no function type: a lambda is an instance of an interface with one method.

### The feature

`fn(A, B) -> R` is a type. The name of a function is a value of it. A value of function type is called as a function is, `f(x)`. Two function values compare with `==`. A function type is no type argument, so a list of functions holds a struct whose field is the function: `List<Step>` with `struct Step { run: fn(int) -> int }`.

`fn(A) -> R may fail` is the type of a function that may fail. A call through it is handled as a direct call is. A function that may fail does not fit a type without the marking. One that cannot fail does not fit a type with it.

A `may fail` after a function type in a result belongs to that type. A function that may fail and gives a function that cannot fail therefore gives it in a struct.

```anti
//! name: wrapped
struct Choice
{
	run: fn(int) -> int,
}

fn twice(n: int) -> int
{
	return n * 2;
}

fn pick(n: int) -> Choice may fail
{
	if n < 0 {
		fail "no operation for a negative number";
	}
	return Choice { run: twice };
}
```

`?fn(A) -> R` may hold `none` and is tested before the call, as a `?*T` is. A plain `fn(A) -> R` never holds `none`.

The form of a function value depends on where it stands.

| Place | Holds | Words |
|---|---|---|
| A field, a module variable, a local, a result | the address of a named function | 1 |
| A parameter | the code and a context | 2 |
| A parameter of type `worker fn` | the address of a named worker, by [chapter 13]({{% relref "13-threads" %}}) | 1 |
| A parameter of an `extern fn` or an `export fn` | a C function pointer | 1 |

A named function fits every place but that of a worker, which takes a `worker fn`. A named `worker fn` fits the places of an Anti function as well, a parameter, a local or a field. An anonymous function fits the second row of the table alone.

```anti
//! name: fnval
import anti.io;
import anti.text;

struct Op
{
	name: str,
	run: fn(int, int) -> int,
	check: ?fn(int) -> bool,
}

fn add(a: int, b: int) -> int { return a + b; }
fn mul(a: int, b: int) -> int { return a * b; }
fn positive(n: int) -> bool { return n > 0; }

fn pick(name: str) -> fn(int, int) -> int
{
	if text.equal(name, "mul") {
		return mul;
	}
	return add;
}

export fn call_it(f: fn(int, int) -> int, a: int, b: int) -> int
{
	return f(a, b);
}

fn half(n: int) -> int may fail
{
	if (n & 1) != 0 {
		fail "odd";
	}
	return n >> 1;
}

fn main() -> int
{
	let ops = [
		Op { name: "add", run: add, check: positive },
		Op { name: "mul", run: mul, check: none },
	];
	for op in ops {
		let ok = true;
		if let c = op.check {
			ok = c(-1);
		}
		io.println(f"{op.name}: {op.run(6, 7)}, checked {ok}");
	}
	let f = pick("mul");
	let h: fn(int) -> int may fail = half;
	let r = h(10) catch { yield -1; };
	let same = f == mul;
	io.println(f"pick {f(3, 4)}, call_it {call_it(add, 3, 4)}, half {r}, same {same}");
	io.println(f"sizes: fn {size_of(fn(int, int) -> int)}, ?fn {size_of(?fn(int) -> bool)}, Op {size_of(Op)}");
	return 0;
}
```

```text output
add: 13, checked false
mul: 42, checked true
pick 12, call_it 7, half 5, same true
sizes: fn 8, ?fn 8, Op 32
```

The checker refuses each of the following.

```anti refused
//! error: `h` may be `none`, check it or use `?fn(...)`
fn caller() -> int
{
	let h: ?fn(int) -> int = none;
	return h(1);
}
```

```anti refused
//! error: expected `fn(int) -> int`, found `fn(int) -> int may fail`
fn half(n: int) -> int may fail
{
	if (n & 1) != 0 {
		fail "odd";
	}
	return n >> 1;
}

fn caller() -> int
{
	let f: fn(int) -> int = half;
	return f(4);
}
```

```anti refused
//! error: `fail` outside a function that may fail
fn twice(n: int) -> int
{
	return n * 2;
}

fn pick(n: int) -> fn(int) -> int may fail
{
	if n < 0 {
		fail "no operation for a negative number";
	}
	return twice;
}
```

The result of this `pick` is a function that may fail, and `pick` itself cannot.

### How antic builds it

A function value of one word is the address of the function, a `ptr` in the LLVM module. `?fn` is the same pointer, with null for `none`. An `Op` is therefore 16 bytes of `str` and two pointers, 32 bytes, and its layout is that of the C struct with two function pointers.

A call through a value of one word is an indirect call with the arguments of the signature. A call through a value of two words adds the context as the last argument.

```llvm excerpt=fnval target=linux-x86_64 mode=release
define internal noundef i64 @call_it(ptr nofree noundef readonly captures(none) %p0, i64 noundef %p1, i64 noundef %p2) #0 {
b0:
  %v3 = tail call i64 %p0(i64 %p1, i64 %p2) #3
  ret i64 %v3
}
```

`call_it` is exported, so `f` is a C function pointer and `%p0` is the whole of it. The call goes through `%p0` and passes `a` and `b`. It is a tail call, so the function builds no frame.

```asm excerpt=fnval target=linux-x86_64 mode=release
<call_it>:
movq %rdi, %rax
movq %rsi, %rdi
movq %rdx, %rsi
jmpq *%rax
```

The three moves put the address of the code aside and `a` and `b` into the first two argument registers. `jmpq *%rax` jumps to the code.

The C header of `call_it` writes `f` as a callback without a context. [Chapter 17]({{% relref "17-c-interop" %}}) shows the header.

Where it lives: `types_fn_form` of `src/antic/types.c` holds the forms of a function type. `sema_param_form` of `src/antic/sema.c` chooses one and `require_fn_form` of `src/antic/sema_expr.c` converts between them. `lower_call` of `src/antic/lower_expr.c` writes the call, and `lower_push_argument` of `src/antic/lower.c` splits a pair.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A value in a field, a local or a result | 8 bytes | 8 bytes |
| A value at a parameter | 16 bytes | 16 bytes, or none when inlined |
| `?fn` | 8 bytes, the same as `fn` | 8 bytes |
| A call through it | one indirect call | one indirect call, or a direct or inlined one when `opt` proves the target |
| The test of a `?fn` | one compare with null | the same |
| Heap allocations | 0 | 0 |
| Checks inserted | none | none |

An indirect call is not inlined unless `opt` learns the target. A dev build calls each entry of `ops` through its pointer. In the release module of the example `opt` sees the array literal, unrolls the loop over it and calls no function value at all. A table that the program fills at run time keeps the indirect call in a release build as well. So does one that comes from a function `opt` did not inline.

The forms that choose code at run time:

| Form | Bytes | A call |
|---|---|---|
| a function value in a field | 8 | one indirect call |
| a function value at a parameter | 16 | one indirect call with the context |
| an interface of [chapter 9]({{% relref "09-classes" %}}) | the object, beside a pointer of two words | a call through the table, or a direct call where a release build devirtualises |
| a generic of [chapter 10]({{% relref "10-generics" %}}) | nothing at run time | a direct call of the copy for the type, chosen at compile time |
| a `switch` over an enum | the enum | compares or a table, and direct calls |

A function value is the form for a table of operations and for a callback. A choice that is known at compile time is a generic, whose call `opt` may inline.

### Pitfalls

For a Java programmer:

- A function type is no interface. `fn(int) -> int` has no methods and no implementing class.
- A method of an object is no value, so `c.area` without a call is refused. A closure that calls `c.area()` takes its place as an argument.

For a C programmer:

- A function value in a field is the C function pointer. Its struct has the C layout.
- A function parameter is two words. In an `export fn` it is one C function pointer, as the header shows.
- `fn` never holds null. `?fn` does, and a call needs the test first.

For a C++ programmer:

- No function value allocates.
- A closure in a field is refused. A field takes a named function.
- Two function values are equal when they hold the address of one function. `==` does not compare what two functions do.
