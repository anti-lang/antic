---
title: "Ownership"
description: "own, values and class values, teardown, the rules at a call and the safety check escaping-local."
summary: "`own`, values and class values, teardown, the rules at a call and the safety check `escaping-local`, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-10-26T12:00:00+01:00
draft: true
weight: 110
tags: [compilers, programming-languages]
keywords: [ownership, borrowing, teardown]
---

A value owns nothing and copies as its bytes. An object of a class owns what its `own` fields point at. It stays where it is made: no class value is copied, passed or returned. An object in a frame is torn down at the end of its block, and an object on the heap is ended by `delete`. Ownership costs no byte per value, and a copy runs no code beside the copy of its bytes.

## own

### What you know

Java frees an object when no reference reaches it, so no reference owns anything. In C the owner of a block is a convention, and a comment says who calls `free`. C++ writes the owner as `std::unique_ptr<T>`, whose destructor frees. A reference and a raw pointer of C++ borrow, and nothing checks that the borrower stops before the owner frees.

### The feature

`own` before a pointer field or a slice field of a class says that the object owns the memory behind the field. The teardown follows the word.

- The teardown of the object frees the memory. An `own` pointer to a class is deleted through the table of the object it points at. An object of a derived class therefore runs its own teardown. The elements of an `own` slice are torn down last to first, and then the buffer is freed.
- `=` to the field frees nothing. The program deletes the old value first, and the memory checks report a value it loses.

A pointer field without `own` is an address. The teardown leaves it alone.

A class value held inline in a field is part of the object and needs no word. It is torn down with the object.

`own` stands on a pointer or a slice field of a class and nowhere else. A `str` is immutable and shared, an inline value is owned already, and a struct owns nothing. A parameter, a local and a result take no `own`.

A pointer stored in an `own` field makes the object its owner. Nothing refuses a second `own` field that takes the same local, and the two teardowns then free one object twice. An `own` field takes a value as a parameter marked `keep` does, by `=` and in a literal. So the safety check `escaping-local` refuses the address of a local there, though the object may end in the same block, and a parameter without `keep`. The teardown would free memory that it must not free. [References to locals and uses after the end]({{% relref "11-ownership#references-to-locals-and-uses-after-the-end" %}}) holds the check and what finds the others.

A pointer parameter or a slice parameter is an address, and the function reads and changes through it. `for p in &s` gives each element of a slice as a pointer.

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

The checker refuses each of the following.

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

`own` stands on a pointer, a pointer to an interface, a slice, a `str`, and on a `List`, a `Map` and a `Set` of `anti.collection`. An `own` slice and an `own` collection delete each element that is a pointer, a slice or a `str`, last to first, and then the storage. Of a map the teardown deletes the value and the key of each entry. The same field without `own` leaves the elements alone, and a plain `delete` of a slice does too.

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

The end of `main` deletes both members and the text of `title`. `names` has no `own`, so its literal stays. An `own` text field and an `own` list of `str` hold text of the heap alone, as `text.format` and the other functions of `anti.text` give it. A literal in one is a bad `free`, which `--memory-checks` reports. `""` is the one text that takes no `free`, so a field may start with it.

`=` from one `own` field into another gives the object two owners, and both teardowns delete it. A program moves the object out of an `own ?*T` field by reading the field into a local and writing `none` into the field, which frees nothing. A list whose nodes own their successor pushes and pops at its front so.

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

`pop_front` takes the first node out of `head`, then moves the second from the first node's `next` into `head` and writes `none` into that `next`. The node it returns owns nothing more, and `main` deletes it. The two nodes left go with `c` at the end of `main`.

### How antic builds it

`own` is a fact of the checker. It does not change the layout of a value.

```llvm excerpt=owners target=linux-x86_64 mode=dev
define hidden void @owners.brighten(ptr noundef nonnull dereferenceable(56) %p0, i8 zeroext noundef %p1) #0 {
...
define hidden noundef i64 @owners.sum(i64 %p0.0, i64 %p0.1) #0 {
...
define hidden void @owners.drop(ptr noundef nonnull dereferenceable(56) %p0) #0 {
```

