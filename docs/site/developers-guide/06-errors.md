---
title: "Errors"
description: "How a function reports that it failed, how you handle the error, how you find out where it happened, and how assert and warnings help you find mistakes."
summary: "How a function reports an error with `may fail` and `fail`, and how you handle it with `try` and `catch`. Also: the origin of an error, stack traces, `assert`, the checks of a dev build, and warnings. Each section shows how the compiler does it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 60
tags: [compilers, programming-languages]
keywords: [errors, may fail, fail, try, catch, stack trace, error origin, assert, dev checks, warnings, allow]
---

Things can go wrong while a program runs. A file is missing, a text that should be a number contains letters, or a value is too large. This chapter shows how a function reports that it failed, and how the code that called it reacts. It also describes the checks that find mistakes in your own program.

Each section starts with a part called "In short". It says what the feature is for, shows a small program and tells what the feature costs. If you are learning the language, read those five parts first. The parts after them contain every rule, what the compiler makes of your code, and the exact cost. You can come back to them when you need them.

| You want to | Section |
|---|---|
| write a function that can fail | [Failing functions](#failing-functions) |
| pass an error on to the caller, or handle it | [Handling an error with try and catch](#handling-an-error-with-try-and-catch) |
| find out where an error came from | [Finding where an error came from](#finding-where-an-error-came-from) |
| stop the program at a mistake in your own code | [assert and the checks of a dev build](#assert-and-the-checks-of-a-dev-build) |
| understand a warning, or silence one | [Warnings, and how to silence them](#warnings-and-how-to-silence-them) |

Not every problem is an error in this sense. Anti has a different solution for each kind of problem. Which one you need depends on who has to do something about it:

| What happened | Use |
|---|---|
| a value is missing, and that is normal | the type `?T` of [chapter 7]({{% relref "07-optionals" %}}) |
| the work failed, and the caller must know why | `may fail` and `fail` |
| your program contains a mistake | `assert`, and the checks of a dev build |
| the program cannot continue | `catch fatal`, or a function that returns `never`, see [chapter 5]({{% relref "05-functions#never-functions-that-do-not-return" %}}) |

Three rules apply to the whole chapter:

- A function that can fail says so in its declaration.
- Every call of such a function says what happens when it fails. You cannot forget an error, because the program then does not compile.
- An error is destroyed when it has been handled.

An error in Anti is an object on the heap, the part of memory for data that must stay after a function returns. A function that fails returns a pointer to the error. After each call the program checks this pointer with one comparison and one branch, which is a jump that depends on the comparison. A call that succeeds costs little more than this check.

This is different from exceptions in Java and C++. With an exception, hidden code goes back through all the calling functions to look for a handler. That is called unwinding the stack. Anti does not do it.

## Failing functions

### In short

You mark a function that can fail with `may fail`, after the result type. Such a function ends in one of two ways. With `return` it returns a result. With `fail` it returns an error. An error contains a message for people to read, and a code that the program can check.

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

The program sells tickets. The second order asks for 0 tickets and the third for more than there are, so `left_after` fails for both.

The `catch` after the call says what to do with the error. Without it, the compiler gives an error. After a failed call `free` still has its old value, because a call that fails returns no result.

Use `fail` when the caller needs to know what went wrong. If it is normal that there is no answer, return a `?T` instead. An example is a function that looks up a name in a list that may not contain it.

Cost: a call that succeeds takes one comparison and one branch. It also has one extra argument, the address where the function stores its result. A call that fails reserves heap memory twice: 112 bytes for the error, and memory for its message. The handler frees both. A dev build also adds a stack trace, which is described in [a later section](#finding-where-an-error-came-from).

### Compared with Java, C and C++

Java and C++ throw an exception. The exception leaves the function, and then every calling function, until a handler catches it. For this the compiler writes tables, and a part of the runtime called the unwinder reads them. A call without an exception therefore costs no extra instruction, but a throw has to search for the handler.

In C a function returns a code or sets `errno`. The caller has to check it, and can forget to.

### All the rules

You mark a function that can fail with `may fail`, after the result type. `return v;` ends the function with a result. `fail e;` ends it with an error, and then there is no result. The error `e` has the type `*Error`.

There are short forms of `fail` for when you only have a text:

- `fail "text";` means the same as `fail alloc lang.Error(0, "text");`.
- `fail reason;` accepts any other `str`, such as a variable.
- `fail f"no file {path}";` accepts a text with values filled in.

In all three cases the code of the error is 0.

`Error` is a class of the module `anti.lang`. You write its name as `lang.Error`, and you do not have to import the module. Its `construct`, the function that runs when the object is made, takes the code and the message. A handler can read these fields:

| Field | Contains |
|---|---|
| `code: int` | a number that the program can check |
| `message: str` | one line of text, which belongs to the error |
| `cause: ?*Error` | another error that led to this one, or `none` |
| `at: SourceLocation` | the place of the first `fail` with this error |

You can also declare your own class of errors, for example to add fields. The class inherits `lang.Error`. Its `construct` first passes the code and the message to `self.super.construct`. A handler uses `as?` to find out whether an error is of your class. [Chapter 9]({{% relref "09-classes" %}}) describes classes, inheritance and `as?`.

When you call a function that may fail, you handle the error at the call. With `try` you pass the error on, and with `catch` you handle it. If you write neither, the compiler gives an error. [The next section](#handling-an-error-with-try-and-catch) describes both.

Only the words `may fail` make a function one that can fail. A function without them can also have the result type `*Error` or `?*Error`. It then returns the error as an ordinary value, and the call needs no handler.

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

`report(12)` succeeds. Half of 12 is 6, and half of 6 is 3.

`report(6)` fails. The first call of `half` in `quarter` returns 3, and the second call fails because 3 is odd. `quarter` passes the `Odd` error on to `report` with `try`. The handler in `report` prints the fields of the error. Then `yield -1` gives `q` the value -1 in place of the missing result.

`report(-4)` fails in the first call of `half`. That error comes from `fail "negative"`, so its code is 0 and it is not an `Odd`.

The last line shows the sizes. An `Odd` is 8 bytes larger than an `Error`, because of its field `value`.

The message of an error belongs to the error and is stored on the heap. An empty message, as in `fail "";`, needs no heap memory. Whether the text is copied depends on how you make the error:

- `lang.Error(code, message)` copies the text. `fail` with a `str` does too, also when the text is written directly in the program.
- `fail f"..."` makes no copy. The text is written directly into the memory that the error then keeps.

When the error is deleted, it frees its message and deletes the error in `cause`.

The class `os.SystemError` of the module `anti.os` is for errors of the operating system, such as a file that does not exist. It inherits `lang.Error`. Its `code` is the error number of the system. You can make one in two ways:

- `alloc os.SystemError(code, subject)` makes an error for a number that you have. The message is the text that the system has for this number. In front of it come `subject` and a colon, unless `subject` is empty. The module `anti.fs` uses the path of the file as the subject.
- `os.SystemError.from_errno(subject)` makes an error from `errno`, the variable in which C functions store their error number. Call it directly after the C function that failed. You may leave out `subject`.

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

The C function `fopen` cannot find the file. It returns `none` and sets `errno` to `ENOENT`, which is 2 on all six targets. `open` then fails with a `SystemError` for that number. In `main` the handler uses `as?` to check that the error is a `SystemError`. `yield none` then makes `f` equal to `none`, so the program prints `file false`.

The compiler does not accept the following programs. The first line of each shows the message.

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

The fourth message is a warning with the name `never-fails`. A dev build prints it and continues. A release build does not accept any warning.

### How the compiler implements it

The compiler turns a function `f(args) -> R may fail` into the C function `?*Error f(args, R *out)`. A C function can return only one value, and here that value is the error, or null if there is none. The result therefore goes back to the caller in another way:

- The caller reserves a place for the result in its own stack frame. A stack frame is the block of memory in which a function keeps its local data while it runs.
- It passes the address of this place as the last argument, `out`. This address is called the out pointer.
- The function writes its result to that address.

In the program below, `half` can fail, `quarter` passes the error on, and `report` handles it.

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

The next excerpts show the IR of these functions. IR stands for intermediate representation: the form in which the compiler keeps your program between the source code and the machine code. `i64` is an integer of 64 bits, and `ptr` is an address. Names such as `%4` are values that the program calculates. `load` reads from memory, `store` writes to it, and `ret` returns from the function. A name such as `b3:` starts a block, which is a group of lines that run one after the other. `branch %12, b3, b5` goes to `b3` if `%12` is true, and to `b5` if not. The lines with `...` are places where the excerpt leaves something out.

The first excerpt is the part of `half` that fails.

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

`half` has two parameters: `%0` is `n`, and `%1` is the out pointer. The excerpt does the following:

- `fail "odd"` calls `Error.of_copy`, a private function of `anti.lang`. It reserves memory for the error, copies the text and returns the address of the error.
- The four lines from `%9` to `%12` read `at.line`, the line where the error was first failed, and compare it with 0. The line is 0 if no `fail` has used this error yet.
- In that case `b3` runs. It copies the position of this `fail`, which is a constant in the program, into the error. It also asks the runtime whether stack traces are on.
- If they are on, `b4` stores a stack trace. [A later section](#finding-where-an-error-came-from) describes positions and traces.
- `b5` ends the function with `ret ptr %8`, which returns the address of the error. Nothing is written through `%1`.

When `half` succeeds, it stores its result through `%1` and returns null. In the IR these are the lines `store i64 %N, %1` and `ret ptr 0`.

The next excerpt is `quarter`, which passes an error on in two places.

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

`%2` is the place in the stack frame for `h`. `quarter` passes its address to `half` as the out pointer. `%4` compares the returned pointer with null. If there is an error, `b1` runs. This is the `try`: it returns the same pointer to the function that called `quarter`. The error is not copied, and nothing about `quarter` is recorded in it.

If there is no error, `b2` continues with the value that `half` stored in `%2`. The second `try` consists of the same three lines: a call, a comparison and a branch. If that call succeeds too, `b4` runs. It writes the result to `%1`, the out pointer of `quarter` itself, and returns null.

The last excerpt is `report`, which handles the error.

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

`%1` is the place for `q`. The call and the comparison are the same as for a `try`. `b1` is the handler, and `%4` is `e`. `e.code` is read from the error at the position of that field. `yield -1` becomes the `store` of -1 into the place of `q`.

At its end the handler calls `anti_rt_delete`. It first does the teardown, which is the work that is needed when an object is destroyed. Here that is freeing the message. Then it frees the memory of the error itself. The program continues in `b2` with or without an error, and reads `q` there.

In machine code the check after each call takes two instructions. The next section shows them in a release build.

`SystemError.from_errno()` is a function of `anti.os`, written in Anti. It reads `errno` with `anti_rt_errno`, a function of the runtime. Then it reserves memory for the error and asks the runtime for the text that belongs to the number. The system writes that text into a buffer that the next such call may overwrite. The error therefore writes the subject and the text into its own memory, which it frees when it is deleted.

In the source of the compiler: `lower_fail` and `write_origin` of `src/antic/lower_error.c` write the code of a `fail`. `lower_handle_error` of the same file writes the check after a call. `lower_function` of `src/antic/lower_function.c` adds the out pointer, and `src/antic/header.c` writes the C form of a function that can fail. `Error` and its functions are in `src/std/anti/lang.anti`, and `SystemError` is in `src/std/anti/os.anti`. `anti_rt_delete` is in `src/rt/object.c`.

### What it costs

antic uses LLVM, a set of tools that turns IR into machine code. In this table and the ones after it, `opt` is the optimizer of LLVM, which runs in a release build. It can inline a function: copy its code to the place of the call, so that no call is left.

| What | In a dev build | In a release build |
|---|---|---|
| A call that does not fail | one extra argument, one comparison with null, one branch that is not taken, and one store of the result through the out pointer | the same, or nothing when `opt` inlines the function |
| `fail` with a new error | one `malloc`, which reserves heap memory, for the error and one for its message. Then one read of `at.line`, one comparison, one copy of 64 bytes, one call of `anti_rt_backtrace_on` | the same |
| `fail` when stack traces are on | also one stack trace, see the later section | off by default |
| `fail f"..."` | the text is written into memory that starts at 32 bytes and grows, and is not copied afterwards | the same |
| Each function that passes the error on | one comparison, one branch that is taken, and one return | the same |
| Handling the error | one call of `anti_rt_delete`: the teardown, which frees the message, and one `free` | the same |
| Memory of an error | 112 bytes on the heap, the message, and the fields that your own class adds | the same |
| `os.SystemError.from_errno(subject)` | one `malloc` of 112 bytes, the calls `anti_rt_errno` and `anti_rt_errno_text`, and memory for the message that starts at 32 bytes and grows. The error frees that memory | the same |
| Stack memory | 8 bytes for a result of 8 bytes | the same or none |
| Locks | 0 | 0 |
| Atomic operations, which are safe between threads but slower | 0 | 0 |
| Checks added by the compiler | none | none |

The executable contains no unwind tables for errors and no table of handlers. The compiler treats a function that may fail like any other function. The only differences are the out pointer and the check after the call.

So success is cheap and failure is more expensive, because an error reserves heap memory twice. If your function often has no result, and this is normal, return a `?T` as in [chapter 7]({{% relref "07-optionals" %}}). That reserves no memory. An example is a parser that tries one form after another until one fits.

### What to watch out for

For a Java programmer:

- You can see in the source which calls can fail. Each one has a `try` or a handler. An error cannot pass through a function that does not say `may fail`.
- An error is deleted at the end of its handler. If you need it longer, pass it on with `fail e;`, or put its code and message into a new error. The compiler does not let you store it.
- A `catch` does not name a type of error. You check the class inside the handler, with `e as? *Odd`.

For a C programmer:

- You cannot forget to check for an error, because a call without a handler does not compile.
- The function stores its result through the out pointer only when it returns null. After an error, nothing has been written there.
- A C program calls the function as `Error *f(args, R *out)`. [Chapter 17]({{% relref "17-c-interop" %}}) shows the header and how C handles an error.

For a C++ programmer:

- `may fail` is part of the type of a function, as `noexcept` is, but it means the opposite.
- There is no unwinding, so no destructor runs because of it. Instead each function runs its own `defer` statements when it returns with an error, as [chapter 4]({{% relref "04-flow" %}}) shows.
- An error is always an object on the heap. It is never a value that is thrown as a copy.

## Handling an error with try and catch

### In short

When you call a function that may fail, you choose between two reactions. `try` passes the error on to the function that called yours, so your function must be marked `may fail` as well. `catch` handles the error on the spot. The block after `catch` is called the handler. In it, `yield` gives the value to use in place of the missing result.

You can write such a call as a statement of its own, after `=` or after `return`. You cannot write it inside a larger expression. So store the result in a variable first, and then calculate with the variable.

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

The program reads three settings for the volume. `percent` does not know what should happen when a setting is wrong. It passes the error of `text.parse_int` on with `try`, and it makes an error of its own for a number that is out of range. `main` does know what to do. Its handler prints the message of either error and continues with a volume of 50.

A handler does not have to use `yield`. It can also leave with `return`, `break`, `continue`, or with a `fail` of its own.

With `catch fatal` the program prints the error and ends. This is useful in a small tool, or for a file that the program cannot start without.

Cost: one comparison and one branch for each call, whichever form you choose. If the handler runs, it also deletes the error.

### Compared with Java, C and C++

In Java and C++ you put a group of statements in a `try` block, and after it you list handlers for different types of exceptions. If a call is not inside a `try` block, its exception passes through your function. Nothing in the source shows this.

In C you check the returned code after each call with an `if`. Functions often use `goto` to share the code that cleans up.

### All the rules

A call of a function that may fail has one of these forms.

| Form | What it does |
|---|---|
| `try f()` | passes the error on to the caller of your function, which must be marked `may fail` |
| `f() catch e { }` | runs the handler, in which `e` is the error |
| `f() catch { }` | runs the handler without giving the error a name |
| `f() catch fatal` | prints the error and ends the program |

You can write such a call in four places: as a statement, as the value of a `let`, on the right of `=`, and after `return`. The arm of a `switch` counts as a statement, and the value of an `if let` counts as the value of a `let`. The compiler gives an error everywhere else, such as inside a calculation, a condition or an argument, or after `+=`. Store the result in a variable first, and use the variable. The same rule applies to `alloc T(args)` if the `construct` of `T` may fail.

`try` is only allowed in a function that may fail itself.

How a handler must end depends on the call:

- If the program uses the result of the call, the handler has to supply a value with `yield v;`. It can also leave the block with `return`, `break`, `continue` or `fail`.
- If the call has no result, the handler ends with `yield;`, or it runs to its closing brace. The same is true for a call that is a statement of its own, because its result is not used.

If the result can be `none`, a handler can end with `yield none;`. A failure then counts as a missing value.

`yield v` works like `let` with a value: `v` is copied. A call never returns an object of a class itself, so `v` is always a plain value or a pointer.

The error belongs to the handler, which deletes it wherever the handler ends. You can use the error inside the handler, but you cannot keep it. This has a few consequences:

- `delete(e)` and `return e` are not allowed. You cannot store `e` either, also not as the `cause` of another error.
- The same rules apply to `e as *Error` and to `x` in `if let x = e as? *T`, because they are the same object as `e`.
- `fail e;` is allowed. It passes the error on to the caller, and then the handler does not delete it. `fail x;` is not allowed, so write `fail e;` inside such an `if let` as well.
- The name `e` exists only inside the handler.

The text `e.message` is freed together with the error. The compiler does not let you keep it after the handler, as in `m = e.message;` or `return e.message;`. The check that finds this has the name `escaping-local`. If you need the text longer, make a copy with `text.copy(e.message)` of the module `anti.text`. You delete that copy yourself.

`catch fatal` ends the whole program, even when a worker calls it on another thread. No `defer` statement runs.

`try` belongs to one call. There is no block that catches the errors of more than one call. If one handler must handle the errors of a group of calls, put these calls in a function that may fail. Write `try` before each of them, and write one handler where you call that function. In the next example, `three` is such a function.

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

The program shows each kind of handler:

- `half(3)` fails because 3 is odd. The handlers give `b` the value 7 and `c` the value 8.
- `find(-1)` fails, and `yield none` makes `d` equal to `none`.
- `both(4)` succeeds, because 4 and 6 are even. The result is 2 + 3.
- `wrapped(3)` handles the error of `half` by failing with a new error, whose code is 9. The handler in `main` reads that code into `w`.
- In `three` the first call adds 4 to the total and the second call fails. The third call never runs. The handler in `main` then adds 1000.
- `half(1) catch { };` ignores the error.

The compiler does not accept the following programs.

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

The last message is the warning `shadowed-catch`, which stops a release build. [The last section](#warnings-and-how-to-silence-them) of this chapter describes warnings.

### How the compiler implements it

Every form starts with the comparison from the previous section. The forms differ in the block that runs when there is an error.

| Form | What the block does |
|---|---|
| `try` | runs the `defer` statements of the blocks that the function leaves, then returns the error with `ret` |
| `catch e { }` | runs the handler, and calls `anti_rt_delete` for the error wherever the handler ends |
| `catch fatal` | calls `Error.fatal`, which does not return |

In a release build the comparison and the branch stay after every call that is not inlined. To show this, the next program calls its functions through the variable `step`. `count_down` changes that variable, so the compiler does not know which function is called and cannot inline it.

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

The next two excerpts are machine code for an x86-64 processor. Names with `%`, such as `%rax`, are registers, the small storage places inside the processor. The first excerpt is `twice`.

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

- `leaq -0x18(%rbp), %rsi` calculates the out pointer: the address of the place for `h` in the stack frame.
- `callq *(%rip)` calls the function that is stored in `step`. The linker, the program that joins the compiled parts into an executable, fills in the address of `step`.
- After the call, `rax` contains the error or null. `testq` and `jne` are the `try`: they check `rax`, and jump to `0x37` if there is an error. Both calls jump to the same place, because the function has one exit. It is the `addq` at the end. The error is still in `rax`, so it is returned.
- If there is no error, the function loads `h` from its place and makes the second call. Then it stores the final result through its own out pointer, which is in `rbx`. `xorl` sets `rax` to null.

The second excerpt is `guarded`, which has a handler.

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

`je` skips the handler if there is no error. The handler keeps the error in `rbx`, calls `note`, and stores -1 in the place of `v`. Then it calls `anti_rt_delete` with two arguments: the error, and the address of the descriptor of `Error`. A descriptor is a table with information about a class. The linker fills in the addresses of the two functions. The last line runs with and without an error, and loads `v`.

On arm64 the check is one instruction, `cbnz` or `cbz` on the register `x0`.

In the source of the compiler: `sema_call.c` of `src/antic/` checks the forms and the `yield`. `lower_handle_error` and `lower_handler` of `src/antic/lower_error.c` write the branch and the handler. `lower_push_error_action` of `src/antic/lower_stmt.c` makes sure that each exit of a handler deletes the error.

### What it costs

| What | In a dev build | In a release build |
|---|---|---|
| `try` | one comparison and one branch for each call | the same: two instructions on x86-64 and one on arm64 |
| A handler that does not run | one comparison and one branch | the same |
| A handler that runs | the code of the handler, and one `anti_rt_delete` | the same |
| Size of the code | each `try` has its own copy of the `defer` statements that it must run | the same, but `opt` may merge the exits |
| Heap memory | 0 | 0 |
| Checks added by the compiler | none | none |

The copies of the `defer` statements can add up. A function with four `try` expressions and three `defer` statements contains each deferred statement five times. [Chapter 4]({{% relref "04-flow" %}}) explains this count.

When the call succeeds, all forms cost the same comparison and branch. They differ in what happens to the error:

| Form | What happens to the error | Cost when the call fails |
|---|---|---|
| `try f()` | the caller gets it | the deferred statements, one return |
| `f() catch e { }` | the handler uses it, and it is deleted at the end | the handler and one `anti_rt_delete` |
| `f() catch { yield none; }` | it is ignored, and the result is `none` | one store and one `anti_rt_delete` |
| `f() catch fatal` | it is printed, and the program ends | printing the error and ending the program |

Use `try` when the caller can decide better what to do. Use a handler when your function has the answer itself, such as a default value. When a group of calls needs the same reaction, put them in a function of their own. That function has a `try` for each call, and its caller has one handler.

### What to watch out for

For a Java programmer:

- `try` is not a block around a group of statements. It belongs to one call, and passes the error of that call on.
- A handler does not list types. One handler gets every error, and you check the class inside it.
- If a `let` or an assignment uses the value of a handler, the handler may not end without giving a value. Otherwise the variable would have no defined value. So every path must end with `yield`, `fail`, `return`, `break`, `continue`, or a call that never returns. The handler of a call that is a statement of its own may run to its closing brace.

For a C programmer:

- `catch { }` with an empty block ignores the error on purpose. It still deletes the error, so no memory is lost.
- The error is freed at the end of the handler. After that, a pointer to `e` or `e.message` would point to freed memory, so the compiler does not let you keep them. Keep `text.copy(e.message)` instead.
- `catch fatal` does the work of `perror` and `exit` together. It prints the error, and ends the program with the code of the error, or with 1 if that code is 0.

For a C++ programmer:

- There is no statement that throws the current error again without naming it. Write `fail e;`. It passes on the same error, and the recorded origin does not change.
- An error owns the error in its field `cause`, and deletes it when it is deleted itself. The error in a handler already belongs to the handler, so you cannot store it in the `cause` of another error.
- You cannot write a handler after a call in the middle of an expression. Store the result with `let` first.

## Finding where an error came from

### In short

An error remembers where it was made. Its field `at` contains the file, the line and the function of the `fail`. This is called the origin of the error. In a dev build the error also has a stack trace: the list of function calls that led to the `fail`. You do not have to write anything for either.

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

`width_of` fails because 0 is too small. It does not know which level it is reading, but `load` does. So `load` handles the error and fails with a new one, whose message also contains the name of the level. The new error has its own origin, so `main` prints `level.load`.

The 4 in `lang.Error(4, why)` is a code that you choose yourself. `lang.Error` can be used without an import. The error makes its own copy of the text, so the `defer` can delete `why`. If you do not need a code, you can do the same in one line with `fail f"level {name}: {e.message}";`.

`f"{e}"` gives the text of the whole error, including the stack trace if there is one.

Show `e.message` to the people who use your program. Write `f"{e}"` and `e.at` to its log file. A release build stores no stack traces, unless you start the program with the option `--anti.backtrace`.

Cost: in every build, a new error copies 64 bytes for its origin. A stack trace reserves heap memory two more times, and the program has to go through the list of active calls. A call that succeeds pays for neither.

### Compared with Java, C and C++

In Java an exception stores its stack trace when it is constructed, in every build, and prints it with the names of the methods.

In C++ an exception contains no position. `std::stacktrace` of C++23 and `backtrace()` of glibc store addresses if you ask for them. The names then come from debug information.

C has `errno`, which contains no place.

### All the rules

Every error has an origin. The first `fail` with an error writes its own position into the field `at`. The type of this field is `SourceLocation`, and it contains the file, the line, the column, the function and the module. If the same error fails again, for example with `fail e;` in a handler, the origin does not change.

The text of an error is `error N: message`. If the code is 0, it is only the message. You get this text in three ways:

- `f"{e}"` gives you the text. It uses `to_text`, a function that every class has.
- `e.print()` writes the text to the standard error output.
- `catch fatal` prints it before the program ends.

If the error has a `cause`, the text of the cause follows on a line of its own. The text does not contain the origin, which you can read from `e.at`. A class that inherits `Error` can have its own `to_text`. `print` and `catch fatal` then use it.

If a handler wants to add information to an error, it fails with a new error. It uses the code of the old error, and puts `{e.message}` into the new message. The function `load` in the program `origin` below does this. The new error has its own origin.

The field `cause` is for a second error that your program has made itself. The standard library uses it as well: the `cause` of a `json.ReadError` can be the error of a `read_json`. A handler can go from error to error through `e.cause`. The causes are deleted together with the error.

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

The text of the error has two lines, one for the error itself and one for its cause. The handler then reads the code of the cause through `e.cause`.

You cannot use a caught error as the `cause`, because its handler deletes it.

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

When you put one error into the message of another, use `{e.message}`. Use `{e}` when you show or log an error. `{e}` is the whole text. Inside a message it would repeat the code, and in a dev build it would also add the stack trace of the old error.

An error can also have a stack trace. It contains the return addresses of the calls that led to the `fail`. A return address is the place where the program continues after a call. The trace is stored together with the origin, at the first `fail`, if stack traces are on. They are on in a dev build and off in a release build. To turn them on for a release build, start the program with the option `--anti.backtrace`. You do not have to build it again. [Chapter 15]({{% relref "15-runtime-options" %}}) describes this and the other options.

The error stores the trace in a raw form, without the names of the functions. A trace is a list of frames, one for each call. A raw frame contains:

- the return address
- the module that contains this address. In a trace, a module is the executable or a library that it has loaded
- the build id of the module, which identifies one particular build
- the base address of the module, which is the address where it was loaded

How you see the names of the functions depends on the build:

- **Dev build**: The text of the error contains the trace after the causes, and adds the function of each frame. It also adds the file and the line where they are known. On Windows it adds nothing.
- **Release build**: The text contains only the raw form. `anti symbols resolve` of [chapter 18]({{% relref "18-the-tool" %}}) turns it into names and lines. It uses the symbols archive, a file that is written with the release build. A dev build writes no such archive, so the command cannot read the traces of a dev build.
- **In your program**: The function `symbolize()` gives your own code the names and the lines.

You can also take a stack trace without an error, anywhere and in any build, with `lang.StackTrace.capture()`. It returns an object that you delete yourself. You can use the following:

- `capture(skip)` also takes a trace, but leaves out the `skip` innermost frames, the calls that were made last.
- The field `frames` of the object contains the raw frames.
- `text()` returns the raw form, in every build.
- `symbolize()` finds the name of the function of each frame in the symbol table of the program. In a build with `-g` it also finds the file and the line. Be careful on macOS if you build the program again while it runs. The files with this information are then replaced, and `symbolize()` may return a line of the new source.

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

This output comes from a release build, so the text contains no trace. `at 17:3` is line 17, column 3: the `fail` in `load`. Line 1 is here `import anti.io;`, because the first line, `//! name: origin`, only gives the example a name. If you keep that line in your file, every line number is one higher, and the program prints `at 18:3`.

The command `anti run` makes a dev build, so the text of the error then contains the trace. The next output comes from such a run on macos-arm64. The file still had its first line there, so the `fail` in `load` is on line 18. The addresses are different each time you run it. The path of the first module is shortened here.

```text
error 7: cannot load: odd
module 0 e0c252b305f302963ba11a8133afc0dd5c675888c24e8d15c59294a1ea9b4a5b 0x0000000104184000 dist/macos-arm64/dev/origin
module 1 - 0x00000001864a5000 /usr/lib/dyld
0x0000000104184db4 0+0xdb4 origin.load origin.anti:18
0x0000000104184e74 0+0xe74 origin.main origin.anti:25
0x000000010418be70 0+0x7e70 main
0x00000001864c54e4 1+0x204e4 start
```

A `module` line contains a number, the build id, the base address and the path of the module. After those come the frames, one on each line. A frame starts with the address. Then come the number of its module and the distance from the start of that module. The function follows, and the file and the line if the build knows them.

The four frames are `load`, `main`, the start code of the runtime, and the loader of the operating system. `half` is not in the list. The trace belongs to the new error, which failed in `load`, and at that moment `half` had already returned.

The field `function` of an origin is the full name of the function with the `fail`. Three kinds of functions have a special name:

- A function without a name is called after the function around it, with a number.
- A copy of a generic function has its type arguments in the name.
- A function of a class has the class in its name.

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

### How the compiler implements it

For each `fail`, the compiler writes code that stores the origin, as the first section of this chapter shows. This code reads `at.line` and compares it with 0. If the line is 0, the error is new. The code then copies a constant `SourceLocation` of 64 bytes into it. The program contains one such constant for each `fail`. If the line is not 0, the error already has an origin. The program then skips the copy and the stack trace.

For a new error, the program then calls `anti_rt_backtrace_on` to find out whether it must store a stack trace. It looks at two values in memory: a flag that the option `--anti.backtrace` sets, and the constant `anti_rt_backtrace_default`. If at least one of them is set, a trace is stored. The constant is 1 in a dev build and 0 in a release build. The compiler adds it when it puts the whole program together, and not when it compiles a library. The same compiled library therefore works in both kinds of build.

The trace is stored by `StackTrace.capture`, a function of `anti.lang`. It takes these steps:

- It reserves space for 64 addresses on the stack, which is 512 bytes.
- It calls `anti_rt_trace_walk`, which fills this space with return addresses. On Linux and macOS, every function that calls another function keeps a frame record, in dev and in release builds. A frame record is a small entry on the stack that points to the record of the caller. The function follows these records, so it needs no unwind tables. On Windows it uses the unwind data of each function.
- It reserves heap memory for the `StackTrace`, which is 40 bytes, and for an array with one `RawFrame` of 48 bytes for each frame.
- It calls `anti_rt_trace_frame` once for each frame, which finds the module of the address, its base address and its build id.

Finding the names of the functions takes time, so it is not done here. It happens later, and only for a trace that somebody reads. `symbolize` and `anti symbols resolve` do it, and so does a dev build when it writes the text of an error.

The next excerpt is LLVM IR, the form in which antic gives the program to LLVM.

```llvm excerpt=travel target=linux-x86_64 mode=dev
declare noundef ptr @anti.lang.StackTrace.capture(i64 noundef) #1
...
declare noundef i8 @anti_rt_backtrace_on() #1
```

These lines declare the two functions that a module with a `fail` calls. A function that goes through the stack and skips a fixed number of frames is never inlined, as [chapter 5]({{% relref "05-functions" %}}) explains. If its code were copied into its caller, it would have no frame of its own, and the number would be wrong. The first frame of the trace is therefore the function with the `fail`.

In a release build `opt` inlines small functions. An inlined function has no frame of its own, so it is missing from the trace.

In the source of the compiler: `lower_fail` of `src/antic/lower_error.c` writes the code for the origin and the call that asks whether traces are on. `anti_rt_backtrace_on` is in `src/rt/backtrace.c`, and `whole_write_backtrace_default` of `src/antic/whole_tables.c` writes the default. `StackTrace` is in `src/std/anti/lang.anti`. `anti_rt_trace_walk` is in `src/rt/platform_posix.c` and `src/rt/platform_windows.c`. `anti_rt_trace_frame`, `anti_rt_trace_write`, `anti_rt_trace_name` and `anti_rt_trace_symbolize` are in `src/rt/trace.c`.

### What it costs

| What | Dev build | Release build | Release build with `--anti.backtrace` |
|---|---|---|---|
| The origin, at the first `fail` | one read, one comparison, a copy of 64 bytes | the same | the same |
| Checking whether traces are on | one call of `anti_rt_backtrace_on`, at most two reads | the same | the same |
| Another `fail` with the same error | one read, one comparison, one branch | the same | the same |
| Storing a trace | once for each new error | never | once for each new error |
| Stack memory for it | 512 bytes | 0 | 512 bytes |
| Runtime calls for it | one `anti_rt_trace_walk`, and one `anti_rt_trace_frame` for each frame | 0 | the same as in a dev build |
| Heap memory for it | reserved 2 times: 40 bytes, and 48 bytes for each frame. The first trace that contains a module reserves memory a few more times | 0 | the same as in a dev build |
| Number of frames | at most 64, the innermost ones | 0 | at most 64 |
| Bytes in the error | 64 for the origin, 8 for the pointer to the trace | the same | the same |
| Read-only data | 64 bytes for each `fail` statement | the same | the same |

For example, an error with a trace of 10 frames uses four blocks of heap memory. The error has 112 bytes, and its message has a block of its own. The trace has 40 bytes and the frames have 480 bytes. Without a trace it uses two.

The program also stores the path and the build id of each module on the heap. It does this for the first trace that contains the module, and keeps them until the program ends. Later traces use them again.

To make a trace, the program reads two values from memory for each frame. `anti_rt_trace_frame` also asks the loader of the operating system which module contains the address. In a dev build, a program that fails in a loop does all this for every new error. A release build without `--anti.backtrace` only stores the origin.

The error does not store its complete text. The text is made each time `f"{e}"`, `to_text` or `print` writes it. It is written piece by piece to its destination and needs no heap memory, also for the frames. `print` first collects the text in 1024 bytes on the stack, so it can print an error even when the heap is full. If you handle an error without printing it, the text is never made.

You choose whether to have traces when you start the program. You do not change the source for it:

- The origin is always there. It costs 64 bytes of read-only data for each `fail`, and a copy for each new error. For an error that a handler reads, knowing this place is enough.
- A stack trace makes each new error more expensive, because of the walk through the stack and the two blocks of heap memory. A dev build always does this.
- A release build does it only if you start the program with `--anti.backtrace`. You do not need a new build.
- `lang.StackTrace.capture()` stores a trace at a place that you choose, in any build. It costs the same as the trace of a `fail`.

### What to watch out for

For a Java programmer:

- A release build stores no stack trace by default. The origin, which is one position, is always there.
- A trace consists of addresses. A dev build adds the names when it prints the trace, and a program can get them with `symbolize()`. For a release build you can also find them afterwards, with `anti symbols resolve` and the symbols archive.
- The origin is the place where the error first failed, not where it was constructed. If `alloc lang.Error(1, "text")` is on one line and `fail` on another, you get the line of the `fail`.

For a C programmer:

- You need no macro to record the position. `fail` does it.
- A release build keeps frame records as well, so a trace works without debug information. A leaf function, which calls no other function, has no frame record.
- A trace ends at the first C function without a frame record.

For a C++ programmer:

- `fail e;` in a handler keeps the first origin and the first trace. The error does not record that it was passed on from there.
- If you make a new error in a handler, it has its own origin and its own trace. Its text contains only the trace of the outermost error.
- In a release build, inlined functions are missing from a trace. A build with `-g` records them for a debugger, as [chapter 20]({{% relref "20-targets" %}}) describes.

## assert and the checks of a dev build

### In short

With `assert` you write down what must be true at a line if your program is correct. A dev build checks it, and stops the program with a message if it is false. A dev build also checks other things, and you write nothing for that. Examples are an index past the end of an array, and a sum that is too large for its type. A release build contains neither the assertions nor these checks.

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

An average of no marks does not exist, so `average` must not be called with an empty slice. The `assert` says so. If you call `average(marks[0..0])` in a dev build, the program stops. It prints `trap: assertion failed: an average needs a mark`, with the file and the line. The mistake is in the code that called `average`, and the message helps you to find it. Without the `assert`, the program would stop a little later, at the division by zero.

Use `assert` for mistakes in your own program. Never use it to check input, because a release build does not run the `assert` and continues with the wrong value. Check input with an `if` and a `fail`.

Cost: in a dev build, one comparison and one branch for each assertion and each check. A release build contains nothing of them.

### Compared with Java, C and C++

In C and C++, `assert(c)` is a macro. If `NDEBUG` is defined, it disappears together with its condition. In Java, `assert` only runs if you start the program with `-ea`.

Java checks every array index and every cast in every build. C and C++ do not check them. There, a wrong index or a signed overflow is undefined behaviour, which means that anything can happen.

### All the rules

There are two forms: `assert(cond);` and `assert(cond, "message");`. The condition must be a `bool`, and the message must be a text that is written directly in the program. If the condition is false, the program prints a message with the place in the source, and then aborts. Such a message is called a trap. If you gave no message, the trap contains the text of the condition.

A dev build keeps every assertion. A release build leaves every one out, together with its condition. If the condition calls a function, a release build would not call it, and the program might behave differently. The compiler therefore gives the warning `assert-call` for such a condition.

A dev build also adds checks around operations that can go wrong. If a check fails, the program prints a trap with the operation, the values and the place, and aborts.

| Check | Fails when | Chapter |
|---|---|---|
| Bounds | an index is not below the length of an array, a slice or a `str`, or a part `xs[lo..hi]` goes past the end | 12 |
| Overflow | the result of a signed `+`, `-` or `*` does not fit its type. Also when the lowest value is divided by -1, when its remainder by -1 is taken, or when unary `-` is used on it | 3 |
| Narrowing | an integer is converted with `as` to a type that cannot contain its value, or a float is too large or too small for the integer type | 3 |
| A `char` | a conversion to `char` gives a surrogate, which is a number that is no character, or a value above `0x10FFFF` | 3 |
| Division | the right side of `/` or `%` is zero | 3 |
| Shift | a value is shifted by less than zero bits, or by as many bits as its type has or more | 3 |
| Bitfield | a value is written to a bitfield that has too few bits for it, also with an operator such as `+=` | 8 |
| Enum | a number is converted to an enum that has no value with this number | 8 |
| Changed collection | the size of a collection changes while a `for` goes through it | 4 |

The trap of such a check always looks like this: `trap: <check> at <file>:<line>:<column>`. The part `<check>` contains the values. Four examples of that part:

```text
overflow in /: left -9223372036854775808, right -1
value out of range for char: value 55296
value out of range for the 3 bits of a: value 9
slice end out of bounds: index 5, length 3
```

After this first line come the frames of the stack, one line for each active call with the name of its function. On Windows these lines contain only addresses. You need the frames if the reported place is in a file of the standard library. The section on [List]({{% relref "16-collections#list" %}}) in chapter 16 shows how you find your own line from there. `anti symbols resolve` cannot read these frames, because a dev build writes no symbols archive.

Text that your program has printed may still be waiting in the buffer of the standard output. The program writes that text before the trap. There are two special cases:

- If another thread uses the standard output for more than a second, the waiting text is lost.
- If the output goes to a pipe that is full and that nobody reads, the trap waits until somebody reads it.

Later chapters describe more checks:

- the number of elements in `alloc [n]T`
- a handle that is no longer valid, such as a closed file
- a table pointer that is zero when a function is called through it
- a lock that the thread has already locked
- a `send` on a closed channel

A release build keeps two of these: the check of an invalid handle and the check of a `send` on a closed channel. Their messages contain no place. The frames show it, but a release build prints frames only if you start it with `--anti.backtrace`. The part "Checks of a release build" of [chapter 21]({{% relref "21-performance" %}}) lists every check, and says what a release build does with it.

No option of antic keeps the assertions in a release build, or the checks that belong to dev builds. The kind of build decides this for every module of the program, also for the standard library.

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

This output comes from a release build. The first assertion is not in the program, so `checked(-5)` returns -4. A dev build of the same program prints `trap: assertion failed: n is not negative at asr.anti:6:9` and the frames, and then aborts.

The compiler does not accept the following programs.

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

The first message is a warning. A dev build prints it and continues, and a release build does not accept it.

### How the compiler implements it

The compiler turns an assertion or a check into a comparison and a branch. The branch goes to a block that calls the runtime, which prints the message and aborts the program. If nothing is wrong, the program only does the comparison and does not take the branch.

At first the compiler writes this code for both kinds of build. The next excerpt is the IR of `checked`. `unreachable` after a call tells the compiler that the call never returns.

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

`b0` checks the first condition: `sge` means "greater than or equal". If the condition is false, the program goes to `b1`. There `%2` is the address of the message, and 48 is its length. The compiler has already put the file and the line into this text. `anti_rt_assert_failed` writes the trap to the standard error output and calls `abort`. `b2` and `b3` do the same for the second assertion.

The code of a check looks the same, but it calls `anti_rt_check_failed`. Its arguments are the text, a kind, and the two values that it prints. If a float does not fit an integer type, the program calls `anti_rt_float_check_failed` with the text and the float.

The compiler then looks at the kind of build. If assertions are off, it replaces each branch to a failure block with a jump to the other side. Nothing uses the failure block then, so the ordinary optimizations remove it, together with the call, the text and the condition. The same happens to the checks if those are off. The next excerpt shows what is left of `checked` in a release build.

```llvm excerpt=asr target=linux-x86_64 mode=release
define internal noundef i64 @checked(i64 noundef %p0) #0 {
b0:
  %v1 = add i64 %p0, 1
  ret i64 %v1
}
```

Only the addition is left. The module contains no comparison of `n`, no text, and no declaration of `anti_rt_assert_failed`.

A failed check or assertion ends the program with `abort`. On Linux and macOS this raises the signal `SIGABRT`. No `defer` statement runs. There is no error object either, so a handler cannot catch it.

In the source of the compiler: `assert_branch` and the case `STMT_ASSERT` of `src/antic/lower_stmt.c` write an assertion, and `src/antic/lower_check.c` writes the checks. `optimize_drop_failures` of `src/antic/optimize.c` removes them. It is called from `back_end` of `src/antic/driver.c`. `anti_rt_assert_failed` and `anti_rt_check_failed` are in `src/rt/check.c`. Both end in `anti_rt_trap` of `src/rt/trap.c`.

### What it costs

| What | In a dev build | In a release build |
|---|---|---|
| An `assert` | its condition and one branch | nothing, because the condition is removed too |
| A check | one comparison or one overflow flag of the processor, and one branch | nothing |
| An assertion or check that fails | one call that does not return | does not exist |
| Read-only data | one text for each assertion and for each place with a check | none |
| Heap memory | 0 | 0 |
| Locks and atomic operations | 0 | 0 |

Each failure block is marked `cold`, which means that it almost never runs. If nothing is wrong, the program runs only the comparison and a branch that it does not take.

A release build does not stop at these mistakes. An index past the end reads or writes other memory. A signed overflow wraps around, so a number that becomes too large continues at the lowest value. [Chapter 3]({{% relref "03-values" %}}) says what each calculation does without its check, and [chapter 12]({{% relref "12-memory" %}}) says it for an index.

How to choose:

- Use `assert(c)` for something that is always true if your program is correct. It costs a comparison and a branch in a dev build, and nothing in a release build.
- Use `if !c { fail "..."; }` for something that can be false in a correct program, such as a condition on the input. It costs the same comparison and branch, but it is in every build. The caller gets an error that it can handle.
- The checks of a dev build are about single operations, such as an index. If your program must also check a limit in a release build, write an `if` for it.

### What to watch out for

For a Java programmer:

- A release build checks no index and no cast. These checks are for development and for tests.
- A check that fails ends the program. It does not throw an exception, so no handler can catch it.
- In a dev build the assertions are always on. You need no option such as `-ea`.

For a C programmer:

- A release build does not accept an assertion whose condition calls a function. So you cannot lose the effect of that function by accident.
- The condition of an `assert` is a `bool`. For a pointer, write `assert(p != none)` and not `assert(p)`.
- In a dev build, some things that are undefined in C have a fixed result. A wrong index or an overflow stops the program, and you see the line and the values.

For a C++ programmer:

- The checks are instructions in the compiled function, and the kind of build switches all of them on or off. They do not come from a special library with checks.
- When an assertion fails, there is no unwinding. `defer` statements and destructors do not run.
- You cannot put values into the message of an `assert`. It is one fixed text in the read-only data of the program.

## Warnings, and how to silence them

### In short

A warning tells you about code that compiles, but is probably wrong. A dev build prints the warning and continues. A release build does not accept it. You can fix the code. If the code is correct, you can silence the warning with `allow`, and give the name of the warning and your reason.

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

`Lines` has room for one line, so its second `write` fails. `Silent` ignores everything, so its `write` never fails. It still has to say `may fail`, because the interface `Log` requires it. The compiler sees a function that says `may fail` and never fails, and gives the warning `never-fails`. Here the code is correct, and the `allow` says why. Without the `allow`, a release build would not compile this program.

You can write an `allow` between the header of a function and its opening brace. You can also write it on the line before a statement, or at the top of the file. The compiler shows the name of a warning in brackets at the end of its message. An `allow` that silences nothing gives a warning as well. So you notice when you no longer need it. You cannot silence an error or a safety check.

Cost: none. A warning and its `allow` add no code to the program.

### Compared with Java, C and C++

C and C++ compilers give warnings if you use options such as `-Wall`. `-Werror` turns warnings into errors. You silence one with `#pragma GCC diagnostic` or `-Wno-<name>`, and the names are different for each compiler.

The Java compiler `javac` gives warnings with `-Xlint`. You silence one by writing `@SuppressWarnings("name")` before a declaration, without a reason. In all three languages a warning is only advice, and the build continues.

### All the rules

antic has two kinds of messages with a name:

- A **warning** is about code that compiles but is probably wrong.
- A **safety check** is about code that would go wrong while the program runs. The compiler does not accept such code.

Both show their name in brackets at the end of the message, as in `` `e` shadows the outer `e` [shadowed-catch] ``. An ordinary error has no name. You can only silence warnings.

| Name | Kind | What it reports | Chapter |
|---|---|---|---|
| `never-fails` | warning | a `may fail` function without a `fail` and without a `try` | 6 |
| `shadowed-catch` | warning | the name after `catch` hides a variable from outside the handler | 6 |
| `assert-call` | warning | the condition of an `assert` calls a function, which a release build does not run | 6 |
| `unused-allow` | warning | an `allow` that silences nothing | 6 |
| `nothing-exported` | warning | a module without exports is built with `--lib static` | 17 |
| `single-segment-path` | warning | the module path of a library has only one part | 18 |
| `pattern-verb` | warning | a pattern contains a verb such as `(*ACCEPT)`, `(*THEN)` or `(*PRUNE)` in a place where PCRE2, the library for patterns, may find a wrong match or miss one | 3 |
| `escaping-local` | safety check | a reference to a local variable that would exist longer than the variable | 11 |

A dev build prints a warning and continues, and antic exits with 0. A release build treats every warning as an error, with the same message and name. So a program that compiles in release mode has no warnings. The option `--warnings-as-errors` makes a dev build do the same, and `anti check` uses it. A safety check stops every build.

To silence a warning, write `allow(name, "reason")`. This is called a clause. The reason may not be empty. It stays in the source for the next person who reads the code. A clause works for a part of the source, which depends on where you write it:

| Level | Where you write it | What it covers |
|---|---|---|
| statement | on the line before a statement | that statement. If it is a statement with a block, the block too |
| declaration | at the end of the header of a function, a class, an interface, a struct, a union or an enum, before its brace | the declaration, from its first word to its closing brace |
| file | at the top of the module, among the imports, with a `;` at the end, as `allow(assert-call, "reason");` | every line of the file |

A clause silences the warnings with its name that are reported inside the part it covers. If there are none, you get the warning `unused-allow`. Not every build looks for every warning, and you only get `unused-allow` if this build did. `nothing-exported` is checked with `--lib static`, and `single-segment-path` with `-c`. If a clause is inside a `tests` block and the build leaves that block out, the clause is left out too, and nothing is reported.

You can still have a function with the name `allow`. Before a statement, `allow(...)` is a call of that function if a `;` follows it. It is also a call if the expression continues after it, for example with a `.` or an operator.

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

This output comes from a release build, which accepts no warnings. So each clause here silences a warning that would stop the build. The clause in the header of `close_it` covers the whole function. The clause in `reuse` covers only the statement after it, where the `e` of the `catch` hides the parameter `e`.

A release build does not accept the following programs. The first two messages are warnings, which a dev build only prints.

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

If you use a name that does not exist, you get the same message as in the third program. For example, `no-such-name` is no warning. A clause for the whole file must come before the first declaration. If it comes later, the message is `a clause of the whole file stands at the top of the module`.

### How the compiler implements it

A clause and a warning do not change the program that is built. The compiler checks the code and collects each warning with its position and its name. In a later step it compares these positions with the parts that the clauses cover. It drops each warning that is covered by a clause with its name. A release build then turns every warning that is left into an error.

The next excerpt is the IR of the function `close_it`. It never fails, but it still has the form of a function that may fail.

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

Both paths return `ret ptr 0`, which is a null pointer in place of an error. Every caller still checks this pointer after the call, as the first section of this chapter shows. So the warning `never-fails` tells you about a comparison and a branch in each call that never find an error. The clause in `close_it` accepts this cost. This can be necessary for a function of an interface, which may fail in one class and never fail in another.

In the source of the compiler: `src/antic/warnings.c` contains the table of all the names. It also contains `warnings_apply`, the step that applies the clauses, and `warnings_promote`, which turns the warnings into errors. The parser records each clause and the part that it covers. `diagnostics_warn` of `src/antic/diagnostic.c` writes a warning. `docs/notes/warnings.md` explains what each name means and how to fix it.

### What it costs

| What | In a dev build | In a release build |
|---|---|---|
| A warning | a message on the standard error output, and antic exits with 0 | the program does not compile |
| A safety check | the program does not compile | the same |
| A clause | no code and no data | the same |

A clause costs nothing when the program runs. The code that it silences may cost something, as with `never-fails`. This is how you choose:

- Fix the code if the warning is right. Each warning in the table is about a mistake or an unnecessary cost.
- Use `allow` if the program is correct and the compiler cannot see why. Write in the reason what the compiler cannot see.
- Use `--warnings-as-errors` with a dev build, as `anti check` does. Then you find early what a release build would not accept.

### What to watch out for

For a Java programmer:

- A warning stops a release build. So no program that you release has warnings.
- `allow` needs a reason, and it may not be empty. `@SuppressWarnings` has no reason.
- A clause that silences nothing gives a warning. So an old `allow` does not stay behind.

For a C programmer:

- There are no options to choose the warnings. All of them are on in every build. The exceptions are `nothing-exported` and `single-segment-path`, which are checked when you build a library.
- A clause names one warning, and covers one statement, one declaration or the whole file. You cannot turn a warning off from one line to the end of the file, as a pragma does.

For a C++ programmer:

- A safety check is stricter than a warning. It stops every build until you fix the code.
- The names are the same on every target and in every build, because there is only one compiler.
