---
title: "Optionals"
description: "Nullable pointers, ?T of a value and its layout, narrowing, if let, let ... else, ?? and the refusals of the checker."
summary: "`*T` and `?*T`, narrowing, `?T` of a value with its layout, and the forms that read an optional, `if let`, `let ... else` and `??`, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 70
tags: [compilers, programming-languages]
keywords: [optional values, nullable pointers, none, narrowing, if let, null coalescing]
---

Some things may be missing: a search finds nothing, a list has no next element, a user leaves a field empty. This chapter describes how a program says so in its types, and how it reads such a value.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those three parts first if you are learning the language. The parts after them hold every rule, what the compiler makes of the feature and its exact cost.

| You want to | Section |
|---|---|
| point at an object that may be absent, or end a chain of objects | [Nullable pointers](#nullable-pointers) |
| give a number, a text or a struct that may be absent | [Optional values](#optional-values) |
| take a default, leave early or bind the value to a name | [Reading an optional](#reading-an-optional) |

Three rules hold in the whole chapter.

- The type says whether a value can be absent. `*T` always points at a `T`, and `?*T` and `?T` may hold `none`.
- The compiler refuses every read of a value that may be `none`, until the program has tested it.
- A test stands in the program only where you write one. No build adds another.

A `?*T` is one pointer. A `?T` of a value is the value and one flag byte.

## Nullable pointers

### In short

A pointer says where an object is. A `*Person` always points at a person, so you read it without a test. A `?*Person` points at a person or holds `none`, which means that no person is there. You test it once, and after the test the compiler treats it as a plain pointer.

The program walks from an employee to the head of the company. The head has no boss, so `boss` may be `none`.

```anti
//! name: bosses
import anti.io;

struct Person
{
	name: str,
	boss: ?*Person,
}

fn print_line(who: *Person)
{
	io.print(who.name);
	let at = who.boss;
	while at != none do {
		io.print(f" reports to {at.name}");
		at = at.boss;
	}
	io.println("");
}

fn main() -> int
{
	let ann = alloc Person { name: "ann", boss: none };
	defer delete(ann);
	let bob = alloc Person { name: "bob", boss: ann };
	defer delete(bob);
	let cas = Person { name: "cas", boss: bob };
	print_line(&cas);
	print_line(ann);
	return 0;
}
```

```text output
cas reports to bob reports to ann
ann
```

`at.name` compiles because the condition of the loop has tested `at`. The test counts for a local variable or a parameter. The field `who.boss` is therefore copied into `at` first.

`ann` and `bob` come from `alloc`, because another person holds their address. The compiler follows the address of a local that you hand over by itself. It does not follow one inside a struct, so with a local `bob` it would refuse `print_line(&cas)`. [Chapter 11]({{% relref "11-ownership#references-to-locals-and-uses-after-the-end" %}}) has the rule.

Take a `*T` as a parameter when the function needs the object. Take a `?*T` when "no object" is an ordinary input, as at the end of a chain.

Cost: both pointers are 8 bytes. A test is one compare and one branch. Reading through a `*T` is one read of memory, with no hidden test.

### What you know

Every reference of Java may be `null`, and a dereference of one throws `NullPointerException` at run time. A C pointer may be `NULL`, and a dereference of one is undefined behaviour, in practice a fault of the processor. C++ adds references, which cannot be null by rule, though nothing checks the rule. In all three the type of a pointer does not say whether null is allowed.

### The feature

`none` is the pointer that points at nothing. `*T` never holds it. `?*T` may hold it and cannot be dereferenced until a test proves that it holds a pointer. Anti has no `null`.

A `*T` converts to a `?*T` wherever one is expected. The other direction needs a test.

A comparison with `none` narrows a local or a parameter of type `?*T`.

- In the block of `if p != none { }`, `p` has type `*T`.
- After `if p == none { ... }` whose block leaves, `p` has type `*T` for the rest of the enclosing block.
- Right of `p != none &&`, and in the block that follows the whole condition, `p` is narrowed. Right of `p == none ||` it is narrowed as well.
- In a `while p != none do { }`, `p` is narrowed in the body.
- An assignment to the name ends the narrowing.

Four things may change the name where the order of the text does not show it, so a check says nothing about it there.

- A closure, a function written in place that uses a name around it, assigns the name. A check never narrows it.
- The function takes its address, as in `f(&p)` for a C function that fills `p`. A check never narrows it.
- The body of a loop assigns the name. A check before the loop does not reach into it, and `while p != none do { }` checks it each turn.
- A statement below a `defer` assigns the name. The `defer` reads it unchecked.

Only a test in a condition narrows. `assert(p != none)` does not, and neither does a `bool` that holds the result of a test, as in `let ok = p != none;`.

A closure does not see the narrowing of a name around it. That holds even when nothing assigns the name. Bind the value with `if let` before the closure, and use the new name inside it.

`if let` reads such a name. It binds the value to a name of its own, which nothing else changes:

```anti
extern fn find(out: ?*?*int) -> bool;

fn found() -> int
{
	let p: ?*int = none;
	find(&p);
	if let q = p {
		return *q;
	}
	return 0;
}
```

Narrowing reaches a local or a parameter and nothing else. A module variable and a field such as `n.next` keep their declared type after a test, because any call in between may write them. Copy such a value into a local first, or bind it with a form of the last section.

`alloc T { }` gives a `*T` and `alloc [n]T` a `[]T`: when no memory is left, the program ends. Every pointer in the signature of an `extern fn` is a `?*T`, since C says nothing about null. A function value follows the same rule: `fn(A) -> R` never holds `none`, and `?fn(A) -> R` may.

```anti
//! name: nodes
import anti.io;

struct Node { value: int, next: ?*Node }

export struct Point { x: int, y: int }

fn length(n: ?*Node) -> int
{
	let count = 0;
	let at = n;
	while at != none do {
		count += 1;
		at = at.next;
	}
	return count;
}

fn second(n: *Node) -> int
{
	let next = n.next;
	if next == none {
		return -1;
	}
	return next.value;
}

export fn origin_or(p: ?*Point) -> int
{
	if p == none {
		return 0;
	}
	return p.x;
}

export fn x_of(p: *Point) -> int
{
	return p.x;
}

fn main() -> int
{
	let c = alloc Node { value: 3, next: none };
	defer delete(c);
	let b = alloc Node { value: 2, next: c };
	defer delete(b);
	let a = Node { value: 1, next: b };
	let at = Point { x: 7, y: 8 };
	io.println(f"length {length(&a)} {length(none)}, second {second(&a)} {second(c)}, origin_or {origin_or(&at)} {origin_or(none)}");
	io.println(f"sizes: *Node {size_of(*Node)}, ?*Node {size_of(?*Node)}, Node {size_of(Node)}");
	return 0;
}
```

```text output
length 3 0, second 2 -1, origin_or 7 0
sizes: *Node 8, ?*Node 8, Node 16
```

In `length` the local `at` is narrowed inside the loop, so `at.next` compiles, and the assignment `at = at.next` ends the narrowing for the next test. `second` copies the field into the local `next` before it tests it.

The checker refuses each of the following.

```anti refused
//! error: `p` may be `none`, check it or use `?*T`
fn read(p: ?*int) -> int
{
	return *p;
}
```

```anti refused
//! error: `*int` cannot hold `none`
fn nothing() -> *int
{
	return none;
}
```

```anti refused
//! error: `null` is no word of Anti, write `none`
let p: ?*int = null;
```

```anti refused
//! error: `n.next` may be `none`, check it or use `?*T`
struct Node { value: int, next: ?*Node }

fn second(n: *Node) -> int
{
	if n.next != none {
		return n.next.value;
	}
	return -1;
}
```

```anti refused
//! error: `p` may be `none`, check it or use `?*T`
fn read(p: ?*int) -> int
{
	if p != none {
		p = none;
		return *p;
	}
	return 0;
}
```

### How antic builds it

Both types are one machine pointer, and `none` is the address 0. The difference is in what antic tells LLVM about each.

```llvm excerpt=nodes target=linux-x86_64 mode=dev
define internal noundef i64 @origin_or(ptr noundef %p0) #0 {
...
define internal noundef i64 @x_of(ptr noundef nonnull dereferenceable(16) %p0) #0 {
```

The parameter of `x_of` is a `*Point`. It is `nonnull` and `dereferenceable(16)`: the optimizer may assume 16 readable bytes behind it. The parameter of `origin_or` is a `?*Point` and carries neither.

A test of `none` is a compare of the pointer with null, and a narrowed name is the same pointer.

```llvm excerpt=nodes target=linux-x86_64 mode=release
define internal noundef i64 @origin_or(ptr nofree noundef readonly captures(address_is_null) %p0) #1 {
b0:
  %v1 = icmp eq ptr %p0, null
  br i1 %v1, label %common.ret, label %b2
...
b2:                                               ; preds = %b0
  %v6 = load i64, ptr %p0, align 8
```

`icmp eq ptr %p0, null` is `p == none`. `b2` is the rest of the function, where `p` is narrowed. The `load` reads `p.x` through the same `%p0`, with no second test.

```asm excerpt=nodes target=linux-x86_64 mode=release
<origin_or>:
testq %rdi, %rdi
je 0x9 <origin_or+0x9>
movq (%rdi), %rax
retq
xorl %eax, %eax
retq
...
<x_of>:
movq (%rdi), %rax
retq
```

`origin_or` is the test, the load and the two returns. `x_of` is the load alone: a `*Point` needs no test, in dev mode as in release mode. On arm64 the test is one `cbz`.

No dev check guards a dereference. A `*T` that holds 0 can only come from outside the rules, such as memory that C code filled. A read through it faults as in C.

Where it lives: `types_with_none` and `types_is_nullable` of `src/antic/types.c`. `checked_against_none` and the narrowing of conditions in `src/antic/sema_stmt.c`. `param_facts` of `src/antic/llvm_emit_call.c` writes `nonnull` and `dereferenceable`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a `*T` | 8 | 8 |
| Bytes of a `?*T` | 8, and 16 for a pointer to an interface of [chapter 9]({{% relref "09-classes" %}}) | the same |
| A test of `none` | one compare, one branch | the same, two instructions on x86-64 and one on arm64 |
| Narrowing | nothing: a rule of the checker | nothing |
| A read through a `*T` | one load, no test | one load, no test |
| Converting `*T` to `?*T` | nothing | nothing |
| Heap allocations | 0 | 0 |
| Checks inserted | none | none |

The cost of safety is the tests the program writes, each once. A function that takes `*T` moves the test to its callers, and a chain of such functions tests once at the top.

The choice of a parameter type follows from where the test belongs. `*T` is the form wherever the function needs the object: it tests nothing, and the optimizer may read through it early. `?*T` is the form where absence is a valid input, as for the head of a list, and the function tests it once.

### Pitfalls

For a Java programmer:

- A `*T` cannot be null, so no `NullPointerException` waits behind a call that takes one. The compiler refuses the call with a `?*T`.
- A field of type `?*T` is tested through a local. A test of the field itself narrows nothing.
- `none` is written, not `null`.

For a C programmer:

- A pointer from an `extern fn` is a `?*T`. It is tested once and is a `*T` from there.
- `if p` is refused. The test is `p != none`.
- `alloc T { }` never gives `none`. The check of `malloc` against null is not written.

For a C++ programmer:

- `*T` is closer to a reference than to a pointer: it always refers to an object. It can still be reassigned.
- The narrowing ends at an assignment to the name. A loop that advances a pointer tests it again each turn. A pointer that a C function fills through `&p` is read with `if let`.
- `nonnull` reaches the optimizer. A `*T` forged from 0 through C is undefined behaviour, as a null reference is.

## Optional values

### In short

A `?T` holds a value of type `T` or `none`. It works for every type that you can copy: `?int`, `?str`, or a struct such as `?Point`. Use one where a missing value is an ordinary answer, as for a search that may find nothing.

```anti
//! name: seats
import anti.io;

fn first_free(taken: []bool) -> ?int
{
	for i, is_taken in taken {
		if !is_taken {
			return i + 1;
		}
	}
	return none;
}

fn report(row: str, taken: []bool)
{
	let seat = first_free(taken);
	if seat == none {
		io.println(f"row {row} is full");
		return;
	}
	io.println(f"row {row}: take seat {seat}");
}

fn main() -> int
{
	let front = [true, true, false, true];
	let back = [true, true];
	report("A", front[0..front.len]);
	report("B", back[0..2]);
	return 0;
}
```

```text output
row A: take seat 3
row B is full
```

`return i + 1;` gives a plain `int`, which becomes a `?int` by itself. After the `if` that returns, `seat` is an `int` for the rest of the function. Without that test `f"{seat}"` is refused, with the message that `?int` does not meet `Text`. It means that a value that may be `none` cannot be printed.

Use an optional when the caller needs to know only that nothing is there. Use an error of [chapter 6]({{% relref "06-errors" %}}) when the caller should hear why.

Cost: the value and one byte, rounded up to the alignment of the value. A `?int` is 16 bytes and a `?bool` is 2. Making one and testing one never uses the heap.

### What you know

Java has `Optional<T>`, an object on the heap that itself may be null, and boxed types such as `Integer` that use null for absent. C++ has `std::optional<T>`, the value and a flag in place. C picks a sentinel, -1 or `NULL`, or adds a `bool` result beside an out parameter.

### The feature

`?T` is a `T` or `none`, for any type `T` but a class: `?int`, `?str`, `?Point`. An object of a class is never copied, so for one that may be absent you write a pointer, `?*Page`. A value of type `T` converts to `?T` wherever one is expected, and `none` is the empty one.

A `?T` follows every rule of a `?*T`. It compares with `none`, a test narrows a local or a parameter to `T`, and before a test only `==` and `!=` look at the value.

`==` and `!=` take a `?T` when `T` has `==`. The other side is a `?T` or a plain `T`. `none` is equal to no value, so for a `v` of type `?int` that is `none`, `v == 5` is false and `v != 5` is true. Two `?T` values are equal when both are `none`, or when both hold values that are equal.

```anti
//! name: seat
import anti.io;

fn describe(seat: ?int) -> str
{
	if seat == 1 {
		return "the first seat";
	}
	if seat != none {
		return "another seat";
	}
	return "no seat";
}

fn main() -> int
{
	io.println(describe(1));
	io.println(describe(7));
	io.println(describe(none));
	return 0;
}
```

```text output
the first seat
another seat
no seat
```

`seat == 1` asks one question: is there a seat, and is it seat 1? It needs no test against `none` before it. It does not narrow `seat` either, so inside that block `seat` is still a `?int`. The order operators have no answer for `none`, so `seat < 5` is refused until `seat` is tested.

`none` means that nothing is there, which is an ordinary answer. A lookup that finds no entry gives `none`. A failure that the caller should hear about is an error of [chapter 6]({{% relref "06-errors" %}}). The standard library follows that line: `map.get(key)` gives a `?V`, and `text.parse_int(s)` may fail.

A `?T` whose `T` is a pointer or a function type is that pointer, with `none` as 0. A pointer to an interface is two words, the object and a table. A `?*I` of an interface `I` stays those two words, and `none` is 0 in the word of the object. `??T` is an optional of an optional, with two flags. A `?U` passes where a `??U` is expected, as the value of the outer optional, and so does `none`. `o ?? b` on a `??U` with a `?U` on the right gives a `?U`, which may itself be `none`.

No `as` converts to an optional value: `n as ?int` is refused, and its message names `as? int`, the form that takes a pointer down to a class. A value becomes a `?T` where one is expected, and `p as ?*T` stays the conversion of a pointer to one that may be `none`. No `as` goes the other way: `p as *T` on a `?*T` is refused, and `if let` or `let ... else` takes the pointer.

```anti
//! name: opts
import anti.io;

export struct Point { x: int, y: int }

export fn positive(n: int) -> ?int
{
	if n > 0 {
		return n;
	}
	return none;
}

fn corner(n: int) -> ?Point
{
	if n == 0 {
		return none;
	}
	return Point { x: n, y: n };
}

fn main() -> int
{
	let a = positive(5);
	let b = positive(-5);
	let got = -1;
	if a != none {
		got = a + 1;
	}
	let same = a == b;
	let filled: ?int = 5;
	let equal = a == filled;
	let c = corner(3);
	let cx = 0;
	if c != none {
		cx = c.x;
	}
	io.println(f"got {got}, b none {b == none}, same {same}, equal {equal}, cx {cx}");
	io.println(f"sizes: ?int {size_of(?int)}, ?bool {size_of(?bool)}, ?u8 {size_of(?u8)}, ?f32 {size_of(?f32)}, ?Point {size_of(?Point)}, ?str {size_of(?str)}, ??int {size_of(??int)}, ?*Point {size_of(?*Point)}");
	return 0;
}
```

```text output
got 6, b none true, same false, equal true, cx 3
sizes: ?int 16, ?bool 2, ?u8 2, ?f32 8, ?Point 24, ?str 24, ??int 24, ?*Point 8
```

```anti
//! name: twice
import anti.io;

fn inner(n: int) -> ?int
{
	if n > 0 {
		return n;
	}
	return none;
}

fn outer(n: int) -> ??int
{
	if n == 0 {
		return none;
	}
	return inner(n);
}

fn main() -> int
{
	let fallback: ?int = 9;
	let x: ?int = outer(5) ?? fallback;
	let y: ?int = outer(-5) ?? fallback;
	let z: ?int = outer(0) ?? fallback;
	io.println(f"{x ?? -1} {y ?? -1} {z ?? -1}");
	return 0;
}
```

```text output
5 -1 9
```

`outer(-5)` is a `??int` that holds a `?int`, and that `?int` is `none`. `??` gives the inner `none` and not the fallback, so `y` prints -1. Only `outer(0)`, whose outer flag is 0, takes the fallback.

The checker refuses each of the following.

```anti refused
//! error: `v` may be `none`, test it before reading it
fn next(v: ?int) -> int
{
	return v + 1;
}
```

```anti refused
//! error: `v` may be `none`, test it before reading it
fn plain(v: ?int) -> int
{
	let n: int = v;
	return n;
}
```

```anti refused
//! error: `as` takes no `?` before its type, write `as? int`
fn wrap(n: int) -> ?int
{
	return n as ?int;
}
```

```anti refused
//! error: expected `?int`, found `str`
fn or_text(v: ?int) -> int
{
	return v ?? "none";
}
```

### How antic builds it

A `?T` of a value is a struct of two fields with the layout C gives it. The field `value`, of type `T`, stands at offset 0, and `has` after it is one byte that is 1 or 0. The size is rounded up to the alignment of `T`. A `?int` is 8 bytes of value, 1 of flag and 7 of padding, 16 in all. A `?u8` is 2 bytes.

The value stands at offset 0, so the address of a `?T` is the address of its value. A narrowed name reads its value there with no adjustment.

The calling convention treats a `?T` as that struct. A `?int` of 16 bytes travels in two registers on System V and AAPCS64.

```llvm excerpt=opts target=linux-x86_64 mode=release
define internal { i64, i64 } @positive(i64 noundef %p0) #1 {
b0:
  %v1 = icmp sgt i64 %p0, 0
  %v14 = insertvalue { i64, i64 } poison, i64 %p0, 0
  %v15 = insertvalue { i64, i64 } %v14, i64 1, 1
  %common.ret.op = select i1 %v1, { i64, i64 } %v15, { i64, i64 } { i64 undef, i64 0 }
  ret { i64, i64 } %common.ret.op
}
```

The result `{ i64, i64 }` is the value and the word that holds the flag. `%v15` is the filled optional: `n` and the flag 1. The other operand of the `select` is `none`: the flag 0 and a value that is `undef`, since nobody may read it.

```asm excerpt=opts target=linux-x86_64 mode=release
<positive>:
movq %rdi, %rax
xorl %edx, %edx
testq %rdi, %rdi
setg %dl
retq
```

The value comes back in `rax` and the flag in `rdx`. The function has no branch: the flag is the result of the compare, and the value is `n` in both cases.

A C header writes a `?T` as `struct anti_opt_<T>` with the fields `value` and `has`, `struct anti_opt_int` for a `?int`. A type of the program puts the length of its name in front, so a `?Point` is `struct anti_opt_5Point`.

A `?T` holds no class value, so it is copied as its bytes and has no teardown. [Chapter 11]({{% relref "11-ownership" %}}) gives the rule.

Where it lives: `TYPE_OPTIONAL` and `types_with_none` of `src/antic/types.c` make the type, and `src/antic/layout.c` lays it out as a struct. `lower_optional_flag` and `lower_set_optional` of `src/antic/lower.c` read and write the flag. `src/antic/header.c` writes the C struct.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a `?T` of a value | the size of `T` plus one byte, rounded up to the alignment of `T` | the same |
| Bytes of a `?T` of a pointer or a function | 8, the pointer. A `?*I` of an interface is 16 | the same |
| Making one from a value | one store of the value, one store of the flag | the same, or two registers |
| Making `none` | one store of the flag | the same |
| A test of `none` | one load of the flag byte, one compare, one branch | one test of a register or a byte |
| Reading a narrowed value | one load at offset 0 | the same |
| Passing and returning | as the C struct: a `?int` in two registers on System V and AAPCS64 | the same |
| Heap allocations | 0 | 0 |
| Checks inserted | none | none |

The sizes are those the example prints. The flag costs the alignment of `T`: 8 bytes for a `?int`, 4 for a `?f32`, 1 for a `?bool`. An array of a million `?int` is 16 megabytes where an array of `int` is 8. A struct that holds four optionals of 8-byte types takes 64 bytes. With one field of flags, or with a sentinel where the range of the values allows one, it takes 40 or 32.

The forms that say a value may be missing:

| Form | Bytes for an `int` | A missing value | The checker |
|---|---|---|---|
| `?int` | 16 | the flag 0, no allocation | refuses a read before a test |
| a sentinel such as -1 | 8 | a value of the range | knows nothing of it |
| `?*T` to a value elsewhere | 8, and the value | the pointer 0 | refuses a read before a test |
| `may fail` | the result, and an error on failure | an error object on the heap | requires a handler at each call |

`?T` is the form for a missing value that is an ordinary answer, at the cost of the flag. A sentinel saves the flag where memory decides, and gives up the check. `may fail` is the form where the caller needs to know why, and it allocates only when the value is missing.

### Pitfalls

For a Java programmer:

- A `?int` is a value in place. It is not boxed, has no identity and allocates nothing.
- A `?T` never is `null` itself. It holds a value or it is `none`, and no third state exists.
- `none` is no error. A function that can explain why nothing was found is written `may fail`.

For a C programmer:

- A `?int` has the layout of `struct { int64_t value; bool has; }`. The header writes that struct, and C reads `has` before `value`.
- The value of a `none` is not defined. The flag alone says what is there.
- A `?*T` is one pointer, not a struct. Null is `none`.

For a C++ programmer:

- `?T` is `std::optional<T>` with the checker in place of `value()`: a read without a test does not compile, and no `bad_optional_access` exists.
- No `operator*` reads an optional unchecked. The narrowed name is the value.
- An optional of a pointer has the size of the pointer, with no flag beside it.

## Reading an optional

### In short

Three short forms read an optional without a separate test. `??` gives another value when nothing is there. `if let` runs a block with the value under a name of its own. `let ... else` leaves the function, or the block around it, when nothing is there.

```anti
//! name: settings
import anti.collection.{Map};
import anti.io;

fn show(settings: *Map<str, str>)
{
	let title = settings.get("title") else {
		io.println("a page needs a title");
		return;
	};
	let colour = settings.get("colour") ?? "black";
	io.println(f"{title} in {colour}");
	if let author = settings.get("author") {
		io.println(f"written by {author}");
	}
}

fn main() -> int
{
	let settings = Map<str, str> { };
	show(&settings);
	settings.set("title", "Birds");
	show(&settings);
	settings.set("colour", "green");
	settings.set("author", "ann");
	show(&settings);
	return 0;
}
```

```text output
a page needs a title
Birds in black
Birds in green
written by ann
```

`get` of a map gives a `?str`. After `let title = ... else`, `title` is a `str` for the rest of the function. `author` exists only inside the block of `if let`.

Take `??` when a default is good enough and `let ... else` when the rest makes no sense without the value. Take `if let` when you do something extra with a value that is there. A variable that you have tested with `!= none` needs none of the three.

Cost: one test and one branch for each form. `if let` and `let ... else` copy the value into the new name. The right side of `??` runs only when it is needed.

### What you know

Java reads an `Optional` with `isPresent` and `get`, `orElse` and `map`. C++ has `has_value`, `value_or` and, since C++23, `and_then`. C tests the pointer or the sentinel with `if`. Kotlin and C# have `?:` or `??` for the same purpose.

### The feature

Three forms read a `?*T` or a `?T`. Each evaluates the optional once.

| Form | What it does |
|---|---|
| `if let x = e { }` | binds `x` to the value in the block when `e` is not `none`. `else if let` and `else` continue the chain |
| `let x = e else { };` | binds `x` to the value for the rest of the block. The `else` block runs on `none` and leaves the enclosing block |
| `e ?? d` | gives the value of `e`, or `d` when `e` is `none`. `d` is evaluated only then |

`if let` and `let ... else` bind a new name, so they also read a field or the result of a call, which narrowing does not reach.

The two names differ in one point. The name of an `if let` is a narrowed `?T`, so an assignment such as `x = 9` ends the narrowing and the next read needs a test. The name of a `let ... else` has the plain type `T`. You assign it and read it as any other variable.

`try` is no fourth form, and neither is `catch`. It forwards an error, and a value that may be `none` carries none, so the checker refuses `try` on an optional and names the two forms that fit. A function that forwards a missing value as an error writes `let x = e else { fail "missing"; };`.

```anti
//! name: rd
import anti.io;

struct Point { x: int, y: int }

fn find(key: int) -> ?int
{
	if key == 1 {
		return 10;
	}
	return none;
}

fn lookup(key: int, p: *Point) -> ?*Point
{
	if key == 1 {
		return p;
	}
	return none;
}

fn sum(a: int, b: int) -> int
{
	let total = 0;
	if let x = find(a) {
		total += x;
	} else if let y = find(b) {
		total += y;
	} else {
		total = -1;
	}
	return total;
}

fn main() -> int
{
	let origin = Point { x: 7, y: 8 };

	let a = find(1) ?? 0;
	let b = find(2) ?? -1;
	let c = lookup(2, &origin) ?? &origin;
	let h = find(1) else {
		return 1;
	};
	io.println(f"a {a}, b {b}, c {c.x}, h {h}");
	io.println(f"sum {sum(1, 1)} {sum(2, 1)} {sum(2, 2)}");
	return 0;
}
```

```text output
a 10, b -1, c 7, h 10
sum 10 10 -1
```

The checker refuses each of the following.

```anti refused
//! error: `??` follows a value of type `?*T` or `?T`, found `*int`
fn read(p: *int) -> int
{
	let q = p ?? p;
	return *q;
}
```

```anti refused
//! error: `if let` takes a value that may be `none`, found `*int`
fn read(p: *int) -> int
{
	if let q = p {
		return *q;
	}
	return 0;
}
```

```anti refused
//! error: the `else` of a `let` follows a value of type `?*T` or `?T`, found `*int`
fn read(p: *int) -> int
{
	let q = p else {
		return 0;
	};
	return *q;
}
```

```anti refused
//! error: the `else` of a `let` leaves the block it stands in
fn read(p: ?*int) -> int
{
	let q = p else {
		let missing = 1;
	};
	return *q;
}
```

```anti refused
//! error: `try` forwards an error, and a value that may be `none` has none: use `let ... else` or `??`
fn find(n: int) -> ?int
{
	if n > 0 {
		return n;
	}
	return none;
}

fn read(n: int) -> int may fail
{
	if n == 0 {
		fail "zero";
	}
	let x = try find(n);
	return x;
}
```

### How antic builds it

Every form is one test and a branch. For a `?*T` the test compares the pointer with 0, and for a `?T` it loads the flag.

```anti
//! name: reads
export fn or_default(v: ?int, d: int) -> int
{
	return v ?? d;
}

export fn read(p: ?*int) -> int
{
	let q = p else {
		return -1;
	};
	return *q;
}
```

```ir excerpt=reads target=linux-x86_64 mode=dev
export fn reads.or_default(%0: agg ?int, %1: i64) -> i64 {
b0:
    %2 = ptradd %0, offset_of ?int.has
    %3 = load i8 %2
    %4 = copy i64 0
    %5 = ne i8 %3, 0
    branch %5, b1, b2
b1:
    %6 = load i64 %0
    %4 = copy i64 %6
    jump b3
b2:
    %4 = copy i64 %1
    jump b3
b3:
    ret i64 %4
}
```

`%3` is the flag, loaded from the offset of `has`. `b1` runs when it is set and loads the value at offset 0. `b2` takes the default. `d` is a parameter here. Were it a call, the call would stand in `b2` and run only for `none`.

```asm excerpt=reads target=linux-x86_64 mode=release
<or_default>:
movq %rdi, %rax
testb %sil, %sil
cmoveq %rdx, %rax
retq
```

In the release build the optional arrives in two registers, the value in `rdi` and the flag in the low byte of `rsi`. `testb` tests the flag and `cmoveq` takes the default when it is 0. The branch is gone.

Where it lives: `if_let_none` of `src/antic/sema_stmt.c` rewrites `if let`. `coalesce` of `src/antic/lower_expr.c` writes `??`. `lower_let_unwrap` of `src/antic/lower_stmt.c` writes `let ... else`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| `if let` | one copy of the whole `?T` into the new name, one load of the flag, one branch | one test, and the copy where `opt` keeps it |
| `let ... else` | one copy of the whole `?T` into a slot, one test, one branch, one copy of the value into the new name | the same, where `opt` keeps the copies |
| `e ?? d` | one test, one branch | one test, and a conditional move where both sides are cheap |
| Heap allocations | 0 | 0 |
| Checks inserted | none | none |

```anti
//! name: unwrap
export fn first_or_zero(v: ?int) -> int
{
	if let x = v {
		return x;
	}
	return 0;
}
```

```ir excerpt=unwrap target=linux-x86_64 mode=dev
export fn unwrap.first_or_zero(%0: agg ?int) -> i64 {
b0:
    %1 = slot ?int
    lifestart %1
    memcopy %1, %0, ?int
    %2 = ptradd %1, offset_of ?int.has
    %3 = load i8 %2
```

In a dev build `if let x = v` copies the 16 bytes of a `?int` into the slot of `x`, `%1`, and reads the flag and the value there. `let x = v else` copies the 16 bytes into a slot and then the 8 bytes of the value into `x`. For a `?T` of a large struct each copy has the size of the struct. A test of the name `v` itself, with narrowing, copies nothing and reads the value in place.

The choice among the forms follows what the code does on `none`:

- A default value is `??`, one test and often a conditional move.
- An early exit from the function or the loop is `let ... else`, which leaves a plain name for the rest of the block.
- Two paths that both go on are `if let` with an `else`.
- A missing value that is a defect of the program is a `let ... else` whose block ends the program, which costs nothing until it happens.
- A walk through a chain of pointers is a `while p != none do { }` that narrows `p` in its body, one test per link.

### Pitfalls

For a Java programmer:

- No `?.` reads a member through an optional. `if let q = p { }` reads `q.count`.
- `??` evaluates its right side only for `none`, as `orElseGet` does. `orElse` evaluates its argument always.
- Narrowing and `if let` differ in what they reach. Narrowing tests a local or a parameter, and `if let` binds any expression.

For a C programmer:

- `let q = p else { return 0; };` is the early return after `if (!p)`, with `q` a pointer that cannot be `none` afterwards.
- `let q = p else { io.exit(1); };` is an `assert(p)` that stays in a release build, since it is a rule of the program and not a check.
- The block of `let ... else` must leave. One that falls through is refused.

For a C++ programmer:

- `e ?? d` is `value_or(d)` with a lazy `d`.
- `if let x = e` copies the value, as `if (auto x = e)` does. Writing `x` does not change `e`. After such a write the next read of `x` needs a test.
- No `and_then` and no `?.` exist. A member is read after `if let` or a test.