`brighten` and `drop` both take a `*Sprite`, the same `ptr` with the same facts. That `drop` ends the object stands in its text and not in its type. The `[]byte` of `sum` is the two words of every slice, the address in `%p0.0` and the length in `%p0.1`.

`own` reaches the code through the teardown that antic writes for every class, a function named `<Class>.destroy`. The table of the class holds it. `delete(s)` is one call, `anti_rt_delete(s, descriptor)`. The runtime reads the teardown from the table of the object and calls it, then frees the object.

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
- The first three lines are the body of `destruct`, which the release build inlined. The `destruct` of a class runs before its fields go, so the body still reads what the object owns.
- The fields go last to first. `shadow` stands at offset 24. `anti_rt_delete` tears down the object behind it through that object's own table and frees it. A pointer that holds `none` does nothing there.
- `pixels` stands at offset 8, and the load reads the address of its buffer. `anti_rt_delete_text` releases the buffer with `free` of the C library, and passes over the address of `b""`, which owns no memory. A byte has no teardown.
- Each `own` field holds `none` after its teardown, so a second teardown of the same object frees nothing.
- `atlas` at offset 32 and `name` at offset 40 are not `own`, and no instruction touches them.

A dev build writes the same calls in the same order and calls `destruct` where the release build inlined it. Dev mode adds no check here, and a release build removes no call.

Where it lives: `lower_class_teardown` and `destroy_buffer` of `src/antic/lower_owning.c` write the teardown. `anti_rt_delete` of `src/rt/object.c`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes `own` adds to a field | 0 | 0 |
| Bytes of an `own` pointer field | 8 | 8 |
| Bytes of an `own` slice field | 16 | 16 |
| Teardown of an `own` pointer to a class | one `anti_rt_delete`, one indirect call of the teardown, one `free`, one store of `none` | the same |
| Teardown of an `own` slice of bytes | one `anti_rt_delete_text` with one `free`, one store of `none` | the same |
| Checks | the test for a zero table in `anti_rt_delete` | the same |
| Atomic operations | what a `destruct` of the program does | the same |
| Locks | 0 | 0 |

`size_of(Sprite)` is 56: the table pointer, 16 bytes of `pixels`, 8 of `shadow`, 8 of `atlas` and 16 of `name`. The same class without the two words `own` has the same 56 bytes.

The example allocates four blocks, two sprites and two pixel buffers. `drop(s)` frees all four with one `delete` in the source. No option turns the test for a zero table off.

Three forms hold a part of an object, and the counts above choose between them.

| Form | Bytes in the object | Heap allocations | Teardown |
|---|---|---|---|
| a class value held inline | the size of the value | 0 | a direct call of the part's teardown, or nothing for a part that owns nothing |
| `own p: *T` or `own p: ?*T` | 8 | 1 per part | `anti_rt_delete`, an indirect call, one `free` |
| `p: *T` without `own` | 8 | 0 | none |

A part with the life of its object and one type is held inline: it costs no allocation and no indirection. An `own` pointer is the form for a part that may be absent, that changes its owner or that holds a derived class. It is also the form for the next node of a recursive structure, which cannot hold itself inline. A plain pointer is the form for an object that lives longer than the holder, such as the texture of the example.

### Pitfalls

For a Java programmer:

- A pointer field without `own` keeps nothing alive. The object behind it may be deleted while the field still holds its address.
- `delete` is written for every `alloc`, either by the program or by the `own` field of an owner. Nothing collects an object that no pointer reaches.

For a C programmer:

- `own` frees with the object. A `delete` of the same field in `destruct` frees it twice. Memory that a class gives back its own way, with `fclose` or a function of a library, stands in a field without `own`.
- `=` to an `own` field frees nothing, as `=` to a plain pointer field does not. The program deletes the old value before the `=`, and `--memory-checks` reports a value it loses.
- An `own` field takes memory of `alloc`. The address of a local stored into an object that a parameter or `self` reaches is refused. Stored into an object the function allocated itself, it compiles, and the teardown frees a stack address.

