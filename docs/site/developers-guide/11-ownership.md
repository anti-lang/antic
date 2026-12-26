---
title: "Ownership"
description: "Who deletes what: class values, alloc and delete, teardown, own fields, keep, and references to locals."
summary: "Who deletes what: class values, `alloc` and `delete`, the teardown, `own` fields, `keep` at a call, references to locals, and what the compiler and the memory checks find."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 110
tags: [compilers, programming-languages]
keywords: [ownership, borrowing, teardown]
---

Everything a program makes takes memory, and at some moment that memory has to go back. In Java and in Python a garbage collector finds the moment while the program runs. Anti has no garbage collector, and it counts no references. The text of the program says where each thing ends, and the rules for that are called ownership.

Ask one question of each thing you make: who ends it, and when? The whole chapter answers it, and every answer is a line of this table.

| What | Who ends it | When |
|---|---|---|
| a number, a `str`, a struct, a pointer, a slice | nobody, it owns nothing | |
| an object of a class in a `let` | the compiler | at the end of its block |
| an object inside another object, or an element of an array | the compiler | with what holds it |
| what an `own` field points at | the compiler | at the teardown of the object with the field |
| memory of `alloc`, and text such as `text.copy` gives | the program, with `delete` | where the `delete` stands |
| a copy in a `mem.Arena` | the `Arena` | at the teardown of the `Arena` |

A struct holds no object of a class, so it has nothing to end. A type that holds a `List` is therefore a class.

A text needs a second look. A variable of type `str` says where a text lies, and its end frees no text. So the question is where the text came from.

```anti
//! name: two_texts
import anti.io;
import anti.text;

fn main() -> int
{
	let name = "ann";
	let loud = text.upper(name);
	defer delete(loud);
	io.println(f"{name} {loud}");
	return 0;
}
```

```text output
ann ANN
```

`name` is a literal. It is a part of the program, and nobody ends it. `text.upper` made a new text for `loud`, so the program deletes that one. `text.copy` and `text.format` make a new text too.

Four words return on every page. The **heap** is memory that stays in use until the program gives it back, and `alloc` takes from it. A **local** is a variable of a function, and it ends with the block that declares it. A **pointer**, written `*T`, says where a thing is and does not hold the thing. [Chapter 3]({{% relref "03-values#pointers-arrays-and-slices-in-short" %}}) introduces it. The **teardown** of an object is what happens at its end.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those six parts first if you are learning the language, in the order they stand. The parts after them hold every rule, what the compiler makes of the feature and its exact cost.

