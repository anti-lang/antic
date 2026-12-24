---
title: "Errors"
description: "may fail, fail, try and handlers, how an error travels back, error origins and stack traces and their cost, assert and the dev checks, warnings with allow."
summary: "`may fail`, `fail`, `try` and the handlers, how an error travels back from `fail` to its handler, error origins and stack traces and their cost, `assert` and the checks of dev mode, and the warnings with `allow` and the safety checks, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 60
tags: [compilers, programming-languages]
keywords: [errors, may fail, fail, try, catch, stack trace, error origin, assert, dev checks, warnings, allow]
---

Things go wrong while a program runs: a file is missing, a number is no number, a value is out of range. This chapter describes how a function says that it failed and how its caller answers. It also covers the checks that find mistakes in the program itself.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those five parts first if you are learning the language. The parts after them hold every rule, what the compiler makes of the feature and its exact cost. Come back to them when a program needs them.

| You want to | Section |
|---|---|
| write a function that can fail | [Failing functions](#failing-functions) |
| pass an error on, or answer it | [try and handlers](#try-and-handlers) |
| know where an error came from | [Error origins and stack traces](#error-origins-and-stack-traces) |
| stop at a mistake in your own program | [assert and the dev checks](#assert-and-the-dev-checks) |
| read a warning, or silence one | [Warnings and allow](#warnings-and-allow) |

Anti has a form for each kind of trouble. Choose by who has to act:

| What happened | Use |
|---|---|
| a value is absent, and that is normal | `?T` of [chapter 7]({{% relref "07-optionals" %}}) |
| the work failed, and the caller must know why | `may fail` and `fail` |
| the program has a mistake | `assert`, and the checks of a dev build |
| the program cannot go on | `catch fatal`, or a `never` function of [chapter 5]({{% relref "05-functions#never" %}}) |

Three rules hold in the whole chapter. A function that can fail says so in its header. A call of one always carries its answer, so you cannot forget an error. An error ends where it is handled.

An error of Anti is an object on the heap, and a function that fails returns a pointer to it. Nothing unwinds the stack: no hidden code walks back through the callers to find a handler. Every caller tests the pointer with one compare and one branch, and the path without an error pays little more than that test.

## Failing functions

### In short

`may fail` after the result marks a function that can fail. It leaves with `return` and a result, or with `fail` and an error. An error has a message for people and a code for the program.

```anti
//! name: tickets
import anti.io;

fn left_after(free: int, wanted: int) -> int may fail
{
	if wanted < 1 {
		fail "order at least one ticket";
	}
	if wanted > free {
		fail f"{wanted} tickets asked, {free} left";
	}
	return free - wanted;
}

fn main() -> int
{
	let free = 10;
	for wanted in [4, 0, 8] {
		free = left_after(free, wanted) catch e {
			io.println(f"refused: {e.message}");
			continue;
		};
		io.println(f"sold {wanted}, {free} left");
	}
	return 0;
}
```

```text output
sold 4, 6 left
refused: order at least one ticket
refused: 8 tickets asked, 6 left
```

The `catch` after the call says what to do with an error. Leave it out, and the compiler refuses the program. `free` keeps its value when the call fails, since a failed call gives no result.

Use `fail` when the caller needs to know what went wrong. Return a `?T` when absence is an ordinary answer, as for a name that a list does not hold.

Cost: a call that succeeds takes one compare, one branch and one more argument, which says where the result goes. A new error takes two blocks of the heap, 112 bytes for the error and one for its message. Its handler frees both. A dev build adds a stack trace, which a later section describes.

### What you know

Java and C++ throw an exception, which leaves the function and every caller until a handler catches it. The compiler writes tables that an unwinder reads, so the path without an exception costs no instruction and a throw costs a search. C returns a code, sets `errno` and leaves the test to the caller, who may forget it.

### The feature

`may fail` after the result marks a function that can fail. Such a function leaves on one of two channels. `return v;` leaves with its result. `fail e;` leaves with an error, a `*Error`, and gives no result.

`fail "text";` is `fail alloc lang.Error(0, "text");`. `fail` takes any other `str` as well, as `fail reason;`, and an `f"..."`, as `fail f"no file {path}";`. Those errors have code 0 too.

`Error` is a class of `anti.lang`, and a file names it `lang.Error` without an import. Its `construct` takes the code and the message. A handler reads these fields:

| Field | Holds |
|---|---|
| `code: int` | a number for the program to act on |
| `message: str` | one line of text, which the error owns |
| `cause: ?*Error` | the error below this one, or `none` |
| `at: SourceLocation` | the place of the first `fail` |

A program declares a class of its own that inherits `lang.Error` and adds fields. Its `construct` gives the code and the message to `self.super.construct` first. A handler tests for the class with `as?`. [Chapter 9]({{% relref "09-classes" %}}) describes classes, inheritance and `as?`.

A call of a function that may fail is handled where it stands. The next section holds the forms: `try` forwards the error, and `catch` handles it. A call with neither is refused.

A function fails by its marking alone. One that returns `*Error` or `?*Error` without `may fail` gives the error as an ordinary value, and its call needs no handler.

```anti
//! name: errs
import anti.io;

class Odd inherits lang.Error
{
	pub value: int = 0,

	fn construct(self, n: int)
	{
		self.super.construct(7, "odd value");
		self.value = n;
	}
}

fn half(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	if (n & 1) != 0 {
		fail alloc Odd(n);
	}
	return n >> 1;
}

fn quarter(n: int) -> int may fail
{
	let h = try half(n);
	return try half(h);
}

fn report(n: int)
{
	let q = quarter(n) catch e {
		io.println(f"quarter({n}) failed: code {e.code}, {e.message}, odd {e as? *Odd != none}");
		yield -1;
	};
	io.println(f"quarter({n}) = {q}");
}

fn main() -> int
{
	report(12);
	report(6);
	report(-4);
	io.println(f"sizes: Error {size_of(lang.Error)}, Odd {size_of(Odd)}, *Error {size_of(*lang.Error)}");
	return 0;
}
```

```text output
quarter(12) = 3
quarter(6) failed: code 7, odd value, odd true
quarter(6) = -1
quarter(-4) failed: code 0, negative, odd false
quarter(-4) = -1
sizes: Error 112, Odd 120, *Error 8
```

`quarter(6)` fails in its second call of `half`, with 3. The `Odd` travels through `quarter` to the handler in `report`, which reads its fields and gives -1 in place of the result.

An error owns its message, which lies on the heap. The empty message of `fail "";` takes no block. `lang.Error(code, message)` copies the text, and so does `fail` of a `str`, a literal among them. `fail f"..."` copies nothing, since the `f"..."` writes its text straight into the memory that the error takes over. The error frees its message and its `cause` when it is deleted.

`os.SystemError` of `anti.os` is the error of a call that the system refuses, and it inherits `lang.Error`. Its `code` is the number of the system.

- `alloc os.SystemError(code, subject)` builds one. The message is the text of the system for the number, after `subject` and a colon unless `subject` is empty. `anti.fs` names the path there.
- `os.SystemError.from_errno(subject)` builds one from `errno`, right after a C call that set it. `subject` may be left out.

```anti
//! name: syserr
import anti.io;
import anti.os;

extern fn fopen(path: ?*byte, mode: ?*byte) -> ?*byte;

fn open(path: str) -> ?*byte may fail
{
	let f = fopen(path.ptr, "r".ptr);
	if f == none {
		fail os.SystemError.from_errno(path);
	}
	return f;
}

fn main() -> int
{
	let f = open("/no/such/file") catch e {
		let system = e as? *os.SystemError;
		io.println(f"code {e.code}, {e.message}, a SystemError {system != none}");
		yield none;
	};
	io.println(f"file {f != none}");
	io.println(f"sizes: SystemError {size_of(os.SystemError)}, Error {size_of(lang.Error)}");
	return 0;
}
```

```text output
code 2, /no/such/file: No such file or directory, a SystemError true
file false
sizes: SystemError 112, Error 112
```

`fopen` of a missing file sets `errno` to `ENOENT`, which is 2 on all six targets. The handler finds the class with `as?`.

The checker refuses each of the following.

```anti refused
//! error: `half` may fail and its error is not handled
fn half(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n >> 1;
}

fn caller() -> int
{
	return half(1);
}
```

```anti refused
//! error: `fail` outside a function that may fail
fn caller() -> int
{
	fail "stopped";
}
```

```anti refused
//! error: expected `*Error`, found an integer literal
fn half(n: int) -> int may fail
{
	if n < 0 {
		fail 5;
	}
	return n >> 1;
}
```

```anti refused
//! error: `half` may fail and never does [never-fails]
fn half(n: int) -> int may fail
{
	return n >> 1;
}

fn main() -> int
{
	let h = half(2) catch { yield 0; };
	return h;
}
```

```anti refused
//! error: a function that returns `never` cannot fail
fn stop(n: int) -> never may fail
{
	fail "stopped";
}
```

The fourth is a warning, `never-fails`. A release build refuses every warning, and a dev build prints it and continues.

### How antic builds it

A function `f(args) -> R may fail` is compiled as the C function `?*Error f(args, R *out)`. The result register holds the error, or null for none. The value goes through `out`, a pointer the caller passes as the last argument, to a slot of the caller's frame.

The three functions below carry one error from `fail` to its handler.

```anti
//! name: travel
import anti.c;

extern fn note(code: c.int);

fn half(n: int) -> int may fail
{
	if (n & 1) != 0 {
		fail "odd";
	}
	return n >> 1;
}

fn quarter(n: int) -> int may fail
{
	let h = try half(n);
	return try half(h);
}

export fn report(n: int) -> int
{
	let q = quarter(n) catch e {
		note(e.code as c.int);
		yield -1;
	};
	return q;
}
```

The path starts at the `fail`.

```ir excerpt=travel target=linux-x86_64 mode=dev
fn travel.half(%0: i64, %1: ptr nonnull deref(size_of i64)) -> ptr {
...
    %7 = call ptr @anti.lang.Error.of_copy(%4)
    %8 = copy ptr %7
    %9 = ptradd %8, offset_of anti.lang.Error.at
    %10 = ptradd %9, offset_of anti.lang.SourceLocation.line
    %11 = load i64 %10
    %12 = eq i8 %11, 0
    branch %12, b3, b5
...
b3:
    %13 = addr @travel.4
    memcopy %9, %13, anti.lang.SourceLocation
    %14 = call i8 @anti_rt_backtrace_on()
    branch %14, b4, b5
b4:
    %15 = call ptr @anti.lang.StackTrace.capture(0)
...
b5:
    ret ptr %8
```

`half` has two parameters: `n` and the out pointer `%1`. `fail "text"` calls the private `Error.of_copy`, which allocates the error with a copy of the text and returns its address. The next four lines load the line of its origin, `at.line`, and compare it with 0. An error that no `fail` has seen yet has line 0. `b3` then writes the origin by copying the constant location of this `fail` into the error. `b3` also asks the runtime whether backtraces are on, and `b4` captures one when they are. A later section describes both. `b5` is the failing exit, `ret ptr %8`: the function returns the address of the error and writes nothing through `%1`.

The successful exit of `half` stores the result through `%1` and returns null, `store i64 %N, %1` and `ret ptr 0`.

The error next passes through `quarter`, which forwards it twice.

```ir excerpt=travel target=linux-x86_64 mode=dev
fn travel.quarter(%0: i64, %1: ptr nonnull deref(size_of i64)) -> ptr {
b0:
    %2 = slot i64
...
    %3 = call ptr @travel.half(%0, %2)
    %4 = eq i8 %3, 0
    branch %4, b2, b1
b1:
    ret ptr %3
b2:
    %6 = load i64 %2 !type i64
    %7 = call ptr @travel.half(%6, %5)
    %8 = eq i8 %7, 0
    branch %8, b4, b3
b3:
    ret ptr %7
b4:
    %9 = load i64 %5
    store i64 %9, %1
    ret ptr 0
```

`%2` is the slot of `h`, which `quarter` passes to `half` as the out pointer. `%4` compares the returned pointer with null. `b1` is the `try`: it returns the same pointer to its own caller. No copy of the error is made and nothing is recorded. `b2` goes on with the value that `half` wrote into `%2`. The second `try` is the same three lines.

The handler is the end of the path.

```ir excerpt=travel target=linux-x86_64 mode=dev
export fn travel.report(%0: i64) -> i64 {
b0:
    %1 = slot i64
    lifestart %1
    %2 = call ptr @travel.quarter(%0, %1)
    %3 = eq i8 %2, 0
    branch %3, b2, b1
b1:
    %4 = copy ptr %2
    %5 = ptradd inbounds %4, offset_of anti.lang.Error.code
    %6 = load i64 %5 !type anti.lang.Error.code
...
    store i64 -1, %1
    %12 = addr @anti.lang.Error.descriptor:written
    call void @anti_rt_delete(%4, %12)
    jump b2
```

`%1` is the slot of `q`. The call and the compare are those of a `try`. `b1` is the handler: `%4` is `e`, and `e.code` is a load at the offset of the field. `yield -1` is the `store` of -1 into the slot of `q`. The handler ends with `anti_rt_delete`, which runs the teardown of the error through its table and frees the object. `b2`, which both paths reach, reads `q` from its slot.

In machine code the test after each call is two instructions. The next section shows them in a release build.

`SystemError.from_errno()` is a function of `anti.os`, written in Anti. It reads `errno` through `anti_rt_errno` of the runtime, allocates the error and asks the runtime for the text of the number. The system writes that text into a buffer that its next call may write over, so the error writes the text and its subject into memory of its own, which it frees when it is deleted.

Where it lives: `lower_fail` and `write_origin` of `src/antic/lower_error.c` write a `fail`, and `lower_handle_error` of the same file the test after a call. `lower_function` of `src/antic/lower_function.c` adds the out pointer. `Error` and its functions are in `src/std/anti/lang.anti`, and `SystemError` in `src/std/anti/os.anti`. `anti_rt_delete` is in `src/rt/object.c`, and `src/antic/header.c` writes the C form of a failing function.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A call that does not fail | one more argument, one compare with null, one branch not taken, one store of the result through the out pointer | the same, or nothing when `opt` inlines the callee |
| `fail` of a new error | one `malloc` of the error and one of its message, one load and one compare of its line, one copy of 64 bytes, one call of `anti_rt_backtrace_on` | the same |
| `fail` with backtraces on | one capture of the stack as well, see the later section | off by default |
| `fail f"..."` | the `f"..."` writes into a block that grows from 32 bytes, with no copy after it | the same |
| Each frame the error passes | one compare, one branch taken, one return | the same |
| Handling it | one call of `anti_rt_delete`: the teardown, which frees the message, and one `free` | the same |
| Bytes of an error | 112 on the heap and those of the message, and what a class of the program adds | the same |
| `os.SystemError.from_errno(subject)` | one `malloc` of 112 bytes, the calls `anti_rt_errno` and `anti_rt_errno_text`, and the message, written into a block that grows from 32 bytes. The error frees it | the same |
| Bytes in a frame | 8 for a result of 8 bytes that a failing call writes | the same or none |
| Locks | 0 | 0 |
| Atomic operations | 0 | 0 |
| Checks inserted | none | none |

The executable holds no unwind tables for errors and no table of handlers. A function that may fail and a function that may not are compiled alike, except for the out pointer and the test.

An error that does occur costs two heap blocks, one for the error and one for its message. A call that succeeds costs one compare. A function that fails as a matter of routine is better written with a `?T` result of [chapter 7]({{% relref "07-optionals" %}}), which allocates nothing. A parser that tries one form after another is such a function.

### Pitfalls

For a Java programmer:

- A failing call is visible in the source. Every one carries `try` or a handler, and no error passes a function that does not say so.
- An error is deleted when its handler ends. A handler hands it on with `fail e;`, or puts its code and message into a new error. Storing it is refused.
- A class of errors is tested with `e as? *Odd`, not chosen by the type in the `catch`.

For a C programmer:

- The test cannot be forgotten: a failing call without a handler does not compile.
- The value arrives through the out pointer only when the result is null. After an error the slot is not written.
- From C the function is called as `Error *f(args, R *out)`. [Chapter 17]({{% relref "17-c-interop" %}}) shows the header and the C side of an error.

For a C++ programmer:

- `may fail` is part of the type of the function, as `noexcept` is, with the meaning reversed.
- No destructor runs during unwinding, since nothing unwinds. Each frame runs its `defer` statements at the failing exit, as [chapter 4]({{% relref "04-flow" %}}) shows.
- An error is always an object on the heap, never a value thrown by copy.

## try and handlers

### In short

You answer a call that may fail in one of two ways. `try` passes the error on to your own caller, so your function may fail as well. `catch` handles it on the spot, and `yield` gives the value to use in place of the result.

A call that may fail stands alone, after `=` or after `return`, and never inside a larger expression. So give its result a name first, and compute with the name.

```anti
//! name: volume
import anti.io;
import anti.text;

fn percent(setting: str) -> int may fail
{
	let n = try text.parse_int(setting);
	if n < 0 || n > 100 {
		fail f"{n} is no percentage";
	}
	return n;
}

fn main() -> int
{
	for setting in ["70", "loud", "250"] {
		let volume = percent(setting) catch e {
			io.println(f"`{setting}`: {e.message}, so take 50");
			yield 50;
		};
		io.println(f"volume {volume}");
	}
	return 0;
}
```

```text output
volume 70
`loud`: the text is not an integer, so take 50
volume 50
`250`: 250 is no percentage, so take 50
volume 50
```

`percent` does not know what a wrong setting should lead to, so it passes the error of `parse_int` on. `main` does know, and handles both errors in one place. A handler may also leave with `return`, `break`, `continue` or a `fail` of its own.

`catch fatal` prints the error and ends the program. It fits a small tool, or a file without which nothing can start.

Cost: one compare and one branch for each call, whichever form you choose. A handler that runs also deletes the error.

### What you know

Java and C++ wrap a region in `try` and list handlers by type after it. A call outside any `try` lets the exception pass, without a mark at the call. C tests the return code after each call with an `if`, and shares the cleanup through a `goto`.

### The feature

A call of a function that may fail takes one of these forms.

| Form | What it does |
|---|---|
| `try f()` | forwards the error to the caller, which itself may fail |
| `f() catch e { }` | runs the handler with the error bound to `e` |
| `f() catch { }` | runs the handler and binds no name |
| `f() catch fatal` | prints the error and ends the program |

A call that may fail stands in four places: as a statement, as the value of a `let`, on the right of `=` and after `return`. The arm of a `switch` is a statement, and `if let` binds its value as a `let` does. Anywhere else, inside an operand, a condition, an argument or after `+=`, it is refused. Bind the value first, and use the name. `alloc T(args)` with a `construct` that may fail is such a call.

`try` is refused outside a function that may fail. Where the call gives a result, the handler supplies one with `yield v;`, or leaves the block with `return`, `break`, `continue` or `fail`. A handler of a call without a result ends with `yield;` or at its brace. So does one of a call that stands as a statement, which drops the result.

A handler that ends with `yield none;` counts a failure as `none`, where the result can be `none`.

The error a handler binds is deleted at every exit of the handler. `fail e;` takes it away first by handing it to the caller. The error is lent to the handler, so `delete(e)`, `return e` and storing `e` are refused, also as the `cause` of another error. The same holds for `e as *Error` and for the `x` of `if let x = e as? *T`, which are the same object. `fail x;` is refused too. `fail e;` is the form to write, inside that `if let` as well. The name of the error ends with the handler.

`e.message` ends with the error as well. antic refuses to keep it past the handler, as in `m = e.message;` or `return e.message;`, by the safety check `escaping-local`. `text.copy(e.message)` of `anti.text` makes a copy that you keep and delete.

`yield v` gives the value as `let` gives a variable its value. No call gives a class value, so `v` is a plain value or a pointer.

`catch fatal` ends the whole program, in a worker as well, and no `defer` runs.

`try` marks one call and forwards its error, and no block takes the errors of more than one call. Calls that share one answer stand in a function that may fail, with a `try` each, and the one call of that function takes the handler.

```anti
//! name: hnd
import anti.io;

fn half(n: int) -> int may fail
{
	if (n & 1) != 0 {
		fail "odd";
	}
	return n >> 1;
}

fn find(n: int) -> ?*int may fail
{
	if n < 0 {
		fail "negative";
	}
	return none;
}

fn both(n: int) -> int may fail
{
	let a = try half(n);
	let b = try half(n + 2);
	return a + b;
}

fn wrapped(n: int) -> int may fail
{
	let h = half(n) catch e {
		fail alloc lang.Error(9 + e.code, "wrapped");
	};
	return h;
}

fn three(total: *int) may fail
{
	let a = try half(8);
	*total += a;
	let b = try half(5);
	*total += b;
	let c = try half(100);
	*total += c;
}

fn main() -> int
{
	let b = half(3) catch { yield 7; };
	let c = 5;
	c = half(3) catch { yield 8; };
	let d = find(-1) catch { yield none; };
	let s = both(4) catch { yield -1; };
	let w = wrapped(3) catch e { yield e.code; };
	let total = 0;
	three(&total) catch {
		total += 1000;
	};
	half(1) catch { };
	io.println(f"b {b}, c {c}, d {d == none}, s {s}, w {w}, total {total}");
	return 0;
}
```

```text output
b 7, c 8, d true, s 5, w 9, total 1004
```

In `three` the first call adds 4, the second fails, and the third never runs. `wrapped` answers the error with a new one of code 9, which the handler in `main` reads.

The checker refuses each of the following.

```anti refused
//! error: a failing call stands as a statement, a `let`, an assignment or after `return`
fn half(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n >> 1;
}

fn caller(n: int) -> int may fail
{
	return 1 + try half(n);
}
```

```anti refused
//! error: `try` outside a function that may fail
fn half(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n >> 1;
}

fn caller() -> int
{
	let h = try half(1);
	return h;
}
```

```anti refused
//! error: expected `int`, found `str`
fn half(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n >> 1;
}

fn caller() -> int
{
	let h = half(1) catch { yield "none"; };
	return h;
}
```

```anti refused
//! error: the call writes no result, so `yield` takes no value
fn log() may fail
{
	fail "full";
}

fn caller()
{
	log() catch { yield 1; };
}
```

```anti refused
//! error: unknown name `e`
fn half(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n >> 1;
}

fn caller() -> int
{
	let h = half(1) catch e { yield 0; };
	return e.code;
}
```

```anti refused
//! error: `e` shadows the outer `e` [shadowed-catch]
fn half(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n >> 1;
}

fn caller() -> int
{
	let e = 1;
	let h = half(1) catch e { yield 0; };
	return h + e;
}
```

The last is the warning `shadowed-catch`, which a release build refuses. The last section of this chapter describes warnings.

### How antic builds it

Every form is the compare of the last section, followed by another block.

| Form | The block after a failed call |
|---|---|
| `try` | the `defer` statements of the blocks left, then `ret` with the error |
| `catch e { }` | the handler, then `anti_rt_delete` of the error at each exit |
| `catch fatal` | a call of `Error.fatal`, which does not return |

A release build keeps the compare and the branch after every call it does not inline. The calls below go through a module variable that `count_down` changes, so antic inlines none.

```anti
//! name: thr
import anti.c;

extern fn note(code: c.int);

fn half(n: int) -> int may fail
{
	if n % 2 != 0 {
		fail "odd";
	}
	return n / 2;
}

fn less(n: int) -> int may fail
{
	if n == 0 {
		fail "zero";
	}
	return n - 1;
}

pub let step: fn(int) -> int may fail = half;

export fn count_down()
{
	step = less;
}

export fn twice(n: int) -> int may fail
{
	let h = try step(n);
	return try step(h);
}

export fn guarded(n: int) -> int
{
	let v = step(n) catch e {
		note(1);
		yield -1;
	};
	return v;
}
```

```asm excerpt=thr target=linux-x86_64 mode=release
leaq -0x18(%rbp), %rsi
callq *(%rip)
testq %rax, %rax
jne 0x37 <twice+0x37>
movq -0x18(%rbp), %rdi
leaq -0x10(%rbp), %rsi
callq *(%rip)
testq %rax, %rax
jne 0x37 <twice+0x37>
movq -0x10(%rbp), %rax
movq %rax, (%rbx)
xorl %eax, %eax
addq $0x18, %rsp
```

This is `twice`. `leaq -0x18(%rbp), %rsi` is the out pointer, the address of the slot of `h`. `callq *(%rip)` calls the function that `step` holds, and the linker fills in the address of `step`. After the call `rax` holds the error or null. `testq` and `jne` are the `try`: both jump to the one exit of the function at `0x37`, the `addq`, with the error still in `rax`. The path without an error loads `h` from its slot and calls again. It stores the final result through the out pointer of `twice` in `rbx` and clears `rax` to return null.

```asm excerpt=thr target=linux-x86_64 mode=release
callq *(%rip)
testq %rax, %rax
je 0x39 <guarded+0x39>
movq %rax, %rbx
movl $0x1, %edi
callq 0x22 <guarded+0x22>
movq $-0x1, -0x10(%rbp)
leaq (%rip), %rsi
movq %rbx, %rdi
callq 0x39 <guarded+0x39>
movq -0x10(%rbp), %rax
```

This is `guarded`. `je` skips the handler when no error came back. The handler keeps the error in `rbx`, calls `note` and stores -1 into the slot of `v`. It then calls `anti_rt_delete` with the error and the address of the descriptor of `Error`. The linker fills in the targets of the two direct calls. The last line, which both paths reach, loads `v`.

On arm64 the test is one instruction, `cbnz` or `cbz` on `x0`.

Where it lives: `sema_call.c` of `src/antic/` checks the forms and the `yield`. `lower_handle_error` and `lower_handler` of `src/antic/lower_error.c` write the branch and the handler. `lower_push_error_action` of `src/antic/lower_stmt.c` records the delete that each exit of a handler runs.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| `try` | one compare and one branch per call | the same, two instructions on x86-64 and one on arm64 |
| A handler that does not run | one compare and one branch | the same |
| A handler that runs | its body, and one `anti_rt_delete` | the same |
| Code size | the `defer` statements of the blocks left, once per `try` | the same, and `opt` may merge the exits |
| Heap allocations | 0 | 0 |
| Checks inserted | none | none |

A function with four `try` expressions and three `defer` statements holds each deferred statement five times, as [chapter 4]({{% relref "04-flow" %}}) counts.

The forms differ in where the error goes, and their cost on the path without an error is the same compare and branch:

| Form | Where the error goes | Cost when the call fails |
|---|---|---|
| `try f()` | to the caller | the deferred statements, one return |
| `f() catch e { }` | into the handler, deleted at its end | the handler and one `anti_rt_delete` |
| `f() catch { yield none; }` | dropped, the result is `none` | one store and one `anti_rt_delete` |
| `f() catch fatal` | printed, and the program ends | the print and the exit |

`try` is the form where the caller can decide better. A handler is the form where the function has the answer, such as a default value. A function of its own is the form for a group of calls that share one answer. It holds a `try` per call, and its caller holds the handler once.

### Pitfalls

For a Java programmer:

- `try` is not a block that guards a region. It marks one call and forwards its error.
- A handler has no type list. One handler takes every error, and tests the class inside.
- A handler whose value a `let` or an assignment takes ends every path in `yield`, `fail`, `return`, `break`, `continue` or a call that never returns. The checker refuses one that can reach its end, since the name would hold no defined value. The handler of a call that stands as a statement may reach its end.

For a C programmer:

- `catch { }` with an empty block drops the error on purpose, and deletes it. Nothing leaks.
- The error is freed at the end of the handler. The checker refuses to keep `e` or `e.message` past the handler, where the pointer would lead to freed memory. Keep `text.copy(e.message)`.
- `catch fatal` is `perror` and `exit` in one: it prints the error and ends the program with its code, or with 1 when the code is 0.

For a C++ programmer:

- A handler cannot rethrow with a bare statement. `fail e;` hands the same error on, with its origin unchanged.
- An error owns the one in its `cause` field and deletes it with itself. The error a handler binds belongs to the handler, so it cannot become that field of another error.
- A handler does not follow a call in the middle of an expression. The call is bound with `let` first.

## Error origins and stack traces

### In short

An error knows where it was made. Its field `at` holds the file, the line and the function of the `fail`. In a dev build it also keeps a stack trace, the list of calls that led there. You write nothing for either.

```anti
//! name: level
import anti.io;
import anti.text;

fn width_of(line: str) -> int may fail
{
	let n = try text.parse_int(line);
	if n < 1 {
		fail "a level is at least 1 wide";
	}
	return n;
}

fn load(name: str, line: str) -> int may fail
{
	let width = width_of(line) catch e {
		io.println(f"{e.at.function} said: {e.message}");
		let why = text.format(f"level {name}: {e.message}");
		defer delete(why);
		fail alloc lang.Error(4, why);
	};
	return width;
}

fn main() -> int
{
	let width = load("cave", "0") catch e {
		io.println(f"{e}");
		io.println(f"from {e.at.function}");
		yield 80;
	};
	io.println(f"width {width}");
	return 0;
}
```

```text output
level.width_of said: a level is at least 1 wide
error 4: level cave: a level is at least 1 wide
from level.load
width 80
```

`load` knows the name of the level and `width_of` does not. So `load` fails with a new error that holds both, and that error has an origin of its own. `lang.Error` needs no import, and the 4 is a code of your choice. The error copies the text, so the `defer` can delete `why`. When you need no code, `fail f"level {name}: {e.message}";` does the same in one line.

`f"{e}"` writes the whole error, with the trace when it has one.

Show `e.message` to the user of a program, and write `f"{e}"` and `e.at` to its log. A release program keeps no trace until you start it with `--anti.backtrace`.

Cost: a new error copies 64 bytes for its origin, in every build. A trace takes two more blocks of the heap and a walk over the calls. A call that succeeds pays nothing for either.

### What you know

A Java exception captures its stack trace when it is constructed, in every build, and prints it with the names of the methods. A C++ exception carries no position. `std::stacktrace` of C++23 and `backtrace()` of glibc capture addresses on request, and the names come from debug information. C has `errno`, which names no place.

### The feature

Every error carries its origin. The first `fail` that gives an error writes the position of that `fail` into the field `at`. The field is a `SourceLocation` with the file, the line, the column, the function and the module. A later `fail` of the same error, such as `fail e;` in a handler, leaves the origin as it is.

The text of an error is `error N: message`, or the message alone when the code is 0. `f"{e}"` writes it, through the function `to_text` that every class has, and `e.print()` writes it to the standard error. An error with a `cause` writes the text of the cause on a line of its own below its own. The text names no position, which a program reads from `e.at`. A class below `Error` may replace `to_text`, and `print` and `catch fatal` then write its text.

A handler that wants to say more fails with a new error. It takes the code of the caught error and puts `{e.message}` into its own message, as `load` does below. The new error has an origin of its own.

The `cause` holds a second error that the program made itself. The library sets it as well: a `json.ReadError` has the error of a `read_json` below it. A handler reads the chain through `e.cause`, and the chain ends with the error.

```anti
//! name: cause
import anti.io;

fn save(room: int, need: int) may fail
{
	if room < need {
		let e = alloc lang.Error(5, "cannot save the level");
		e.cause = alloc lang.Error(28, "the disk is full");
		fail e;
	}
}

fn main() -> int
{
	save(10, 64) catch e {
		io.println(f"{e}");
		if let below = e.cause {
			io.println(f"the code below is {below.code}");
		}
	};
	return 0;
}
```

```text output
error 5: cannot save the level
error 28: the disk is full
the code below is 28
```

The caught error is no such cause, since its handler deletes it.

```anti refused
//! error: `e` outlives its `catch`
fn low() -> int may fail
{
	fail "low";
}

fn high() -> int may fail
{
	return low() catch e {
		let above = alloc lang.Error(2, "high");
		above.cause = e;
		fail above;
	};
}
```

Use `{e.message}` to wrap an error and `{e}` to show or log one. `{e}` is the whole text. In a message it repeats the code, and in a dev build it puts the frames of the caught error there as well.

An error may also carry a stack trace, the return addresses of the calls that led to the `fail`. The trace is captured at the first `fail`, together with the origin, when backtraces are on. They are on in a dev build and off in a release build. A release program turns them on with the option `--anti.backtrace` on its command line, without being built again. [Chapter 15]({{% relref "15-runtime-options" %}}) describes the options of the runtime.

A trace holds raw frames: an address, and the module it lies in with its build id and its base address. The text of the error holds them after the causes in that raw form. A dev build adds the function of each frame, and its file and line where they are known. On Windows it adds nothing. `anti symbols resolve` of [chapter 18]({{% relref "18-the-tool" %}}) turns the trace of a release build into names and lines, from the symbols archive of that build. A dev build writes no such archive, so the command cannot read its traces. `symbolize()` gives the names and the lines to the program itself.

`lang.StackTrace.capture()` takes a trace anywhere, in any build, and the program deletes it. `capture(skip)` leaves out the `skip` innermost frames. Its `frames` are the raw frames, and `text()` gives the raw form in every build. `symbolize()` reads the name of the function of each frame from the symbol table of the program. In a build with `-g` it reads the file and the line as well. On macOS a build that runs beside the program writes those files again, and `symbolize()` may then give a line of the new source.

```anti
//! name: origin
import anti.io;
import anti.text;

fn half(n: int) -> int may fail
{
	if (n & 1) != 0 {
		fail alloc lang.Error(7, "odd");
	}
	return n >> 1;
}

fn load(n: int) -> int may fail
{
	let h = half(n) catch e {
		let why = text.format(f"cannot load: {e.message}");
		defer delete(why);
		fail alloc lang.Error(e.code, why);
	};
	return h;
}

fn main() -> int
{
	let v = load(3) catch e {
		io.println(f"{e}");
		io.println(f"at {e.at.line}:{e.at.column} in {e.at.function}");
		yield 0;
	};
	io.println(f"sizes: SourceLocation {size_of(lang.SourceLocation)}, StackTrace {size_of(lang.StackTrace)}, RawFrame {size_of(lang.RawFrame)}");
	return v;
}
```

```text output
error 7: cannot load: odd
at 17:3 in origin.load
sizes: SourceLocation 64, StackTrace 40, RawFrame 48
```

The page builds this program in release mode, so the text holds no trace. The line numbers count the lines of the module that the test of this page builds, which has no blank lines between its items.

A dev build of the same program, made with `anti run` on macos-arm64, prints the trace of the new error. The addresses differ per run, and the path of the first module is shortened here.

```text
error 7: cannot load: odd
module 0 e0c252b305f302963ba11a8133afc0dd5c675888c24e8d15c59294a1ea9b4a5b 0x0000000104184000 dist/macos-arm64/dev/origin
module 1 - 0x00000001864a5000 /usr/lib/dyld
0x0000000104184db4 0+0xdb4 origin.load origin.anti:18
0x0000000104184e74 0+0xe74 origin.main origin.anti:25
0x000000010418be70 0+0x7e70 main
0x00000001864c54e4 1+0x204e4 start
```

A `module` line gives a number, the build id, the base address and the path. A frame line gives the address, then the number of its module and the offset in it. The function follows, and the file and line where the build knows them. The frames are `load`, `main`, the entry of the runtime and the loader of the system. `half` is not among them, since the trace starts where the new error failed.

The `function` of an origin is the full name of the function that holds the `fail`. An anonymous function is named after the function around it and its number. A copy of a generic carries its type arguments, and a function of a class names its class.

```anti
//! name: fnames
import anti.io;

class Inner
{
	pub fn check(self, n: int) -> int may fail
	{
		if n < 0 {
			fail "inner";
		}
		return n;
	}
}

class Outer
{
	pub fn run(self, n: int) -> int may fail
	{
		let i = Inner { };
		return try i.check(n);
	}
}

fn first<T>(x: T) -> T may fail
{
	fail "generic";
}

fn call(f: fn() -> int may fail) -> int may fail
{
	return try f();
}

fn show(e: *lang.Error)
{
	io.println(e.at.function);
}

fn main() -> int
{
	let a = first(3) catch e {
		show(e);
		yield 0;
	};
	let b = call(fn() { fail "anonymous"; }) catch e {
		show(e);
		yield 0;
	};
	let o = Outer { };
	let c = o.run(-1) catch e {
		show(e);
		yield 0;
	};
	return a + b + c;
}
```

```text output
fnames.first<int>
fnames.main.0
fnames.Inner.check
```

### How antic builds it

The code after each `fail` writes the origin, as the first section shows. It is a load of `at.line`, a compare with 0 and, for a new error, a copy of a constant `SourceLocation` of 64 bytes. The constant is data of the module, one per `fail`. An error that already has a line skips the copy and the rest.

Whether a trace follows is decided at run time by `anti_rt_backtrace_on`. It reads two words, the flag that `--anti.backtrace` sets and the constant `anti_rt_backtrace_default`, and a trace follows when either is set. The whole-program pass writes the constant into every program that can fail: 1 in a dev build, 0 in a release build. A library is therefore compiled once and serves both.

The capture is `StackTrace.capture`, a function of `anti.lang`.

- It reserves 64 addresses, 512 bytes, in its frame.
- It calls `anti_rt_trace_walk`, which fills them with return addresses. On Linux and macOS the walk follows the chain of frame records from its own frame. Every function that calls another keeps a frame record, in both modes, so the walk needs no unwind tables. On Windows it unwinds through the unwind data of each function.
- It allocates the `StackTrace`, 40 bytes, and an array of one `RawFrame` of 48 bytes per frame.
- It calls `anti_rt_trace_frame` once per frame, which finds the module of the address, its base and its build id.

No name is looked up at the capture. `symbolize` and `anti symbols resolve` do that later, and only for a trace that is read. So does a dev build when it writes an error.

```llvm excerpt=travel target=linux-x86_64 mode=dev
declare noundef ptr @anti.lang.StackTrace.capture(i64 noundef) #1
...
declare noundef i8 @anti_rt_backtrace_on() #1
```

The module of a function that fails declares the two functions it calls. A function that walks the stack and skips frames by count stays out of line, as [chapter 5]({{% relref "05-functions" %}}) says. The first frame of the trace is therefore the function with the `fail`.

In a release build `opt` inlines small functions, and an inlined function has no frame. A trace of a release build lists the functions that still have one.

Where it lives: `lower_fail` of `src/antic/lower_error.c` writes the origin and the question. `anti_rt_backtrace_on` is in `src/rt/backtrace.c`, and `whole_write_backtrace_default` of `src/antic/whole_tables.c` writes the default. `StackTrace` is in `src/std/anti/lang.anti`. `anti_rt_trace_walk` is in `src/rt/platform_posix.c` and `src/rt/platform_windows.c`, and `anti_rt_trace_frame`, `anti_rt_trace_write`, `anti_rt_trace_name` and `anti_rt_trace_symbolize` are in `src/rt/trace.c`.

### What it costs

| Cost | Dev | Release | Release with `--anti.backtrace` |
|---|---|---|---|
| The origin, at the first `fail` | one load, one compare, a copy of 64 bytes | the same | the same |
| The question | one call of `anti_rt_backtrace_on`, at most two loads | the same | the same |
| A later `fail` of the same error | one load, one compare, one branch | the same | the same |
| The capture | one per new error | none | one per new error |
| Stack used by a capture | 512 bytes | 0 | 512 bytes |
| Runtime calls of a capture | one `anti_rt_trace_walk`, one `anti_rt_trace_frame` per frame | 0 | the same as dev |
| Heap allocations of a capture | 2: 40 bytes, and 48 bytes per frame. The first capture that meets a module makes a few more | 0 | the same as dev |
| Frames kept | at most 64, the innermost | 0 | at most 64 |
| Bytes in the error | 64 for the origin, 8 for the pointer to the trace | the same | the same |
| Read-only data | 64 bytes per `fail` statement | the same | the same |

An error with a trace of 10 frames takes four heap blocks. The error has 112 bytes and its message a block of its own, the trace has 40 and the frames 480. Without a trace it takes two. A module is the executable or a library it loads. The first trace that meets one also keeps its path and build id on the heap until the program ends. Later traces use them again.

The walk reads two words per frame, and `anti_rt_trace_frame` asks the loader for the module of each address. A program that fails in a loop pays the capture at every new error in a dev build. A release build without `--anti.backtrace` drops the capture and leaves the origin.

The text of an error is formed each time `f"{e}"`, `to_text` or `print` writes it, and the error keeps none. It goes to its sink piece by piece and takes no heap block, frames included. `print` gathers it in 1024 bytes of the stack, so an error prints when the heap is full. An error that is handled without being printed never forms a text.

The choice is a setting of the run, not a form of the source:

- The origin costs 64 bytes of read-only data per `fail` and a copy at each new error, in every build. It names the place, which is enough for an error that a handler reads.
- A trace costs a walk of the stack and two heap blocks per new error. A dev build always pays it.
- A release run pays no trace until `--anti.backtrace` asks for it, without a new build.
- `lang.StackTrace.capture()` takes a trace at a place of the program's choosing, in any build, at the same cost as a capture of a `fail`.

### Pitfalls

For a Java programmer:

- A release build captures no stack trace by default. The origin, one position, is always there.
- A trace is raw addresses, and a dev build names them when it prints. A program gets the names from `symbolize()`. For a release build they also come afterwards, from `anti symbols resolve` and the symbols archive.
- The origin is where the error was first failed, not where it was constructed. `alloc lang.Error(1, "text")` on one line and `fail` on another gives the line of the `fail`.

For a C programmer:

- The position costs no macro. `fail` writes it.
- Frame records are kept in release builds as well, so a trace works without debug information. A leaf function keeps none.
- A trace ends at the first C frame that has no frame record.

For a C++ programmer:

- `fail e;` in a handler keeps the first origin and the first trace. The path of the rethrow is not recorded.
- A wrapped error has an origin and a trace of its own, and its text holds the trace of the outermost error alone.
- Inlining removes frames from the trace of a release build. A build with `-g` records the inlined calls for a debugger, and [chapter 20]({{% relref "20-targets" %}}) describes it.

## assert and the dev checks

### In short

`assert` states what must be true at a line if the program is right. A dev build tests it and stops with the line when it is false. A dev build tests more by itself, such as an index past the end or a sum that does not fit. A release build does none of this.

```anti
//! name: average
import anti.io;

fn average(marks: []int) -> int
{
	assert(marks.len > 0, "an average needs a mark");
	let sum = 0;
	for m in marks {
		sum += m;
	}
	return sum / marks.len;
}

fn main() -> int
{
	let marks = [7, 9, 5];
	io.println(f"average {average(marks[0..marks.len])}");
	return 0;
}
```

```text output
average 7
```

Call `average(marks[0..0])` in a dev build, and the program stops with `trap: assertion failed: an average needs a mark`, the file and the line. The mistake is in the caller, and the message leads you there. Without the `assert` the check of the division would stop it one step later.

Use `assert` for mistakes of the programmer. Never use it for input, since a release build goes on past a wrong value. Test input with an `if` and a `fail`.

Cost: a compare and a branch for each assertion and each check in a dev build. A release build holds nothing of them.

### What you know

`assert(c)` of C and C++ is a macro that vanishes under `NDEBUG`, with its argument. Java's `assert` runs only under `-ea`. Java checks every array index and every cast in every build. C and C++ check nothing, and a wrong index or a signed overflow is undefined behaviour.

### The feature

`assert(cond);` and `assert(cond, "message");` test a `bool`. The message is a string literal. When the condition is false the program prints a trap with the message and the place, and aborts. Without a message it prints the text of the condition.

A dev build keeps every assertion and a release build drops every one, with its condition. A condition that calls a function is therefore the warning `assert-call`, since a release build would not run the call.

A dev build also inserts checks around operations that can go wrong. Each prints a trap with the operation, the values and the place, and aborts.

| Check | Fails when | Chapter |
|---|---|---|
| Bounds | an index is not below the length of an array, a slice or a `str`, or a part `xs[lo..hi]` reaches past its length | 12 |
| Overflow | a signed `+`, `-` or `*` leaves the range of its type, the least value is divided by -1 or its remainder by -1 taken, or unary `-` negates it | 3 |
| Narrowing | a conversion with `as` loses the value, or the integer type cannot hold the float | 3 |
| A `char` | a conversion to `char` gives a surrogate or a value past `0x10FFFF` | 3 |
| Division | the divisor of `/` or `%` is zero | 3 |
| Shift | a shift count is below zero or not below the width of the type | 3 |
| Bitfield | a write or a compound assignment gives a bitfield a value its width does not hold | 8 |
| Enum | a number converted to an enum names none of its values | 8 |
| Changed collection | a collection changed its size while a `for` walks it | 4 |

A trap of these checks has one form, `trap: <check> at <file>:<line>:<column>`, and the values stand in the check. That first line names your file and line. The frames of the stack follow it, one for each call with its function. On Windows they are addresses alone. Text that waits in the standard output is written before the trap. It is lost where another thread holds that stream for more than a second. Where the text goes to a pipe that is full and that nobody reads, the trap waits for the reader. You need the frames when the place lies in a file of the library. The section on [List]({{% relref "16-collections#list" %}}) in chapter 16 shows how to get from there to your own line. `anti symbols resolve` cannot read the frames, since a dev build writes no symbols archive. Four of the checks read:

```text
overflow in /: left -9223372036854775808, right -1
value out of range for char: value 55296
value out of range for the 3 bits of a: value 9
slice end out of bounds: index 5, length 3
```

Later chapters add checks of their own. They cover the count of `alloc [n]T`, a stale handle such as a closed file, and a zero table pointer before a dispatch. A lock that the thread holds already and a `send` on a closed channel are checked too. A release build keeps the checks of a stale handle and of that `send`. Their messages name no place. The frames show it, and a release program prints them only with `--anti.backtrace`. "Checks of a release build" of [chapter 21]({{% relref "21-performance" %}}) lists the checks with what a release build does with each.

No option of antic keeps an assertion in a release build, or a check that a dev build alone has. The build of the program decides for every module in it, the standard library included.

```anti
//! name: asr
import anti.io;

export fn checked(n: int) -> int
{
	assert(n >= 0, "n is not negative");
	assert(n < 1000);
	return n +% 1;
}

fn main() -> int
{
	io.println(f"checked {checked(-5)}");
	return 0;
}
```

```text output
checked -4
```

The page builds the program in release mode, where the first assertion is gone and `checked(-5)` returns -4. A dev build of it prints `trap: assertion failed: n is not negative at asr.anti:6:9`, then the frames, and aborts.

The checker refuses each of the following.

```anti refused
//! error: this `assert` condition calls a function, which a release build does not run [assert-call]
fn next(n: int) -> int { return n + 1; }

fn main() -> int
{
	assert(next(1) > 0);
	return 0;
}
```

```anti refused
//! error: the message of an `assert` is a string literal
let reason = "positive";
assert(1 > 0, reason);
```

```anti refused
//! error: expected `bool`, found an integer literal
assert(1);
```

The first is a warning, which a release build refuses and a dev build prints.

### How antic builds it

An assertion and a check are a compare and a branch. The branch leads to a block that calls the runtime, which prints the message and aborts. A program that passes runs the compare and a branch that is not taken. Where the mode drops them, nothing of either is left in the program.

Lowering writes both in both modes, each as a branch into a block that ends in `unreachable`.

```ir excerpt=asr target=linux-x86_64 mode=dev
export fn asr.checked(%0: i64) -> i64 {
b0:
    %1 = sge i8 %0, 0
    branch %1, b2, b1
b1:
    %2 = addr @asr.0
    call void @anti_rt_assert_failed(%2, 48)
    unreachable
b2:
    %3 = slt i8 %0, 1000
    branch %3, b4, b3
b3:
    %4 = addr @asr.1
    call void @anti_rt_assert_failed(%4, 39)
    unreachable
b4:
    %5 = add i64 %0, 1
    ret i64 %5
}
```

`b0` is the first condition. `b1` is its failure block: the address of the text, which the compiler built with the place in it, and the length 48. `anti_rt_assert_failed` writes the trap to the standard error and calls `abort`. A check has the same form with `anti_rt_check_failed`, which takes the text, a kind and the two values it prints. A float that an integer type cannot hold goes to `anti_rt_float_check_failed`, which takes the text and the float.

The driver then decides per build. Where assertions are off it replaces each branch into an assertion block with a jump to the other side. The ordinary passes then remove the block, the call, the text and the condition. It does the same for the check blocks where checks are off.

```llvm excerpt=asr target=linux-x86_64 mode=release
define internal noundef i64 @checked(i64 noundef %p0) #0 {
b0:
  %v1 = add i64 %p0, 1
  ret i64 %v1
}
```

The release function is the addition alone. The module holds no compare of `n`, no text and no declaration of `anti_rt_assert_failed`.

A failed check or assertion ends the program with `abort`, which raises `SIGABRT` on Linux and macOS. No `defer` runs and no error is made, so a handler cannot catch it.

Where it lives: `assert_branch` and the `STMT_ASSERT` case of `src/antic/lower_stmt.c` write an assertion, and `src/antic/lower_check.c` the checks. `optimize_drop_failures` of `src/antic/optimize.c` drops them, called from `back_end` of `src/antic/driver.c`. `anti_rt_assert_failed` and `anti_rt_check_failed` are in `src/rt/check.c`. Both end in `anti_rt_trap` of `src/rt/trap.c`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| An `assert` | its condition, one branch | nothing: the condition is removed too |
| A check | one compare or one overflow flag, one branch | nothing |
| A failed one | one call that does not return | none exists |
| Read-only data | one text per assertion and per check site | none |
| Heap allocations | 0 | 0 |
| Locks and atomic operations | 0 | 0 |

Each failure block is `cold`, so the compare and a branch that is not taken are all that the passing path runs.

A release build gives up the stop. Without the bounds check an index past the end reads or writes other memory. Without the overflow check a signed overflow wraps. [Chapter 3]({{% relref "03-values" %}}) states what each arithmetic operation does without its check, and [chapter 12]({{% relref "12-memory" %}}) what an index does.

The forms that state a condition:

- `assert(c)` states a fact of the program's own logic. It costs a compare and a branch in a dev build and nothing in a release build.
- `if !c { fail "..."; }` tests a condition that a run can break, such as its input. It stays in every build, costs the same compare and branch, and hands the caller an error to handle.
- The checks of dev mode cover the operations themselves. A program that needs a bound in production tests it with an `if`.

### Pitfalls

For a Java programmer:

- A release build checks no index and no cast. The checks belong to dev mode and to tests.
- A failed check ends the program. It is no exception, and no handler sees it.
- An assertion is on by default in a dev build, without a flag such as `-ea`.

For a C programmer:

- An assertion with a call in its condition is refused in a release build, so a side effect cannot vanish with it.
- The condition of an `assert` is a `bool`. `assert(p)` on a pointer is written `assert(p != none)`.
- A dev build defines what C leaves undefined: a wrong index or an overflow stops with the line and the values.

For a C++ programmer:

- The checks are instructions of the compiled function, and one option of the build removes all of them. No checked library stands behind them.
- An assertion that fails does not unwind. `defer` statements and destructors do not run.
- `assert` takes no formatted message. The message is one literal, built into the read-only data.

## Warnings and allow

### In short

A warning points at code that compiles and is probably wrong. A dev build prints it and goes on, and a release build refuses the program. Fix the code, or write `allow` with the name of the warning and your reason.

```anti
//! name: quiet
import anti.io;

interface Log
{
	fn write(self, line: str) may fail;
}

class Lines implements Log
{
	room: int = 1,

	pub fn write(self, line: str) may fail
	{
		if self.room == 0 {
			fail "the log is full";
		}
		self.room -= 1;
		io.println(f"log: {line}");
	}
}

class Silent implements Log
{
	pub fn write(self, line: str) may fail
		allow(never-fails, "the interface says that a log may fail")
	{
	}
}

fn report(log: *Log)
{
	for line in ["started", "stopped"] {
		log.write(line) catch e {
			io.println(f"lost `{line}`: {e.message}");
		};
	}
}

fn main() -> int
{
	let lines = Lines { };
	let silent = Silent { };
	report(&lines);
	report(&silent);
	return 0;
}
```

```text output
log: started
lost `stopped`: the log is full
```

`Silent.write` says `may fail` and never does, which is the warning `never-fails`. Here the interface asks for it, so the code is right and the `allow` says why. Without that line a release build refuses the program.

An `allow` stands between the header of a function and its brace, on the line before a statement, or at the top of the file. The name stands in brackets at the end of each warning. An `allow` that silences nothing is a warning too, so none stays behind after the code changed. An error and a safety check cannot be silenced.

Cost: none in the program. A warning and its `allow` add no code.

### What you know

C and C++ compilers warn under flags such as `-Wall`, turn warnings into errors with `-Werror`, and silence one with `#pragma GCC diagnostic` or `-Wno-<name>` and a name that differs per compiler. Java's `javac` warns under `-Xlint` and silences with `@SuppressWarnings("name")` on a declaration, without a reason. In all three a warning is advice, and a build goes on.

### The feature

antic reports two kinds of finding with a name. A warning points at code that compiles and is likely wrong. A safety check refuses code that would be wrong at run time. Each prints its name in brackets at the end of its message: `` `e` shadows the outer `e` [shadowed-catch] ``. An error has no name. Nothing silences an error or a safety check.

| Name | Kind | Reports | Chapter |
|---|---|---|---|
| `never-fails` | warning | a `may fail` function with no `fail` and no `try` | 6 |
| `shadowed-catch` | warning | the name a `catch` binds hides a variable of an outer scope | 6 |
| `assert-call` | warning | an `assert` condition calls a function, which a release build does not run | 6 |
| `unused-allow` | warning | an `allow` that silences nothing | 6 |
| `nothing-exported` | warning | `--lib static` of a module that exports nothing | 17 |
| `single-segment-path` | warning | a library whose module path has one segment | 18 |
| `pattern-verb` | warning | an `(*ACCEPT)` or a `(*THEN)` of a pattern where PCRE2 may lose it | 3 |
| `escaping-local` | safety check | a reference to a local that would outlive it | 11 |

A dev build prints a warning and goes on, and antic exits with 0. A release build refuses every warning as an error with the same message and name, so a program that compiles in release mode has none. `--warnings-as-errors` gives a dev build the same rule, and `anti check` passes it. A safety check refuses the program in every build.

`allow(name, "reason")` silences a warning. The reason is a text that is not empty, and it stays in the source for the next reader. A clause covers a range of the source and stands at one of three levels.

| Level | Where it stands | What it covers |
|---|---|---|
| statement | on the line before a statement | that statement, a block statement with its body |
| declaration | last in the header of a function, a class, an interface, a struct, a union or an enum, before its brace | the declaration, from its first word to its closing brace |
| file | at the top of the module, among the imports, ended by `;`, as `allow(assert-call, "reason");` | every line of the file |

A clause silences a finding of its name whose position it covers. A clause that covers none is the warning `unused-allow`, reported only when the check of its name ran in this build. `nothing-exported` runs under `--lib static`, and `single-segment-path` under `-c`. A clause in a `tests` block goes with the block, so a build that drops the block reports nothing of it.

The word is contextual. Before a statement, `allow(...)` followed by `;` or by more of an expression, such as `.` or an operator, is a call of a function named `allow`.

```anti
//! name: clauses
import anti.io;

fn close_it(n: int) may fail
	allow(never-fails, "an implementation of the contract may fail")
{
	if n < 0 {
		return;
	}
}

fn reuse(e: int) -> int
{
	allow(shadowed-catch, "the handler reads the error alone")
	close_it(e) catch e {
		return e.code;
	};
	return e;
}

fn main() -> int
{
	io.println(f"reuse {reuse(4)}");
	return 0;
}
```

```text output
reuse 4
```

The program builds in release mode, which refuses every warning, so each clause silences a finding that is there. The clause in the header of `close_it` covers the function, and the one in `reuse` the call statement.

A release build refuses each of the following. The first two are warnings that a dev build prints.

```anti refused
//! error: `allow(never-fails)` silences nothing [unused-allow]
fn half(n: int) -> int
{
	allow(never-fails, "nothing here fails")
	let h = n / 2;
	return h;
}
```

```anti refused
//! error: `close_it` may fail and never does [never-fails]
fn close_it(n: int) may fail
{
	if n < 0 {
		return;
	}
}
```

```anti refused
//! error: `escaping-local` is no warning, and `allow` silences a warning alone
fn half(n: int) -> int
{
	allow(escaping-local, "a safety check is an error")
	let h = n / 2;
	return h;
}
```

```anti refused
//! error: the reason of `allow(never-fails)` is empty
fn close_it(n: int) may fail
	allow(never-fails, "")
{
	if n < 0 {
		return;
	}
}
```

```anti refused
//! error: `allow` stands before a statement, last in a declaration's header or at the top of the file
class Box
{
	n: int allow(never-fails, "a field takes no clause"),
}
```

A name that names nothing gets the same message, as `no-such-name` is no warning. A clause of the whole file that stands after an item is refused with `a clause of the whole file stands at the top of the module`.

### How antic builds it

A clause changes no code, and neither does a warning. The checker writes each finding with its position and its name. A pass after the checker compares the positions with the ranges of the clauses and drops each finding that a clause of its name covers. A release build then turns every warning that is left into an error. What runs is the code that the program says, with or without the clause.

The function `close_it` keeps the form of a function that may fail, although no path fails.

```ir excerpt=clauses target=linux-x86_64 mode=dev
fn clauses.close_it(%0: i64) -> ptr {
b0:
    %1 = slt i8 %0, 0
    branch %1, b1, b2
b1:
    ret ptr 0
b2:
    ret ptr 0
}
```

Both paths return a null error pointer, `ret ptr 0`. Every caller still tests that pointer after the call, as the first section of this chapter shows. The warning `never-fails` therefore points at a compare and a branch per call that never finds an error. The `allow` keeps that cost where an implementation of an interface may fail and another does not.

Where it lives: `src/antic/warnings.c` holds the one table of the names, the pass that applies the clauses, `warnings_apply`, and `warnings_promote`, which turns the warnings into errors. The parser records each clause and its range. `diagnostics_warn` of `src/antic/diagnostic.c` writes a warning, and `docs/notes/warnings.md` gives the meaning and the fix of each name.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A warning | a line on the standard error, and antic exits with 0 | the build is refused |
| A safety check | the build is refused | the same |
| A clause | no code and no data | the same |

A clause costs nothing at run time. The finding it silences may cost something, as `never-fails` does. The choice for each finding:

- Fix the code where the finding is right. Each row of the table names a defect or a cost.
- `allow` where the program is right and the warning cannot see why, with the reason that it can.
- `--warnings-as-errors` on a dev build, as `anti check` does, finds before a release build what that build would refuse.

### Pitfalls

For a Java programmer:

- A warning stops a release build. No release program carries a warning.
- `allow` takes a reason, and an empty one is refused. `@SuppressWarnings` takes none.
- A clause that silences nothing is itself a warning, so a stale `allow` does not stay.

For a C programmer:

- No flag selects the warnings. Each is on in every build, apart from `nothing-exported` and `single-segment-path`, which run when you build a library.
- A clause names one finding and covers one statement, one declaration or the whole file. No pragma turns a warning off for the rest of the file from where it stands.

For a C++ programmer:

- A safety check is not a warning. It refuses every build until the code is right.
- The names are the same on every target and in every build, since one compiler gives them.