For a C++ programmer:

- An `own` field is a `unique_ptr` without the wrapper type and without `reset`: the field is 8 bytes, the class teardown frees it, and `=` frees nothing.
- `std::move` of a `unique_ptr` field is a read of the field and an `=` of `none`. A plain `=` from one `own` field into another copies the pointer, and both teardowns free it, as in C++.
- A `*T` parameter without `keep` is lent for the call. One marked `keep` may be stored by the function. An `own` field takes that one alone.

## Values and class values

### What you know

`b = a` in Java copies a reference, and both names reach one object. In C it copies the bytes, and a struct that holds a pointer then has two holders of one block. C++ calls the copy constructor, which may allocate, and `std::move` leaves the source in a valid state that the program may still name.

### The feature

A value copies as its bytes, by `let`, `=`, an argument, `return` and a literal. That holds for a number, a `str`, a pointer, a slice, a tuple, an array, a `?T` and a struct. A pointer in the copy points where the original points. No copy allocates, and none runs code of the program. A value owns nothing, so its end runs nothing either.

A class value is the exception, since its teardown would run once per copy. It is made in one of four places and stays there.

- In a `let`.
- In an inline field of a class, by the literal of its owner or the default of the field. A `construct` changes the parts of such a field and never assigns the field.
- As an element of an array that a `let` or a class field holds.
- On the heap, by `alloc`.

`&x` hands it on. A `let`, an `=`, an argument, a `return` and `*p` that would copy it are refused. No struct, tuple, union or `?T` holds a class value, since each of those copies. Such a type holds a pointer to the object. A generic takes a class as its argument where it keeps the value in place, by [chapter 10]({{% relref "10-generics" %}}).

`*alloc T { }` is refused. The dereference would drop the only pointer to a new object, and nothing could free it.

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

The checker refuses each of the following.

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

```anti refused
//! error: a class value cannot be copied, pass `&x`
class Box
{
	pub n: int = 0,
}

fn from_pointer(p: *Box) -> int
{
	let b = *p;
	return b.n;
}
```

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

### How antic builds it

A copy is a load and a store for a value of one register and a `memcopy` for a larger one.

```ir excerpt=values target=linux-x86_64 mode=dev
fn values.main() -> i64 {
...
    lifestart %1
    memcopy %1, %0, values.Point
    store i64 10, %1 !type values.Point.x
```

`%0` is the slot of `p` and `%1` the slot of `q`. `memcopy` copies the 16 bytes, and nothing marks `p` afterwards. A class value has no such line anywhere: its literal writes the table pointer and the fields into the place where it stays.

Where it lives: `sema_refuse_class_copy` of `src/antic/sema_value.c` refuses the copy of a class value. `lower_build_into` of `src/antic/lower_expr.c` writes a value into its place.

### What it costs

| Operation | Bytes copied | Heap allocations | Calls into the runtime | Other |
|---|---|---|---|---|
| A copy of a value | its size | 0 | 0 | none |
| A class value in a `let`, a field or an element | 0 | 0 | 0 | the stores of its literal |
| `&x` of a class value | 0 | 0 | 0 | none |

The lowering is the same in dev and in release. A copy costs no atomic operation and takes no lock.

### Pitfalls

For a Java programmer:

- `let b = a;` of an object is refused, and `let b = &a;` makes a second name of it. `let q = p;` of a struct makes a second value.

For a C programmer:

- A struct with a pointer copies the pointer. Two copies reach one block, and the program decides which of them frees it.

For a C++ programmer:

- No copy constructor and no move constructor exist. A thing that is copied is a struct, and an object that must reach another owner is on the heap behind a pointer.

## Teardown

### What you know