| You want to | Section |
|---|---|
| know what `=` copies, and give an object a second name | [Values and class values](#values-and-class-values) |
| make something that outlives the function that makes it | [alloc and delete](#alloc-and-delete) |
| do something at the end of an object | [Teardown](#teardown) |
| let one object end another | [own](#own) |
| hand an object to a function, or store what you are given | [The rules at a call](#the-rules-at-a-call) |
| understand a refusal that names `escaping-local` | [References to locals and uses after the end](#references-to-locals-and-uses-after-the-end) |

Three rules hold in the whole chapter. A copy of a pointer is a second name of one thing and never a second thing. An object of a class is never copied. What `alloc` gives is ended once, by one `delete` or by one `own` field.

Take the first line of this list that fits the thing you make. [Chapter 26]({{% relref "26-choosing-memory" %}}) treats the choice at length.

1. It is needed in one block, and no other object stores its address. Put it in a `let`, and write nothing for its end.
2. It is a part of one object. Put it in a field of that object, and it ends with the object.
3. It belongs to one object, and it may be absent, may be replaced or comes in a list. Make it with `alloc` and let an `own` field hold it.
4. It outlives the function that makes it, or other objects store its address. Make it with `alloc`, and write `defer delete(p);` in the function that ends it.
5. It is one of many texts that end together. Copy them into a `mem.Arena`.

The compiler refuses a reference to a local that would outlive it, where one function shows that. It does not follow a pointer to the heap past its `delete`. `--memory-checks` finds those mistakes while the program runs, and `anti run` has it on.

## Values and class values

### In short

A struct and a number are values. `=` copies a value, so each name has its own. An object of a class is a thing with one place in memory, and nothing copies it. A second name for an object is its address, `&x`, and a function takes that address as a `*T`.

```anti
//! name: lamps
import anti.io;

struct Color { red: int, green: int }

class Lamp
{
	pub on: bool = false,
	pub presses: int = 0,

	pub fn press(self)
	{
		self.on = !self.on;
		self.presses += 1;
	}
}

fn press_twice(lamp: *Lamp)
{
	lamp.press();
	lamp.press();
}

fn main() -> int
{
	let warm = Color { red: 200, green: 120 };
	let cold = warm;
	cold.red = 20;
	io.println(f"warm {warm.red}, cold {cold.red}");

	let desk = Lamp { };
	desk.press();
	press_twice(&desk);
	io.println(f"on: {desk.on}, pressed {desk.presses} times");
	return 0;
}
```

```text output
warm 200, cold 20
on: true, pressed 3 times
```

`cold` is a value of its own, so `warm` keeps its red. In Java and in Python both names would lead to one object. `press_twice` receives the address of `desk`, so it presses the lamp of `main` and no copy of it.

Who ends them? Nobody ends `warm` and `cold`, since a value owns nothing. The compiler ends `desk` at the closing brace of `main`. No line of the program says so.

Use a struct for data that you compare and copy, such as a point or a color. Use a class for a thing that changes and that other parts of the program point at, such as a player.

Cost: copying a value copies its bytes. A `Lamp` in a `let` lives in the frame, the memory that a function has while it runs, and `&desk` is one address. Neither takes memory of the heap.

### What you know

`b = a` copies a reference in Java and in Python, and both names reach one object. C copies the bytes, and a struct that holds a pointer then has two holders of one block. C++ calls the copy constructor, which may allocate, and `std::move` leaves behind a source that the program may still name.

### The feature

A **value** copies as its bytes, by `let`, `=`, an argument, `return` and a literal. Numbers, `str`, pointers, slices, tuples, arrays, a `?T` and structs are values. A pointer in the copy points where the original points. A copy allocates nothing and runs no code of the program. A value owns nothing, so nothing happens at its end.

A **class value** is an object of a class. It has a teardown, which would run once per copy, so it is never copied. It is made in one of four places and stays there.

- In a `let`, as `let a = Box { };`.
- In an inline field of a class, by the literal of the owner or by the default of the field.
- As an element of an array, as `[Box { }; 8]`. The literal runs once per element, and each element is made in place.
- On the heap, by `alloc`.

Code reaches an object through its address. `&a` gives it, and `a.f()` passes it by itself.

```anti
//! name: values
import anti.io;

struct Point { x: int, y: int }

struct View { bytes: []byte, at: *Point }

class Box
{
	pub own data: ?*Point = none,
	pub n: int = 0,

	fn destruct(self)
	{
		io.println(f"  destruct {self.n}");
	}
}

class Shelf
{
	pub own top: ?*Box = none,
	pub held: Box = Box { n: 6 },
}

fn made(n: int) -> *Box
{
	return alloc Box { n: n };
}

fn bump(b: *Box) -> int
{
	b.n += 1;
	return b.n;
}

fn main() -> int
{
	let p = Point { x: 1, y: 2 };
	let q = p;
	q.x = 10;
	let raw: [2]byte = [7, 8];
	let v = View { bytes: raw[0..2], at: &p };
	let w = v;
	w.at.y = 20;
	io.println(f"p {p.x} {p.y}, q {q.x} {q.y}, same bytes {v.bytes.ptr == w.bytes.ptr}");
	let a = Box { n: 1 };
	let row: [2]Box = [Box { n: 2 }, Box { n: 3 }];
	let s = Shelf { };
	s.top = made(5);
	io.println(f"bump {bump(&a)} {bump(&row[1])} {bump(&s.held)}, sizes: Box {size_of(Box)}, *Box {size_of(*Box)}");
	io.println("end of main");
	return 0;
}
```

```text output
p 1 20, q 10 2, same bytes true
bump 2 4 7, sizes: Box 24, *Box 8
end of main
  destruct 5
  destruct 7
  destruct 4
  destruct 2
  destruct 2
```

`q` is a copy, so its `x` stays apart. `w` copies the slice and the pointer of `v`, so `w.at.y` writes into `p`. The boxes stand in a local, in two elements, in an inline field and on the heap, and `bump` reaches each through its address.

A `let`, an `=`, an argument, a `return` and `*p` that would copy an object are refused.

```anti refused
//! error: a class value cannot be copied, pass `&x`
class Box
{
	pub own data: ?*int = none,
}

fn main() -> int
{
	let a = Box { };
	let b = a;
	return 0;
}
```

`let b = &a;` gives the object a second name. A function takes the address in the same way, `b: *Box` in place of `b: Box`.

```anti refused
//! error: a class value cannot be copied, pass `&x`
class Box
{
	pub n: int = 0,
}

fn read(b: Box) -> int
{
	return b.n;
}
```

To make an object for its caller, a function returns `*Box` from `alloc`, as `made` of the example does.

```anti refused
//! error: a class value cannot be copied, pass `&x`
class Box
{
	pub n: int = 0,
}

fn made(n: int) -> Box
{
	return Box { n: n };
}
```

A struct, a tuple, a union and a `?T` copy as bytes, so none of them holds an object. Each holds a pointer to one, `box: *Box`.

```anti refused
//! error: a struct holds no class value, and `Box` is one
class Box
{
	pub n: int = 0,
}

struct Slot
{
	box: Box,
}
```

`*alloc Box { }` would drop the only pointer to a new object. The program keeps the pointer in a `let`.

```anti refused
//! error: `*` of a new object drops its only pointer, so nothing could free it. Keep the pointer in a `let`
class Box
{
	pub own data: ?*int = none,
}

fn main() -> int
{
	let v = *alloc Box { };
	return 0;
}
```

A generic takes a class as its argument where its body copies no value of the type, by [chapter 10]({{% relref "10-generics" %}}).

### How antic builds it

A copy is a load and a store for a value of one register and a `memcopy` for a larger one.

```ir excerpt=values target=linux-x86_64 mode=dev
fn values.main() -> i64 {
...
    lifestart %1
    memcopy %1, %0, values.Point
    store i64 10, %1 !type values.Point.x
```

`%0` is the slot of `p` and `%1` the slot of `q`. `memcopy` copies the 16 bytes, and nothing marks `p` afterwards. A class value has no such line: its literal writes the table pointer and the fields into the place where it stays.

Where it lives: `sema_refuse_class_copy` of `src/antic/sema_value.c` refuses the copy of a class value. `lower_build_into` of `src/antic/lower_expr.c` writes a value into its place.

### What it costs

| Operation | Bytes copied | Heap allocations | Calls into the runtime | Other |
|---|---|---|---|---|
| A copy of a value | its size | 0 | 0 | none |
| A class value in a `let`, a field or an element | 0 | 0 | 0 | the stores of its literal |
| `&x` of a class value | 0 | 0 | 0 | none |

The lowering is the same in dev and in release. A copy costs no atomic operation and takes no lock.

### Pitfalls

For a Java or a Python programmer:

- `let b = a;` of an object is refused, and `let b = &a;` makes a second name of it. `let q = p;` of a struct makes a second value.

For a C programmer:

- A struct with a pointer copies the pointer. Two copies reach one block, and the program decides which of them frees it.

For a C++ programmer:

- No copy constructor and no move constructor exist. A thing that is copied is a struct, and an object that changes its owner is on the heap behind a pointer.

## alloc and delete

### In short

`alloc` makes a thing on the heap and gives you a pointer to it. The thing does not end with a block. It lives until the program calls `delete`, so a function can make it and hand it to its caller. `alloc [n]T` makes `n` of them side by side, where `n` is a number that the program computes.

```anti
//! name: theatre
import anti.io;

class Ticket
{
	pub seat: int,

	fn destruct(self) { io.println(f"ticket {self.seat} is torn up"); }
}

fn sell(taken: []bool, seat: int) -> *Ticket
{
	taken[seat] = true;
	return alloc Ticket { seat: seat };
}

fn main() -> int
{
	let rows = 3;
	let taken = alloc [rows * 4]bool;
	defer delete(taken);
	let ticket = sell(taken, 7);
	defer delete(ticket);
	let free = 0;
	for t in taken {
		if !t {
			free += 1;
		}
	}
	io.println(f"seat {ticket.seat} sold, {free} of {taken.len} free");
	return 0;
}
```

```text output
seat 7 sold, 11 of 12 free
ticket 7 is torn up
```

The ticket outlives `sell`, which a `let` of `sell` could not do. Who ends it? The program does, in `main`, since `sell` hands it over with its result. `defer` writes the `delete` right below the line that receives the ticket and runs it when `main` ends. A `return` that you add later cannot skip it.

A pointer that nobody deletes is a leak: the memory stays in use until the program ends. A pointer that is deleted twice, or read after its `delete`, is an error that the compiler does not see. `anti run` finds both and names the line of the `alloc`.

Use `alloc` when a thing outlives its function or when its size is known only at run time. Use a `let` for a thing of one block. For a row that grows, take a `List` of [chapter 16]({{% relref "16-collections" %}}), which holds its own memory.

Cost: one call of `malloc` per `alloc` and one of `free` per `delete`. A pointer is 8 bytes. `alloc [n]T` gives a slice, an address and a length, which is 16.

### What you know

Java and Python take memory with each object, and a collector gives it back. C pairs `malloc` with `free`. C++ pairs `new` with `delete` and `new[]` with `delete[]`, and a mistake between the two is undefined.

### The feature

| Form | What it gives or does |
|---|---|
| `alloc T { }` | a struct or an object on the heap with the fields of the literal, a `*T` |
| `alloc T(args)` | an object whose class has a `construct`, a `*T` |
| `alloc [n]T` | `n` values, each with the default of `T`, a `[]T` |
| `delete(p)` | runs the teardown of the object, or of each element of a slice last to first, and frees the memory |
| `collection.delete_all(&c)` | deletes each element of a `List`, a `Map` or a `Set` and leaves it empty |

Every `alloc` needs one `delete`, by the program or by an `own` field. `alloc T(args)` of a `construct` that may fail is a failing call, which takes a `try` or a `catch`, and its failure frees the memory. `delete` takes a pointer, a slice, a `str` or a pointer to an interface, and does nothing for `none`. A `defer` puts the `delete` beside the `alloc`, as [chapter 4]({{% relref "04-flow" %}}) describes. When memory runs out, the program ends with a message, so `alloc` never gives `none`.

```anti
//! name: heap
import anti.collection.{List};
import anti.io;
import anti.text;

class Enemy
{
	pub hp: int = 10,

	fn destruct(self)
	{
		io.println(f"  destruct {self.hp}");
	}
}

fn main() -> int
{
	let boss = alloc Enemy { hp: 100 };
	defer delete(boss);
	let wave = alloc [2]Enemy;
	wave[1].hp = 20;
	delete(wave);
	let slots = alloc [3]?*Enemy;
	defer delete(slots);
	slots[0] = boss;
	let name = text.copy("dragon");
	defer delete(name);
	let all = List<*Enemy> { };
	all.push(alloc Enemy { hp: 1 });
	all.push(alloc Enemy { hp: 2 });
	collection.delete_all(&all);
	io.println(f"{name}, left {all.len()}, second slot empty {slots[1] == none}");
	return 0;
}
```

```text output
  destruct 20
  destruct 10
  destruct 2
  destruct 1
dragon, left 0, second slot empty true
  destruct 100
```

`delete(slots)` frees the slice alone. Its elements are plain pointers, and `boss` has a `delete` of its own. A `List` without `own` also leaves its elements alone, so the program calls `delete_all`.

`delete` takes memory of `alloc`. The address of a local, a string literal and a pattern literal are refused.

```anti refused
//! error: `delete` takes memory from `alloc`
class Enemy
{
	pub hp: int = 10,
}

fn main() -> int
{
	let e = Enemy { };
	delete(&e);
	return 0;
}
```

The local needs no `delete`, since its block ends it. A value has nothing to delete either.

```anti refused
//! error: `delete` takes a pointer, a slice or a `str`, found `Pair`
struct Pair
{
	first: int,
	second: int,
}

fn end(p: Pair)
{
	delete(p);
}
```

A `*T` has no default, so an array of pointers that starts empty holds `?*Enemy`, as `slots` does.

```anti refused
//! error: `*Enemy` has no default, write `alloc [n]?*Enemy`
class Enemy
{
	pub hp: int = 10,
}

fn main() -> int
{
	let slots = alloc [3]*Enemy;
	delete(slots);
	return 0;
}
```

[Chapter 12]({{% relref "12-memory" %}}) holds the code and the cost of both, and the alignment of the memory.

### How antic builds it

The program below ends four kinds of memory, each in a function of its own.

```anti
//! name: ends
import anti.io;
import anti.text;

class Enemy
{
	pub hp: int = 10,

	fn destruct(self)
	{
		io.println(f"  destruct {self.hp}");
	}
}

struct Point { x: int, y: int }

fn boss(hp: int) -> *Enemy
{
	return alloc Enemy { hp: hp };
}

fn wave(n: int) -> []Enemy
{
	return alloc [n]Enemy;
}

fn end_enemy(e: *Enemy)
{
	delete(e);
}

fn end_point(p: *Point)
{
	delete(p);
}

fn end_name(name: str)
{
	delete(name);
}

fn end_wave(w: []Enemy)
{
	delete(w);
}

fn main() -> int
{
	end_enemy(boss(100));
	end_point(alloc Point { x: 1, y: 2 });
	end_name(text.copy("dragon"));
	end_wave(wave(2));
	io.println(f"an Enemy takes {size_of(Enemy)} bytes, a Point {size_of(Point)}");
	return 0;
}
```

```text output
  destruct 100
  destruct 10
  destruct 10
an Enemy takes 16 bytes, a Point 16
```

`alloc T { }` is a call of `malloc`, a test of its result and the literal, which goes straight into the new memory.

```ir excerpt=ends target=linux-x86_64 mode=dev
fn ends.boss(%0: i64) -> ptr {
b0:
    %1 = call ptr @malloc(size_of ends.Enemy)
    %2 = eq i8 %1, 0
    branch %2, b1, b2
b1:
    call void @anti_rt_out_of_memory(size_of ends.Enemy)
    unreachable
b2:
    %3 = addr @ends.Enemy.table:written
    store ptr %3, %1 !table
    %4 = ptradd %1, offset_of ends.Enemy.hp
    store i64 %0, %4
    ret ptr %1
}
```

- `b1` ends the program with a message when no memory is left. So `alloc` never gives `none`, and the code after it tests nothing.
- `b2` writes the pointer to the table of the class and the field `hp`. No object is built elsewhere and copied.

`alloc [n]T` calls `anti_rt_alloc_aligned`, and a loop then gives each element its default.

```ir excerpt=ends target=linux-x86_64 mode=dev
fn ends.wave(%0: i64) -> agg []ends.Enemy {
...
    %4 = call ptr @anti_rt_alloc_aligned(%0, size_of ends.Enemy, 16, 0)
...
    call void @ends.Enemy.init:written(%8)
```

An element whose default is all zero bytes, such as an `int` or a `?*T`, needs no loop. The runtime then takes zeroed memory of `calloc`.

What `delete` becomes depends on the type it is given. The compiler chooses, and nothing is looked up at run time but the table of an object.

```ir excerpt=ends target=linux-x86_64 mode=dev
fn ends.end_enemy(%0: ptr nonnull deref(size_of ends.Enemy)) {
b0:
    %1 = addr @ends.Enemy.descriptor:written
    call void @anti_rt_delete(%0, %1)
    ret
}
fn ends.end_point(%0: ptr nonnull deref(size_of ends.Point)) {
b0:
    call void @free(%0)
    ret
}
fn ends.end_name(%0: agg str) {
b0:
    %1 = load ptr %0
    call void @anti_rt_delete_text(%1)
    ret
}
```

- An object goes to `anti_rt_delete`, which calls the teardown through the table of the object and then calls `free`. The object may be of a class derived from the one that the pointer names, and the table leads to the right teardown.
- A struct has no teardown, so its `delete` is `free` alone.
- A `str` and a `[]byte` go to `anti_rt_delete_text`. It calls `free` unless the address is that of `""`, which owns no memory.

`delete` of a slice of objects is a loop from the last element to the first, and one `free` after it.

```ir excerpt=ends target=linux-x86_64 mode=dev
fn ends.end_wave(%0: agg []ends.Enemy) {
...
    %7 = sub i64 %5, 1
...
    %11 = eq i8 %10, 0
    branch %11, b6, b7
...
    call void @ends.Enemy.destroy(%9)
```

- `%5` counts down, and `%9` is the address of the element.
- The compare tests the table pointer of the element for zero, as [Teardown](#teardown) describes.
- The call names the teardown of `Enemy`, since every element of the slice is an `Enemy`.
- The `free` stands in the block after the loop. A slice whose elements need no teardown has the `free` alone. The elements of `[]?*Enemy` are such, so its `delete` leaves the objects alone.

A release build writes the same calls and drops the check of the count in `wave`.

Where it lives: `lower_new_memory` of `src/antic/lower.c` takes the memory. `lower_delete` and `delete_memory` of `src/antic/lower_owning.c` choose the form of a `delete`. `anti_rt_alloc_aligned` and `anti_rt_delete_text` stand in `src/rt/mem.c` and `anti_rt_delete` in `src/rt/object.c`.

### What it costs

The counts are the same in dev and in release, apart from the check of the last row.

| Operation | Calls | Beside them |
|---|---|---|
| `alloc T { }` | one `malloc` | one compare, one branch, the stores of the literal |
| `alloc [n]T`, a default of zero bytes | one `anti_rt_alloc_aligned`, one `calloc` | one multiplication and its test |
| `alloc [n]T`, any other default | one `anti_rt_alloc_aligned`, one `malloc` | the same, and the stores of the default per element |
| `delete` of an object | one `anti_rt_delete`, one indirect call of the teardown, one `free` | the test for a zero table |
| `delete` of a pointer to an interface | one `anti_rt_delete_interface`, one indirect call of the teardown, one `free` | the test for a zero teardown |
| `delete` of a pointer to a struct | one `free` | none |
| `delete` of a `str` or a `[]byte` | one `anti_rt_delete_text`, one `free` | one compare |
| `delete` of a slice of objects | one teardown per element, one `free` | one load, one compare and one branch per element |
| `delete` of any other slice | one `free` | none |
| Bytes in the block beside the value | 0 of Anti. The allocator of the C library keeps what it needs | |
| Locks and atomic operations of Anti | 0 | |
| Check of a count below zero in `alloc [n]T` | dev alone | one compare, one branch |

A slice of 1000 objects is one block and takes one `malloc`. A list of 1000 pointers to objects takes 1000 of them, beside the block of the list. Choose the slice when the objects live and end together, and the pointers when each has its own end.

### Pitfalls

For a Java or a Python programmer:

- An object of `alloc` stays until its `delete`. Nothing collects an object that no pointer reaches.

For a C or a C++ programmer:

- One `delete` serves an object and a slice. It takes the slice that `alloc` gave, and a later part of it is a bad free.
- `delete` of a pointer to a struct frees the memory and runs nothing, since a struct has no teardown.

## Teardown

### In short

The teardown is what happens when an object ends. The compiler writes the call, at the end of the block that holds the object. A class may declare a function `destruct`, which runs at that moment. There an object gives back what it took, such as a file or a lock. It runs on every way out of the block, also on a `return` in the middle.

```anti
//! name: doors
import anti.io;

class Door
{
	pub name: str,

	fn destruct(self) { io.println(f"  {self.name} door closes"); }
}

fn visit(has_key: bool)
{
	let front = Door { name: "front" };
	io.println("in the hall");
	if !has_key {
		return;
	}
	let vault = Door { name: "vault" };
	io.println("in the vault");
}

fn main() -> int
{
	visit(false);
	visit(true);
	return 0;
}
```

```text output
in the hall
  front door closes
in the hall
in the vault
  vault door closes
  front door closes
```

Who ends the doors? The compiler does, when `visit` ends. The visit without a key made one door, so one door closes. The visit with a key made two, and the last one made closes first. That order lets a later object use an earlier one until its own end.

You write a `destruct` only for something that the compiler cannot see, such as a file of the system. Fields that hold objects, and `own` fields, need no line in it. Use `defer` of [chapter 4]({{% relref "04-flow" %}}) for one action at the end of one block, and a `destruct` for an action that belongs to every object of a class.

Cost: one direct call per object at each way out of the block. No list of cleanups is kept while the program runs, and a class that needs no teardown gets no code for one.

### What you know

C++ runs the destructors of the locals at the end of their scope, last to first. Java closes files and locks in `finally` or try-with-resources, and Python in `with`. C frees by hand on every path out of a function, which is where its leaks come from.

### The feature

An object in a `let` is torn down at the end of its block. That holds on every exit: the closing brace, `return`, `break`, `continue`, `fail` and a `try` that forwards an error. The objects and the `defer` statements of a block stand on one stack, and the last one goes first.

The teardown of one object has a fixed order.

1. The `destruct` of its class runs. It still sees everything that the object holds.
2. Each `own` field is deleted, last to first.
3. Each inline class value is torn down, last to first.
4. The same three steps follow for the base.

The result of a `return` is computed before any teardown runs.

```anti
//! name: teardown
import anti.io;

class Res
{
	pub n: int = 0,

	fn destruct(self)
	{
		io.println(f"  destruct {self.n}");
	}
}

class Pair
{
	pub first: Res,
	pub second: Res,
}

fn early(stop: bool) -> int
{
	let a = Res { n: 1 };
	if stop {
		return 0;
	}
	let b = Res { n: 2 };
	return a.n + b.n;
}

fn main() -> int
{
	io.println("block");
	{
		let a = Res { n: 1 };
		let p = Pair { first: Res { n: 2 }, second: Res { n: 3 } };
		io.println("end of block");
	}
	io.println("early(true)");
	early(true);
	io.println("early(false)");
	early(false);
	io.println("loop");
	for i in 0..3 {
		let r = Res { n: 10 + i };
		if i == 1 {
			break;
		}
	}
	io.println("array");
	{
		let row: [2]Res = [Res { n: 20 }, Res { n: 21 }];
		defer io.println("  defer");
	}
	io.println("heap");
	let h = alloc Res { n: 7 };
	let k = alloc Res { n: 8 };
	delete(k);
	delete(h);
	io.println(f"sizes: Res {size_of(Res)}, Pair {size_of(Pair)}");
	return 0;
}
```

```text output
block
end of block
  destruct 3
  destruct 2
  destruct 1
early(true)
  destruct 1
early(false)
  destruct 2
  destruct 1
loop
  destruct 10
  destruct 11
array
  defer
  destruct 21
  destruct 20
heap
  destruct 8
  destruct 7
sizes: Res 16, Pair 40
```

- The block tears down `p` before `a`, and inside `p` the field `second` before `first`.
- `early(true)` leaves by its first `return` with one local, and `early(false)` by its second with two.
- The local of the loop body goes at the end of each turn, and on the `break`.
- The `defer` stands after `row`, so it runs before the elements go.

### How antic builds it

antic writes the teardown of a local once per exit of its block. No table of cleanups exists at run time, and no code runs to register a local.

```ir excerpt=teardown target=linux-x86_64 mode=dev
fn teardown.early(%0: i8 zeroext) -> i64 {
...
    branch %0, b1, b2
b1:
    %5 = copy i64 0
...
b4:
    call void @teardown.Res.destroy(%1)
    ret i64 %5
...
b8:
    call void @teardown.Res.destroy(%2)
...
b10:
    call void @teardown.Res.destroy(%1)
    ret i64 %17
}
```

- `%1` is the slot of `a` and `%2` the slot of `b`.
- `b1` is the first `return`. It computes the result into `%5`, and `b4` tears down `a` and returns.
- `b8` and `b10` belong to the second `return`. They tear down `b` and then `a`, the last local first.
- The call of the teardown of `a` stands in the function twice, once per exit.

A test for a zero table stands before each of those calls.

```ir excerpt=teardown target=linux-x86_64 mode=dev
    %6 = load ptr %1
    %7 = eq i8 %6, 0
    branch %7, b3, b4
...
b3:
    %8 = addr @teardown.2
    call void @anti_rt_table_unset(%8, 12)
    unreachable
```

A zero table there is an error of the program, such as a value that C code cleared. `anti_rt_table_unset` ends the program with the name of the class, in every build.

The teardown of a class is a function named `<Class>.destroy`, which antic writes. For `Res` it is one call.

```ir excerpt=teardown target=linux-x86_64 mode=release
fn teardown.Res.destroy(%0: ptr) {
b0:
    call void @teardown.Res.destruct(%0)
    ret
}
```

In a release build `opt` inlines the body of `destruct` there, since this call is its only one.

`delete(h)` of a heap object is `anti_rt_delete(h, descriptor)`, which calls the same function through the table and then calls `free`.

Where it lives: `destroy_local` and `push_exit_action` of `src/antic/lower_stmt.c`. `lower_destroy_owned` of `src/antic/lower_owning.c` is the one teardown of a class value and of an array of them. `anti_rt_destroy` and `anti_rt_delete` of `src/rt/object.c`.

### What it costs

The lowering is the same in dev and in release, and both keep the test for a zero table.

| Cost | Dev and release |
|---|---|
| Bytes of a `Res` | 16: the table pointer and `n` |
| Code per class local with a teardown | one teardown sequence per exit of its block |
| Teardown of a class local | one load, one compare, one branch, one direct call of `<Class>.destroy` |
| Inside `<Class>.destroy` | one direct call per `destruct` of the chain, the teardown of each `own` field and each inline class field |
| `delete(p)` | one `anti_rt_delete`, one indirect call of the teardown, one `free` |
| Heap allocations, locks, atomic operations | 0 |

A class whose chain declares no `destruct` and that owns nothing has no teardown, and its block emits no code for it.

`early` has two exits and two locals, and its body holds three calls of `teardown.Res.destroy`. A function with many exits and many such locals grows by that product.

An object whose life is its block belongs in a `let`, which allocates nothing. An object that outlives the function that made it comes from `alloc`, and its `delete` costs a call into the runtime, an indirect call and a `free`.

### Pitfalls

For a Java or a Python programmer:

- The teardown runs at a known place, the end of the block. A `destruct` may close a file or release a lock, and no `finally` is needed for it.

For a C programmer:

- A `return` in the middle of a function tears down the objects made so far. No `goto cleanup` is written.
- A `defer` that stands before the `let` of an object runs after its teardown. The deferred statement must not read the object. The compiler refuses the forms that [References to locals](#references-to-locals-and-uses-after-the-end) names.

For a C++ programmer:

- No temporary of a class exists. An object has a name, a field, an element or a pointer, so no question arises about the end of one that an expression made.
- A constructor that fails runs the `destruct` of each base that was built and no `destruct` of its own class, as [chapter 9]({{% relref "09-classes" %}}) shows.

## own

### In short

`own` before a field says that the object ends what the field points at. The teardown of the object deletes it, so no line of the program has to. A pointer field without `own` is an address of something that another part of the program ends.

```anti
//! name: cars
import anti.io;

class Driver
{
	pub name: str,

	fn destruct(self) { io.println(f"{self.name} goes home"); }
}

class Engine
{
	pub power: int = 90,

	fn destruct(self) { io.println(f"engine of {self.power} is scrapped"); }
}

class Car
{
	pub own engine: *Engine,
	pub driver: *Driver,
}

fn main() -> int
{
	let ann = alloc Driver { name: "ann" };
	defer delete(ann);
	let car = alloc Car { engine: alloc Engine { }, driver: ann };
	io.println(f"{car.driver.name} drives with {car.engine.power}");
	delete(car);
	io.println(f"the car is gone, {ann.name} is not");
	return 0;
}
```

```text output
ann drives with 90
engine of 90 is scrapped
the car is gone, ann is not
ann goes home
```

Who ends the engine? The car does, at its own end, because `engine` is an `own` field. Who ends the driver? Not the car, whose field is a plain pointer. `main` made the driver and deletes it.

These fields take `own`.

| Field | What ends with the object |
|---|---|
| `own engine: *Engine` | the engine. A pointer to an interface works the same |
| `own trailer: ?*Trailer` | the trailer, when there is one |
| `own players: List<*Player>` | every player in the list, and the list. A `Map` and a `Set` work the same |
| `own pixels: []byte` | the memory of the slice, and what its elements lead to when they are pointers or texts |
| `own name: str` | the text, which has to come from the heap |

An `own` text therefore comes from `text.copy`, `text.format` or another function that makes a new text. The object frees the text at its end, and a literal cannot be freed. So the compiler refuses `Player { name: "zed" }`, and you write `Player { name: text.copy("zed") }`. The empty text `""` is allowed. An `own []byte` refuses `b"abc"` for the same reason and takes memory of `alloc`.

Two mistakes are left to you. Two `own` fields that hold one object delete it twice. An `=` into an `own` field deletes nothing, so the old object is lost unless you `delete` it first. `anti run` reports both.

Hold a part inline, as `engine: Engine`, when every object has one and it never changes. Take `own` with a pointer for a part that may be absent, that is replaced, or of which a list holds many. Leave `own` out for a thing that others use as well.

Cost: the word adds no byte and no check. The end of an object makes a few calls per `own` pointer: one that ends the thing and one of `free` for its memory.

### What you know

In C the owner of a block is a convention, and a comment says who calls `free`. C++ writes the owner as `std::unique_ptr<T>`, whose destructor frees. A reference and a raw pointer of C++ borrow, and nothing checks that the borrower stops before the owner frees. Java and Python have no owner.

### The feature

`own` before a field of a class says that the object owns what the field points at. The teardown of the object deletes it. A pointer field without `own` is an address, and the teardown leaves it alone.

| Type of an `own` field | What the teardown deletes |
|---|---|
| `*T`, `?*T`, a pointer to an interface | the object, by the teardown of its own class |
| `[]T` | each element that is an object, a pointer, a slice or a `str`, last to first, then the memory |
| `str` | the text |
| `List`, `Map`, `Set` | each element, key and value that is a pointer, a slice or a `str`, then the storage |

An object held inline in a field needs no word. It is part of its owner.

```anti
//! name: owners
import anti.io;

pub let live: int = 0;

class Texture
{
	pub id: int = 0,
}

class Sprite
{
	pub own pixels: []byte,
	pub own shadow: ?*Sprite = none,
	pub atlas: *Texture,
	pub name: str = "",

	fn destruct(self)
	{
		live -= 1;
	}
}

fn sprite(atlas: *Texture, n: int) -> *Sprite
{
	live += 1;
	return alloc Sprite { pixels: alloc [n]byte, atlas: atlas };
}

fn brighten(s: *Sprite, by: byte)
{
	for p in &s.pixels {
		*p += by;
	}
}

fn sum(pixels: []byte) -> int
{
	let total = 0;
	for b in pixels {
		total += b as int;
	}
	return total;
}

fn each(s: *Sprite, f: fn(*Sprite))
{
	f(s);
	let shadow = s.shadow;
	if shadow != none {
		f(shadow);
	}
}

fn drop(s: *Sprite)
{
	delete(s);
}

fn main() -> int
{
	let atlas = alloc Texture { id: 7 };
	defer delete(atlas);
	let s = sprite(atlas, 4);
	s.shadow = sprite(atlas, 2);
	brighten(s, 3);
	each(s, fn(p) { brighten(p, 1); });
	let shadow = s.shadow else { return 1; };
	io.println(f"sum {sum(s.pixels)}, shadow {sum(shadow.pixels)}, live {live}");
	io.println(f"sizes: Sprite {size_of(Sprite)}, *Sprite {size_of(*Sprite)}, []byte {size_of([]byte)}");
	drop(s);
	io.println(f"live {live}, atlas {atlas.id}");
	return 0;
}
```

```text output
sum 16, shadow 2, live 2
sizes: Sprite 56, *Sprite 8, []byte 16
live 0, atlas 7
```

`drop(s)` deletes one sprite, and the count of live sprites falls from 2 to 0. The teardown of `s` deleted the shadow through the `own` field and freed both pixel buffers. The texture is a plain pointer field and stays.

An `own` collection deletes its elements. The same field without `own` leaves them.

```anti
//! name: crew
import anti.collection.{List};
import anti.io;
import anti.text;

class Member
{
	pub id: int = 0,

	fn destruct(self)
	{
		io.println("gone");
	}
}

class Crew
{
	pub own title: str = "",
	pub own members: List<*Member>,
	pub names: List<str>,
}

fn main() -> int
{
	let crew = Crew { };
	let n = 3;
	crew.title = text.format(f"crew {n}");
	crew.members.push(alloc Member { id: 1 });
	crew.members.push(alloc Member { id: 2 });
	crew.names.push("ada");
	io.println(crew.title);
	return 0;
}
```

```text output
crew 3
gone
gone
```

The end of `main` deletes both members and the text of `title`. `names` has no `own`, so its literal stays. An `own` text and an `own` list of `str` hold heap text alone, such as `text.format` and `text.copy` give. A literal there is refused, in a class literal, by `=` and by `push`. The compiler does not follow a literal through a parameter. The delete of such a text is a bad `free`, and `--memory-checks` stops the program there. `""` is the one text that takes no `free`, so a field may start with it.

`own` stands on a field of a class and nowhere else. A number and an inline object take no `own`, and neither does a field of a struct, a parameter or a local.

```anti refused
//! error: `own` stands on a field of a class
class Label
{
	own size: int,
}
```

```anti refused
//! error: `own` stands on a field of a class
class Texture
{
	pub id: int = 0,
}

class Sprite
{
	own atlas: Texture,
}
```

The second class drops the word, `atlas: Texture,` for a texture of its own, or writes `own atlas: *Texture,` for one on the heap.

**`=` into an `own` field frees nothing.** The program deletes the old value first.

```anti
//! name: renewed
import anti.io;

class Node
{
	pub n: int = 0,

	fn destruct(self)
	{
		io.println(f"  destruct {self.n}");
	}
}

class Box
{
	pub own one: *Node,

	pub fn renew(self, n: int)
	{
		delete(self.one);
		self.one = alloc Node { n: n };
	}
}

fn main() -> int
{
	let b = Box { one: alloc Node { n: 1 } };
	io.println("renew");
	b.renew(2);
	io.println("end of main");
	return 0;
}
```

```text output
renew
  destruct 1
end of main
  destruct 2
```

A `renew` without its `delete` compiles, and node 1 is never freed. `--memory-checks` reports that as a leak at exit.

**One object has one owner.** `=` from one `own` field into another gives it two, and both teardowns delete it. To take an object out of a field, read the field into a local and write `none` into the field, which frees nothing. A list whose nodes own their successor pushes and pops at its front so.

```anti
//! name: chain
import anti.io;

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

	pub fn pop_front(self) -> ?*Node
	{
		let first = self.head;
		let n = first else {
			return none;
		};
		self.head = n.next;
		n.next = none;
		return n;
	}

	pub fn count(self) -> int
	{
		let total = 0;
		let p = self.head;
		while p != none do {
			total += 1;
			p = p.next;
		}
		return total;
	}
}

fn main() -> int
{
	let c = alloc Chain { };
	defer delete(c);
	for i in 1..4 {
		c.push_front(i);
	}
	let first = c.pop_front() else { return 1; };
	io.println(f"popped {first.value}, {c.count()} left, its next none: {first.next == none}");
	delete(first);
	return 0;
}
```

```text output
popped 3, 2 left, its next none: true
```

`pop_front` takes the first node out of `head`. It moves the second from the first node's `next` into `head` and writes `none` into that `next`. The node it returns owns nothing more, and `main` deletes it. The two nodes left go with `c` at the end of `main`. A long `own` chain ends by one call inside the other and can overflow the stack, and [chapter 26]({{% relref "26-choosing-memory#a-tree" %}}) shows how to end it in a loop.

**An `own` field takes memory of the heap.** The block of a local ends it, and the teardown would delete it once more. So the address of a local is refused, even where the object ends in the same block.

```anti refused
//! error: `&n` refers to the local `n`, which ends at line
class Node
{
	pub n: int = 0,
}

class Box
{
	pub own one: ?*Node = none,
}

fn main() -> int
{
	let b = Box { };
	let n = Node { n: 1 };
	b.one = &n;
	return 0;
}
```

`b.one = alloc Node { n: 1 };` compiles. So does a field without `own`, `pub one: ?*Node = none,`, whose `n` then ends with its block.

### How antic builds it

`own` is a fact of the checker. It does not change the layout of a value or the type of a pointer.

```llvm excerpt=owners target=linux-x86_64 mode=dev
define hidden void @owners.brighten(ptr noundef nonnull dereferenceable(56) %p0, i8 zeroext noundef %p1) #0 {
...
define hidden noundef i64 @owners.sum(i64 %p0.0, i64 %p0.1) #0 {
...
define hidden void @owners.drop(ptr noundef nonnull dereferenceable(56) %p0) #0 {
```

`brighten` and `drop` both take a `*Sprite`, the same `ptr` with the same facts. That `drop` ends the object stands in its text and not in its type. The `[]byte` of `sum` is the two words of every slice, the address in `%p0.0` and the length in `%p0.1`.

`own` reaches the code through the teardown of the class.

```llvm excerpt=owners target=linux-x86_64 mode=release
define internal void @owners.Sprite.destroy(ptr nofree noundef captures(none) %p0) #0 {
b0:
  %v1.i = load i64, ptr @owners.live.0, align 8
  %v3.i = add i64 %v1.i, -1
  store i64 %v3.i, ptr @owners.live.0, align 8
  %v2 = getelementptr i8, ptr %p0, i64 24
  %v4 = load ptr, ptr %v2, align 8
  tail call void @anti_rt_delete(ptr %v4, ptr nonnull @"owners.Sprite.descriptor$3awritten")
  store ptr null, ptr %v2, align 8
  %v9 = getelementptr i8, ptr %p0, i64 8
  %v11 = load ptr, ptr %v9, align 8
  tail call void @anti_rt_delete_text(ptr %v11)
  store ptr null, ptr %v9, align 8
  ret void
}
```

- `%p0` is the object.
- The first three lines are the body of `destruct`, which the release build inlined.
- The fields go last to first. `shadow` stands at offset 24. `anti_rt_delete` tears down the object behind it through that object's own table and frees it. A pointer that holds `none` does nothing there.
- `pixels` stands at offset 8, and the load reads the address of its buffer. `anti_rt_delete_text` releases the buffer with `free` of the C library, and passes over the address of `b""`, which owns no memory. A byte has no teardown.
- The two `store ptr null` lines clear the address in each `own` pointer, slice or `str` after its teardown. A second teardown of the same object frees none of them again.
- `atlas` at offset 32 and `name` at offset 40 are not `own`, and no instruction touches them.

A dev build writes the same calls in the same order and calls `destruct` where the release build inlined it.

Where it lives: `lower_class_teardown`, `teardown_field` and `delete_words` of `src/antic/lower_owning.c` write the teardown. `anti_rt_delete` stands in `src/rt/object.c`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes `own` adds to a field | 0 | 0 |
| Teardown of an `own` pointer to a class | one `anti_rt_delete`, one indirect call of the teardown, one `free`, one store of `none` | the same |
| Teardown of an `own` slice of bytes | one `anti_rt_delete_text` with one `free`, one store of `none` | the same |
| Checks | the test for a zero table in `anti_rt_delete` | the same |
| Atomic operations | what a `destruct` of the program does | the same |
| Locks | 0 | 0 |

`size_of(Sprite)` is 56: the table pointer, 16 bytes of `pixels`, 8 of `shadow`, 8 of `atlas` and 16 of `name`. The same class without the two words `own` has the same 56 bytes.

Three forms hold a part of an object, and the counts choose between them.

| Form | Bytes in the object | Heap allocations | Teardown |
|---|---|---|---|
| a class value held inline | the size of the value | 0 | a direct call of the part's teardown, or nothing for a part that owns nothing |
| `own p: *T` or `own p: ?*T` | 8 | 1 per part | `anti_rt_delete`, an indirect call, one `free` |
| `p: *T` without `own` | 8 | 0 | none |

A part with the life of its object and one type is held inline. An `own` pointer is the form for a part that may be absent, that changes its owner or that is of a derived class. It is also the form for the next node of a list, which cannot hold itself inline. A plain pointer is the form for an object that lives longer than its holder, such as the texture of the example.

### Pitfalls

For a Java or a Python programmer:

- A pointer field without `own` keeps nothing alive. The object behind it may be deleted while the field still holds its address.

For a C programmer:

- A `delete` of an `own` field in `destruct` frees it twice, unless the `destruct` writes `none` into it. Memory that a function of a C library gives back stands in a field without `own`.
- A `delete` on one path alone, followed by `=`, leaks on the other path.

For a C++ programmer:

- An `own` field is a `unique_ptr` without the wrapper type. `std::move` is a read of the field and an `=` of `none`, and `reset` is a `delete` and an `=`.

## The rules at a call

### In short

A call lends. A function that takes `b: *Book` may read and change the book while it runs, and the caller still has it afterwards. A function that takes a value, such as an `int` or a struct, gets a copy. The word `keep` before a parameter says that the function may store the pointer, so the thing has to live on after the call.

```anti
//! name: reading
import anti.io;

class Book
{
	pub title: str,
	pub page: int = 0,
}

class Desk
{
	open: ?*Book = none,

	pub fn put(self, keep book: *Book) { self.open = book; }

	pub fn show(self)
	{
		if let book = self.open {
			io.println(f"{book.title} lies open at {book.page}");
		}
	}
}

fn read(book: *Book, pages: int)
{
	book.page += pages;
}

fn main() -> int
{
	let book = alloc Book { title: "Emma" };
	defer delete(book);
	let desk = Desk { };
	desk.put(book);
	read(book, 30);
	desk.show();
	return 0;
}
```

```text output
Emma lies open at 30
```

Who ends the book? `main` does. `read` was lent it for one call. `put` stored its address in the desk, and its signature says so with `keep`. Without that word the compiler refuses the `=` in `put`.

A pointer that you hand to a `keep` parameter leads to something that lives on, such as an object from `alloc`, as the book is here. A number or a literal text needs no `alloc`. The address of a local is refused there, also when both end together. The compiler does not know where the address goes, so it cannot compare the two ends. The `push` of a list keeps what it gets, so it refuses the same.

```anti refused
//! error: `&book` refers to the local `book`, which ends at line
import anti.collection.{List};

class Book { pub title: str, }

fn main() -> int
{
	let shelf = List<*Book> { };
	let book = Book { title: "Emma" };
	shelf.push(&book);
	return 0;
}
```

With `let book = alloc Book { title: "Emma" };`, `defer delete(book);` and `shelf.push(book);` it compiles.

A pointer that a function of a local object gives you is refused as well. Take a local `library` and `let ann = library.join("ann");`. The compiler assumes that `ann` may lead into `library`, so no `keep` parameter takes it. Make `library` with `alloc` too. So objects that share others all come from `alloc`, and so does the object that makes them.

Putting a pointer inside a struct does not change who may store it. The compiler looks at what the called function does with the struct. It refuses the call when it is sure that the function stores the pointer. It is not always sure, and the last part of the feature below lists the cases. That part also shows the ways out.

A message that a parameter "is not marked `keep`" has two answers. Mark it, when the caller's thing lives on. For a text, store `text.copy(name)` in an `own` field.

So a signature tells the caller what to look after. After a call without `keep` the caller may end the thing at once. After a call with `keep` it must live for as long as the function's object uses it. When the function puts it into an `own` field, that object ends it, and the documentation of the function says so.

Take a pointer for an object and for a large struct that you want to change. Take a value for a number, a text and a small struct.

Cost: 8 bytes for a pointer, and the bytes of the value for a copy. `keep` is a word for the compiler and leaves nothing in the program.

### What you know

Java and Python pass every object as a reference, and nothing says whether the callee stores it. C passes bytes, and a comment says whether the callee frees a pointer it receives. C++ chooses per parameter: by value with a copy, by reference, or by value of a `unique_ptr` with a move at the call.

### The feature

A parameter receives a copy of its argument, and the caller keeps the argument. A `str`, a slice and a struct with one of them hold a pointer, so the rules for pointers cover them.

| Parameter | What the call passes | What the function may do with it |
|---|---|---|
| `p: Point`, a value without a pointer in it | the bytes of the value | read it, change its own copy, store it, return it |
| `s: str`, or another value that holds a pointer | the bytes, and what the pointer leads to is **lent** | read it, change its own copy, return it |
| `b: *Box` | the address, **lent** for the call | read and change the object, pass it to another function that is lent it, return it |
| `keep b: *Box`, `keep s: str` | the same | the same, and store it |
| `b: Box`, an object | refused | |

```anti
//! name: calls
import anti.io;

struct Point { x: int, y: int, z: int }

class Box
{
	pub n: int = 0,

	fn destruct(self)
	{
		io.println(f"  destruct {self.n}");
	}
}

fn shifted(p: Point) -> int
{
	p.x += 100;
	return p.x;
}

fn bump(b: *Box)
{
	b.n += 1;
}

fn end(b: *Box)
{
	delete(b);
}

fn main() -> int
{
	let p = Point { x: 1, y: 2, z: 3 };
	let seen = shifted(p);
	let a = Box { n: 1 };
	bump(&a);
	io.println(f"shifted {seen}, p.x {p.x}, a.n {a.n}");
	let h = alloc Box { n: 5 };
	bump(h);
	io.println("end(h)");
	end(h);
	io.println("end of main");
	return 0;
}
```

```text output
shifted 101, p.x 1, a.n 2
end(h)
  destruct 6
end of main
  destruct 2
```

`shifted` adds 100 to its own copy and returns 101, and `p.x` is still 1 after it. `bump` writes through a pointer. `end` deletes the object it is given, and `main` names `h` no more after the call. The type of `end` does not say so, and the compiler refuses no use of `h` after it. Such a function says it in its documentation.

**`keep` marks a parameter that the function may store.** Without the mark the function stores the parameter nowhere that outlives the call. A field or an element of a local of the function may hold it, since the local ends with the call. The function passes it to no parameter marked `keep` either. The caller reads in the signature what outlives the call.

```anti
//! name: kept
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

	pub fn total(self) -> int
	{
		let sum = 0;
		for e in self.enemies {
			sum += e.hp;
		}
		return sum;
	}
}

fn main() -> int
{
	let w = Wave { };
	w.add(alloc Enemy { hp: 3 });
	w.add(alloc Enemy { });
	io.println(f"total {w.total()}");
	return 0;
}
```

```text output
total 13
```

The same `add` without the mark is refused, since `push` of a `List` keeps its argument.

```anti refused
//! error: `e` is not marked `keep`, so `push` cannot store it [escaping-local]
import anti.collection.{List};

class Enemy
{
	pub hp: int = 10,
}

class Wave
{
	pub enemies: List<*Enemy>,

	pub fn add(self, e: *Enemy)
	{
		self.enemies.push(e);
	}
}
```

A `str` is a pointer to bytes, so a function that stores a text needs the mark as well.

```anti refused
//! error: `n` is not marked `keep` and cannot be stored [escaping-local]
class Player
{
	pub name: str = "",

	pub fn set(self, n: str)
	{
		self.name = n;
	}
}
```

`pub fn set(self, keep n: str)` compiles. The caller then passes a text that outlives the player, such as a literal, and no text of a local builder. A player that takes any text makes a copy of its own:

```anti
import anti.text;

class Player
{
	pub own name: str = "",

	pub fn set(self, n: str)
	{
		let fresh = text.copy(n);
		delete(self.name);
		self.name = fresh;
	}
}
```

The copy comes first and the `delete` after it. `n` may be a part of the old name, as in `p.set(p.name[0..3])`, and must still be there when the copy is made.

An `own` field takes a value as a `keep` parameter does, by `=` and in a literal.

```anti refused
//! error: `n` is not marked `keep` and cannot be stored [escaping-local]
class Node
{
	pub n: int = 0,
}

class Box
{
	pub own one: *Node,
}

fn boxed(n: *Node) -> *Box
{
	return alloc Box { one: n };
}
```

`fn boxed(keep n: *Node) -> *Box` compiles, and tells the caller that the box takes the node over.

A few rules hold the mark in place.

- It stands on a parameter whose type holds a pointer or is a type parameter. `keep self` marks the object of the call.
- An interface function declares it, and an implementation and a `concrete fn` repeat it.
- A function type carries no mark, so a function that keeps a parameter is no function value.
- An object whose `construct` has `keep self` is made by `alloc`.
- C reads a pointer parameter of an `extern fn` during the call alone. `keep` on one says that C stores it.

```anti refused
//! error: `A.take` does not keep `n`, and `Taker.take` does
class Node
{
	pub n: int = 0,
}

interface Taker
{
	fn take(self, keep n: *Node);
}

class A implements Taker
{
	pub fn take(self, n: *Node) { }
}
```

```anti refused
//! error: `store` keeps a parameter, so it is no function value
class Node
{
	pub n: int = 0,
}

fn store(keep n: *Node) { }

fn each(f: fn(*Node)) { }

fn main() -> int
{
	each(store);
	return 0;
}
```

**A pointer inside a struct stays lent.** A function may put a parameter into a struct and pass the struct on. The parameter is still lent. Here `file_order` borrows a lamp, and the order it makes holds the address. `file` stores that address in the room and counts it. The room may outlive the lamp, and nothing in the signature of `file_order` says so. The call is refused.

```anti refused
//! error: `lamp` is not marked `keep`, so `file` cannot store it [escaping-local]
class Lamp
{
	pub level: int = 0,
}

struct Order
{
	lamp: *Lamp,
	level: int,
}

class Room
{
	pub lamp: ?*Lamp = none,
	pub count: int = 0,
}

fn file(room: *Room, o: *Order)
{
	room.lamp = o.lamp;
	room.count += 1;
}

fn file_order(room: *Room, lamp: *Lamp)
{
	let o = Order { lamp: lamp, level: 3 };
	file(room, &o);
}
```

There are two ways out. Which one fits depends on what the function is for.

- The room must remember the lamp. Then `file_order` says so with `keep`, and its caller passes a lamp that lives long enough.
- The room needs the lamp only during the call. Then the function that gets the order reads it and stores nothing.

This program does both. `hang` stores the lamp and has the mark. `dim` changes the lamp through an order and stores nothing, so it needs no mark and also takes a local lamp.

```anti
//! name: orders
import anti.io;

class Lamp
{
	pub level: int = 0,
}

struct Order
{
	lamp: *Lamp,
	level: int,
}

class Room
{
	pub lamp: ?*Lamp = none,
}

fn file(room: *Room, o: *Order)
{
	room.lamp = o.lamp;
}

fn apply(o: *Order)
{
	o.lamp.level = o.level;
}

fn hang(room: *Room, keep lamp: *Lamp)
{
	let o = Order { lamp: lamp, level: 0 };
	file(room, &o);
}

fn dim(lamp: *Lamp)
{
	let o = Order { lamp: lamp, level: 1 };
	apply(&o);
}

fn main() -> int
{
	let desk = Lamp { level: 5 };
	dim(&desk);
	let ceiling = alloc Lamp { level: 9 };
	defer delete(ceiling);
	let room = Room { };
	hang(&room, ceiling);
	dim(ceiling);
	if let lamp = room.lamp {
		io.println(f"desk {desk.level}, ceiling {lamp.level}");
	}
	return 0;
}
```

```text output
desk 1, ceiling 1
```

`hang(&room, &desk)` is refused, as for every `keep` parameter: `desk` is a local. That is what the mark is for. The refusal moves to the caller, who knows how long the lamp lives.

A text in a struct follows the same rule, since a `str` is a pointer to bytes. When the function only wants the letters, it stores a copy and needs no mark:

```anti
import anti.text;

struct Label
{
	text: str,
}

class Shop
{
	pub own name: str = "",

	pub fn take(self, l: *Label)
	{
		let fresh = text.copy(l.text);
		delete(self.name);
		self.name = fresh;
	}
}

fn rename(shop: *Shop, name: str)
{
	let l = Label { text: name };
	shop.take(&l);
}
```

**What the compiler does not see.** It refuses a call only when it is sure that the pointer is stored and stays there. These forms compile, among others, and you have to watch them yourself:

- Another statement stands before or after the store and may change a pointer in an object, as `room.spare = none;` does for a second `?*Lamp` in the room. A call of a function in another module, `delete` and a loop count as well. This holds in the called function and after the call in yours. The statement might take the store back, so the compiler stays silent. A write to a number in a field of an object, as `room.count += 1;`, does not silence it. One through a pointer to the number itself does, as `*n += 1;`. A write to a `bool` or a byte in a struct does too, and one in a class does not.
- The called function copies the whole struct, as in `room.order = *o;`.
- The called function stores the pointer under an `if`, in a loop, or in a `List`.
- The pointer goes into the struct after it was made, as in `o.lamp = lamp;`.
- The call goes through an interface, a function value, or a public method that a class in another module may replace.

Write `keep` in those cases too. The compiler then checks every caller.

### How antic builds it

The kind of a parameter shows in the signature of the function. `keep` is a fact of the checker and of the library file, and leaves nothing in the code. The library file also says which part of a parameter each function surely stores. So the check of a pointer inside a struct holds across modules, and it reads no source of the library.

```llvm excerpt=calls target=linux-x86_64 mode=dev
define hidden noundef i64 @calls.shifted(ptr byval([24 x i8]) align 8 %p0) #0 {
...
define hidden void @calls.bump(ptr noundef nonnull dereferenceable(16) %p0) #0 {
...
define hidden void @calls.end(ptr noundef nonnull dereferenceable(16) %p0) #0 {
```

- `shifted` receives a `Point` by value. A value of 24 bytes passes in the memory of the stack on linux-x86_64, which `byval` says.
- `bump` and `end` receive a pointer. `nonnull` and `dereferenceable(16)` come from the type `*Box`.

A value of 16 bytes passes in two registers on five targets. On windows-x86_64 only a value of 1, 2, 4 or 8 bytes takes a register, and any other passes as a pointer to a copy. On arm64 a value above 16 bytes passes as such a pointer too, and the caller makes the copy before the call. A struct of three or four `f64` alone is the exception there, and takes that many vector registers.

Where it lives: `param_facts` of `src/antic/llvm_emit_call.c` writes the facts of a parameter, and `abi_classify` of `src/antic/abi.c` decides between registers and memory.

### What it costs

| Parameter | At the call | In the function |
|---|---|---|
| `p: Point`, 24 bytes | one copy of 24 bytes | nothing |
| `b: *Box`, with `keep` or without | one register | nothing |

No kind of parameter allocates, calls the runtime at the call, or takes a lock. A pointer is one register for a value of any size, and is the form for a function that reads or changes the caller's value. A value parameter suits a small value that the function changes as a scratch copy.

### Pitfalls

For a Java or a Python programmer:

- A parameter of a struct type is the value. A write to its field stays in the function. A parameter of type `*Box` is the reference.

For a C programmer:

- `b: *Box` says that the function does not store the pointer. It does not say whether the function deletes the object.

For a Rust programmer:

- A struct that holds a pointer has no lifetime in its type. `keep` is a yes or a no on a parameter, so Anti checks less than Rust does. `struct Holder<'a>` has no counterpart.
- There is no `Rc` and no `Arc`. One place deletes an object: the `own` field that holds it, or a `delete` that you write.

For a C++ programmer:

- No `unique_ptr` parameter marks a function that takes an object over. `keep` says that it may be stored, and an `own` field inside the function takes a `keep` parameter alone.

## References to locals and uses after the end

### In short

A local ends with its block, so a pointer to it must not live longer than the block. The compiler refuses one that would, and names the check `escaping-local`. You may lend the address of a local to a function, and that function may hand it back. You may not return it from the function that declares the local. A `keep` parameter refuses it too, as [the section before](#the-rules-at-a-call) shows.

```anti
//! name: budget
import anti.io;

fn largest(costs: []int) -> *int
{
	let at = 0;
	for i, cost in costs {
		if cost > costs[at] {
			at = i;
		}
	}
	return &costs[at];
}

fn main() -> int
{
	let costs = [120, 640, 75];
	let most = largest(costs[0..costs.len]);
	io.println(f"the largest is {*most}");
	*most = 500;
	io.println(f"now {costs[0]}, {costs[1]}, {costs[2]}");
	return 0;
}
```

```text output
the largest is 640
now 120, 500, 75
```

`largest` gives the address of a number in the array of `main`. That is allowed, since the array belongs to the caller and lives on after the call. `costs[0..costs.len]` is a slice, the whole array handed over by its address.

The next function declares the array itself. The array ends with the function, so its caller would get the address of memory that is gone.

```anti refused
//! error: `&costs[1]` refers to the local `costs`, which ends at line
fn largest_of_today() -> *int
{
	let costs = [120, 640, 75];
	return &costs[1];
}
```

The message names the local and the line where it ends.

Three ways lead out of a refusal.

- Return the value in place of its address, `return x;`.
- Make the thing with `alloc`, and let the caller end it.
- Give a text of its own with `text.copy`, when the text lies in something local.

The compiler does not see everything. It follows no pointer past a `delete`, so a read after the end of a heap object compiles. `anti run` stops such a program and names the lines. Run your tests with it.

Cost: nothing at run time. The check happens while the program is compiled, in a dev build and in a release build.

### What you know

A C or C++ function may return the address of a local, and the caller reads a frame that is gone. clang and gcc warn for `return &x`, and neither language refuses it. A read after `free` or `delete` compiles in both, and AddressSanitizer finds it in a run that reaches it. Java and Python have neither mistake.

### The feature

A **reference to a local** is a pointer, a slice or a text that leads into a local. The safety check `escaping-local` follows references through one function at a time. It refuses one that would outlive its local, in every build.

These are references to a local `x`.

- `&x`, and the address of a field or an element of it.
- A slice `a[0..2]` of a local array, and the `p` of `for p in &a`.
- A struct, a tuple, an array or a `?T` that holds one of them, and a local that is set to one.
- The result of a call that was given one without `keep`, when the type of the result may lead into the local.

**What a reference may do.** It may stand in a local of its own block or of a block inside it. It may be passed alone to a parameter without `keep`. The function it goes to is lent it for the call.

```anti
//! name: refs
import anti.io;

class Counter
{
	pub n: int = 0,
}

struct Holder
{
	p: ?*int,
}

fn bump(c: *Counter, by: int) -> int
{
	c.n += by;
	return c.n;
}

fn square(xs: []int) -> int
{
	for x in &xs {
		*x = *x * *x;
	}
	return xs.len;
}

fn grow(p: *int)
{
	*p += 1;
}

fn total(xs: []int) -> int
{
	let sum = 0;
	for x in xs {
		sum += x;
	}
	return sum;
}

fn main() -> int
{
	let x = 41;
	let h = Holder { p: none };
	h.p = &x;
	grow(&x);
	let nums: [4]int = [1, 2, 3, 4];
	square(nums[0..4]);
	let c = Counter { };
	let after = bump(&c, 5);
	let p = h.p else { return 1; };
	io.println(f"x {*p}, squares {total(nums[0..4])}, counter {after}");
	return 0;
}
```

```text output
x 42, squares 30, counter 5
```

`h` stands in the block of `x`, so `h.p = &x` passes. `grow`, `square` and `bump` get the address lent.

**What it may not do.** It may not leave its block. The message names the reference, its local and the line where the local ends, and ends with the name of the check:

```text
app.anti:4:9: error: `&x` refers to the local `x`, which ends at line 5 [escaping-local]
```

The examples below leave out what follows "at line".

| Refused | What compiles instead |
|---|---|
| `return &x;` | return the value, or an object from `alloc` |
| a store into a local of an outer block or into a module variable | declare the local in the outer block |
| a store into memory behind a pointer, also of `alloc` | store memory of `alloc`, or a copy of the value |
| an argument at a `keep` parameter, or an `own` field | the same |
| a `yield` out of the handler that declares the local | `yield` a value |
| an argument that holds the reference inside a struct | pass the reference alone |

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
fn address() -> *int
{
	let x = 5;
	return &x;
}
```

`fn address() -> int` with `return x;` gives the value.

```anti refused
//! error: `a[0..2]` refers to the local `a`, which ends at line
fn head() -> []int
{
	let a: [3]int = [1, 2, 3];
	return a[0..2];
}
```

A slice for the caller is a slice of the heap, `alloc [2]int`, which the caller deletes. A function may also fill a slice that the caller passes.

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
fn main() -> int
{
	let p: ?*int = none;
	if true {
		let x = 5;
		p = &x;
	}
	return 0;
}
```

Here `let x = 5;` belongs above the `if`.

The locals and the `defer` statements of one block end last to first. So a `destruct` or a `defer` that stands before a local runs after it has ended. The check refuses the store where it sees such a read.

```anti refused
//! error: `&c` refers to the local `c`, which ends before the `destruct` of `h` reads it, declare `c` before `h`
import anti.io;

class Count
{
	pub n: int = 5,
}

class Holder
{
	pub m: ?*Count = none,

	fn destruct(self)
	{
		if let m = self.m {
			io.println(f"{m.n}");
		}
	}
}

fn main() -> int
{
	let h = Holder { };
	let c = Count { };
	h.m = &c;
	return 0;
}
```

With `let c` above `let h` the program compiles. It also compiles where `h.m = none;` follows before the block ends. A `return` between the two is refused, since the `destruct` runs there as well. One under `if h.m == none` passes, since it does not run while `h.m` holds `&c`. A `defer` that reads through `h.m` and stands above `let c` is refused the same way. So is one that gives `h.m` to a function of the module that reads through it. A `Holder` whose `destruct` does not read through `m` may hold `&c` in either order.

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
import anti.collection.{List};

fn fill(xs: *List<*int>)
{
	let x = 5;
	xs.push(&x);
}
```

`push` keeps its argument, so it takes a pointer into memory of `alloc`, or one that the caller got by `keep`. That holds in `main` too. An object may be shared by pointer for the whole life of the program. It comes from `alloc`, as `let player = alloc Player { };` with `defer delete(player);`.

```anti refused
//! error: `&spare` refers to the local `spare`, which ends at line
fn value(n: int) -> *int may fail
{
	fail "no";
}

fn pick() -> int
{
	let p = value(1) catch e {
		let spare = 7;
		yield &spare;
	};
	return *p;
}
```

```anti refused
//! error: `h` holds the local reference `&x`, and `read` could keep it, put `x` in an object of `alloc` and `defer` its `delete` before `h` [escaping-local]
struct Holder
{
	p: *int,
}

fn read(h: Holder) -> int
{
	return *h.p;
}

fn main() -> int
{
	let x = 5;
	let h = Holder { p: &x };
	return read(h);
}
```

`read(h)` would hide the reference from the check of `read`. The function takes the `*int` itself, `read(h.p)`, and `h` is used where it stands. A function of `Holder` is refused in the same way, since `h.f()` passes `&h`.

To pass the holder as a whole, let it refer to memory of `alloc`. An object, a struct or an array is made there, and a number becomes a part of one. The memory stands above the holder, so a `destruct` of the holder still finds it.

```anti
class Count
{
	pub n: int = 5,
}

class Holder
{
	pub m: ?*Count = none,

	pub fn close(self) { self.m = none; }
}

fn main() -> int
{
	let c = alloc Count { };
	defer delete(c);
	let h = Holder { };
	h.m = c;
	h.close();
	return 0;
}
```

With `let c = Count { };` and `h.m = &c;` the message for `h.close()` ends in "make `c` with `alloc` and `defer delete(c)` before `h`, and store `c`". That is the program above. For a value that you write in the call, `read(Holder { p: &x })`, it says "let `read` take `&x` itself".

**What a call gives.** A function that is given a reference may hand it back, so its result counts as one. It may be passed on alone, as in `show(b.text())`, and it may not leave the block.

```anti refused
//! error: `b.text(...)` may hold `&b`, which a call was given, and the local `b` ends at line
import anti.text;

fn label(n: int) -> str
{
	let b = text.Builder { };
	b.add(f"item {n}");
	return b.text();
}
```

The text lies in the builder, which ends with the function. The message goes on with the way out, "`text.copy` gives a text of its own". `return text.copy(b.text());` gives a text of its own, which the caller deletes. The check knows the functions of the library that give heap text. They are `text.copy`, `text.format`, `text.join`, `text.lower`, `text.upper`, `text.to_c` and `fs.list`.

A pointer that a function gives is judged by the call and not by the body. A pointer read from a field without `own` is no reference to the object.

```anti refused
//! error: `t` may hold `&room`, which a call was given, and the local `room` ends at line
class Enemy
{
	pub hp: int = 10,
}

class Room
{
	pub boss: ?*Enemy = none,

	pub fn boss_of(self) -> ?*Enemy
	{
		return self.boss;
	}
}

fn boss(e: *Enemy) -> ?*Enemy
{
	let room = Room { boss: e };
	let t = room.boss_of();
	return t;
}
```

`return room.boss;` compiles. The room does not own the enemy, so the pointer outlives the room.

**What an `own` field holds.** The teardown of a local object deletes what its `own` fields hold. So a text, a slice or an object read from such a field is a reference to the local.

```anti refused
//! error: `h.name` refers to the local `h`, which ends at line
import anti.text;

class Hero
{
	pub own name: str = "",
}

fn name_of(n: int) -> str
{
	let h = Hero { name: text.format(f"hero {n}") };
	return h.name;
}
```

The message goes on with the two ways out: "give the field another value after the read, or `text.copy` gives a text of its own". After the `=` the caller owns what the function read, and the teardown deletes the new value of the field. The type of the field says which value fits.

| Field | The value to leave in it |
|---|---|
| `str` | `""`, which takes no `free` |
| `?*T`, a `?*` pointer to an interface | `none`, which takes no `delete` |
| `[]T` | an empty slice, `alloc [0]T` |
| `*T` | a new object. A field that is emptied often is declared `?*T` |

Three more values end with the object. An `own` field behind another does, `h.next.name`. An element of an `own` slice or collection does, `h.parts[0]`. The last is a value that the program gave to such a field and then returns, since the object deletes it.

```anti refused
//! error: `h` owns `s` from line
class Hero
{
	pub own next: ?*Hero = none,
}

fn squire() -> *Hero
{
	let h = Hero { };
	let s = alloc Hero { };
	h.next = s;
	return s;
}
```

`return s;` is refused where the `=` stands before it in the same block with no call between. Beside the object such a value goes where the program needs it. `g.player = p; g.all.push(p);` compiles for a local `g` that owns `player` and lists its heroes in `all`. An `=` takes an element out as it does a field: `let p = h.parts[0]; h.parts[0] = none; return p;`. In a loop `for i, x in h.parts` the line `h.parts[i] = none;` does it for `x`. A loop that moves every hero to another list empties the first one after it: `for x in g.items { out.push(x); } g.items.clear();`. For a `return` the `=` or the call stands before it, since a `defer` does not count there. A place outside that holds an element for a moment is refused as well, `current = x; show(); current = none;`.

One object has one owner. A name at two `own` fields of a literal is refused, `Game { player: e, boss: e }`. So is `g.player = e; g.boss = e;` in the block of a local `g`, unless a later line empties a field or calls a function that reaches `g`. A class with a `destruct` is left out, because its `destruct` may empty one of the two.

The error of a `catch` is such an object, since the handler deletes it at its end. A program that keeps `e.message` past the handler meets the same refusal.

```anti refused
//! error: `e.message` refers to the local `e`, which ends at line
fn load(n: int) -> int may fail
{
	fail f"no file {n}";
}

fn main() -> int
{
	let last = "";
	let n = load(1) catch e {
		last = e.message;
		yield 0;
	};
	return n + last.len;
}
```

Each function below takes the value out or copies it.

```anti
//! name: taken
import anti.io;
import anti.text;

class Hero
{
	pub own name: str = "",
	pub own next: ?*Hero = none,
}

fn load(n: int) -> int may fail
{
	fail f"no file {n}";
}

fn name_of(n: int) -> str
{
	let h = Hero { name: text.format(f"hero {n}") };
	let t = h.name;
	h.name = "";
	return t;
}

fn follower() -> ?*Hero
{
	let h = Hero { next: alloc Hero { name: text.copy("squire") } };
	if let n = h.next {
		h.next = none;
		return n;
	}
	return none;
}

fn main() -> int
{
	let name = name_of(1);
	defer delete(name);
	let f = follower() else { return 1; };
	defer delete(f);
	let last = "";
	let n = load(7) catch e {
		last = text.copy(e.message);
		yield 0;
	};
	defer delete(last);
	io.println(f"{name}, {f.name}, {last}, {n}");
	return 0;
}
```

```text output
hero 1, squire, no file 7, 0
```

The `=` stands after the read and counts to the end of its own block. One in each branch of an `if` does not count after the `if`. A store passes too where the `=` follows it in the same block, as `all.push(h.next); h.next = none;` does. A field of an object from `alloc` or of a parameter gives no such reference, since the function does not end that object by itself.

**An object whose parts others keep** comes from `alloc`. A game owns its hero, and the list of actors, the camera and the enemies point at the hero as well. In a local `let g = Game { };` the hero is a reference to `g`. It may be passed alone, as in `show(g.hero)`, and walked, as in `for p in [g.hero, g.foe]`. The check refuses `g.actors.push(g.hero);`, since `push` keeps it, and `c.update();` of a camera that holds it.

```anti refused
//! error: `c` holds the local reference `g.hero`, make `g` with `alloc` to share it [escaping-local]
class Player
{
	pub hp: int = 10,
}

class Game
{
	pub own hero: *Player,
}

class Camera
{
	pub target: ?*Player = none,

	pub fn update(self) { }
}

fn main() -> int
{
	let g = Game { hero: alloc Player { } };
	let c = Camera { };
	c.target = g.hero;
	c.update();
	return 0;
}
```

With the game on the heap, or behind a parameter `g: *Game`, all of that compiles.

```anti
//! name: game
import anti.collection.{List};
import anti.io;

class Player
{
	pub name: str,
	pub hp: int = 10,
}

class Camera
{
	pub target: ?*Player = none,

	pub fn update(self)
	{
		if let t = self.target {
			io.println(f"camera on {t.name}");
		}
	}
}

struct Pair { a: *Player, b: *Player }

class Game
{
	pub own hero: *Player,
	pub own foe: *Player,
	pub actors: List<*Player>,
	pub camera: Camera,
}

fn fight(p: Pair)
{
	p.a.hp -= 1;
	p.b.hp -= 3;
}

fn start(g: *Game)
{
	g.actors.push(g.hero);
	g.actors.push(g.foe);
	g.camera.target = g.hero;
}

fn main() -> int
{
	let g = alloc Game { hero: alloc Player { name: "Ann" }, foe: alloc Player { name: "orc" } };
	defer delete(g);
	start(g);
	fight(Pair { a: g.hero, b: g.foe });
	g.camera.update();
	for p in g.actors {
		io.println(f"{p.name} {p.hp}");
	}
	return 0;
}
```

```text output
camera on Ann
Ann 9
orc 7
```

`hero` and `foe` are the `own` fields, so each player has one owner. `actors` and `camera` hold plain pointers, which the teardown leaves alone. This is the normal form for the state of a program: one `alloc` in `main`, one `defer`, and functions that take the pointer.

What `g` owns still ends with `g`. After `defer delete(g);` a `return g.hero;` compiles, and the caller gets an object that is deleted. The compiler does not say so.

**Loops over a collection.** `m.get(k)` of a map and `l[i]` of a list are calls. A pointer, a slice or a text that one gives does not leave the block of a local collection. A loop gives the elements themselves, so it is the way to hand on what a local collection holds.

```anti
//! name: loops
import anti.collection.{List, Map};
import anti.io;

class Enemy
{
	pub hp: int = 10,
}

fn gather(found: *List<*Enemy>)
{
	let by_name = Map<str, *Enemy> { };
	by_name.set("orc", alloc Enemy { hp: 4 });
	by_name.set("elf", alloc Enemy { hp: 5 });
	for e in by_name.values() {
		found.push(e);
	}
}

fn blocks(found: *List<[]byte>)
{
	let by_name = Map<str, []byte> { };
	by_name.set("a", alloc [2]byte);
	by_name.set("b", alloc [3]byte);
	for (name, bytes) in by_name {
		found.push(bytes);
	}
}

class Found
{
	pub own enemies: List<*Enemy>,
	pub own bytes: List<[]byte>,
}

fn main() -> int
{
	let f = Found { };
	gather(&f.enemies);
	blocks(&f.bytes);
	let hp = 0;
	for e in f.enemies {
		hp += e.hp;
	}
	io.println(f"hp {hp}, blocks {f.bytes.len()}");
	return 0;
}
```

```text output
hp 9, blocks 2
```

`m.values()` is a call too. Where an element might point into the map itself, by its type, the element of that loop is refused. A `[]byte` and an `*int` are such types, since the table of a map holds bytes and numbers. The loop over the map, `for (name, bytes) in by_name`, passes there.

```anti refused
//! error: `bytes` may hold `&by_name`, which a call was given, and the local `by_name` ends at line
import anti.collection.{List, Map};

fn blocks(found: *List<[]byte>)
{
	let by_name = Map<str, []byte> { };
	for bytes in by_name.values() {
		found.push(bytes);
	}
}
```

**Values of a statement.** A struct that a call gives without a name lives until the end of its statement. So `made(1).me().x` reads through a pointer into that value, and a name that would keep the pointer is refused. A `let` for the value is the way out.

```anti refused
//! error: `made(...)` ends with this statement, bind it with `let` first [escaping-local]
struct Vec
{
	x: int = 0,

	fn me(self) -> *Vec
	{
		return self;
	}
}

fn made(x: int) -> Vec
{
	return Vec { x: x };
}

fn main() -> int
{
	let p = made(1).me();
	return p.x;
}
```

`let v = made(1); let p = v.me();` compiles. A chain on a struct that may point into its own parts needs a `let` for each step for the same reason. `let c = a * b + d;` is then written `let t = a * b;` and `let c = t + d;`.

**Copies in an `Arena`.** A copy in a `mem.Arena` of [chapter 12]({{% relref "12-memory" %}}) ends with the `Arena`, so it is a reference to it. A function that builds texts for its caller takes the `Arena` of the caller.

```anti refused
//! error: `texts.copy(...)` may hold `&texts`, which a call was given, and the local `texts` ends at line
import anti.mem;

fn title(name: str) -> str
{
	let texts = mem.Arena { };
	return texts.copy(name);
}
```

```anti
//! name: arena
import anti.io;
import anti.mem;
import anti.text;

fn title(texts: *mem.Arena, name: str) -> str
{
	let b = text.Builder { };
	b.add(f"Sir {name}");
	return texts.copy(b.text());
}

fn main() -> int
{
	let texts = mem.Arena { };
	let a = title(&texts, "Robin");
	let b = title(&texts, "Galahad");
	io.println(f"{a}, {b}");
	return 0;
}
```

```text output
Sir Robin, Sir Galahad
```

No text has a `delete` of its own. All of them go with `texts` at the end of `main`.

**Parts that a function stores.** A new object may hold the address of a local, and a call may take that object. It is refused where every run of the function called stores the part that holds the address.

```anti refused
//! error: `stash` stores `h.p`, which is `&x`, and `x` ends at line 24, put `x` in an object of `alloc` [escaping-local]
struct Holder
{
	p: *int,
}

class Last
{
	pub seen: ?*int = none,

	pub fn stash(self, h: *Holder)
	{
		self.seen = h.p;
	}
}

fn hold(p: *int) -> *Holder
{
	return alloc Holder { p: p };
}

fn leaks(l: *Last)
{
	let x = 1;
	l.stash(hold(&x));
}
```

The signature stays the contract: a function marks a parameter with `keep` to store the argument itself. What a body does with the parts of an argument finds a program that is wrong for certain, and nothing else. The library file of a module says it, so the refusal holds across modules. A body that starts to store a part may refuse a caller in another module.

The message names the function, the part it stores and the local. An object of `alloc` lives until its `delete`, so make the local with `alloc` and delete it after the last use of the holder. For an `int` or another plain value, put it in a field of such an object.

The check passes a call where the function stores another field, and one where anything after the store may take it back.

```anti
//! name: borrowed
import anti.io;

class World
{
	pub enemies: int = 0,

	pub fn spawn(self, keep name: str) -> *Actor
	{
		self.enemies += 1;
		return alloc Actor { world: self, name: name };
	}
}

class Actor
{
	pub world: *World,
	pub name: str,
}

class Screen
{
	pub last: str = "",
	pub current: ?*World = none,

	pub fn note(self, a: *Actor)
	{
		self.last = a.name;
	}

	pub fn show(self)
	{
		if let w = self.current {
			io.println(f"{w.enemies} after {self.last}");
		}
	}

	pub fn run(self, a: *Actor)
	{
		self.current = a.world;
		self.show();
		self.current = none;
	}
}

fn main() -> int
{
	let s = Screen { };
	let w = World { };
	let a = w.spawn("orc");
	defer delete(a);
	s.note(a);
	s.run(a);
	return 0;
}
```

```text output
1 after orc
```

`note` stores the name and not the world. `run` lends the world to `show` and takes it back.

A store counts under these rules:

- It is a plain statement of the body. A store in a branch, a loop, a `defer` or a handler counts for nothing, and neither does one after a way out.
- The function called is known. A public method called through a pointer is not, since a class in another module may replace it. It is known for an object in a variable of its own class, as `s` in `main`.
- Nothing after the store may change an object. Reads, new objects, `io.println` of plain values and an `=` to a number change none. Any other `=`, a `delete`, a `destruct` and most calls may.

A result counts the same way, from the point where the value is made. Every `return` must give the same part of the argument.

**Where the check is stricter than the program.** It proves no order between statements, so it refuses some programs that would run right.

- A pointer that may lead to several places counts as leading to all of them.
- A pointer read from a local whose address went to a function may lead anywhere, so no reference is stored through it. `for e in &t { (*e).q = &x; }` is refused for that reason, and `for e in t { e.q = &x; }` passes.
- A local that a `defer` or a function literal names holds what any `=` of the function gives it.
- A function literal returns no reference to a local of the function around it.
- A result of a call that may refer to more than 16 locals is no argument of a further call.

### What the compiler does not find

The check walks one function. Of the functions it calls it knows the signature and what their bodies store. What a type does not show it does not see. Each of these compiles and leaves a pointer to an ended place.

- A `next` of the program that gives the address of a field of its own iterator. The element leaves the block of a local iterator. The iterators of the library have no such `next`.
- A parameter that comes back from a call, `let g = same(p);`, and is then stored without `keep`.
- A pointer to a field that a class below declares, given by a function that takes the class above. `part_of(b)` with a `b: *Base` that leads to a local `Low` may return a struct that holds `&low.n`, found by `b as? *Low`.
- A value given to a field, `g.player = e;`, and then used in another form than a plain `return e;`: `out.push(e);`, `return e.s;` or `return (e, 1);`. The same holds for an element `x` that goes through a function, `return id(x);`.
- A place inside a collection that also stores a pointer of that type. The `iter` of a pool with `nodes: [8]Node` and `first: ?*Node` may give `&self.nodes[i]`, and the check takes it for a pointer that the program put in.
- A value that goes into an own list of a local and is used on, `g.items.push(e); return e;`. The same holds for a function that stores it, `h.set(t); return t;`, for a swap, and for an `=` in another block or before a call.
- An element that goes to a list outside, with a call after it that could have emptied the object: `for x in g.items { out.push(x); } return g.items.len();`. The check does not know what the call does. It also takes a pointer or a text in a later local for a way to the object. So `let s = "done"; io.println(s);` after the loop has the same effect.
- Another name for a given value, `let u = t; h.s = t; return u;`, and a part read before, `let n = e.next; g.player = e; return n;`.
- An element of an own list that your own iterator walks, or that went through a second list: `for x in g.items { g.all.push(x); }` and then `for y in g.all { out.push(y); }`.
- An element that a local object owns, stored through a pointer: `let w = world(); for x in g.items { w.hero = x; }`.
- A text or a part of a tuple that `as?` leads to: `if let l = text_of(b.text()) as? *L { return l.t; }` of a local `b`, and `let (b, i) = pair(&x);` followed by `b as? *L`.
- A part of an object that the function itself deletes, `let g = made(); defer delete(g); return g.hero;`. The check knows the end of a local and not that of an object of `alloc`.
- A cast that hides what a pointer leads to, such as `p as *u32` of a `p: *int` in a struct that a function returns.
- A store through the address of an `own` field, `let at = &b.one; *at = &n;`. The teardown of `b` then deletes a local, which is a bad free.
- A parameter without `keep` inside a struct, `use(Pair { a: p, b: p })` or `store(&h)` of a local `h` that holds it, whose part the function stores.
- A part that a function puts in a list it was given, `l.push(h.p);` or in a list of its own object, `self.parts.push(h.p);`.
- A holder that lies in a list, `stash(l[0])`, one that a loop gives, `for h in l { stash(h); }`, and a part that a function literal stores.
- A store under a condition, `if h.live { self.seen = h.p; }`, and a result that only one of two `return`s gives.
- The result of a call that holds a reference, where antic does not know the body that stores the part. That is a call through an interface or a function value, as `leaves` below shows, an `extern fn`, and a public method through a pointer.
- A part that a function reads from another object than the one that holds the reference, `last = a.next;`. The same holds for a part behind more than four reads.
- A store that a later statement might take back and does not. `h.track(hold(&x)); h.next_frame();` compiles where `next_frame` changes any object.
- A reference to a later local, read at the end of the block in one of these ways:
  - by a function that a `destruct` calls with the pointer, `if let k = self.m { k.show(); }`
  - by a `destruct` of another module
  - under an `if` that asks for something else, `if self.open { }`, or after a `return` in such an `if`
  - under an `if` that asks for the length of a slice, `if self.xs.len > 1 { }`
  - by a `defer` that gives the place to a function of another module, or to one that hands it on or reads it under such an `if`
  - after a `break` that leaves a loop before the `=` that gives the place another value
  - by a `defer` that reads the place through a pointer to the object, `let q = &h; defer show(q.m);`
  - through a second local, `h.p = &s; s.m = &c;`, where `s` stands before `h` or nothing reads through `h.p`
  - out of an object whose address another local or a function literal has, or after a store through a pointer to it
  - out of a place that a call or a struct gave the reference, or out of an element at an index that is not constant
  - after a later `=` that gives the place another value on some paths alone, `h.m = &c; if done { h.m = none; }`

```anti
struct Holder
{
	p: *int,
}

interface Watcher
{
	fn watch(self, h: *Holder);
}

class Last implements Watcher
{
	pub seen: ?*int = none,

	pub fn watch(self, h: *Holder)
	{
		self.seen = h.p;
	}
}

fn hold(p: *int) -> *Holder
{
	return alloc Holder { p: p };
}

fn leaves(w: *Watcher)
{
	let x = 1;
	w.watch(hold(&x));
}
```

`leaves` compiles, and the `Last` of its caller points into a frame that has ended. A function that takes the `*Last` itself is refused.

**A use after the end** of an object on the heap compiles as well. `delete` ends an object for every pointer to it, and no check of the compiler follows them. That covers a second `delete`, two `own` fields with one object, and a function literal that reads an object after its `delete`. It covers the slice of `items()` and the pointers of `refs()` of a list too, since a `push` that grows the list frees the block they lead into. [Chapter 16]({{% relref "16-collections#list" %}}) describes the growth.

```anti
class Node
{
	pub n: int = 0,
}

fn end_and_read(p: *Node, read: fn() -> int) -> int
{
	delete(p);
	return read();
}

fn late() -> int
{
	let p = alloc Node { n: 1 };
	return end_and_read(p, fn() { return p.n; });
}
```

`late` compiles, and the call of `read` reads freed memory.

`--memory-checks` finds such mistakes in a run that reaches them. `anti run` and `anti test` have it on. A plain dev build and a release build run on with whatever the memory holds.

| Mistake the compiler lets pass | `--memory-checks` |
|---|---|
| A read or a write of an object after `delete` | reported as a use after free |
| A second `delete` of an object | reported as a use after free in `anti_rt_delete` |
| A second `delete` of a slice or of a struct | reported as a double free |
| A value that `=` into an `own` field loses, and a `delete` that is missing | reported as a leak at exit. The runtime of AddressSanitizer of Windows has no leak check |
| A literal that came through a call, or a local, that an `own` field deletes | stopped at the `free` |
| A reference to a local read after its block ends | nothing. The memory checks cover the heap alone |

The last row is why `escaping-local` stops a build: no later check finds what it refuses.

### How antic builds it

The check runs in the checker, after the types of the function are known, and leaves nothing in the code. A program it accepts compiles to the same code with it as without it. `stale` reads a freed object, which no check stops, and the code does exactly what the source says.

```anti
//! name: escape
class Node
{
	pub n: int = 0,
}

fn stale() -> int
{
	let p = alloc Node { n: 1 };
	delete(p);
	return p.n;
}
```

```ir excerpt=escape target=linux-x86_64 mode=dev
    %4 = copy ptr %0
    %5 = addr @escape.Node.descriptor:written
    call void @anti_rt_delete(%4, %5)
    %6 = ptradd inbounds %4, offset_of escape.Node.n
    %7 = load i64 %6 !type escape.Node.n
    ret i64 %7
```

- `anti_rt_delete` runs the teardown of the node and gives its memory to `free`.
- The `load` reads `n` from the freed memory. `free` may have handed the block to the allocator's lists, so the load reads whatever stands there.

Where it lives: `sema_check_escapes` of `src/antic/sema_escape.c` is `escaping-local`, with its rules in the DESIGN comments of the file. `sema_find_facts` of `src/antic/sema_facts.c` finds what each body does with the parts of its parameters.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes per value | 0 | 0 |
| Instructions, calls into the runtime, checks | 0 | 0 |
| Atomic operations and locks | 0 | 0 |

The check costs compile time alone. A refusal asks for a change of the code, and the change has its price. An object on the heap costs an `alloc` and a `delete`. `text.copy` costs an allocation and the copy of the bytes.

### Pitfalls

For a Java or a Python programmer:

- A reference to a local is valid inside its block alone. An object that must live on comes from `alloc`.
- A function literal keeps nothing alive. It may still read an object after its `delete`.

For a C programmer:

- `return &x` is an error and not a warning. So is the same address passed through a local or a field of an outer block.

For a C++ programmer:

- The check reads signatures and one body. It has no lifetimes to write, and `keep` is the one mark.
- Nothing overrules the check. Code that is right and that the check refuses takes another form.
