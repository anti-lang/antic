---
title: "Functions"
description: "How to write and call functions, default values, functions that never return, closures, and functions stored in a variable."
summary: "How to declare a function, its parameters and their default values, and functions that never return. How arguments are passed, and when a call disappears in a release build. Closures, and functions that you store in a variable. For each you read how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 50
tags: [compilers, programming-languages]
keywords: [functions, parameters, calling convention, inlining, closures, function values, noreturn]
---

A function gives a name to a piece of work, so you write it once and use it in many places. In this chapter you read how to declare and call functions. You also read how to pass a function to another function, and what a call costs.

Each section starts with a part called "In short". It says what the feature is for, shows a small program and gives the cost. If you are learning the language, first read that part of these four sections:

- [Declaration and parameters](#declaration-and-parameters)
- [Defaults](#defaults)
- [Anonymous functions and closures](#anonymous-functions-and-closures)
- [Storing a function in a variable](#storing-a-function-in-a-variable)

The other three sections can wait until you need them. The parts after "In short" contain every rule, explain what the compiler makes of the feature, and give the exact cost.

| You want to | Section |
|---|---|
| write a function and pass values to it | [Declaration and parameters](#declaration-and-parameters) |
| leave out an argument that is almost always the same | [Defaults](#defaults) |
| write a function that ends the program | [never](#never-functions-that-do-not-return) |
| know how a value gets into a function, or call C | [How arguments are passed](#how-arguments-are-passed) |
| know what a small function costs | [Inlining](#inlining) |
| write a function at the place where you use it | [Anonymous functions and closures](#anonymous-functions-and-closures) |
| store a function in a variable or a table | [Storing a function in a variable](#storing-a-function-in-a-variable) |

Three rules are the same in the whole chapter:

- Two functions of one module cannot have the same name, even if their parameters are different.
- A function receives a copy of each argument. To change a variable of its caller, it needs a pointer to that variable.
- A call by itself reserves no memory, and neither does a function that you store in a variable.

The compiler makes the same kind of function as a C compiler does. That is why a debugger, a profiler and a C program can work with your functions. [How arguments are passed](#how-arguments-are-passed) explains this.

## Declaration and parameters

### In short

You declare a function with `fn`. You write the type of each parameter, and after `->` the type of the result. A function that returns nothing has no `->`. The function receives a copy of each argument. If it must change a variable of the caller, pass a pointer to that variable with `&`.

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

- `deposit` has a parameter of type `*Account`, a pointer. So it changes `mine` itself. In the call you see `&mine`, and the `&` tells you that the function may change it.
- `interest` calculates a number and returns it. `main` passes that number to `deposit`.
- `show` has a parameter of type `Account`, so it receives a copy. If `show` changed that copy, `mine` would stay the same.

Pass a small struct as a value. Pass a pointer if the function must change the struct, or if the struct is large. An object of a class is always passed by pointer.

Cost: one call instruction, and usually one register for each number or pointer. A register is a storage place inside the processor. A struct of more than 16 bytes is copied completely for most calls, while a pointer to it has only 8 bytes. An `Account` has 24 bytes.

### Compared with Java, C and C++

In C each function has a name and one list of parameters, and arguments are copied. C++ adds overloading, references and default arguments. Overloading means that functions with the same name have different parameters. Java copies numbers. For an object it copies the reference, so the function works with the same object. Java has overloading too.

In C, other files can use a function unless you mark it `static`. In Java and C++ you write `public` or `private` for the members of a class.

### All the rules

You declare a function with `fn name(params) -> R { }`. A parameter is a name, a colon and a type. If a function returns nothing, leave out the `->`. It then ends with `return;` or at its closing brace. A function with a result needs a `return v;` at the end of every path.

Each argument is copied into its parameter. A parameter is a variable of the function, so the body can assign to it. A struct, a tuple and an array are copied completely, so the caller does not see a change that the function makes. To let the function change something of the caller, pass a pointer, `*T`.

A slice and a `str` are special. Each of them is a pointer and a length. Only these two are copied. The elements themselves are not, so the function and the caller use the same elements.

These rules are about names and places:

- A name belongs to one function. Anti has no overloading.
- The functions of a file can be in any order. A function can call itself.
- You write a named function at the top level of a file or inside a type, but never inside another function. Inside a function you use an anonymous function, which a later section describes.

These rules are about calls:

- You pass one argument for each parameter that has no default value, in the order of the parameters.
- You cannot write the name of a parameter in a call, so `area(w: 3, h: 4)` is an error.
- You may ignore the result of a call. If the function can fail, you must handle its error, also when you ignore the result. [Chapter 6]({{% relref "06-errors" %}}) describes those functions.

The word before `fn` says who can call the function.

| You write | Who can call it |
|---|---|
| nothing | the same module |
| `pub` | every module |
| `export` | every module, and C. The C header contains the function under the same name |

A parameter can have one mark, `keep`. It says that the function may store the pointer somewhere that still exists after the call, for example in a list. Without `keep` the function can read and change what the pointer points to, and it can return the pointer. But the compiler does not let it store the pointer in such a place.

You can write `keep` for a parameter whose type contains a pointer, for one whose type is a type parameter, and for `self`.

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

`add` puts the pointer to the enemy into the list, so its parameter needs `keep`. `weaken` stores nothing, so it needs no mark. The word `own` before the list means that the wave deletes its enemies when it is destroyed itself. If you leave out the `keep` in `add`, you get this error:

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

So the first line of a function tells you whether it may store your pointer. This matters because the object must then exist as long as the pointer is used. If you pass a pointer to a local variable to a `keep` parameter, the compiler gives an error. [Chapter 11]({{% relref "11-ownership" %}}) describes this check, which is called `escaping-local`.

You can write `main` in three ways: `fn main() -> int`, `fn main(args: []str) -> int` or `fn main(args: []str, env: []str) -> int`. `args` contains the arguments of the command line, and `env` the environment variables. The result of `main` is the exit status of the program.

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

- `clamp` assigns to its own parameter `n`. The caller does not notice this.
- `moved` adds 10 to its copy of the point. So `q.x` is 11, and `p.x` is still 1.
- `widen` receives a pointer, so it changes `b` in `main`. That is why the width is 11 and not 10.
- `first` receives a slice. `items[0..3]` makes a slice of the first three elements of the array.
- `alloc Point { x: 5, y: 6 }` reserves memory on the heap for a `Point` and returns a pointer to it. The heap is the memory that a program reserves while it runs. `consume` reads the point and frees its memory with `delete(p)`. [Chapter 12]({{% relref "12-memory" %}}) describes both.

The compiler does not accept the following examples.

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

In the first example two functions have the same name. The next two contain a call with too few arguments, and a call with an argument of the wrong type. Then a program uses the result of a function that has none, and a `return` has no value. The last three use the type `void`, a `keep` on a number, and a wrong parameter list for `main`.

### How the compiler implements it

antic, the compiler, translates your program to LLVM IR, the language of LLVM. LLVM is the set of tools that makes the machine code. Each function becomes one function in LLVM IR. Its name there is the path of the module, a dot and the name of the function. An `export fn` keeps its own name.

A dev build compiles each module to an object file of its own. The linker then combines these files into the program. The functions are marked `hidden`: the other object files of the program can use them, but nothing outside the program can.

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

`i64` is an integer of 64 bits, `ptr` is an address, and `%p0` and `%p1` are the parameters.

- `area` has two parameters of type `i64`. `noundef` says that an `int` always has a defined value.
- `moved` receives its `Point` of 16 bytes as two `i64`, and returns two.
- `widen` receives a pointer. A `*Box` is never `none`, and it points to 40 bytes. `nonnull dereferenceable(40)` tells the optimizer both facts.
- `width` receives a `Box` as a value. `byval([40 x i8])` is a copy of 40 bytes, which the caller puts on the stack.
- `first` receives its slice as two numbers: the address and the length.
- `consume` receives a pointer and frees the object. In LLVM IR its parameter looks like that of `widen`, because the type of a pointer does not say who frees the object.
- `twice` is the `export fn`, so it has its own name without `decl.`. It is marked `internal`, which means that only code in the same object file can call it. The reason follows below.
- `main` is marked `noinline`, so the runtime can find it as a function. The runtime is the small C library that is part of every Anti program, and it starts `main`.

`#0` refers to one list of attributes that all these functions share. It contains `nounwind`, because an Anti function never throws an exception. It also contains `"frame-pointer"="non-leaf"`, which helps a debugger to find the calling functions.

You export a function so that C can call it, so `internal` looks wrong for `twice`. It prevents a problem with names. The excerpt is from a program for Linux, and such a program contains the C library itself, called musl. Suppose that you export a function with the name `write`. The C library has a function `write` too, and calls it. Without `internal`, the C library would call your function instead of its own.

Here `internal` does no harm, because the program contains no C code of yours that could call `twice`. If you add an object file of your own, antic does not use `internal`, so your C code can call `twice`. On macOS and in a library for C, an exported function is not marked `internal` either.

An `internal` function that nothing calls would normally be removed. antic puts `twice` in a list called `llvm.used`, and that keeps it in the program.

A release build puts the whole program into one LLVM module. Every function that is not exported is then `internal`.

```llvm excerpt=decl target=linux-x86_64 mode=release
define internal noundef range(i64 0, 201) i64 @twice(i64 noundef %p0) #1 {
...
define internal noundef i64 @decl.main() #2 {
```

Only two functions of the example are left. The optimizer of LLVM is called `opt`. It copied the bodies of `area`, `clamp`, `moved`, `widen`, `width`, `first` and `consume` into `main`. Then it removed the functions, which is allowed because they are `internal`. `twice` stays, because it is in the list `llvm.used`. `opt` also found out that the result of `twice` is always between 0 and 200. That is what `range` says.

On the two Windows targets there is no `hidden`, because the object files of Windows do not have it. The name in the object file also looks different, without a dot. It is `_A`, then for each part of the module path its length and its text, then `_` and the name of the function. So `decl.area` becomes `_A4decl_area`. The function `target_mangle` in `src/antic/target.c` writes these names.

In the source of the compiler: `parser_item.c` and `parser_decl.c` in `src/antic/` read a function. `sema_check_main` and the rules for `return` in `src/antic/sema_stmt.c` check it. `lower_function` in `src/antic/lower_function.c` writes its IR. `llvm_emit_linkage` and `param_facts` in `src/antic/llvm_emit_call.c` write the lines that you see above.

### What it costs

System V and AAPCS64 are the rules for calls on all targets except windows-x86_64. The section [How arguments are passed](#how-arguments-are-passed) explains them. The stack is the memory for local variables. The part that one call uses is called its frame.

| Cost | Dev build | Release build |
|---|---|---|
| A call | one call instruction, and one store of each parameter into the frame of the called function | one call, or none if `opt` copies the body into the caller |
| A number or another single value as argument | one register | one register |
| A struct of up to 16 bytes | two registers on System V and AAPCS64 | the same |
| A larger struct, passed as a value | the caller copies all its bytes | the same, unless the call disappears |
| A pointer, `*T` | one register | one register |
| A slice or a `str` | two registers on System V and AAPCS64 | the same |
| Memory reserved on the heap | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks added by the compiler | none | none |

The example prints the sizes: a `Point` has 16 bytes, a `Box` has 40 and a slice has 16. So `width(b)` copies 40 bytes for each call. A `width` with a parameter of type `*Box` would copy only 8.

In a release build, a function that nothing calls needs no space, because the compiler removes it. An exported function stays. A dev build keeps every function of every module that it compiles.

The type of the parameter decides what a call copies:

| Parameter | What is copied | What the caller sees after the call |
|---|---|---|
| `p: Point`, a value of up to 16 bytes | two registers, or a copy and a pointer on windows-x86_64 | its own value, unchanged |
| `b: Box`, a value of more than 16 bytes | the whole value, 40 bytes for a `Box` | its own value, unchanged |
| `b: *Box` | one pointer | every change that the function made |

Pass a small struct as a value. This is the cheapest way, and the function cannot change the variable of the caller. If a function only reads a struct of more than 16 bytes, a pointer is cheaper, because only 8 bytes are copied.

### What to watch out for

If you know Java:

- A struct that you pass to a function is copied. The function and the caller do not share it. An object of a class cannot be passed as a value. A function that reads or changes an object has a pointer as its parameter.
- Two functions cannot have the same name. Give them different names, such as `add_int` and `add_float`.
- A function without `pub` can be used only in its own file. In Java a method without `public` or `private` can be used in the whole package.

If you know C:

- An empty parameter list `()` means that there are no parameters. There is no type `void`.
- A function without `->` returns nothing, so you cannot use its call as a value.
- You can call a function before the line where you declare it. You need no prototype.
- A struct of 40 bytes that you pass as a value is copied, as in C. To pass a pointer, write `&b` in the call.

If you know C++:

- Anti has no reference parameters. Use `*T`, which can never be `none`.
- There is no overloading. In many cases you can write a generic function, which [chapter 10]({{% relref "10-generics" %}}) describes.
- The type of a parameter does not say that the function takes over the object, as `std::unique_ptr<T>` does. If a function frees the object that it receives, its documentation must say so.

## Defaults

### In short

A parameter can have a default value. If you leave out the argument, the call uses that value. This is useful for a parameter that has the same value in nearly every call.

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

`rule` prints a line. The call `rule(16, "=")` passes both arguments. `rule()` uses both default values, and `rule(4)` uses only the default for `mark`. In `rule` itself, `for 0..width` repeats its body `width` times. It has no variable, because the body does not need the number.

Arguments are passed in order, so you cannot pass `mark` and leave out `width`. Put the parameter that you will pass most often first.

A default value must be a constant. If the value has to be calculated while the program runs, do that inside the function.

Cost: only the argument itself. The compiler writes the default value into the call, as if you had typed it.

### Compared with Java, C and C++

In C++ a parameter can have a default argument. It is an expression that is evaluated for each call. Java has no default values, so you write an extra method with fewer parameters. C has no default values either.

### All the rules

You give a parameter a default value with `name: T = value`. A call can then leave out that argument. You can leave out only the last arguments of a call. So if a parameter has a default value, all parameters after it must have one too.

The default is a constant expression, which means that the compiler can calculate it. It can be a literal, a `const`, an enum value, `none`, or an operation on these. It cannot use another parameter and cannot call a function.

Two types have an extra rule. A parameter of type `Format`, which accepts an `f"..."`, cannot have a default value. A parameter that accepts a function can have only the default `none`, as in `f: ?fn(int) = none`.

The defaults belong to the function and not to its type:

- They also work when you call the function from another module.
- If you call the function through a variable, you must pass every argument. The type of that variable must contain all the parameters.
- An `extern fn`, which declares a function of C, cannot have default values, because C does not have them.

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

`plus` has the default `BASE * 2`, which is 20. So `scaled(4)` is 4 * 2 + 20, `scaled(4, 3)` is 4 * 3 + 20, and `scaled(4, 3, 1)` is 4 * 3 + 1. The operator `+%` in `caller` is an addition that starts again at the lowest value when the result is too large.

The compiler does not accept the following examples.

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

The first three have a default in the wrong place, a default that uses another parameter, and a default that calls a function. Then a call has too many arguments. In the next one, `f` is a variable that contains a function, so the call needs both arguments. The last one is a function of C.

### How the compiler implements it

The code of the function contains nothing about its default values. The compiler adds the missing arguments to each call. After that, every call has all its arguments.

The excerpt shows the IR of antic, a form between your source code and LLVM IR. [Chapter 2]({{% relref "02-how-antic-works" %}}) explains it.

```ir excerpt=dflt target=linux-x86_64 mode=dev
export fn dflt.caller(%0: i64) -> i64 {
b0:
    %1 = call i64 @dflt.scaled(%0, 2, 20)
    %2 = call i64 @dflt.scaled(%0, 3, 20)
    %3 = add i64 %1, %2
    %4 = call i64 @dflt.scaled(%0, 3, 4)
```

This is the start of `caller`, and `%0` is `n`. The first call passes 2 for `by` and 20 for `plus`. The compiler has already calculated `BASE * 2`. The function `scaled` has three parameters and no code for a missing argument.

In the source of the compiler: `check_defaults` in `src/antic/sema_declare.c` checks a default value. It uses `sema_eval_const` in `src/antic/sema_const.c` to calculate the constant. `default_argument` in `src/antic/sema_call.c` adds the argument to a call.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A default value that is a number | one constant argument in the call | the same, or nothing if the call disappears |
| Memory reserved on the heap | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks added by the compiler | none | none |

### What to watch out for

If you know Java:

- A default value replaces the pair of overloads `f(a)` and `f(a, b)`. There is only one function.

If you know C:

- A call can have fewer arguments than the declaration has parameters. The compiler adds the others.

If you know C++:

- A default is a constant that the compiler calculates. It does not run again for each call, so it cannot call a function or read a variable.
- A default cannot use an earlier parameter.
- If you change a default value, a call in another module uses the new value only after that module is compiled again.

## never: functions that do not return

### In short

Write `-> never` for a function that never returns to its caller. Such a function ends the program or loops forever. The compiler then knows that nothing after the call can run. So you do not need a `return` there.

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

`port_of` turns a text into a port number. If the text is not a number, or if the number is too large or too small, it calls `stop`. `stop` prints a message and ends the program with `io.exit`. So `port_of` can end with the call of `stop`, without a `return` after it. If you change the setting to `80x`, the program prints `the port is not a number` and ends with status 2.

After `catch` you can write a name for the error, but here the handler does not need it.

Use `never` for a mistake after which the program cannot continue, such as a wrong setting at the start. If the caller could still do something useful, let the function fail with `may fail` instead. [Chapter 6]({{% relref "06-errors" %}}) describes this. `io.exit` ends the program at once, without running any `defer`.

Cost: one call. The compiler writes no code after it.

### Compared with Java, C and C++

In C you mark a function that does not return with `_Noreturn` or `[[noreturn]]`, and in C++ with `[[noreturn]]`. The compiler does not enforce this. If such a function does return, the behaviour is undefined. Java has no such mark. After a call of a method that always throws, the Java compiler still wants a `return` or a `throw`.

### All the rules

You write `-> never` in place of a result type. On every path the function must end the program or loop forever. The compiler checks this. The body cannot contain a `return`, and it is an error if a path can reach the closing brace.

A call of such a function ends the path, as a `return` does. So a function with a result may end with this call. The type of a function can also have `never` as its result, such as `fn(int) -> never`. A call through a variable of that type ends the path too.

`never` can only be the result of a function. A variable, a parameter or a field cannot have this type. A function that returns `never` cannot also be marked `may fail`.

The library contains such a function for errors, `Error.fatal`. `e.fatal()` prints the error and ends the program. The exit status is the code of the error, or 1 if that code is 0. `catch fatal` calls `e.fatal()` for you.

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

`half` ends with the call of `stop`, so it needs no `return` after it.

The compiler does not accept the following examples.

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

The first function can reach its end, the second one contains a `return`, and the third example declares a variable of type `never`.

### How the compiler implements it

After the call, antic writes the instruction `unreachable`. It means that the program can never get to this place. There is no jump and no return after it.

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

The first excerpt is `stop`, which ends with the call of `exit`. The second is the end of `half`, which calls `stop`. Neither has a `ret`, the instruction that returns to the caller.

```llvm excerpt=nev target=linux-x86_64 mode=dev
define hidden void @nev.stop(i64 %p0.0, i64 %p0.1) noreturn cold #0 {
...
declare void @exit(i32 noundef) noreturn cold #1
```

In LLVM IR both functions are marked `noreturn cold`. `noreturn` lets `opt` remove everything after the call. `cold` says that this path is rarely taken. So `opt` moves the block away from the code that runs often. The branch to it is arranged for the case that it is not taken.

The functions of the runtime that report a failed check have the same two marks. They are `anti_rt_check_failed` and `anti_rt_assert_failed`.

In the source of the compiler: the rules for `never` are in `check_stmt` and in the check of a function in `src/antic/sema_stmt.c`. `lower_calls_never` in `src/antic/lower_stmt.c` ends the block with `IR_UNREACHABLE`. `llvm_emit_definition` in `src/antic/llvm_emit_function.c` and `declaration` in `src/antic/llvm_emit.c` write `noreturn cold` if `never_returns` is set for the function.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A call of a function that returns `never` | one call, and no instruction after it | the same |
| The code after the call | not written | not written |
| The path to the call | one branch | one branch, arranged for the case that it is not taken |
| Memory reserved on the heap | 0 | 0 |
| Checks added by the compiler | none | none |

With `never` the caller becomes smaller, because it needs no code to continue after the call.

You can leave a function in three ways when it cannot go on:

- Call a function that returns `never`, such as `io.exit` or one of your own. The program ends. No caller can prevent this, and no `defer` in the calling functions runs.
- Use `e.fatal()` or `catch fatal`. The program prints the error first and then ends, because both call `Error.fatal`.
- Let the function fail with `may fail`. The caller then decides what to do. Use this whenever a caller may be able to continue. After each call the program must check for an error. [Chapter 6]({{% relref "06-errors" %}}) gives the cost of that check.

### What to watch out for

If you know Java:

- After a call of a function that returns `never` you need no `return` or `throw`. The compiler knows that the path ends there.
- `e.fatal()` ends the program without running the `defer` statements of the calling functions.

If you know C:

- The compiler checks `never`. If the function could return, it does not compile.
- You can declare the C function `exit` as `extern fn exit(status: c.int) -> never;`. The compiler cannot check a function of C, so here your declaration must be right.

If you know C++:

- `never` is a result type and not an attribute. So it is part of the type when you store the function in a variable.
- No value has the type `never`, and it does not convert to another type. In C++ a `throw` expression can take the place of a value of any type.

## How arguments are passed

### In short

A calling convention is a set of rules for calls. It says where the arguments and the result are while a function is called. Some are in registers, the storage places inside the processor. Others are on the stack, the part of memory for local variables.

Anti follows the same rules as C on every system. So your program can call a C library directly, and C code can call your functions.

You need this section if you want to call C. It also helps you to choose the parameters of a function that is called often.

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

`div` is a function of the C library. It divides two numbers and returns a struct with the quotient and the remainder. `extern fn` declares a function that is written in C. The struct `Division` has the same fields as the struct in C, in the same order. So nothing has to be converted.

Cost: a number or a pointer uses one register, as long as there are free registers. A struct of up to 16 bytes is passed in registers too, on every target except windows-x86_64. Most larger structs are copied for each call. So if a function is called often, let it receive a pointer to such a struct.

### Compared with Java, C and C++

Each platform has one calling convention for C:

- System V, for x86-64 on Linux and macOS
- AAPCS64, for arm64
- the convention of Microsoft, for x86-64 on Windows

The convention says which registers are used for the arguments and the result, and how a struct is passed. C follows it. C++ follows it for functions with `extern "C"`. For `this`, references and exceptions it has rules of its own. In Java the virtual machine takes care of this, and you call C through JNI.

### All the rules

Every Anti function follows the C convention of its target, also when it is not exported. You cannot choose another convention.

| Value | How it is passed |
|---|---|
| An integer, a `bool`, a `char`, a floating point number, a pointer | in one register |
| A struct, a tuple, a `?T` | in the same way as a C struct with the same fields |
| A slice, a `str` | as a struct with a pointer and a length |
| `self` | as a pointer, the first argument |
| An object of a class | never as a value. The function receives or returns a pointer to it |
| A function as argument | as two pointers: the address of the code, and a context |
| A function as result | as one pointer to the code |
| The result of a function that may fail | the error is in the register for the result. The value is stored through a pointer, which is the last argument |

The context is for closures. It contains the addresses of the variables that the closure uses. The section [Anonymous functions and closures](#anonymous-functions-and-closures) explains it.

The three conventions pass a struct in different ways. In most cases the size of the struct decides. arm64 has one extra rule, for a struct that contains only floating point numbers. That rule uses vector registers, the registers for floating point numbers.

| Struct | System V, x86-64 | AAPCS64, arm64 | Microsoft, x86-64 |
|---|---|---|---|
| Up to 16 bytes | up to two registers. The fields decide whether these are integer or vector registers | up to two integer registers | one register if the size is 1, 2, 4 or 8 bytes, otherwise a pointer to a copy |
| One to four fields, all `f64` or all `f32` | no extra rule, its size decides | one vector register for each field, also if it has more than 16 bytes | no extra rule, its size decides |
| More than 16 bytes, if the row above does not apply | a copy on the stack | a pointer to a copy | a pointer to a copy |
| As a result, if it does not fit in the registers | through a pointer that the caller passes | the same | the same |

An example for the second row is a struct with three `f64`. It has 24 bytes. On x86-64 it is copied to memory, as every struct of more than 16 bytes. On arm64 its three numbers are passed in three vector registers, so nothing is copied to memory. The same is true for four `f64`, which are 32 bytes. Four `f32` are only 16 bytes. So three or four `f64` are the only structs of more than 16 bytes that arm64 passes in registers.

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

The functions in the example have parameters and results of most kinds in the first table. The next part shows how each of them is passed. `half` is a function that may fail. If it fails, the handler `catch { yield -1; }` uses -1 as the result. [Chapter 6]({{% relref "06-errors" %}}) describes handlers. [Chapter 9]({{% relref "09-classes" %}}) describes classes such as `Counter`, and `self`.

### How the compiler implements it

antic itself decides how each parameter and each result is passed. It writes the outcome into the first line of the LLVM function. So you can read the convention in these lines.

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

This is System V. `rdi`, `rsi`, `rax` and `rdx` are integer registers, and `xmm0` to `xmm3` are vector registers.

- `add` receives `self` as `%p0`, a pointer to the 16 bytes of a `Counter`. It receives `k` as `%p1`.
- `flip` receives a `Point` as two `i64`, in `rdi` and `rsi`. It returns one in `rax` and `rdx`.
- `dot` receives each `Vec2` as two values of type `double`, in `xmm0` to `xmm3`.
- `grow` returns a `Box` of 40 bytes. The caller passes a pointer to the place for it, `%sret`, in `rdi`. The parameter `b` is a copy on the stack, and `by` is in `rsi`.
- `count` receives the slice and the `str` as two `i64` each, so in four registers.
- `half` returns a pointer: the error, or null if there is none. It stores its result through `%p1`, a pointer to 8 bytes.
- `apply` receives the function `f` as `%p1`, the code, and `%p2`, the context.

```asm excerpt=conv target=linux-x86_64 mode=release
<flip>:
movq %rsi, %rax
movq %rdi, %rdx
retq
```

These are the machine instructions of `flip`: it only copies two registers. The field `x` of the parameter arrives in `rdi`. It leaves in `rdx`, as the second field of the result.

```llvm excerpt=conv target=linux-arm64 mode=dev
define internal [2 x i64] @flip([2 x i64] %p0.0) #0 {
...
define hidden noundef double @conv.dot([2 x double] %p0.0, [2 x double] %p1.0) #0 {
...
define hidden void @conv.grow(ptr sret([40 x i8]) align 8 %sret, ptr %p0, i64 noundef %p1) #0 {
...
define hidden noundef i64 @conv.count([2 x i64] %p0.0, [2 x i64] %p1.0) #0 {
```

This is arm64. A `Point` is an array of two `i64`, in the registers `x0` and `x1`. A `Vec2` is an array of two `double`, in the vector registers `d0` and `d1`, because both fields have the same floating point type. For the large `Box` the caller makes a copy and passes a pointer to it, `%p0`.

```llvm excerpt=conv target=windows-x86_64 mode=dev
define dso_local void @flip(ptr sret([16 x i8]) align 8 %sret, ptr %p0) #0
...
define noundef double @_A4conv_dot(ptr %p0, ptr %p1) #0
...
define noundef i64 @_A4conv_count(ptr %p0, ptr %p1) #0
```

On windows-x86_64 a struct of 16 bytes does not fit in a register. `flip` receives a pointer to a copy of its `Point`, and it returns its result through `%sret`. `dot` and `count` receive two pointers each. So a function with many small structs reads and writes more memory on this target than on the other five.

In the source of the compiler: `src/antic/abi.c` contains the rules of the three conventions, `sysv`, `aapcs64` and `windows_x64`. `abi_classify` chooses one for the target. `src/antic/layout.c` calculates the sizes. `param_facts` and the code for the first line of a function in `src/antic/llvm_emit_call.c` write the result.

### What it costs

| Cost | linux-x86_64, macos-x86_64 | the three arm64 targets | windows-x86_64 |
|---|---|---|---|
| A single value as argument | one of 6 integer or 8 vector registers. When these are full, the stack | one of 8 integer or 8 vector registers. When these are full, the stack | one of 4 registers. When these are full, the stack |
| A `Point`, 16 bytes | 2 registers | 2 registers | a copy of 16 bytes and a pointer |
| A `Box`, 40 bytes | a copy of 40 bytes on the stack | a copy of 40 bytes and a pointer | a copy of 40 bytes and a pointer |
| A slice or a `str` | 2 registers | 2 registers | a copy of 16 bytes and a pointer |
| A result of 40 bytes | a hidden pointer, through which the function writes the result | the same | the same |
| The result of a function that may fail | one more pointer as argument, and one store through it | the same | the same |
| A function as argument | 2 registers | 2 registers | 2 registers |

The convention is the same in a dev build and in a release build. In a release build `opt` can copy the body of a function into its caller, and then the cost of the call disappears. The cost stays for a call through a pointer, for a call from C, and for a call that `opt` leaves as it is.

A call uses no lock and no atomic operation. It reserves no heap memory, and the compiler adds no check for it.

You cannot change the convention, but you can choose the parameters of a function that is called often:

- Up to 16 bytes are passed in registers on five of the six targets. Two single values cost the same as one struct that contains both.
- A struct of more than 16 bytes is copied for each call. With a `*T` as parameter only 8 bytes are copied. The exception is the struct of three or four `f64` on arm64, which is passed in vector registers.
- A result of more than 16 bytes is written through the hidden pointer to a place in the caller. On arm64 a result of three or four `f64` comes back in vector registers instead.
- After `let b = grow(...)` the program copies the result from that place to `b`. This is a `memcopy` in the IR of antic, and `opt` may remove it in a release build. If you pass a pointer to `b` and let the function fill it, there is no such copy.
- A function that may fail has one more pointer as argument and stores its value through it. [Chapter 6]({{% relref "06-errors" %}}) describes the rest of the cost.

### What to watch out for

If you know Java:

- The cost of a struct as argument depends on its size. If it has more than 16 bytes, it is copied for each call, except three or four `f64` on arm64. Use a pointer to avoid the copy.
- `self` is a normal first argument, a pointer to the object. Some calls of methods first look up the function in a table of the class. [Chapter 9]({{% relref "09-classes" %}}) describes when this happens.

If you know C:

- You call an Anti function from C with the prototype in the generated header. There is no extra function in between.
- A slice is a struct with a pointer and a length. The C code receives both in the order that the header shows.
- A function that may fail returns the error. It stores its value through the last pointer, which the C code must pass.

If you know C++:

- Anti does not adjust a hidden `this`, and there are no tables for exceptions. Every function is `nounwind`.
- In C++ a struct with a destructor is passed by pointer. In Anti only the fields of a struct decide how it is passed, because a struct owns nothing.
- A result that does not fit in the registers is written to a place in the caller. The program then copies it to your variable. In a release build `opt` may remove this copy.

## Inlining

### In short

Inlining means that the compiler puts the body of a function in the place of a call, so there is no call any more. You do not have to ask for it. A release build does this for small functions. A dev build never does it, so that you can step into every function with a debugger.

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

The small functions `square` and `hits` make the program easier to read. Split your own code into functions like these where it helps the reader. Do not copy the body of a function by hand to avoid a call.

Cost: in a dev build each call takes its normal time. In a release build a small function costs only the instructions of its body. The program then contains a copy of that body for each place that uses it.

### Compared with Java, C and C++

In C and C++, `inline` is a hint, and it is also a rule for the linker. The optimizer decides what is inlined. In C++ a function in a header can be inlined in every file. A function in another source file can be inlined only if the linker optimizes the program too. In Java the virtual machine inlines while the program runs. It counts the calls to decide.

### All the rules

Anti has no word `inline`, and no other way to ask for it. Only the kind of build matters.

A dev build inlines nothing. Each call in your source code is a call in the program. So a debugger can step into each function, and a stack trace shows every function that was called.

A release build puts the whole program into one LLVM module and runs `opt`, the optimizer of LLVM, on it. The standard library is part of that module, so its small functions can be inlined too. For each call `opt` estimates the size of the function. If this is below a limit of 225, `opt` inlines the call. If every call of an `internal` function is inlined, the function itself is removed. The steps that `opt` runs are `lto-pre-link<O3>`, or `default<O3>` with `--lto none`.

By default the linker of a release build optimizes the program once more, together with the runtime. The runtime is the small C library that is part of every Anti program. This is called LTO, link time optimization, and the linker is `lld`. It uses the same limit of 225, so it can also inline small functions of the runtime. With `--lto none` there is no such step, and every call into the runtime stays a call.

Three kinds of functions are never inlined:

- `main`, because the runtime calls it by its name.
- `StackTrace.capture`, which records which functions were called. A function that calls it with a `skip` other than 0 is not inlined either. `skip` says how many of these functions to leave out, so each of them must really be there.
- A function that is called only through a pointer or a table, if `opt` cannot find out which function it is.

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

### How the compiler implements it

In a dev build `hyp2` contains both calls of `square`.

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

These are the machine instructions of `hyp2` in a dev build. The function makes a stack frame of 48 bytes and stores its two parameters in it. Then it calls `square` twice. The linker fills in the address after each `callq`. The result of each call is stored in the frame, and `addq` adds the two.

```llvm excerpt=inl target=linux-x86_64 mode=release
define internal noundef i64 @hyp2(i64 noundef %p0, i64 noundef %p1) #0 {
b0:
  %v2.i = mul i64 %p0, %p0
  %v2.i1 = mul i64 %p1, %p1
  %v6 = add i64 %v2.i1, %v2.i
  ret i64 %v6
}
```

In a release build the body of `square` is in `hyp2` twice, as the two lines with `mul`. The `.i` in their names shows that they were inlined. The function `inl.square` is gone.

```asm excerpt=inl target=linux-x86_64 mode=release
<hyp2>:
imulq %rdi, %rdi
imulq %rsi, %rsi
leaq (%rsi,%rdi), %rax
retq
```

`hyp2` now has four instructions and no stack frame.

If you build a release program with `-g`, the debug information still contains the inlined calls. A debugger then shows `square` with the mark `[inlined]`. [Chapter 20]({{% relref "20-targets" %}}) shows this in a session with the debugger lldb.

In the source of the compiler: `run_lto` and `run_opt` in `src/antic/llvm_run.c` contain the steps of `opt`. `LLVM_INLINE_THRESHOLD` in `src/antic/llvm_run.h` is the limit, and `src/antic/linker.c` passes it to the linker. `llvm_emit_frames_kept` in `src/antic/llvm_emit_facts.c` and `main_kept` in `src/antic/llvm_emit.c` mark the functions that are never inlined.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A call of a small function | one call, one return, one stack frame | none, because the body is in the caller |
| A call of a large function | the same | one call |
| Size of the code | one copy of each function | one copy for each call that is inlined. The function itself is removed if all its calls are inlined |
| A call into the runtime | one call | one call with `--lto none`. With the default, full LTO, `lld` may inline it |
| Time to compile | no optimizer runs | `opt` and the LTO step of the linker run |

`opt` measures the limit in units of its own. It does not count lines of source code. antic has no option to change the limit.

You cannot ask for inlining, but you can choose the kind of call:

- If you call a small function by its name, a release build inlines it. So a small helper function costs nothing there, and in a dev build you can still step into it.
- If you call a function through a variable or a table, `opt` inlines it only if it can prove which function it is. The function `each` in the next section is an example. A generic function has a separate copy for each type, and calls in that copy are direct. [Chapter 10]({{% relref "10-generics" %}}) describes generics.
- A call into the runtime can be inlined only by LTO. `--lto full` is the default. `--lto none` keeps every call.

### What to watch out for

If you know Java:

- Inlining is decided when you build the program. It does not change while the program runs.
- A dev build inlines nothing and keeps every local variable in memory, as the excerpt of `hyp2` shows.

If you know C:

- You need no header and no `static inline`. A release build sees every function of the program and the library.
- If the program still uses the address of a function, the function stays in the program, even if every direct call is inlined.

If you know C++:

- The language has no `inline`, `always_inline` or `noinline`.
- You need no LTO to inline functions of another module, because a release build compiles all modules together. LTO adds the runtime, which is written in C.
- A stack trace of a release build without `-g` does not show functions that were inlined.

## Anonymous functions and closures

### In short

An anonymous function is a function without a name. You write it directly as an argument of a call, and the function that you call can then use it. It can also use the variables of the function around it. Then it is called a closure. A closure works with those variables themselves and not with copies, so it can change them.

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

`sort_by` has to know which of two stops comes first. It calls the closure to find out. The closure compares the distance of `a` and `b` to `home`, a variable of `main`. It also counts its calls in `asked`, another variable of `main`. You do not write the types of `a` and `b`, because the compiler knows them from `sort_by`.

You can write an anonymous function only as an argument of a call. So `let f = fn(x: int) { };` is an error. You also cannot store a closure or return it, because the variables that it uses disappear when their function ends. The same rule applies to an anonymous function that uses no such variables. If you want to keep a function for later, use a named function or an object.

Cost: 16 bytes on the stack, and 8 more for each variable that the closure uses. No heap memory is reserved. Each call goes through a pointer, unless a release build inlines the function that receives the closure.

### Compared with Java, C and C++

A function pointer in C contains only the address of the code. So a callback, a function that you pass to another function, usually comes with an extra `void *` for its data. A lambda in C++ is an object that contains the variables it uses, as copies or as references. With references the lambda may exist longer than the variables. A lambda in Java copies variables that never change after their first value, and it is an object on the heap.

### All the rules

You write an anonymous function as `fn(params) -> R { body }`. It is also called a function literal, and the error messages use that name. You can use it only as an argument, for a parameter that accepts a function. You may leave out the types of its parameters and its result. The compiler takes them from the type of that parameter.

An anonymous function that uses a local variable of the function around it is a closure. This is called capturing a variable. The closure captures by reference, so it always sees the current value. It can also assign a new value, and the function around it sees that change.

A closure never exists longer than the variables it captures. It is an argument, so it is gone when the call ends, and the variables still exist at that moment. This is also why you cannot store a closure. A local variable, a field, an element of an array, a variable of the module and a result can contain only a named function. If their type is `?fn`, they can also contain `none`.

You may combine a stored function and an anonymous one with `??` in an argument. `each(s, handler ?? fn(n) { })` passes `handler`, or the anonymous function if `handler` is `none`.

A parameter that accepts a function may contain a closure. So the compiler limits what you can do with such a parameter `f`:

| Allowed | Not allowed |
|---|---|
| call it | store it |
| pass it on as an argument | return it |
| use it in an anonymous function that is itself an argument | assign it to a local variable, also with `if let g = f` |
| compare it with `==`, or check a `?fn` with `f != none` | take its address with `&` |

Sometimes a function must store another function, for example what a button does when you click it. Then use a parameter of type `f: *fn(int)`, a pointer to a variable that contains a function. The function copies the value out of that variable. A variable can contain only a named function, so this can never be a closure. The caller first stores the function in a local variable, and then passes the address of that variable. You cannot write `&shown`, because the name of a function is not a variable.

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

`main` stores `shown` in the variable `g` and passes `&g`. `on_click` copies the function into the field `click`, and `b.click(3)` calls it.

The mark `keep` cannot be part of the type of a function. A call through a variable therefore cannot store its arguments. For this reason you cannot use a named function with a `keep` parameter as a value. You also cannot write `keep` for a parameter that accepts a function, because a function never stores such a parameter.

```anti refused
//! error: `add` keeps a parameter, so it is no function value
fn add(keep p: *int) { }

fn main() -> int
{
	let f = add;
	return 0;
}
```

You cannot pass a function to a `worker fn`, a function that runs on another thread. [Chapter 13]({{% relref "13-threads" %}}) describes that rule.

You can write an anonymous function only in the body of another function. It is not allowed in the initial value of a variable of the module, not even as an argument of a call there.

The body of an anonymous function is a function of its own. A `return` leaves only the anonymous function. A `break` or a `continue` in it does not work for a loop around it.

An anonymous function can fail if the parameter that accepts it says `may fail`. Then you can use `fail` and `try` in its body. The error goes first to the function that called the anonymous function. From there it goes on in the normal way, until a handler catches it.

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

The closure in `sum` fails for the number -2. `each` called the closure, so it receives the error, and `try f(x)` passes it on to `sum`. The `try` in `sum` passes it on to `main`, where the `catch` prints the message.

A captured variable of type `?*T` or `?fn` needs a new check for `none` inside the closure. A check in the function around it does not count there. The reason is that the variable may have changed before the closure runs.

There is one exception: the name that you declare with `if let`. A closure in the block of the `if let` can use that name as a value that is never `none`. This works only if nothing in the block assigns to the name or takes its address with `&`. Closures in that block count too.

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

- `each(s[0..2], show)` passes a named function. It prints the first two items.
- The closure in `count_even` changes `hits`, a variable of `count_even`.
- The closure in `main` reads `limit` and changes `above`.
- The function that `fold` receives captures nothing. It only adds its two parameters.

The compiler does not accept the following examples.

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

The first four try to return, store or assign a function that may be a closure. In the next two, the compiler cannot find the type of `n`, and the number of parameters is wrong. Then follow an anonymous function as the default of a field, and a `break` for a loop outside the function. In the last two, the closure uses a value that may be `none`. In the example with `q`, the reason is the assignment `q = 5`.

### How the compiler implements it

An anonymous function becomes a normal function in the program. Its name consists of the function around it and a number, such as `clo.count_even.0`. A closure has one more parameter at the end: a pointer to its context.

The context is a small record in the stack frame of the function around the closure. The frame is the memory for the local variables of one call. The context contains one pointer for each captured variable. When you pass a function as an argument, two addresses are passed: the address of the code and the address of the context.

The excerpts marked `ir` show the IR of antic, a form between your source code and LLVM IR. [Chapter 2]({{% relref "02-how-antic-works" %}}) explains it.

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

This is `count_even`. A `slot` is a place in the frame.

- `%1` is the variable `hits`. It is in the frame and not in a register, because the closure needs its address. `lifestart` says that this place is used from here on.
- `%3` is the context. `store ptr %1, %3` puts the address of `hits` into it.
- `%4` is the pair of addresses. The first is the code, `@clo.count_even.0`, and the second is the address of the context.
- The call of `each` passes three arguments: the slice and the two addresses.
- After the call, the function loads `hits` from its place in the frame, where the closure has changed it.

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

`each` receives the address of the code as `%1` and the address of the context as `%2`. In the loop it calls the function through the address in `%13`. This is called an indirect call. It passes the element first and then the context.

```ir excerpt=clo target=linux-x86_64 mode=dev
fn clo.count_even.0(%0: i64, %1: ptr) {
b0:
    %2 = load ptr %1
```

This is the start of the closure. It loads the address of `hits` from its context once. Each time the body uses `hits`, it reads or writes through that address, `%2`.

A named function such as `show` has no context, so null is passed for it. The call then has one more argument than `show` has parameters. `show` does not read it. The C calling conventions of all six targets allow this.

A release build often removes all of this. In this example, only one function of the program is left, `clo.main`. `opt` inlined `each`, `count_even`, `fold`, `show` and the three anonymous functions into it. Inlining means that the body of a function replaces its call. So there is no indirect call and no context any more.

```llvm excerpt=clo target=linux-x86_64 mode=release
define internal noundef i64 @clo.main() #1 {
...
  call fastcc void @anti.lang.Format.whole(i64 %0, i64 ptrtoint (ptr @"anti.io.Line.anti.lang.Sink.table$3awritten" to i64), i64 3)
...
  call fastcc void @anti.lang.Format.whole(i64 %0, i64 ptrtoint (ptr @"anti.io.Line.anti.lang.Sink.table$3awritten" to i64), i64 4)
```

These two lines are what is left of `each(s[0..2], show)`. `Format.whole` is the function that writes a number. The loop in `each` is gone, and so is the call through the address. Each call of `show` is now in `main`, with its number as a constant: first 3 and then 4. The first two arguments say where the text goes: a `Line`, and its table for the interface `Sink`.

In the source of the compiler: `sema_check_anonymous` and `sema_capture` in `src/antic/sema_closure.c` check a closure. `lower_closure` and `lower_anonymous_function` in `src/antic/lower_function.c` write the context and the function. `lower_add_param` in `src/antic/lower.c` splits a parameter that accepts a function into its two addresses.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| Making a closure | one store for each captured variable, and two stores for the pair of addresses | the same, or nothing if the called function is inlined |
| Bytes in the stack frame | 8 for each captured variable, and 16 for the pair | the same, or none |
| A captured variable | is in memory and not in a register | the same, unless the closure is inlined |
| A call of a function that was passed as an argument | one indirect call, with one more argument | the same, or a direct or inlined call if `opt` knows which function it is |
| Start of a closure | one load for each captured variable | the same |
| Memory reserved on the heap | 0 | 0 |
| Locks and atomic operations | 0 | 0 |
| Checks added by the compiler | none | none |

A closure never reserves heap memory, neither in a dev build nor in a release build. Its context can be in the stack frame, because that frame always exists longer than the closure. The rules above make sure of this.

A callback often needs data of its own. You can give it that data in three ways:

| Use | Where the data is | Cost of each call | Can you store it |
|---|---|---|---|
| a closure | in the variables of the caller, which the closure reaches through its context | one indirect call, and one load for each variable at the start | no |
| a named function and a pointer as an extra parameter | in a struct that the caller passes | one indirect call | the function, as one address |
| an interface, see [chapter 9]({{% relref "09-classes" %}}) | in the fields of an object | a call through the table of its type | yes |

Use a closure if the function that receives it calls it directly and does not keep it. Examples are the body of a loop, and the comparison for a sort. A closure is then the cheaper solution. If the callback is kept for later, use a named function or an object.

### What to watch out for

If you know Java:

- A closure can change the variables that it captures. They do not have to be "effectively final".
- You cannot store or return a closure. If something must exist after the call, use a named function or an object.
- A closure is not an object. It has no class, and you cannot compare its identity.

If you know C:

- For calls between Anti functions you do not need the extra `void *`. An argument that is a function already consists of the code and the context.
- In an `extern fn` or an `export fn`, a function as parameter is one C pointer. You can pass a named function there, or a function from a field, a local variable or through a pointer. You cannot pass an anonymous function.

If you know C++:

- Every capture is by reference, as with `[&]`. There is no capture list, and nothing is captured as a copy.
- If a closure could be used after its variables are gone, the compiler gives an error. In C++ this is undefined behaviour.
- A closure does not convert to a normal function pointer. This is also true for an anonymous function that captures nothing. If you need a function pointer, use a named function.

## Storing a function in a variable

### In short

You can use the name of a function as a value, and store it in a variable or a field. Such a value is called a function value. With it, the program can choose while it runs which function to call. For example, it can take the function from a table.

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

`fn(int) -> int` is the type of a function that has one `int` as parameter and returns an `int`. Each `Step` in the table has a name and such a function in the field `run`. The loop calls them one after the other and prints the amount after each step. If you want a new step, you add one line to the table. The loop stays the same.

If there are only a few choices and they never change, use a `switch`. If each choice has data of its own, use an interface, which [chapter 9]({{% relref "09-classes" %}}) describes.

Cost: 8 bytes in a field. A call goes to the address in that field. A release build can inline the call only if it can prove which function it is.

### Compared with Java, C and C++

A function pointer in C is one address. You call it with `(*f)(x)` or `f(x)`. In C++ a `std::function` is an object that is larger than one pointer and may reserve heap memory. Each lambda in C++ has a type of its own. Java has no function types. There a lambda is an object of an interface with one method.

### All the rules

`fn(A, B) -> R` is a type, and the name of a function is a value of such a type. You call a function value like a function, `f(x)`. You can compare two function values with `==`.

You cannot use the type of a function as a type argument, so `List<fn(int) -> int>` is not possible. Put the function in a struct instead: `List<Step>` with `struct Step { run: fn(int) -> int }`.

`fn(A) -> R may fail` is the type of a function that can fail. You handle the error of a call as you do for a normal call. The mark must be the same on both sides. You cannot use a function that may fail where the type has no `may fail`. You also cannot use a function that cannot fail where the type has it.

If a function returns a function, a `may fail` at the end belongs to the type of the returned function. Sometimes you need the other meaning: a function that may fail, and that returns a function that cannot fail. Then return a struct that contains the function.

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

`pick` can fail, because its result is the struct `Choice`. The function in the field `run` cannot fail.

A value of type `?fn(A) -> R` can be `none`. You must check it before you call it, as you do for a `?*T`. A value of type `fn(A) -> R` is never `none`.

What a function value contains depends on the place where you use it. A word is 8 bytes here.

| Place | Contents | Words |
|---|---|---|
| A field, a variable of the module, a local variable, a result | the address of a named function | 1 |
| A parameter | the address of the code, and a context | 2 |
| A parameter of type `worker fn` | the address of a named worker, see [chapter 13]({{% relref "13-threads" %}}) | 1 |
| A parameter of an `extern fn` or an `export fn` | a C function pointer | 1 |

You can use a named function in every place except the third. That place needs a `worker fn`. A named `worker fn` can also be used where a normal Anti function is expected: as a parameter, in a local variable or in a field. An anonymous function can be used only in the second place, as an argument for a parameter.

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

- `ops` is a table of two operations. The field `check` can be `none`, so the loop uses `if let` before it calls the function. `positive(-1)` is false.
- `pick` returns a function. `f` then contains `mul`, so `f(3, 4)` is 12 and `f == mul` is true.
- `h` has a type with `may fail`, so the call `h(10)` needs a handler.
- The last line shows the sizes. A `?fn` has the same size as an `fn`.

The compiler does not accept the following examples.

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

In the first example `h` may be `none`. In the second, `half` may fail and the type of `f` does not say so. In the third, the `may fail` belongs to the function that `pick` returns. So `pick` itself cannot fail, and `fail` is an error there.

### How the compiler implements it

A function value of one word is the address of the function. In LLVM IR it is a `ptr`. A `?fn` is the same, with the address 0 (null) for `none`. An `Op` is therefore 32 bytes: 16 for the `str` and 8 for each of the two pointers. It has the same layout in memory as a C struct with two function pointers.

A call through a function value of one word passes only the normal arguments. A call through a value of two words also passes the context, as the last argument.

```llvm excerpt=fnval target=linux-x86_64 mode=release
define internal noundef i64 @call_it(ptr nofree noundef readonly captures(none) %p0, i64 noundef %p1, i64 noundef %p2) #0 {
b0:
  %v3 = tail call i64 %p0(i64 %p1, i64 %p2) #3
  ret i64 %v3
}
```

`call_it` is exported, so `f` is a C function pointer. `%p0` is that pointer, and there is no context. The call goes to the address in `%p0` and passes `a` and `b`. It is a tail call: `call_it` jumps to the function, which then returns directly to the caller of `call_it`. So `call_it` needs no stack frame.

```asm excerpt=fnval target=linux-x86_64 mode=release
<call_it>:
movq %rdi, %rax
movq %rsi, %rdi
movq %rdx, %rsi
jmpq *%rax
```

The first `movq` puts the address of the function in `rax`. The next two put `a` and `b` in the first two registers for arguments. `jmpq *%rax` jumps to the function.

In the C header of `call_it`, `f` is a function pointer without a context. [Chapter 17]({{% relref "17-c-interop" %}}) shows the header.

In the source of the compiler: `types_fn_form` in `src/antic/types.c` contains the forms of a function type. `sema_param_form` in `src/antic/sema.c` chooses one, and `require_fn_form` in `src/antic/sema_expr.c` converts between them. `lower_call` in `src/antic/lower_expr.c` writes the call. `lower_push_argument` in `src/antic/lower.c` splits the pair of addresses.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A value in a field, a local variable or a result | 8 bytes | 8 bytes |
| A value as argument | 16 bytes | 16 bytes, or none if the call is inlined |
| `?fn` | 8 bytes, the same as `fn` | 8 bytes |
| A call through it | one indirect call | one indirect call, or a direct or inlined one if `opt` can prove which function it is |
| The check of a `?fn` | one comparison with null | the same |
| Memory reserved on the heap | 0 | 0 |
| Checks added by the compiler | none | none |

An indirect call can be inlined only if `opt` finds out which function it is. A dev build calls each function in `ops` through its address. In a release build of this example `opt` can see the whole table. It writes out the turns of the loop one after the other, and no call through an address is left. If the program fills the table while it runs, the indirect calls stay in a release build too. They also stay if the table comes from a function that `opt` did not inline.

These are the ways to choose code while the program runs, and generics for a choice that is made earlier:

| Use | Bytes | A call |
|---|---|---|
| a function value in a field | 8 | one indirect call |
| a function value as a parameter | 16 | one indirect call with the context |
| an interface, see [chapter 9]({{% relref "09-classes" %}}) | the object, and a pointer of two words | a call through the table, or a direct call if a release build knows the type |
| a generic, see [chapter 10]({{% relref "10-generics" %}}) | nothing while the program runs | a direct call of the copy for the type, which the compiler chooses |
| a `switch` over an enum | the enum | comparisons or a table, and direct calls |

Use a function value for a table of operations and for a callback. If the choice is already known when you compile the program, use a generic, because `opt` can inline its calls.

### What to watch out for

If you know Java:

- The type of a function is not an interface. `fn(int) -> int` has no methods, and no class implements it.
- You cannot use a method of an object as a value, so `c.area` without a call is an error. As an argument you can write a closure that calls `c.area()`.

If you know C:

- A function value in a field is a C function pointer, and the struct has the same layout as in C.
- As a parameter, a function value is two words. In an `export fn` it is one C function pointer, as the header shows.
- An `fn` is never null. A `?fn` can be, so you must check it before you call it.

If you know C++:

- A function value never reserves memory.
- You cannot store a closure in a field. A field accepts only a named function.
- Two function values are equal if they contain the address of the same function. `==` does not compare what the functions do.