C++ runs the destructors of the locals at the end of their scope, last to first. Java has no destructor. A `finally` block or try-with-resources closes the files and locks that the collector leaves open. C frees by hand on every path out of a function, which is where its leaks come from.

### The feature

A class value in a `let` is torn down at the end of its block. That holds on every exit: the closing brace, `return`, `break`, `continue`, `fail` and a `try` that forwards an error. The effect is that of a `defer` written after the `let` that tears the local down. The locals and the `defer` statements of a block run in one order, the last one first.

- The teardown takes the classes of the chain one after the other, the concrete class first. Each runs its `destruct`, deletes what its `own` fields hold and tears down its inline class values, both last to first.
- A local array of class values tears its elements down last to first.
- Every other value has no teardown.

An object on the heap is never torn down by itself. `delete(p)` runs the teardown and frees the memory. `delete` takes a pointer to a class.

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

The checker refuses the following.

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

A zero table there is an error of the program, such as a value that C code cleared. `anti_rt_table_unset` ends the program with the name of the class.

The teardown of the class is the function of the section on `own`. For `Res` it is one call.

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

Two forms end an object, and the counts above choose between them.

- The end of the block costs one teardown sequence per exit and no allocation. It is the form for an object whose life is the block.
- `delete(p)` costs one call into the runtime, one indirect call and one `free`, beside the `malloc` that made the object. It is the form for an object that outlives the function that made it.

### Pitfalls

For a Java programmer:

- The teardown runs at a known place, the end of the block. A `destruct` may close a file or release a lock, and no `finally` is needed for it.
- An object of `alloc` has no such place. Without `delete` it stays until the program ends.

For a C programmer:

- A `delete` by hand of what an object owns frees it twice, since the teardown frees it again.
- A `return` in the middle of a function tears down the objects made so far. No `goto cleanup` is written.

For a C++ programmer:

- No temporary of a class exists. An object has a name, a field, an element or a pointer, so no question arises about the end of one that an expression made.
- A constructor that fails runs the `destruct` of each base that was built and no `destruct` of its own class, as [chapter 9]({{% relref "09-classes" %}}) shows.
- `delete` of a pointer to a struct gives the memory back and runs nothing, since a struct has no teardown.

## The rules at a call

### What you know

Java passes every object as a reference by value, so the callee and the caller reach one object and neither owns it. C passes bytes, and a comment says whether the callee frees a pointer it receives. C++ chooses per parameter: by value with a copy, by reference, or by value of a `unique_ptr` with a move at the call.

### The feature

A parameter receives a copy of its argument, and the caller keeps the argument unchanged.

| Parameter | What the call passes | What the function may do with it |
|---|---|---|
| `p: Point`, a value | the bytes of the value | read it, change its own copy, store it, return it |
| `b: *Box` | the address | read and change the object, store the pointer, return it, `delete` it |
| `b: Box`, a class value | refused | none |

No parameter takes ownership in its type. A function that ends the object behind a pointer, or stores the pointer in an `own` field, says so in its text. The caller uses the object no more. The compiler refuses no use after it. [References to locals and uses after the end]({{% relref "11-ownership#references-to-locals-and-uses-after-the-end" %}}) says what finds such a mistake.

The object of a call, `self`, is a pointer to the object. A function of a class reads and changes the object in place.

`keep` before a parameter says that the function may store it. It stands on a parameter whose type holds a pointer or is a type parameter, and `keep self` marks the object of the call. The mark is a part of the signature, so a `concrete fn` has the marks of the function it replaces. A function that stores a parameter without the mark is refused. [References to locals and uses after the end]({{% relref "11-ownership#references-to-locals-and-uses-after-the-end" %}}) holds both checks.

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

`shifted` adds 100 to its own copy and returns 101, and `p.x` is still 1 after it. `bump` writes through a pointer. `end` deletes the object it is given, and `main` names `h` no more after the call.

The checker refuses the following.

```anti refused
//! error: `own` stands on a field of a class
class Box
{
	pub n: int = 0,
}

fn end(own b: *Box)
{
	delete(b);
}
```

