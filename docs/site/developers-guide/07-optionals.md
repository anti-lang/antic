---
title: "Optionals"
description: "Values and pointers that can be missing: how to declare them, how the compiler makes you check them, and the short forms if let, let ... else and ??."
summary: "How to work with a value that can be missing. Pointers that may be `none`, optional values such as `?int`, and the forms that read them: `if let`, `let ... else` and `??`. Each section shows what the compiler makes of the code and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 70
tags: [compilers, programming-languages]
keywords: [optional values, nullable pointers, none, narrowing, if let, null coalescing]
---

Some things can be missing. A search finds nothing, a list has no next element, or a user leaves a field empty. In Anti you show this in the type of the value. The compiler then makes you check for it before you use the value. This chapter explains how you declare such a value and how you read it.

Each section starts with a part called "In short". It says what the feature is for, shows a small program and tells you what the feature costs. If you are learning the language, first read only those three parts. The other parts contain every rule, explain what the compiler makes of your code, and give the exact cost.

| You want to | Section |
|---|---|
| point to an object that can be missing, or end a chain of objects that point to each other | [Pointers that may be none](#pointers-that-may-be-none) |
| return or store a number, a text or a struct that can be missing | [Optional values](#optional-values) |
| use a default, leave early, or give the value a name | [Reading an optional](#reading-an-optional) |

Three rules apply in the whole chapter.

- The type tells you whether a value can be missing. A `*T` always points to a `T`. A `?*T` and a `?T` may be `none`, which is the word for "nothing here".
- If a value may be `none`, the compiler gives an error when you read it without checking it first.
- The program only contains the checks that you write. No build adds another one.

A `?*T` is a single pointer in memory. A `?T` of a value is the value and one extra byte, the flag, which says whether there is a value.

## Pointers that may be none

### In short

A pointer contains the address of an object. A `*Person` always points to a person, so you can use it without a check. A `?*Person` points to a person or is `none`, which means that there is no person. You check it once. After the check, the compiler treats it like a `*Person`.

This program goes from an employee up to the head of the company. The head has no boss, so the field `boss` may be `none`.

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

The loop in `print_line` runs as long as `at` is not `none`. Because the condition checks `at`, you can use `at.name` inside the loop.

The compiler only remembers a check for a local variable or a parameter, not for a field. That is why the program first copies the field `who.boss` into the variable `at`.

`ann` and `bob` are made with `alloc`, because another person stores their address. `alloc` puts an object on the heap, the memory that a program asks for while it runs. The object stays there until `delete` frees it, and `defer` runs that `delete` at the end of `main`. If you pass the address of a local variable directly to a function, the compiler can follow it. It cannot follow an address inside a struct. If `bob` were a local variable, the compiler would therefore not accept `print_line(&cas)`. [Chapter 11]({{% relref "11-ownership#pointers-to-something-that-no-longer-exists" %}}) explains this rule.

Use a `*T` as a parameter when the function needs the object. Use a `?*T` when it is normal that there is no object, as at the end of a chain.

Cost: both kinds of pointer are 8 bytes. A check is one comparison and one branch, an instruction that jumps to another place if a condition is true. Reading through a `*T` is one read from memory, without a hidden check.

### Compared with Java, C and C++

In Java every reference can be `null`. If you use one that is `null`, the program throws a `NullPointerException` when it runs.

In C a pointer can be `NULL`. If you read through it, the behaviour is undefined, and in practice the processor usually stops the program. C++ also has references. A reference must not be null, but nothing checks this.

In all three languages, the type of a pointer does not tell you whether it can be null.

### All the rules

`none` is a pointer that points to nothing. A `*T` is never `none`. A `?*T` may be `none`, so you cannot read through it until a check has shown that there is an object. Anti has no word `null`.

You can use a `*T` everywhere a `?*T` is expected. For the other direction you need a check.

If you compare a local variable or a parameter of type `?*T` with `none`, the compiler treats it as a `*T` where it cannot be `none`. This is called narrowing. For a variable `p` it works like this:

- In the block of `if p != none { }`, `p` has the type `*T`.
- After `if p == none { ... }`, `p` has the type `*T` until the end of the surrounding block. This only works if the block of the `if` always leaves, for example with a `return`.
- In `p != none && ...`, `p` is narrowed in the part after `&&`, and in the block that follows the whole condition. In `p == none || ...`, `p` is narrowed in the part after `||`.
- In `while p != none do { }`, `p` is narrowed inside the loop.
- If you assign a new value to `p`, the narrowing ends.

In four situations the variable can change at a moment that the compiler cannot see from the order of the code. An earlier check does not count there:

- A closure assigns to the variable. A closure is a small function, written in place, that uses a variable around it. A check never narrows such a variable.
- The function takes the address of the variable, for example with `f(&p)` for a C function that stores something in `p`. A check never narrows such a variable.
- The body of a loop assigns to the variable. A check before the loop does not count inside the loop. Use `while p != none do { }`, which checks it in each turn.
- A statement below a `defer` assigns to the variable. The code of the `defer` only runs at the end of the block, so inside it the variable counts as unchecked.

Only a check in a condition narrows a variable. `assert(p != none)` does not do this. Storing the result of the check in a `bool`, as in `let ok = p != none;`, does not do it either.

Inside a closure, the narrowing of a variable around it does not count, even if nothing assigns to that variable. Use `if let` before the closure to give the value a new name, and use the new name inside the closure.

With `if let` you can also read a variable that a check cannot narrow. It gives the value a name of its own, and nothing else can change that one:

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

Narrowing only works for a local variable or a parameter. A module variable, or a field such as `n.next`, keeps its declared type after a check. The reason is that any function that you call after the check could change it. First copy such a value into a local variable, or use one of the forms in the last section of this chapter.

These rules tell you which of the two kinds of pointer you get:

- `alloc T { }` gives a `*T` and `alloc [n]T` gives a `[]T`. They are never `none`, because the program ends if there is no memory left.
- Every pointer in the declaration of an `extern fn`, a function from C, is a `?*T`. C does not say whether a pointer can be null.
- For a variable that contains a function, the same rule applies. A `fn(A) -> R` is never `none`, and a `?fn(A) -> R` may be.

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

In `length`, the condition of the loop checks `at`, so `at.next` compiles. The assignment `at = at.next` ends the narrowing, and the condition checks `at` again before the next turn. `second` first copies the field into the local variable `next` and then checks that variable. The last line of the output shows that a `*Node` and a `?*Node` have the same size.

The compiler does not accept any of the following.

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

### How the compiler implements it

Both types are one ordinary pointer in memory, and `none` is the address 0. The difference is in what antic tells LLVM, the toolkit that makes the machine code. These are the first lines of two functions of the program above. `define` starts a function, and its parameters are between the parentheses.

```llvm excerpt=nodes target=linux-x86_64 mode=dev
define internal noundef i64 @origin_or(ptr noundef %p0) #0 {
...
define internal noundef i64 @x_of(ptr noundef nonnull dereferenceable(16) %p0) #0 {
```

The parameter of `x_of` is a `*Point`. It is marked with `nonnull`, so it is never 0, and with `dereferenceable(16)`, so there are 16 bytes at that address that can be read. LLVM may use these promises to make the code faster. The parameter of `origin_or` is a `?*Point`, so it has neither mark.

A check for `none` compares the pointer with 0. After the check, the code uses the same pointer.

```llvm excerpt=nodes target=linux-x86_64 mode=release
define internal noundef i64 @origin_or(ptr nofree noundef readonly captures(address_is_null) %p0) #1 {
b0:
  %v1 = icmp eq ptr %p0, null
  br i1 %v1, label %common.ret, label %b2
...
b2:                                               ; preds = %b0
  %v6 = load i64, ptr %p0, align 8
```

Here `opt`, the optimizer of LLVM, has added more marks to the parameter. They describe what the function does with the pointer, and you can ignore them. `icmp eq ptr %p0, null` is the check `p == none`. `br` jumps to one of two places, depending on the result. `b2` is the rest of the function, where `p` is narrowed. The `load` reads `p.x` through the same pointer `%p0`, without a second check.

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

This is the machine code. `origin_or` consists of the check (`testq` and `je`), the load (`movq`) and two returns. `x_of` is only the load, because a `*Point` needs no check. In a dev build `x_of` has no check either. On arm64 the check is one instruction, `cbz`.

A dev build adds no check when you read through a pointer. A `*T` can only be 0 if something breaks the rules, for example C code that writes to memory. Reading through it then goes wrong in the same way as in C.

In the source of the compiler: `types_with_none` and `types_is_nullable` of `src/antic/types.c` handle the types. `checked_against_none` in `src/antic/sema_stmt.c` and the code for conditions there do the narrowing. `param_facts` of `src/antic/llvm_emit_call.c` writes `nonnull` and `dereferenceable`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| Bytes of a `*T` | 8 | 8 |
| Bytes of a `?*T` | 8, or 16 for a pointer to an interface, which [chapter 9]({{% relref "09-classes" %}}) explains | the same |
| A check for `none` | one comparison, one branch | the same: two instructions on x86-64 and one on arm64 |
| Narrowing | nothing, because only the compiler uses it | nothing |
| Reading through a `*T` | one load, no check | one load, no check |
| Using a `*T` as a `?*T` | nothing | nothing |
| Memory reserved on the heap | 0 | 0 |
| Checks that the compiler adds | none | none |

You only pay for the checks that you write, and you write each check once. If a function has a `*T` as its parameter, it needs no check. The function that calls it must already have a pointer that is not `none`. If that pointer comes from a `*T` parameter too, there is again nothing to check. So when functions pass a pointer on to each other, one check in the first function is enough.

So choose the type of a parameter by asking where the check belongs. Use `*T` if the function needs the object. It then has no check, and LLVM may read through the pointer early. Use `?*T` if it is valid to have no object, as for the start of a list that may be empty. The function then checks it once.

### What to watch out for

For a Java programmer:

- A `*T` cannot be null, so using it never throws something like a `NullPointerException`. If you pass a `?*T` where a `*T` is needed, you get a compiler error.
- To check a field of type `?*T`, copy it into a local variable first. A check of the field itself does not narrow it.
- You write `none`, not `null`.

For a C programmer:

- A pointer from an `extern fn` is a `?*T`. Check it once, and from there on it is a `*T`.
- `if p` is an error. Write `p != none`.
- `alloc T { }` never gives `none`. You do not write the check that you write after `malloc`.

For a C++ programmer:

- A `*T` is more like a reference than like a pointer, because it always refers to an object. Unlike a reference, it can be changed to refer to another object.
- The narrowing ends when you assign to the variable. A loop that moves a pointer forward therefore checks it in each turn. If a C function stores a pointer through `&p`, read it with `if let`.
- The compiler tells LLVM that a `*T` is never 0. If C code gives you a `*T` that is 0, the behaviour is undefined, as with a null reference.

## Optional values

### In short

A `?T` is either a value of type `T` or `none`. It works for every type that you can copy, for example `?int`, `?str`, or a struct as in `?Point`. Use one when it is normal that a value is missing, for example when a search may find nothing.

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

`first_free` returns the number of the first free seat. `return i + 1;` returns an ordinary `int`, and the compiler makes a `?int` of it. If every seat is taken, the function returns `none`.

In `report`, the `if` handles the case `none` and returns. After it, `seat` is an `int` for the rest of the function. Without that check, the compiler does not accept `f"{seat}"`. The message says that `?int` does not meet `Text`. It means that you cannot print a value that may be `none`.

Use an optional when the caller only needs to know that there is nothing. Use an error, as in [chapter 6]({{% relref "06-errors" %}}), when the caller must know why.

Cost: an optional uses the bytes of the value and one byte more. The size is then rounded up, so that the value can be at an address that suits its type. A `?int` is 16 bytes and a `?bool` is 2. You can make and check one without reserving memory on the heap.

### Compared with Java, C and C++

Java has `Optional<T>`. It is an object on the heap, and the reference to it can itself be null. Java also uses types such as `Integer`, where null means that there is no number.

C++ has `std::optional<T>`, which stores the value and a flag together. In C you choose a special value such as -1 or `NULL`. Or the function returns a `bool` and writes the value through a pointer.

### All the rules

A `?T` is a `T` or `none`. `T` can be any type except a class, so you can write `?int`, `?str` and `?Point`. An object of a class is never copied. If such an object can be missing, use a pointer: `?*Page`. You can use a value of type `T` everywhere a `?T` is expected, and `none` too.

A `?T` follows the same rules as a `?*T`. You can compare it with `none`, and a check narrows a local variable or a parameter to `T`. Before the check, you can copy the optional or pass it on as a `?T`. You can also use `==`, `!=` and `??` with it, but you cannot use the value inside.

You can compare a `?T` with `==` and `!=` if `T` itself can be compared with `==`. The other side can be a `?T` or a `T`.

- `none` is not equal to any value. If `v` is a `?int` that is `none`, then `v == 5` is false and `v != 5` is true.
- Two `?T` are equal if both are `none`, or if both have a value and the values are equal.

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

`seat == 1` asks two things at the same time: is there a seat, and is it seat 1? You do not need to check for `none` first. It does not narrow `seat`, so inside that block `seat` is still a `?int`. The operators `<`, `<=`, `>` and `>=` have no answer for `none`. The compiler therefore does not accept `seat < 5` until you have checked `seat`.

`none` says that there is nothing, and this is a normal answer. If a function looks something up and does not find it, it returns `none`. If something went wrong and the caller must know about it, use an error of [chapter 6]({{% relref "06-errors" %}}). The standard library does the same: `map.get(key)` returns a `?V`, and `text.parse_int(s)` may fail.

Some types can be 0 in memory to say `none`, so they need no flag:

- If `T` is a pointer or a function type, a `?T` is only that pointer, and `none` is 0.
- A pointer to an interface consists of two addresses: the object and a table of functions. For an interface `I`, a `?*I` also consists of these two, and `none` is a 0 in the place of the object.

A `??T` is an optional that contains another optional, so it has two flags. You can use a `?U` where a `??U` is expected. It then becomes the value of the outer optional, also if it is `none` itself. If you write the word `none` there, the outer optional is empty. The result of `o ?? b`, with a `??U` on the left and a `?U` on the right, is a `?U`. That result may be `none`.

You do not use `as` to make an optional value. `n as ?int` is an error. The message mentions `as? int`, which is the form that converts a pointer to a pointer to a more specific class. A value becomes a `?T` when it is used where a `?T` is expected. For pointers you can write `p as ?*T`. You cannot go back with `as`: `p as *T` on a `?*T` is an error. Use `if let` or `let ... else` to get the pointer.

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

In `main`, `a` contains 5 and `b` is `none`. `a` is checked before the program calculates `a + 1`. `a == b` compares two optionals, of which one is `none`, so `same` is false. `a` and `filled` both contain 5, so `equal` is true. `corner(3)` returns a `Point`, so `cx` is 3. The last line shows the sizes in bytes.

The next program uses an optional inside an optional.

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

`outer(-5)` returns a `??int` that has a value, and that value is a `?int` that is `none`. `??` returns this inner `none` and not the fallback, so the program prints -1 for `y`. Only `outer(0)` returns an outer `none`, so only `z` gets the fallback 9.

The compiler does not accept any of the following.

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

### How the compiler implements it

In memory a `?T` of a value is a struct with two fields, with the layout that C gives such a struct. The field `value` has the type `T` and is at offset 0. After it comes `has`, one byte that is 1 or 0. The size is rounded up to a multiple of the alignment of `T`. The alignment is the number of which the address of a value must be a multiple, 8 for an `int`.

A `?int` therefore has 8 bytes for the value, 1 for the flag and 7 unused bytes, called padding. Together that is 16. A `?u8` is 2 bytes.

The value is at offset 0, so a `?T` and its value have the same address. After a check, the program reads the value directly at that address.

A `?T` is passed to a function and returned from it like that struct. A `?int` of 16 bytes is passed in two registers, the storage places inside the processor. This is so on System V and AAPCS64, the calling conventions of Linux and macOS on x86_64 and arm64. The next excerpt is the function `positive` in a release build.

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

The result `{ i64, i64 }` contains the value and the flag, each in 8 bytes. `icmp sgt` is the test `n > 0`. `insertvalue` fills in one of the two parts, starting from `poison`, in which nothing is filled in yet. So `%v15` is the optional with a value: `n` and the flag 1. `select` chooses `%v15` if the test is true. Otherwise it chooses `none`, which has the flag 0. Its value is `undef`, which means that it can be anything, because no code may read it.

```asm excerpt=opts target=linux-x86_64 mode=release
<positive>:
movq %rdi, %rax
xorl %edx, %edx
testq %rdi, %rdi
setg %dl
retq
```

In the machine code, the value is returned in `rax` and the flag in `rdx`. There is no branch. The flag is the result of the comparison, and the value is `n` in both cases.

In a C header, a `?T` is a `struct anti_opt_<T>` with the fields `value` and `has`. For a `?int` this is `struct anti_opt_int`. For a type from your own program, the length of its name comes before the name, so a `?Point` is `struct anti_opt_5Point`.

A `?T` never contains an object of a class. It can therefore be copied byte by byte, and nothing has to be done when it goes away. [Chapter 11]({{% relref "11-ownership" %}}) gives the rule.

In the source of the compiler: `TYPE_OPTIONAL` and `types_with_none` of `src/antic/types.c` make the type, and `src/antic/layout.c` gives it the layout of a struct. `lower_optional_flag` and `lower_set_optional` of `src/antic/lower.c` read and write the flag. `src/antic/header.c` writes the C struct.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| Bytes of a `?T` of a value | the size of `T` plus one byte, rounded up to the alignment of `T` | the same |
| Bytes of a `?T` of a pointer or a function | 8, only the pointer. A `?*I` of an interface is 16 | the same |
| Making one from a value | one store of the value, one store of the flag | the same, or two registers |
| Making `none` | one store of the flag | the same |
| A check for `none` | one load of the flag byte, one comparison, one branch | one test of a register or a byte |
| Reading a value after a check | one load at offset 0 | the same |
| Passing and returning | like the C struct: a `?int` in two registers on System V and AAPCS64 | the same |
| Memory reserved on the heap | 0 | 0 |
| Checks that the compiler adds | none | none |

The program above prints the sizes. Because of the rounding, the flag uses as many bytes as the alignment of `T`: 8 bytes for a `?int`, 4 for a `?f32` and 1 for a `?bool`.

This matters when you store many of them. An array of a million `?int` uses 16 megabytes, and an array of a million `int` uses 8. A struct with four optionals of 8-byte types uses 64 bytes. If you store the four flags in one field of their own, it uses 40 bytes. If you use a special value for "missing", it uses 32. This is only possible if the type has a value that you never need.

There are four ways to say that a value may be missing:

| Form | Bytes for an `int` | A missing value | The compiler |
|---|---|---|---|
| `?int` | 16 | the flag is 0, and no memory is reserved | does not let you read it before a check |
| a special value such as -1 | 8 | one of the possible numbers | does not know about it |
| `?*T` to a value somewhere else | 8, and the value itself | the pointer is 0 | does not let you read it before a check |
| `may fail` | the result, and an error if it fails | an error object on the heap | makes you handle the error at each call |

Use a `?T` when a missing value is a normal answer. It costs the flag. Use a special value only if memory is the most important, because the compiler then cannot help you. Use `may fail` if the caller needs to know why. It only reserves memory when the value is missing.

### What to watch out for

For a Java programmer:

- A `?int` is stored in its place like an `int`. It is not an object, and making one reserves no memory.
- A `?T` itself is never `null`. It has a value or it is `none`, and there is nothing else.
- `none` is not an error. If your function can explain why it found nothing, declare it with `may fail`.

For a C programmer:

- A `?int` has the layout of `struct { int64_t value; bool has; }`. The C header contains this struct. In C, read `has` before you read `value`.
- If an optional is `none`, its `value` is not defined. Only the flag tells you whether there is a value.
- A `?*T` is one pointer and not a struct. A null pointer is `none`.

For a C++ programmer:

- A `?T` is like a `std::optional<T>`, but the compiler does the work of `value()`. Reading without a check does not compile, so there is no `bad_optional_access`.
- There is no `operator*` to read an optional without a check. After a check, the variable itself is the value.
- An optional pointer is as large as the pointer, without a flag beside it.

## Reading an optional

### In short

There are three short ways to read an optional, so you do not have to write a separate check.

- `??` gives another value when there is nothing.
- `if let` runs a block only when there is a value, and gives the value a name.
- `let ... else` leaves the function, or the block around it, when there is nothing.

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

The `get` of a map returns a `?str`, because the map may not contain the key. A page must have a title, so `show` prints a message and returns if there is none. After `let title = ... else`, `title` is a `str` for the rest of the function. If there is no colour, `??` gives `"black"`. The author is only printed if there is one, and the name `author` only exists inside the block of `if let`.

Use `??` when a default is good enough. Use `let ... else` when the rest of the code makes no sense without the value. Use `if let` when you do something extra if there is a value. If you have already checked a variable with `!= none`, you need none of the three.

Cost: each form takes one check and one branch. `if let` and `let ... else` copy the value into the new variable. The right side of `??` only runs when it is needed.

### Compared with Java, C and C++

Java reads an `Optional` with `isPresent` and `get`, or with `orElse` and `map`. C++ has `has_value` and `value_or`, and since C++23 also `and_then`. In C you test the pointer or the special value with an `if`. Kotlin has `?:` for a default, and C# has `??`.

### All the rules

Three forms read a `?*T` or a `?T`. In each of them the optional expression is calculated once.

| Form | What it does |
|---|---|
| `if let x = e { }` | if `e` is not `none`, the block runs and `x` is the value. You can add `else if let` and `else` |
| `let x = e else { };` | `x` is the value for the rest of the block. If `e` is `none`, the `else` block runs. It must leave the surrounding block, for example with `return` |
| `e ?? d` | gives the value of `e`, or `d` if `e` is `none`. `d` is only calculated in that case |

`if let` and `let ... else` declare a new variable. You can therefore use them for a field or the result of a call too, where a check with `!= none` does not help.

The two new variables differ in one point:

- The variable of an `if let` is a `?T` that has been narrowed. If you assign to it, as in `x = 9`, the narrowing ends and you need a new check before you read it.
- The variable of a `let ... else` has the type `T`. You can assign to it and read it like any other variable.

You cannot use `try` or `catch` to read an optional. `try` passes an error on to the caller, but a `none` contains no error. The compiler does not accept `try` on an optional, and its message names the two forms that you can use. If your function must fail when a value is missing, write `let x = e else { fail "missing"; };`.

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

`find(1)` returns 10, so `a` is 10 and the default is not used. `find(2)` returns `none`, so `b` is -1. `lookup(2, &origin)` returns `none` as well, so `c` is the address of `origin`. The three results of `sum` show the three parts of the `if let` chain: `a` is found, only `b` is found, and neither is found.

The compiler does not accept any of the following.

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
//! error: the `else` of `let` must leave the block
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

### How the compiler implements it

Each form is one check and a branch. For a `?*T` the check compares the pointer with 0. For a `?T` it loads the flag.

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

This is `or_default` in the IR, the compiler's own list of small steps that comes before the machine code. The excerpt is from a dev build.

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

`%0` is the optional and `%1` is the parameter `d`. `%3` is the flag, read from the place of `has`. `%5` says whether the flag is not 0, and `branch` chooses the next block with it. `%4` is the result. The names `b0` to `b3` mark blocks of code.

- If the flag is set, the program goes to `b1`, which reads the value at offset 0.
- If it is not set, the program goes to `b2`, which takes the default.
- Both continue in `b3`, which returns the result.

If the right side of `??` were a call, the call would be in `b2`. It would therefore only run for `none`.

```asm excerpt=reads target=linux-x86_64 mode=release
<or_default>:
movq %rdi, %rax
testb %sil, %sil
cmoveq %rdx, %rax
retq
```

In the release build, the optional arrives in two registers. The value is in `rdi` and the flag is in the lowest byte of `rsi`. `testb` tests the flag, and `cmoveq` takes the default if the flag is 0. The branch is gone.

In the source of the compiler: `if_let_none` of `src/antic/sema_stmt.c` rewrites an `if let`. `coalesce` of `src/antic/lower_expr.c` writes `??`. `lower_let_unwrap` of `src/antic/lower_stmt.c` writes `let ... else`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| `if let` | one copy of the whole `?T` into the new variable, one load of the flag, one branch | one check, and the copy if `opt`, the optimizer, does not remove it |
| `let ... else` | one copy of the whole `?T` to a place on the stack, one check, one branch, one copy of the value into the new variable | the same, but `opt` may remove the copies |
| `e ?? d` | one check, one branch | one check. If both sides are cheap, a conditional move replaces the branch |
| Memory reserved on the heap | 0 | 0 |
| Checks that the compiler adds | none | none |

The next example shows the copy of an `if let` in the IR.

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

In a dev build, `if let x = v` reserves a place on the stack for `x`. This is the slot `%1`. `memcopy` copies the 16 bytes of the `?int` into it, and the program then reads the flag and the value there.

`let x = v else` copies the 16 bytes to a place on the stack, and then copies the 8 bytes of the value into `x`. For a `?T` of a large struct, each copy is as large as the struct. If you check the variable `v` itself with `!= none`, nothing is copied and the value is read where it is.

Choose the form by what your code must do when the value is `none`:

- Use `??` for a default value. It is one check, and often there is no branch.
- Use `let ... else` to leave the function or the loop early. After it you have an ordinary variable for the rest of the block.
- Use `if let` with an `else` if the program continues in both cases.
- Use `let ... else` with a block that ends the program if a missing value is a mistake in the program. The block costs nothing until it runs.
- Use `while p != none do { }` to follow a chain of pointers. `p` is narrowed inside the loop, and there is one check for each step.

### What to watch out for

For a Java programmer:

- There is no `?.` to read a field through an optional. Write `if let q = p { }` and read `q.count` inside the block.
- `??` only calculates its right side for `none`, like `orElseGet`. The `orElse` of Java always calculates its argument.
- A check with `!= none` only works for a local variable or a parameter. `if let` works for every expression that has an optional value, such as a field or a call.

For a C programmer:

- `let q = p else { return 0; };` does the same as an early return after `if (!p)`. After it, `q` is a pointer that cannot be `none`.
- `let q = p else { io.exit(1); };` is like an `assert(p)` that is also there in a release build. A release build does not remove it, because it is a part of your program and not a check that a dev build adds.
- The block of `let ... else` must leave. If the code can continue after the block, you get an error.

For a C++ programmer:

- `e ?? d` is like `value_or(d)`, but `d` is only calculated when it is needed.
- `if let x = e` copies the value, like `if (auto x = e)`. If you write to `x`, `e` does not change, and you must check `x` before you read it again.
- There is no `and_then` and no `?.`. Read a field after an `if let` or a check.