### How antic builds it

The kind of a parameter shows in the signature of the function.

```llvm excerpt=calls target=linux-x86_64 mode=dev
define hidden noundef i64 @calls.shifted(ptr byval([24 x i8]) align 8 %p0) #0 {
...
define hidden void @calls.bump(ptr noundef nonnull dereferenceable(16) %p0) #0 {
...
define hidden void @calls.end(ptr noundef nonnull dereferenceable(16) %p0) #0 {
```

- `shifted` receives a `Point` by value. A value of 24 bytes passes in the memory of the stack on linux-x86_64, which `byval` says.
- `bump` and `end` receive a pointer. `nonnull` and `dereferenceable(16)` come from the type `*Box`.

A value of 16 bytes passes in two registers. On arm64 a value above 16 bytes passes as a pointer to a copy that the caller makes with a `memcpy` before the call.

Where it lives: `param_facts` of `src/antic/llvm_emit_call.c` writes the facts of a parameter, and `abi_classify` of `src/antic/abi.c` decides between registers and memory.

### What it costs

| Parameter | At the call | In the function |
|---|---|---|
| `p: Point`, 24 bytes | one copy of 24 bytes | nothing |
| `b: *Box` | one register | nothing |

No kind of parameter allocates, calls the runtime at the call, or takes a lock. A pointer is one register for a value of any size, and is the form for a function that reads or changes the caller's value. A value parameter copies the bytes and suits a small value that the function changes as a scratch copy.

### Pitfalls

For a Java programmer:

- A parameter of a struct type is the value. A write to its field stays in the function. A parameter of type `*Box` is the reference.

For a C programmer:

- A `b: *Box` may be stored or deleted by the function. The signature does not say so.

For a C++ programmer:

- No `unique_ptr` parameter marks a function that takes the object over. The text of the function says it, and `--memory-checks` finds a use after the end.

## References to locals and uses after the end

### What you know

A C or C++ function may return the address of a local, and the caller reads a frame that is gone. clang and gcc warn for `return &x`, and neither language refuses it. A read after `free` or `delete` compiles in both languages, and AddressSanitizer or Valgrind finds it in a run that reaches it. Java has neither mistake: no reference reaches a local, and the collector frees no object that a reference reaches.

### The feature

The safety check `escaping-local` follows one function at a time and refuses what it shows. It stops every build, in dev and in release. No check of the compiler follows a value past its end.

**`escaping-local`** refuses a reference that outlives its local. The address of a local or of a parameter is a reference to it. So are the address of a part of one and a slice of a local array. So is every value made from one by a field access, an index, a slice or a view with `as`. The result of a call is one too, that of an `extern fn` included, when its type holds a pointer and a parameter without `keep` takes a reference. So is a pointer read out of that result, where its type allows it to be the reference. Two results are none. The first is heap text of the library, from `text.copy`, `text.format`, `text.join`, `text.lower`, `text.upper`, `text.to_c` and `fs.list`. The second is a struct whose pointers cannot point into the argument, by their types. A reference may stand in the locals of the block of its local and of the blocks inside it. It may stand in a part of such a local as well. A call it is passed to gets it lent. The check refuses a reference in each of these places.

- Returned, given to `fail`, or yielded out of a handler that declares its local. A function literal returns no reference to a local of the function around it either, since the function that calls the literal may hand it on. So `read(fn() { return &x; })` is refused where `read` takes a `fn() -> *int`, though it reads `x` alone. `fail` with a text is allowed, since the error it makes owns a copy.
- Stored into a local of an outer block or a part of one, or into a module variable.
- Stored into memory that a pointer reaches, that of `alloc` and of a parameter among them.
- Passed to a parameter marked `keep`, as the value of `push` of a `List` is.
- Given to an `own` field, by `=` or in a literal, whatever outlives what.
- Passed inside another value. A struct that holds a reference, or a pointer to such a struct, goes to no function. Its parts are passed alone.

What an `own` field of a local object holds ends with that object, so a read of the field gives a reference to the object. The same holds for the error of a `catch`, as in `return e.message;`. The value leaves the object where the function gives the field another value after the read, on every path: `let t = h.s; h.s = ""; return t;`. A copy by `text.copy` is the other way out. The check follows a local and the fields after its name alone. A field without `own`, an object of `alloc` and that of a parameter give no such reference.

What a call gives for a local reference counts as one. It may be passed on alone, as in `show(parse(b.text()))`, and it is refused in each of the places above. What is read out of an object that the call gives may hold the reference too. It may be a receiver but no other argument.

A loop over an iterator of a local gives what the local holds. So `for x in m.values() { all.push(x); }` passes for a local map of pointers. A text that an iterator gives out of a builder is a reference to the builder.

A value that may refer to more than 16 locals goes to no function, and the message says so.

A pointer that may lead to one of several places counts as leading to all of them. A pointer read from a local whose address the function gives away, by `&`, a slice or a call on it, may lead anywhere, so no reference is stored through it. A local that a `defer` or a function literal names holds what any `=` of the function gives it. An object whose `construct` has `keep self` is made by `alloc`.

A walk by `&` gives the address of the array away as well. Over an array `t` of pointers to locals, `for e in &t { (*e).q = &x; }` is refused, even where every one of those locals outlives the store. `for e in t { e.q = &x; }` takes the pointers by value and passes, and so does `t[i].q = &x;`.

The message names the reference, its local and the line where the local ends.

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

The checker refuses each of the following.

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
fn address() -> *int
{
	let x = 5;
	return &x;
}
```

```anti refused
//! error: `a[0..2]` refers to the local `a`, which ends at line
fn head() -> []int
{
	let a: [3]int = [1, 2, 3];
	return a[0..2];
}
```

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

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
class Node
{
	pub n: int = 0,
}

class Holder
{
	pub own node: ?*Node = none,
}

fn put(h: *Holder)
{
	let x = Node { n: 1 };
	h.node = &x;
}
```

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
import anti.collection.{List};

fn fill(xs: *List<*int>)
{
	let x = 5;
	xs.push(&x);
}
```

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
//! error: `h` holds the local reference `&x`, pass it alone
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

A struct literal and a struct that a call gives have an address until the end of their statement. So `made(1).me().x` reads through a pointer into the value, and a name that would keep the pointer is refused. `let v = made(1);` before it gives the value a name.

A struct that holds a pointer to a type of its own parts needs a `let` for each step of a chain. Its operators and its functions give the next value by value, and each result may point into the one before. So `let c = a * b + d;` and `let q = query(cols).where("x").take(3);` are refused for such a struct, and `let t = a * b; let c = t + d;` passes.

```anti refused
//! error: `made(...)` ends with this statement, bind it with `let` first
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

`read(Holder { p: at })` passes where `at` comes from `alloc`, and so does a function that takes the `*int` itself.

**A parameter that a function stores.** Each function is checked against its own signature. It may read a parameter without `keep`, write through it, return it and pass it to a parameter without `keep`. It stores the parameter in no field, element or module variable, and passes it to no parameter marked `keep`. It gives it to no `own` field of a literal. The same holds for the error that a `catch` binds, since the handler deletes it.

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
//! error: `e` is not marked `keep`, so `push` cannot store it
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

Three forms follow from the check.

- A value that a function shares by pointer for the life of the program comes from `alloc`, as `let player = alloc Player { };` with `defer delete(player);`. A `keep` parameter takes no address of a local, even in `main`.
- A function that returns a pointer gives a reference to its object when that object is a local, whatever the pointer is. The field itself does not. `list.push(lv.target)` passes where `list.push(lv.target_of())` is refused.
- A struct that holds a reference is used where it stands, since a reference is never passed inside another value.

**A use after the end.** `delete` ends an object, and so does the end of the block of its `let`. The compiler refuses no use after the end. A program built with `--memory-checks` reports a read and a write of memory that is free, with the line of each. It stops at a second `delete` as well, and the report names a use after free in `anti_rt_delete` of the runtime for an object. Dev mode and release mode run on with whatever the memory holds.

`=` into an `own` field frees nothing. The program deletes the old value first, as `renew` does.

```anti
class Node
{
	pub n: int = 0,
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
	let b = alloc Box { one: alloc Node { n: 1 } };
	b.renew(2);
	let n = b.one.n;
	let k = alloc Node { n: 3 };
	delete(k);
	delete(b);
	return n - 2;
}
```

An `own` field that one path deletes and another keeps loses its old object on the second path, since the `=` that follows frees nothing on either. The program stays defined and the same in every mode, and `--memory-checks` reports the leak.

```anti
//! name: halfdead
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

	pub fn renew(self, n: int, first: bool)
	{
		if first {
			delete(self.one);
		}
		self.one = alloc Node { n: n };
	}
}

fn main() -> int
{
	let b = Box { one: alloc Node { n: 1 } };
	io.println("renew(2, true)");
	b.renew(2, true);
	io.println("renew(3, false)");
	b.renew(3, false);
	io.println("end of main");
	return 0;
}
```

```text output
renew(2, true)
  destruct 1
renew(3, false)
end of main
  destruct 3
```

The 2 is never torn down. A `renew` that deletes on both paths frees every node.

`escaping-local` refuses what it proves and lets pass what one function cannot see. These compile.

- A parameter that comes back from a call, `let g = same(p);`, and is stored after it.
- A parameter without `keep` inside a struct or behind `&`, as in `use(Pair { a: p, b: p })`, whose parts `use` stores.
- The result of a call, in `stash(hold(&x))`, where `hold` puts the reference in an object and `stash` stores it from there.
- An operand that holds a reference, in `v == w`, whose `eq` stores a field of it.
- An element that a `next` gives by value in a `for` loop, stored after it, when it lies in the iterator.
- A closure that reads an object which the function it is passed to deletes first.
- Two places that hold one object, of which one deletes it while the other keeps the pointer.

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

The function holds no check. Dev mode adds none for the mistake, and a release build has none to remove.

Where it lives: `sema_check_escapes` of `src/antic/sema_escape.c` is `escaping-local`, with its rules in the DESIGN comments of the file.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes per value | 0 | 0 |
| Instructions, calls into the runtime, checks | 0 | 0 |
| Atomic operations and locks | 0 | 0 |

The check costs compile time alone. What the compiler lets pass, the run-time tools find in part.

| Mistake the compiler lets pass | Dev mode | `--memory-checks` |
|---|---|---|
| A reference to a local read after its block ends | nothing | nothing, since the memory checks cover the heap alone |
| A read or a write of an object after `delete` | nothing | reported as a use after free |
| A second `delete` of an object | nothing | reported as a use after free in `anti_rt_delete` |
| A second `delete` of memory without a teardown | nothing | reported as a double free |
| A node that the `own` field of `halfdead` leaks | nothing | reported as a leak at exit, on macOS and Linux. The runtime of AddressSanitizer of Windows has no leak check |

A refusal asks for a change of the code. A value that must outlive its block goes to the heap with `alloc` and into an `own` field. A function returns a value in place of its address. Each costs what its section counts.

### Pitfalls

For a Java programmer:

- A reference into a local is valid inside its block alone. A pointer that must live on points into memory of `alloc`.
- A closure made before a `delete` may still read the object after it. Nothing keeps the object alive for the closure.

For a C programmer:

- `return &x` is an error, not a warning, and so is the same address passed through a local or a field of an outer block.
- A `delete` of an `own` field of `self` on one path alone, followed by `=`, leaks on the other path. Delete on every path or on none.

For a C++ programmer:

- The check sees one function. A reference that a callee stores into memory it allocated passes, as the dangling reference of a lambda capture passes in C++.
- Nothing overrules the check. Code that is right and that the check refuses takes another form.
