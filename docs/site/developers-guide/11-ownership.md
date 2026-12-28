---
title: "Ownership"
description: "How memory is freed in Anti: objects in variables, alloc and delete, the work done when an object is destroyed, own fields, keep, and pointers to local variables."
summary: "Who frees the memory of your program, and when: objects in variables, `alloc` and `delete`, the teardown of an object, `own` fields, `keep` parameters, pointers to local variables, and which mistakes the compiler and the memory checks find."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 110
tags: [compilers, programming-languages]
keywords: [ownership, borrowing, teardown]
---

Everything that a program creates uses memory. When the program no longer needs something, its memory must be freed, so that it can be used again. In Java and in Python you do not think about this. A garbage collector runs beside your program, finds the objects that nobody uses any more and frees them.

Anti has no garbage collector. It also does not count how many references an object has. Instead, every object has an owner, and the owner decides when the object is destroyed. The rules for this are called ownership. For most objects the compiler adds the code that destroys them, at a place that you can point to in your source code. For the other objects you write that line yourself.

So for everything you create, ask one question: who destroys it, and when? This table gives the answers. The rest of the chapter explains them.

| What you have | Who destroys or frees it | When |
|---|---|---|
| a number, a `str`, a struct, a pointer, a slice | nobody, because it owns nothing | |
| an object of a class in a `let` variable | the compiler adds the code | at the end of the block with the `let` |
| an object inside another object, or in an array | the compiler adds the code | together with the outer object or the array |
| the thing that an `own` field points to | the compiler adds the code | when the object with the field is destroyed |
| memory from `alloc`, and a text from a function such as `text.copy` | you, with `delete` | at the line where you write the `delete` |
| a copy in a `mem.Arena`, an object that stores many texts | the `Arena` | when the `Arena` is destroyed |

A struct is not allowed to contain an object of a class. So there is never anything to destroy in a struct. This has a consequence for your own types: a type that contains a `List` must be a class, because a `List` is an object.

Text needs some extra explanation. A variable of type `str` does not contain the text itself. It contains the address of the text and its length. When the variable goes away, the text is not freed. So to know who frees a text, you have to know where the text came from.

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

`name` is a literal, a text that you write in the source code. It is a part of the program itself, so nobody has to free it. `text.upper` is different: it reserves memory for a new text. That is why the program frees `loud` with `delete`. The word `defer` makes the `delete` run at the end of `main`. `text.copy` and `text.format` also create a new text, so you delete their results too.

You will meet these four terms in the whole chapter.

- **Heap**: memory that stays reserved until the program frees it. `alloc` reserves memory on the heap.
- **Local**: a variable of a function. It exists until the end of the block in which it is declared.
- **Pointer**: the address of something, written as the type `*T`. A pointer tells you where a thing is, but it does not contain the thing. [Chapter 3]({{% relref "03-values#pointers-arrays-and-slices-in-short" %}}) introduces pointers.
- **Teardown**: the work that is done when an object is destroyed.

Each section starts with a part called "In short". It explains what the feature is for, shows a small program and tells you the cost. If you are learning the language, first read these six parts in order. The other parts of a section contain all the rules, how the compiler implements the feature and its exact cost. You can read them later.

| You want to | Section |
|---|---|
| know what `=` copies, and use one object under two names | [What is copied and what is not](#what-is-copied-and-what-is-not) |
| create something that still exists after the function has returned | [alloc and delete](#alloc-and-delete) |
| run your own code when an object is destroyed | [Teardown: what happens when an object is destroyed](#teardown-what-happens-when-an-object-is-destroyed) |
| let one object destroy another object | [own](#own-objects-that-belong-to-another-object) |
| pass an object to a function, or store an object that you received | [Passing pointers to a function](#passing-pointers-to-a-function) |
| understand a compiler error that mentions `escaping-local` | [Pointers to something that no longer exists](#pointers-to-something-that-no-longer-exists) |

Three rules are true everywhere in this chapter.

- When you copy a pointer, you get a second pointer to the same thing. The thing itself is not copied.
- An object of a class is never copied.
- Everything that you create with `alloc` must be destroyed exactly once. Either one `delete` does it, or one `own` field.

When you create something, you have to decide where to put it. Go through this list from the top and take the first line that fits. [Chapter 26]({{% relref "26-choosing-memory" %}}) discusses the choice in detail.

1. You need it in one block only, and no other object stores its address. Put it in a `let`. You do not have to write anything to destroy it.
2. It is a part of one object. Put it in a field of that object. It is then destroyed together with the object.
3. It belongs to one object, but it can be missing, it can be replaced, or there is a list of them. Create it with `alloc` and store it in an `own` field.
4. It must still exist after the function that creates it has returned, or other objects store its address. Create it with `alloc`. Write `defer delete(p);` in the function that must destroy it.
5. It is one of many texts that you can all free at the same moment. Copy them into a `mem.Arena`, which frees all of them at once.

The compiler helps you with some mistakes. If you keep a pointer to a local longer than the local exists, you get a compiler error. For this, the mistake must be visible inside one function. The compiler does not check whether you use a pointer to the heap after its `delete`. The option `--memory-checks` finds those mistakes while the program runs. `anti run` turns this option on for you.

## What is copied and what is not

### In short

Anti has two kinds of things. Numbers and structs are values. `=` copies a value, so afterwards each variable has its own. An object of a class is different. It stays at one place in memory and is never copied. To use the same object under a second name, you take its address with `&x`. A function that works on an object has a parameter of type `*T` for that address.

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

In the first part of `main`, `cold` is a copy of `warm`. When the program changes `cold.red`, `warm` keeps its own red. In Java and in Python both names would refer to one object, and both would change.

`Lamp` is a class. `press_twice` receives the address of `desk`. So it presses the lamp in `main`, and not a copy of it. The first `press` and these two together make 3.

Who destroys these things? Nobody has to destroy `warm` and `cold`, because a value owns nothing. The compiler adds the code that destroys `desk` at the closing brace of `main`. You do not write anything for it.

Use a struct for data that you compare and copy, such as a point or a color. Use a class for a thing that changes and that other parts of the program point to, such as a player in a game.

Cost: copying a value copies its bytes. A `Lamp` in a `let` is stored in the frame of the function. The frame is the memory that a function uses for its local variables while it runs. `&desk` is one address. No memory is reserved on the heap for any of this.

### Compared with Java, C and C++

In Java and in Python, `b = a` copies a reference, so both names refer to one object. C copies the bytes. If a C struct contains a pointer, both copies then point to the same block of memory. It is not clear which of the two must free it. C++ calls the copy constructor, which can reserve memory. After a `std::move` in C++, the program can still use the variable that was moved from.

### All the rules

A **value** is copied byte by byte. This happens with `let`, with `=`, when you pass it to a function, when you return it and when you use it in a literal. Numbers, `str`, pointers, slices, tuples, arrays, structs and every `?T` are values. If a value contains a pointer, the pointer in the copy points to the same place as the original. Copying a value never reserves memory and never runs code that you wrote. A value owns nothing, so nothing happens when it goes away.

A **class value** is an object of a class. When an object is destroyed, its teardown runs, and the teardown can for example free memory. If objects could be copied, the teardown would run once for each copy, and the same memory would be freed twice. That is why an object is never copied. You create it in one of these four places, and it stays there.

- In a `let`, for example `let a = Box { };`.
- In a field of another object, stored inside that object. The literal of the outer object creates it, or the default value of the field does.
- As an element of an array, for example `[Box { }; 8]`. The literal then runs once for each element, and every element is created directly at its place in the array.
- On the heap, with `alloc`.

You use an object through its address. `&a` gives you the address of `a`. When you call a function of the object with `a.f()`, the compiler passes the address for you.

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

- `q` is a copy of `p`, so the assignment to `q.x` does not change `p.x`.
- `w` is a copy of `v`. The copy contains the same slice and the same pointer. That is why `w.at.y = 20` changes `p`, and why the bytes of both are at the same address.
- The program has boxes in all four places. They are the local `a`, the two elements of `row`, the field `held` of `s`, and one box on the heap. `bump` receives the address each time, so it works for every one of them.
- At the end of `main` all objects are destroyed. The last lines of the output show the order, which the section [Teardown: what happens when an object is destroyed](#teardown-what-happens-when-an-object-is-destroyed) explains.

If a `let`, an `=`, an argument, a `return` or `*p` would copy an object, the compiler gives an error.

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

If you want a second name for the same object, write `let b = &a;`. A parameter works the same way: write `b: *Box` instead of `b: Box`.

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

A function cannot return an object directly, because that would be a copy as well. Create the object with `alloc` and return a `*Box`, as `made` does in the example above.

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

Structs, tuples, unions and values of type `?T` are copied byte by byte. If one of them contained an object, that object would be copied too. So this is not allowed. They can contain a pointer to an object, for example `box: *Box`.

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

`*alloc Box { }` is also an error. `alloc` returns the only pointer to the new object, and the `*` would throw it away. Then nothing in the program could free the object. Store the pointer in a `let` instead.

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

You can use a class as the type argument of a generic. The condition is that the generic does not copy a value of that type. [Chapter 10]({{% relref "10-generics" %}}) explains this.

### How the compiler implements it

antic first translates your program into an intermediate form, the IR (intermediate representation). The IR is a list of small steps, close to the instructions of a processor. A copy of a value that fits in one register is one load and one store. The load reads the value from memory, and the store writes it to the new place. For a larger value the IR contains one `memcopy`, which copies all the bytes.

```ir excerpt=values target=linux-x86_64 mode=dev
fn values.main() -> i64 {
...
    lifestart %1
    memcopy %1, %0, values.Point
    store i64 10, %1 !type values.Point.x
```

This is the line `let q = p;` of the example, followed by `q.x = 10;`.

- `%0` is the place of `p` in the frame, and `%1` is the place of `q`. `lifestart` marks the point where `q` starts to exist.
- `memcopy` copies the 16 bytes of a `Point` from `%0` to `%1`. Nothing is done to `p` afterwards.
- `store` writes 10 into the field `x` of `q`.

You never find such a copy for an object of a class. Its literal writes the fields directly into the place where the object stays. It also writes the table pointer. That is a hidden pointer to a table with the functions of the class.

In the source of the compiler: `sema_refuse_class_copy` of `src/antic/sema_value.c` gives the error for a copy of an object. `lower_build_into` of `src/antic/lower_expr.c` writes a value into its place.

### What it costs

| Operation | Bytes copied | Heap allocations | Calls into the runtime | Other |
|---|---|---|---|---|
| Copying a value | the size of the value | 0 | 0 | none |
| Creating an object in a `let`, a field or an element | 0 | 0 | 0 | writing the fields of its literal |
| `&x` of an object | 0 | 0 | 0 | none |

The runtime is the small library that every Anti program contains. The IR for these operations is the same in a dev build and in a release build. A copy uses no lock and no atomic operation. An atomic operation is a special, slower instruction. It is needed when more threads use the same memory.

### What to watch out for

If you know Java or Python:

- `let b = a;` is a compiler error when `a` is an object. Write `let b = &a;` for a second name. When `p` is a struct, `let q = p;` creates a second value, and a change to `q` does not change `p`.

If you know C:

- Copying a struct with a pointer copies only the pointer. Both copies then point to the same block, and you have to decide which one frees it.

If you know C++:

- Anti has no copy constructors and no move constructors. If you want something that can be copied, make it a struct. If an object must get another owner, put it on the heap and pass on the pointer.

## alloc and delete

### In short

A local variable disappears at the end of its block. Sometimes you need something that exists longer. For example, a function creates an object and returns it to its caller. For that you use `alloc`. It creates a thing on the heap and returns a pointer to it. The thing stays there until the program calls `delete`.

`alloc [n]T` creates `n` values in a row. Here `n` can be a number that the program calculates while it runs.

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

`sell` creates a ticket and returns the pointer. The ticket still exists after `sell` has returned, which would not be possible with a `let` in `sell`. `taken` has 12 elements, because `rows * 4` is 12. The loop counts the elements that are still `false`.

Who destroys the ticket? `main` does, because it received the ticket from `sell`. `main` has `defer delete(ticket);` directly below the line that receives it. `defer` postpones the `delete` until the end of `main`. You could write the `delete` at the bottom of `main` instead. But if somebody later adds a `return` in the middle, that `delete` would be skipped. With `defer` it always runs.

There are two mistakes you can make here.

- You never call `delete`. This is called a leak: the memory stays reserved until the program ends.
- You call `delete` twice, or you read something after its `delete`. The memory may then already be in use for something else.

The compiler does not see these mistakes. `anti run` finds both kinds and shows the line of the `alloc`.

Use `alloc` when something must exist longer than the function that creates it, or when you only know its size at run time. Use a `let` for something that you need in one block. For a row that grows, use a `List`, which manages its own memory. [Chapter 16]({{% relref "16-collections" %}}) describes it.

Cost: every `alloc` calls the C function `malloc` once, and every `delete` calls `free` once. A pointer is 8 bytes. `alloc [n]T` returns a slice, which is an address and a length. That is 16 bytes.

### Compared with Java, C and C++

Java and Python reserve memory for every object, and the garbage collector frees it. In C you call `malloc` and later `free`. In C++ you use `new` with `delete`, and `new[]` with `delete[]`. If you mix up those two pairs in C++, the behaviour of the program is undefined.

### All the rules

| You write | What it does |
|---|---|
| `alloc T { }` | creates a struct or an object on the heap with the fields of the literal, and returns a `*T` |
| `alloc T(args)` | creates an object of a class that has a `construct`, the function that prepares a new object. It returns a `*T` |
| `alloc [n]T` | creates `n` values, each with the default value of `T`, and returns a `[]T` |
| `delete(p)` | runs the teardown of the object and frees the memory. For a slice it runs the teardown of each element, from the last to the first |
| `collection.delete_all(&c)` | deletes every element of a `List`, a `Map` or a `Set`. The collection is empty afterwards |

These rules apply.

- Every `alloc` needs exactly one `delete`. You write it yourself, or an `own` field does it for you.
- If a `construct` may fail, then `alloc T(args)` may fail as well. So you have to write `try` or `catch`, as for every call that may fail. When the `construct` fails, the memory is freed for you.
- `delete` accepts a pointer, a slice, a `str` or a pointer to an interface. If the pointer is `none`, `delete` does nothing.
- Use `defer` to put the `delete` next to the `alloc`. [Chapter 4]({{% relref "04-flow" %}}) describes `defer`.
- If there is no memory left, the program stops with a message. So `alloc` never returns `none`, and you do not have to check for it.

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

- `delete(wave)` destroys two enemies, the last one first. So the program prints 20 before 10, which is the default value of `hp`.
- `delete(slots)` frees only the slice. The elements of `slots` are plain pointers, and `delete` does not follow them. That is correct here, because `boss` has its own `delete`.
- A `List` deletes its elements only if it is an `own` field. `all` is a local, so the program calls `delete_all`, which destroys the last enemy first.
- `boss` is destroyed last, because its `defer` was written first.

`delete` only works on memory that came from `alloc`. The address of a local, a string literal and a pattern literal give a compiler error.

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

You do not need a `delete` for a local, because it is destroyed at the end of its block. A value such as a struct cannot be deleted either, because it owns nothing.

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

`alloc [n]T` fills every element with the default value of `T`. A `*T` has no default value, because it must always point to something. So an array of pointers that starts empty must have the type `?*Enemy`, as `slots` has in the example.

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

[Chapter 12]({{% relref "12-memory" %}}) shows the machine code for `alloc` and `delete`, what they cost, and how the memory is aligned.

### How the compiler implements it

The next program deletes four kinds of things. Each kind has its own function, so that you can see what `delete` becomes for each of them.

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

`alloc T { }` becomes a call of `malloc` and a check of the result. After that the fields of the literal are written directly into the new memory.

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

This is the function `boss`. A name such as `b0` marks the start of a block of instructions, and `branch` jumps to one of two blocks.

- `b0` calls `malloc` for the size of an `Enemy` and compares the result with 0. `malloc` returns 0 when there is no memory left.
- `b1` runs in that case. It stops the program with a message. So `alloc` never returns `none`, and the code after it does not have to check anything.
- `b2` runs when there is memory. It writes the pointer to the table of the class, and then the field `hp`. The object is created at its final place, so nothing has to be copied.

`alloc [n]T` calls the function `anti_rt_alloc_aligned` of the runtime. After that, a loop gives each element its default value.

```ir excerpt=ends target=linux-x86_64 mode=dev
fn ends.wave(%0: i64) -> agg []ends.Enemy {
...
    %4 = call ptr @anti_rt_alloc_aligned(%0, size_of ends.Enemy, 16, 0)
...
    call void @ends.Enemy.init:written(%8)
```

If the default value consists of zero bytes only, no loop is needed. This is true for an `int` or a `?*T`, for example. The runtime then calls `calloc`, which returns memory that is already filled with zeros.

`delete` becomes different code for different types. The compiler chooses the code when it builds the program. The only thing that is looked up at run time is the table of an object.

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

- `end_enemy` deletes an object. It calls `anti_rt_delete`, which finds the teardown in the table of the object, runs it and then calls `free`. The table is needed because the object can be of a derived class, while the pointer has the type of the base class. The table always leads to the teardown of the real class.
- `end_point` deletes a struct. A struct has no teardown, so only `free` is called.
- `end_name` deletes a text. For a `str` and a `[]byte` the code calls `anti_rt_delete_text`. It calls `free`, except when the address is that of the empty text `""`. The empty text has no memory of its own, so there is nothing to free.

`delete` of a slice of objects becomes a loop from the last element to the first. After the loop there is one `free` for the whole slice.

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

- `%5` counts down, and `%9` is the address of the current element.
- The comparison checks whether the table pointer of the element is zero. [Teardown: what happens when an object is destroyed](#teardown-what-happens-when-an-object-is-destroyed) explains why.
- The call goes directly to the teardown of `Enemy`. No table is needed, because every element of the slice is an `Enemy`.
- The `free` is in the block after the loop, which the excerpt does not show. If the elements need no teardown, there is no loop and only the `free` remains. This is the case for a `[]?*Enemy`, and it is why `delete` of such a slice does not delete the objects.

A release build contains the same calls. It only leaves out the check of the count in `wave`.

In the source of the compiler: `lower_new_memory` of `src/antic/lower.c` reserves the memory. `lower_delete` and `delete_memory` of `src/antic/lower_owning.c` choose the code for a `delete`. The runtime functions `anti_rt_alloc_aligned` and `anti_rt_delete_text` are in `src/rt/mem.c`, and `anti_rt_delete` is in `src/rt/object.c`.

### What it costs

A dev build and a release build do the same work here. The only difference is the check in the last row of the table. An indirect call is a call whose target is read from memory, for example from the table of an object. It is a little slower than a direct call.

| Operation | Calls | Other work |
|---|---|---|
| `alloc T { }` | one `malloc` | one compare, one branch, writing the fields of the literal |
| `alloc [n]T` with a default of zero bytes | one `anti_rt_alloc_aligned`, one `calloc` | one multiplication and a check of its result |
| `alloc [n]T` with any other default | one `anti_rt_alloc_aligned`, one `malloc` | the same, and writing the default value into each element |
| `delete` of an object | one `anti_rt_delete`, one indirect call of the teardown, one `free` | the check for a zero table |
| `delete` of a pointer to an interface | one `anti_rt_delete_interface`, one indirect call of the teardown, one `free` | the check for a zero teardown |
| `delete` of a pointer to a struct | one `free` | none |
| `delete` of a `str` or a `[]byte` | one `anti_rt_delete_text`, one `free` | one compare |
| `delete` of a slice of objects | one teardown for each element, one `free` | one load, one compare and one branch for each element |
| `delete` of any other slice | one `free` | none |
| Extra bytes in the block beside the value | Anti adds 0. The allocator of the C library may add its own | |
| Locks and atomic operations of Anti | 0 | |
| Check for a negative count in `alloc [n]T` | only in a dev build | one compare, one branch |

This table helps you choose between a slice of objects and a list of pointers. A slice of 1000 objects is one block, so it needs one `malloc`. A list of 1000 pointers to objects needs 1000 of them, plus the block of the list itself. Use the slice when all objects are created and destroyed together. Use pointers when each object is destroyed at its own moment.

### What to watch out for

If you know Java or Python:

- An object from `alloc` stays in memory until you delete it. It also stays there when no pointer leads to it any more, because there is no garbage collector.

If you know C or C++:

- There is one `delete` for objects and for slices. Pass it the slice exactly as `alloc` returned it. A slice that starts at a later element is a different address, and freeing it is an error.
- `delete` of a pointer to a struct only frees the memory. It runs no other code, because a struct has no teardown.

## Teardown: what happens when an object is destroyed

### In short

Some objects use something that must be given back, such as an open file or a lock. You want that to happen when the object is destroyed, and you do not want to forget it. For this, a class can declare a function `destruct`. It runs automatically when an object of the class is destroyed.

All the work that is done when an object is destroyed is called its teardown. For an object in a `let`, the compiler adds the teardown at the end of the block. It runs however the block is left, also by a `return` in the middle.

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

The first call, `visit(false)`, returns early. Only the front door exists at that moment, so only that door closes. The second call, `visit(true)`, creates two doors. Both close at the end of the function, and the one that was created last closes first. This order is useful: a later object can use an earlier one, and the earlier one still exists until the later one is gone.

Who destroys the doors? The compiler adds the code for it at each place where `visit` ends.

You write a `destruct` only for things that the compiler does not know about, such as a file of the operating system. You do not write anything for fields that are objects themselves, or for `own` fields. The compiler destroys those for you. If you need one action at the end of one block, use `defer` from [chapter 4]({{% relref "04-flow" %}}). Use a `destruct` when every object of a class needs the action.

Cost: one direct call for each object, at each place where the block can be left. The program does not keep a list of things to destroy while it runs. If a class needs no teardown, the compiler adds no code for it.

### Compared with Java, C and C++

C++ works the same way: the destructors of local variables run at the end of their scope, the last one first. In Java you close files and locks in a `finally` or with try-with-resources, and in Python with `with`. In C you free everything by hand on every path out of a function. If you forget one path, the program leaks.

### All the rules

An object in a `let` is destroyed at the end of its block. This happens for every way to leave the block: the closing brace, `return`, `break`, `continue`, `fail`, and a `try` that passes on an error. The objects and the `defer` statements of a block share one order. Whatever came last in the block runs first.

The teardown of one object always has the same order.

1. The `destruct` of its class runs. At this moment all fields of the object still exist, so the `destruct` can use them.
2. Each `own` field is deleted, from the last to the first.
3. Each object that is stored inside a field is torn down, from the last to the first.
4. The same three steps are done for the base class.

When you write `return` with a value, the value is calculated before any object is destroyed.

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

- In the first block, `p` is destroyed before `a`. Inside `p`, the field `second` is destroyed before `first`. So the numbers are 3, 2, 1.
- `early(true)` leaves at the first `return`, when only `a` exists. `early(false)` leaves at the second `return` and destroys both `b` and `a`.
- In the loop, `r` is destroyed at the end of each round, and also when the `break` leaves the loop.
- In the part "array", the `defer` was written after `row`. So it runs first, and the two elements are destroyed after it.
- In the part "heap", the program decides the order itself with its two calls of `delete`.

### How the compiler implements it

The compiler writes the teardown of a local at every place where its block can be left. All of this is decided when the program is compiled. At run time there is no table of things to destroy, and no code that registers a local.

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

This is the function `early` with its two locals.

- `%1` is the place of `a` in the frame, and `%2` is the place of `b`.
- `b1` belongs to the first `return`. It puts the result, 0, into `%5`. Then `b4` destroys `a` and returns that result.
- `b8` and `b10` belong to the second `return`. They destroy `b` first and then `a`.
- So the call that destroys `a` is in the function twice, once for each `return`.

Before each of these calls there is a check that the table pointer of the object is not zero.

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

An object always has a table. If the pointer is zero, something in the program is wrong. For example, C code may have cleared the memory of the object. In that case `anti_rt_table_unset` stops the program and names the class. This check is present in every build.

The teardown of a class is a function that the compiler writes. Its name is `<Class>.destroy`. For `Res` it does nothing but call `destruct`.

```ir excerpt=teardown target=linux-x86_64 mode=release
fn teardown.Res.destroy(%0: ptr) {
b0:
    call void @teardown.Res.destruct(%0)
    ret
}
```

In a release build, the optimizer of LLVM, a program called `opt`, copies the body of `destruct` into `Res.destroy`. It can do so because this is the only call of `destruct`.

For an object on the heap, `delete(h)` becomes `anti_rt_delete(h, descriptor)`. This runtime function finds the same teardown through the table of the object, calls it and then calls `free`.

In the source of the compiler: `destroy_local` and `push_exit_action` of `src/antic/lower_stmt.c`. `lower_destroy_owned` of `src/antic/lower_owning.c` writes the teardown of an object and of an array of objects. The runtime functions are `anti_rt_destroy` and `anti_rt_delete` of `src/rt/object.c`.

### What it costs

The code is the same in a dev build and in a release build. Both contain the check for a zero table.

| What | Dev and release |
|---|---|
| Size of a `Res` | 16 bytes: the table pointer and `n` |
| Code for each local object with a teardown | one teardown at each place where its block can be left |
| Teardown of a local object | one load, one compare, one branch, one direct call of `<Class>.destroy` |
| Inside `<Class>.destroy` | one direct call for the `destruct` of the class and of each base class that has one, and the teardown of each `own` field and of each object inside a field |
| `delete(p)` | one `anti_rt_delete`, one indirect call of the teardown, one `free` |
| Heap allocations, locks, atomic operations | 0 |

Some classes need no teardown at all. That is the case when neither the class nor a base class declares a `destruct`, and the object owns nothing. The compiler then adds no code at the end of the block.

`early` has two locals and two places where it returns, and it contains three calls of `teardown.Res.destroy`. If a function has many places where it returns and many such locals, it contains many of these calls and becomes larger.

If you need an object only in one block, use a `let`. It reserves no memory on the heap. If the object must still exist after the function has returned, use `alloc`. Its `delete` then costs a call into the runtime, an indirect call and a `free`.

### What to watch out for

If you know Java or Python:

- You know exactly when the teardown runs: at the end of the block. So a `destruct` can close a file or release a lock, and you need no `finally` for it.

If you know C:

- A `return` in the middle of a function destroys all objects that exist at that point. You do not need a `goto cleanup`.
- If a `defer` is written before the `let` of an object, it runs after that object was destroyed. So the statement in the `defer` must not use the object. The compiler gives an error for the cases that [References to locals](#pointers-to-something-that-no-longer-exists) lists.

If you know C++:

- Anti has no temporary objects of a class. Every object is a variable, a field, an element or something behind a pointer. So you never have to ask when an object is destroyed that was created in the middle of an expression.
- When a constructor fails, the `destruct` of each base class that was already built runs. The `destruct` of the class itself does not run. [Chapter 9]({{% relref "09-classes" %}}) shows this.

## own: objects that belong to another object

### In short

Often one object belongs to another, such as an engine to a car. When the car is destroyed, the engine must be destroyed too. A pointer in the car does not tell the compiler this. The pointer could also lead to something that the car only uses, such as its driver.

You tell the compiler by writing `own` before the field. It means: this object owns what the field points to. The teardown of the object then deletes it, so you do not have to. A pointer field without `own` is only an address. Some other part of the program must destroy the thing it points to.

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

Who destroys the engine? The car does. `engine` is an `own` field, so `delete(car)` also deletes the engine. You see that in the second line of the output.

Who destroys the driver? The car does not, because `driver` is a plain pointer. `main` created the driver and deletes it with its own `delete`. So ann still exists after the car is gone.

You can write `own` before these kinds of fields.

| Field | What is destroyed together with the object |
|---|---|
| `own engine: *Engine` | the engine. This also works for a pointer to an interface |
| `own trailer: ?*Trailer` | the trailer, if there is one |
| `own players: List<*Player>` | every player in the list, and the list itself. This also works for a `Map` and a `Set` |
| `own pixels: []byte` | the memory of the slice. If the elements are pointers or texts, the things they lead to are deleted as well |
| `own name: str` | the text, which must be on the heap |

The last row needs some care. The object frees the text when it is destroyed, but a literal such as `"zed"` is a part of the program and cannot be freed. So the compiler gives an error for `Player { name: "zed" }`. Write `Player { name: text.copy("zed") }` instead. `text.copy`, `text.format` and other functions that create a new text return a text on the heap. The empty text `""` is allowed. For the same reason you cannot put `b"abc"` into an `own []byte`. Use memory from `alloc` there.

There are two mistakes that you have to prevent yourself.

- Two `own` fields point to the same object. Both delete it, so it is deleted twice. The compiler gives an error only in the clearest cases, such as `Game { player: e, boss: e }`.
- You assign a new value to an `own` field. The `=` does not delete the old object, so the old object is lost. Call `delete` for it first.

`anti run` reports both.

How do you choose between the three kinds of fields? If every object has the part and the part is never replaced, store it inside the object: `engine: Engine`. Use `own` with a pointer if the part can be missing, if it can be replaced, or if you have a list of them. Leave `own` out if other parts of the program use the thing as well.

Cost: `own` adds no bytes to the object and no checks. When the object is destroyed, each `own` pointer costs a few calls. One of them destroys the thing, and one calls `free` for its memory.

### Compared with Java, C and C++

In C, only a comment can tell you who must call `free` for a block of memory. In C++ you use `std::unique_ptr<T>` for the owner, and its destructor frees the memory. References and raw pointers in C++ only borrow the object. Nothing checks that they are no longer used when the owner frees it. Java and Python have no owners.

### All the rules

`own` before a field of a class means that the object owns what the field points to. When the object is destroyed, its teardown deletes that thing. If a pointer field has no `own`, the teardown does nothing with it.

| Type of the `own` field | What the teardown deletes |
|---|---|
| `*T`, `?*T`, a pointer to an interface | the object, using the teardown of its own class |
| `[]T` | each element that is an object, a pointer, a slice or a `str`, from the last to the first. Then the memory of the slice |
| `str` | the text |
| `List`, `Map`, `Set` | each element, key and value that is a pointer, a slice or a `str`. Then the memory of the collection |

If an object is stored directly inside a field, you do not write `own`. It is a part of the outer object and is always destroyed with it.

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

- `pixels` and `shadow` are `own` fields. `atlas` is a plain pointer to a texture that sprites can share.
- Before `drop(s)` there are two sprites: `s` and its shadow. `live` counts them.
- `drop(s)` deletes one sprite, but `live` goes from 2 to 0. The teardown of `s` also deleted the shadow, because `shadow` is an `own` field. The pixels of both sprites were freed as well.
- The texture still exists after that, and the program prints its `id`. `main` deletes it at the end.

If a collection is an `own` field, its elements are deleted too. If the field has no `own`, the elements are left alone.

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

At the end of `main`, `crew` is destroyed. Its teardown deletes both members, which each print "gone", and the text of `title`. `names` is not marked `own`, so the literal `"ada"` in it is not freed.

An `own` field of type `str` must contain a text from the heap, and so must every text in an `own` list of `str`. `text.format` and `text.copy` return such a text. If you use a literal, you get a compiler error. This is checked in a class literal, for `=` and for `push`. The compiler does not follow a literal that you pass through a parameter. In that case the program later tries to free memory that was never reserved. `--memory-checks` stops the program at that point. The empty text `""` is an exception. It is never freed, so you can use it as the first value of a field.

You can only write `own` before a field of a class. You cannot use it for a field of a struct, for a parameter or for a local. It is also not allowed for a number or for an object that is stored inside the field. Those are a part of the outer object, so there is no separate block of memory to free.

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

There are two ways to correct the second class. Write `atlas: Texture,` if every sprite has its own texture inside it. Write `own atlas: *Texture,` if the texture is on the heap.

**`=` does not free the old value.** When you replace the value of an `own` field, delete the old value first. The function `renew` does this.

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

`b.renew(2)` deletes node 1 and stores node 2 in the field. At the end of `main`, the teardown of `b` deletes node 2. If you leave out the `delete` in `renew`, the program still compiles, but node 1 is never freed. `--memory-checks` reports that as a leak when the program ends.

**An object must have one owner only.** If you assign one `own` field to another, the object has two owners, and both delete it. So how do you move an object out of a field? Read the field into a local, and then write `none` into the field. Writing `none` frees nothing. The next program uses this for a linked list, in which every node owns the next one.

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

`pop_front` takes the first node out of the list. It works in three steps.

1. `first` gets the pointer to the first node.
2. `self.head = n.next` makes the second node the new start of the list.
3. `n.next = none` makes sure that the removed node no longer owns the second node.

The removed node now owns nothing, and `main` deletes it. The two nodes that are left are deleted together with `c` at the end of `main`.

There is one thing to know about long chains like this one. The teardown of a node calls the teardown of the next node, which calls the one after that. For a long chain these nested calls can use more memory than the stack has. [Chapter 26]({{% relref "26-choosing-memory#a-tree" %}}) shows how to delete such a chain with a loop.

**An `own` field must point to the heap.** It cannot point to a local. The local is destroyed at the end of its block, and the teardown would then delete it a second time. So the address of a local gives a compiler error, even if both are destroyed at the end of the same block.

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

`b.one = alloc Node { n: 1 };` compiles. You can also leave out `own` and declare the field as `pub one: ?*Node = none,`. Then `b` does not delete the node, and `n` is destroyed at the end of its own block.

### How the compiler implements it

`own` is information for the compiler. An `own` pointer is stored in the same way as a plain pointer, and it has the same type. You can see that in the LLVM IR. LLVM is the compiler library that turns the output of antic into machine code. LLVM IR is the language of that output.

```llvm excerpt=owners target=linux-x86_64 mode=dev
define hidden void @owners.brighten(ptr noundef nonnull dereferenceable(56) %p0, i8 zeroext noundef %p1) #0 {
...
define hidden noundef i64 @owners.sum(i64 %p0.0, i64 %p0.1) #0 {
...
define hidden void @owners.drop(ptr noundef nonnull dereferenceable(56) %p0) #0 {
```

These are the first lines of three functions. `brighten` and `drop` both have a parameter of type `*Sprite`. Both lines describe it in the same way: a `ptr` that is not null and leads to 56 bytes. The line does not tell you that `drop` deletes the object. You only see that in the body of the function. `sum` receives a `[]byte`. Like every slice it is two numbers: the address in `%p0.0` and the length in `%p0.1`.

`own` changes the code of one function only: the teardown of the class.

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

`%p0` is the address of the sprite. The comments below follow the code from top to bottom.

- The first three lines are the body of `destruct`: read `live`, subtract 1, write it back. The release build has copied that code into the teardown.
- Then the `own` fields are deleted, from the last to the first. `getelementptr` calculates the address of a field. `shadow` is at byte 24 of the object. `anti_rt_delete` destroys the object it points to, using the table of that object, and frees it. If the pointer is `none`, `anti_rt_delete` does nothing.
- `pixels` is at byte 8. The `load` reads the address of the pixels, and `anti_rt_delete_text` frees them with `free` of the C library. It skips the address of `b""`, which has no memory of its own. The bytes themselves need no teardown.
- After each delete, `store ptr null` clears the address in the field. This is done for every `own` pointer, slice and `str`. If the teardown runs a second time for the same object, nothing is freed twice.
- `atlas` is at byte 32 and `name` is at byte 40. They are not marked `own`, so no instruction uses them.

A dev build makes the same calls in the same order. The only difference is that it calls `destruct`, where the release build has copied its body.

In the source of the compiler: `lower_class_teardown`, `teardown_field` and `delete_words` of `src/antic/lower_owning.c` write the teardown. The runtime function `anti_rt_delete` is in `src/rt/object.c`.

### What it costs

| What | Dev | Release |
|---|---|---|
| Bytes that `own` adds to a field | 0 | 0 |
| Teardown of an `own` pointer to a class | one `anti_rt_delete`, one indirect call of the teardown, one `free`, writing `none` once | the same |
| Teardown of an `own` slice of bytes | one `anti_rt_delete_text` with one `free`, writing `none` once | the same |
| Checks | the check for a zero table in `anti_rt_delete` | the same |
| Atomic operations | only those that a `destruct` of your program does | the same |
| Locks | 0 | 0 |

`size_of(Sprite)` is 56. That is the table pointer of 8 bytes, 16 bytes for `pixels`, 8 for `shadow`, 8 for `atlas` and 16 for `name`. Without the two words `own` the class would have the same 56 bytes.

An object can contain a part in three ways. This table compares their costs.

| Field | Bytes in the object | Heap allocations | Teardown |
|---|---|---|---|
| the part is stored inside the object | the size of the part | 0 | a direct call of the teardown of the part, or nothing if the part owns nothing |
| `own p: *T` or `own p: ?*T` | 8 | 1 for each part | `anti_rt_delete`, an indirect call, one `free` |
| `p: *T` without `own` | 8 | 0 | none |

- Store the part inside the object if it exists exactly as long as the object and always has the same type.
- Use an `own` pointer if the part can be missing, if it can move to another owner, or if it can be of a derived class. You also need it for the next node of a linked list, because a node cannot contain another node of its own type.
- Use a plain pointer for something that exists longer than the object that points to it, such as the texture in the example.

### What to watch out for

If you know Java or Python:

- A pointer field without `own` does not keep the object alive. The object can already be deleted while the field still contains its address.

If you know C:

- Do not `delete` an `own` field in your `destruct`, because the teardown deletes it again after that. If you have to, write `none` into the field after the `delete`. If a C library function has to free the memory, use a field without `own`.
- When you replace the value of an `own` field, make sure the `delete` runs on every path. If it is inside one branch of an `if`, the other path leaks.

If you know C++:

- An `own` field does what a `unique_ptr` does, but there is no wrapper type. Instead of `std::move`, you read the field and then assign `none` to it. Instead of `reset`, you call `delete` and then assign the new value.

## Passing pointers to a function

### In short

When you pass a pointer to a function, you want to know what the function does with it. Does it only use the object during the call? Or does it store the pointer somewhere, so that the object must still exist later? In Anti you see the answer in the declaration of the function.

- A parameter such as `b: *Book` is lent. The function can read and change the book during the call, and it must not store the pointer. After the call the caller still has the book.
- With `keep` before the parameter, the function is allowed to store the pointer. So the book must still exist after the call.
- A parameter that is a value, such as an `int` or a struct, receives a copy.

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

`read` needs the book only during the call, so its parameter has no `keep`. `put` stores the address of the book in the desk. Its declaration says so with `keep`. If you leave out that word, the compiler gives an error for the `=` in `put`. `main` created the book, and `main` destroys it with its `delete`.

When a parameter has `keep`, you must pass a pointer to something that continues to exist, such as an object from `alloc`. In the example the book comes from `alloc`. For a number or a literal text you do not need `alloc`. The address of a local gives a compiler error, because the local disappears at the end of its block. You get this error even if the local and the object that stores its address are destroyed at the same moment. The compiler does not know where the function stores the address, so it cannot compare the two moments.

`push` of a list also stores what it receives, so the same rule applies there.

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

To correct this, create the book with `let book = alloc Book { title: "Emma" };`. Then add `defer delete(book);` and write `shelf.push(book);`.

The same happens with a pointer that you got from a function of a local object. Suppose that `library` is a local and that you write `let ann = library.join("ann");`. The compiler has to assume that `ann` points to something inside `library`. So you cannot pass `ann` to a `keep` parameter. The solution is to create `library` with `alloc` too. In general, when objects are shared with other objects, create them all with `alloc`. Do the same for the object that creates them.

You cannot avoid the rule by putting the pointer into a struct. If you pass a struct with a lent pointer, the compiler looks at what the called function does with it. If it is certain that the function stores the pointer, you get an error. The compiler is not always certain. The last part of "All the rules" below lists those cases. It also shows how to solve the error.

You may see a message that a parameter "is not marked `keep`". There are two solutions. If the thing continues to exist after the call, add `keep` to the parameter. If the parameter is a text, you can also store a copy: put `text.copy(name)` into an `own` field.

So the declaration tells you what you have to take care of as the caller.

- After a call without `keep`, you can destroy the thing immediately. Take care if the call returned a pointer: it can lead to the thing or to a part of it.
- After a call with `keep`, it must exist for as long as the object that stored it uses it.
- A function can also put the pointer into an `own` field. Then that object destroys the thing, and you must not. The documentation of the function tells you this.

Which kind of parameter should you use? Use a pointer for an object, and for a large struct that you want to change. Use a value for a number, a text or a small struct.

Cost: passing a pointer copies 8 bytes. Passing a value copies its bytes. `keep` is only used by the compiler and adds nothing to the program.

### Compared with Java, C and C++

Java and Python pass every object as a reference, and the declaration does not tell you whether the function stores it. C passes bytes, and only a comment tells you whether the function frees a pointer that it receives. In C++ you choose for each parameter. You can pass a copy, a reference, or a `unique_ptr` that you move into the function.

### All the rules

A parameter always receives a copy of its argument, and the caller keeps the original. For a pointer that means that the address is copied, and both addresses lead to the same object. A `str`, a slice and a struct with one of them also contain a pointer. So the rules for pointers apply to them as well.

| Parameter | What the call passes | What the function can do with it |
|---|---|---|
| `p: Point`, a value that contains no pointer | the bytes of the value | read it, change its own copy, store it, return it |
| `s: str`, or another value that contains a pointer | the bytes. What the pointer leads to is **lent** | read it, change its own copy, return it |
| `b: *Box` | the address, **lent** for the duration of the call | read and change the object, pass it to another function that does not store it, return it |
| `keep b: *Box`, `keep s: str` | the same | the same, and also store it |
| `b: Box`, an object | this is a compiler error | |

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

- `shifted` adds 100 to its own copy of the point and returns 101. In `main`, `p.x` is still 1.
- `bump` receives an address, so it changes `a` itself. `a.n` is 2 afterwards.
- `end` deletes the object that it receives. `main` does not use `h` after that call.

Be careful with a function like `end`. Its declaration does not say that it deletes the object. If you use `h` after the call, the compiler gives no error. So write it in the documentation of the function.

**`keep` marks a parameter that the function may store.** Without `keep`, the function must not store the parameter anywhere that still exists after the call. It can put it into a field or an element of one of its own locals, because those disappear when the function returns. It also cannot pass it to a `keep` parameter of another function. So the caller only has to read the declaration to know what is still used after the call.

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

`add` stores the enemy in the list of the wave, so its parameter `e` has `keep`. If you leave out `keep`, you get an error. The reason is that `push` of a `List` stores its argument, so `push` itself has a `keep` parameter.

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

A `str` contains the address of a text. So a function that stores a text needs `keep` too.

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

`pub fn set(self, keep n: str)` compiles. But now every caller must pass a text that exists longer than the player, for example a literal. A text from a local text builder is not possible. If you want `set` to accept any text, let the player make its own copy:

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

The order of the lines matters here. The copy is made before the old name is deleted, because `n` can be a part of the old name. An example is the call `p.set(p.name[0..3])`. If the old name were deleted first, `n` would point to freed memory.

Putting a pointer into an `own` field also stores it. So the parameter needs `keep` there too, both for `=` and in a literal.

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

`fn boxed(keep n: *Node) -> *Box` compiles. It tells the caller that the box stores the node.

There are a few more rules for `keep`. They make sure that a caller can rely on it.

- You can write `keep` only for a parameter whose type contains a pointer or is a type parameter. `keep self` is for the object on which the function is called.
- If a function of an interface has `keep`, every implementation of it must have `keep` as well. The same applies to a `concrete fn`, which implements a function of its base class.
- The type of a function value cannot contain `keep`. So you cannot use a function with a `keep` parameter as a function value.
- If the `construct` of a class has `keep self`, you must create its objects with `alloc`.
- For an `extern fn`, which is a function written in C, a pointer parameter without `keep` means that C uses it only during the call. Write `keep` if the C function stores the pointer.

The first example breaks the rule for interfaces, and the second one the rule for function values.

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

**A pointer inside a struct is still lent.** A function can put a parameter into a struct and pass that struct to another function. The parameter is still lent, so nobody is allowed to store it. In the next example, `file_order` receives a lamp and puts its address into an order. Then it calls `file`, which stores the address in the room. The room may exist longer than the lamp. The caller of `file_order` cannot know this, because the declaration has no `keep`. That is why the compiler gives an error.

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

There are two solutions. Which one fits depends on what the function is for.

- The room has to remember the lamp. Then add `keep` to the parameter of `file_order`. Its caller must then pass a lamp that exists long enough.
- The room needs the lamp only during the call. Then change the function that receives the order, so that it reads the order and stores nothing.

The next program shows both. `hang` stores the lamp, so it has `keep`. `dim` changes the lamp through an order and stores nothing. So it needs no `keep`, and you can also call it with a local lamp.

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

`hang(&room, &desk)` would be a compiler error, because `desk` is a local and `hang` has a `keep` parameter. This is the purpose of `keep`. The error now appears at the caller, and the caller is the one who knows how long the lamp exists.

The same rule applies to a text in a struct, because a `str` contains an address. If the function only needs the characters of the text, let it store a copy. Then no `keep` is needed:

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

**What the compiler does not see.** The compiler gives an error only if it is certain that the pointer is stored and stays stored. The following code compiles, and there are more such cases. Here you have to be careful yourself.

- The called function has another statement, before or after the store, that may change a pointer in an object. An example is `room.spare = none;`, if the room had a second field of type `?*Lamp`.
  - Your own function has such a statement after the line that creates the struct. It can be before or after the call.
  - A `delete`, a loop and a call of a function in another module count as such a statement too.
  - The reason is that such a statement could remove the stored pointer again. The compiler is then no longer certain, and it gives no error.
- The called function writes a number through a pointer, as in `*n += 1;`, or writes to a `bool` or a byte in a struct. The compiler treats these like the statements above. You still get the error if the function writes a number into a field of an object, as in `room.count += 1;`, or a `bool` into a field of a class.
- The called function copies the whole struct, as in `room.order = *o;`.
- The called function stores the pointer inside an `if`, in a loop or in a `List`.
- The pointer is put into the struct after the struct was created, as in `o.lamp = lamp;`.
- The function is called through an interface or through a function value. The same is true for a `pub fn` of a `pub` class that you call through a pointer, because a class in another module can replace that function.

Write `keep` in these cases too, although the compiler does not ask for it. The compiler then checks every call of your function.

### How the compiler implements it

You can see the kind of a parameter in the machine code of the function, but you cannot see `keep` there. The compiler uses `keep` for its checks and writes it into the library file. That is the compiled form of a module, which other modules import. The library file also contains which part of a parameter each function certainly stores. So the check of a pointer inside a struct works across modules, and it does not need the source code of the library.

```llvm excerpt=calls target=linux-x86_64 mode=dev
define hidden noundef i64 @calls.shifted(ptr byval([24 x i8]) align 8 %p0) #0 {
...
define hidden void @calls.bump(ptr noundef nonnull dereferenceable(16) %p0) #0 {
...
define hidden void @calls.end(ptr noundef nonnull dereferenceable(16) %p0) #0 {
```

These are the first lines of three functions in LLVM IR.

- `shifted` receives a `Point` by value. A point is 24 bytes, which is too large for registers on linux-x86_64. So the caller puts the copy on the stack, and `byval` says so.
- `bump` and `end` receive a pointer. `nonnull` says that it is never null, and `dereferenceable(16)` says that it leads to 16 bytes. The compiler knows both from the type `*Box`.

How a value is passed depends on its size and on the target.

- A value of 16 bytes is passed in two registers on five of the six targets.
- On windows-x86_64, only a value of 1, 2, 4 or 8 bytes is passed in a register. For any other value, the function receives a pointer to a copy.
- On arm64, a value of more than 16 bytes is also passed as a pointer to a copy, which the caller makes before the call. There is one exception: a struct that consists of three or four `f64` is passed in that many vector registers. Those are the registers for floating point numbers.

In the source of the compiler: `param_facts` of `src/antic/llvm_emit_call.c` writes what is known about a parameter. `abi_classify` of `src/antic/abi.c` chooses between registers and memory.

### What it costs

| Parameter | At the call | In the function |
|---|---|---|
| `p: Point`, 24 bytes | one copy of 24 bytes | nothing |
| `b: *Box`, with or without `keep` | one register | nothing |

No kind of parameter reserves memory, calls the runtime or uses a lock. A pointer is always one register, however large the object is. So use a pointer when the function reads or changes something of the caller. Use a value for something small that the function may change without an effect on the caller.

### What to watch out for

If you know Java or Python:

- If a parameter has a struct type, the function works on a copy. A change to a field is not visible to the caller. Use a parameter of type `*Box` if you want what a reference does in Java.

If you know C:

- `b: *Box` without `keep` tells you that the function does not store the pointer. It does not tell you whether the function deletes the object.

If you know Rust:

- In Anti, the type of a struct that contains a pointer does not have a lifetime. There is nothing like `struct Holder<'a>`. `keep` is only a yes or a no for a parameter, so Anti finds fewer mistakes than Rust.
- Anti has no `Rc` and no `Arc`. An object is deleted at one place: by the `own` field that points to it, or by a `delete` that you write.

If you know C++:

- A parameter cannot say that the function becomes the owner, as a `unique_ptr` parameter does. `keep` only says that the function may store the pointer. If the function wants to put it into an `own` field, the parameter must have `keep`.

## Pointers to something that no longer exists

### In short

A local variable exists until the end of its block. After that, its memory is used for other things. So a pointer to a local is dangerous if you keep it longer than the local exists. It then leads to memory that contains something else. The compiler gives an error when you try this. The name of this check is `escaping-local`, because the address of the local escapes from its block.

These are the main rules for the address of a local.

- You can pass it to a function, and that function can return it to you.
- You cannot return it from the function in which the local is declared.
- You cannot pass it to a `keep` parameter, as [the previous section](#passing-pointers-to-a-function) explains.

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

`largest` returns the address of a number in the array of `main`. This is allowed. The array belongs to `main`, so it still exists after `largest` has returned. `main` then changes the number through that address, which you see in the last line of the output. `costs[0..costs.len]` is a slice of the whole array. It passes the address of the array and its length, and copies no elements.

The next function declares the array itself. The array disappears when the function returns. The caller would receive the address of memory that is no longer in use for the array, so the compiler gives an error.

```anti refused
//! error: `&costs[1]` refers to the local `costs`, which ends at line
fn largest_of_today() -> *int
{
	let costs = [120, 640, 75];
	return &costs[1];
}
```

The message tells you which local it is about, and at which line that local ends.

There are three ways to solve this error.

- Return the value instead of its address: `return x;`.
- Create the thing with `alloc`, and let the caller destroy it.
- If it is a text that is stored in something local, return a copy with `text.copy`.

The compiler does not find everything. It does not check whether you use a pointer after a `delete`. So a program that reads an object on the heap after it was deleted still compiles. `anti run` stops such a program when it does this, and shows you the lines. That is why you should run your tests with it.

Cost: nothing at run time. The compiler does this check while it compiles, for a dev build and for a release build.

### Compared with Java, C and C++

In C and C++, a function can return the address of a local. The caller then reads memory that is no longer in use for that local. clang and gcc give a warning for `return &x`, but neither language forbids it. Reading something after `free` or `delete` also compiles in both languages. AddressSanitizer can find it, if you run the program and it reaches that line. Java and Python do not have either problem.

### All the rules

A **reference to a local** is a pointer, a slice or a text that leads to memory inside a local. The check `escaping-local` looks at one function at a time and follows these references through its code. If a reference could be used after its local has disappeared, you get a compiler error. This check is done in every build.

These are references to a local `x`.

- `&x`, and the address of a field or an element of `x`.
- A slice `a[0..2]` of a local array, and the `p` in `for p in &a`.
- A struct, a tuple, an array or a `?T` that contains such a reference, and a local to which you assign one.
- The result of a call, if you passed such a reference to a parameter without `keep`. This applies if the type of the result can lead into the local.

**What you can do with a reference.** You can store it in a local of the same block or of a block inside it. You can also pass it to a parameter without `keep`, as long as you pass the reference itself and not something that contains it. The function can then use it during the call.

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

`h` and `x` are declared in the same block, so `h.p = &x` is allowed. `grow`, `square` and `bump` receive an address of a local and use it only during the call. `grow` adds 1 to `x`, so the output shows 42 when it reads `x` through `h.p`.

**What you cannot do with a reference.** The reference must not leave the block of its local. If it does, the error message gives the reference, the local and the line where the local ends. The name of the check is at the end of the message:

```text
app.anti:4:9: error: `&x` refers to the local `x`, which ends at line 5 [escaping-local]
```

In the examples below, the comment with the message stops at "at line", so the line number is left out.

| This gives an error | Write this instead |
|---|---|
| `return &x;` | return the value, or an object from `alloc` |
| storing the reference in a local of an outer block or in a module variable | declare the local in the outer block |
| storing the reference in memory behind a pointer, also in memory from `alloc` | store a pointer to memory from `alloc`, or a copy of the value |
| passing the reference to a `keep` parameter, or putting it in an `own` field | the same |
| a `yield` that takes the reference out of the handler in which the local is declared | `yield` a value |
| passing something that contains the reference, such as a struct | pass the reference itself |

The rest of this part shows examples. The first one returns the address of a local.

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
fn address() -> *int
{
	let x = 5;
	return &x;
}
```

Declare the function as `fn address() -> int` and write `return x;`. It then returns the value.

```anti refused
//! error: `a[0..2]` refers to the local `a`, which ends at line
fn head() -> []int
{
	let a: [3]int = [1, 2, 3];
	return a[0..2];
}
```

If the caller needs a slice, create it on the heap with `alloc [2]int`. The caller must then delete it. The function can also have a slice as a parameter and fill it, so that the caller decides where the memory is.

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

`x` disappears at the end of the block after `if`, but `p` still exists after that block. The solution is to move `let x = 5;` to a line above the `if`.

**The order of two locals.** Locals can also cause a problem when they are in the same block. The locals and the `defer` statements of a block end in reverse order: the last one ends first. So if a `destruct` or a `defer` belongs to an earlier line, it runs after the later locals have already ended. If it reads one of them, it reads memory that is no longer valid. The compiler gives an error if it sees such a read.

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

`h` is declared before `c`, so `c` ends first. After that the `destruct` of `h` runs and reads `c` through `h.m`. If you move `let c` above `let h`, the program compiles, because `c` then ends last.

Here is what the compiler accepts and what it does not accept in this situation.

- It compiles if you write `h.m = none;` before the block ends. The `destruct` then finds no pointer.
- If there is a `return` between the two assignments, you still get the error, because the `destruct` also runs at that `return`. A `return` inside `if h.m == none` is allowed. It cannot run while `h.m` contains `&c`.
- A `defer` above `let c` that reads through `h.m` gives the same error. So does a `defer` that passes `h.m` to a function of the module that reads through it.
- If the `destruct` of `Holder` does not read through `m`, the order of the two locals does not matter.

**A reference in a list or another `keep` parameter.** `push` stores its argument. So you can only pass it a pointer to memory from `alloc`, or a pointer that your function itself received through a `keep` parameter.

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
import anti.collection.{List};

fn fill(xs: *List<*int>)
{
	let x = 5;
	xs.push(&x);
}
```

This rule also applies in `main`. In many programs, one object is shared through pointers for as long as the program runs. Create such an object with `alloc`, for example `let player = alloc Player { };`, and add `defer delete(player);`.

**A reference in the value of a handler.** The `catch` block is the handler of the error, and `yield` returns a value from it. Here `spare` is a local of that block, so the `yield` would take its address out of the block.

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

**A reference inside an argument.** Here the reference is hidden in a struct.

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

When the compiler checks `read`, it does not know that the holder contains the address of a local. So `read` could store that address without an error. To prevent this, the call `read(h)` gives an error. The solution is to give `read` a parameter of type `*int` and to call it with `read(h.p)`. The struct `h` can still be used inside `main`. A call of a function of `Holder` gives the same error, because `h.f()` passes `&h`.

Sometimes you do want to pass the whole struct. Then let it point to memory from `alloc`. You can create an object, a struct or an array that way. A number must be a field of an object or a struct for this. Create the memory on a line above the holder. It then still exists when the `destruct` of the holder runs.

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

The error messages tell you the same. Suppose that you write `let c = Count { };` and `h.m = &c;` in the last program. The message for `h.close()` then ends with "make `c` with `alloc` and `defer delete(c)` before `h`, and store `c`". If you create the value in the call itself, as in `read(Holder { p: &x })`, the message says "let `read` take `&x` itself".

**The result of a call.** A function that receives a reference can return it. So the compiler treats the result of the call as a reference to the same local. You can pass the result on to another call, as in `show(b.text())`, but it must not leave the block.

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

The text is stored inside the builder `b`, and `b` is destroyed when `label` returns. The rest of the message tells you what to do: "`text.copy` gives a text of its own". With `return text.copy(b.text());` the caller receives its own text and must delete it.

The compiler knows which library functions return a new text on the heap. The result of such a function is not a reference to a local. They are `text.copy`, `text.format`, `text.join`, `text.lower`, `text.upper`, `text.to_c` and `fs.list`.

The compiler looks only at the declaration of the function, and not at its body. The next example shows an effect of that. `boss_of` returns a pointer that was stored in the room, but the pointer does not lead into the room. The compiler gives an error anyway, because it only sees that `boss_of` received `&room`.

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

`return room.boss;` compiles. Here the compiler sees that you read a field without `own`. So the room does not own the enemy, and the enemy still exists after the room is gone.

**The value of an `own` field.** When a local object is destroyed, its teardown deletes everything in its `own` fields. Suppose that you read a text, a slice or an object from such a field. The compiler treats it as a reference to the local object.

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

`h` is destroyed when the function returns, and its teardown frees the text in `name`. The caller would receive a text that was already freed. The rest of the message gives two solutions: "give the field another value after the read, or `text.copy` gives a text of its own".

With the first solution you move the text out of the object. You read the field into a local, and then assign another value to the field. The teardown then deletes that other value, and the caller owns the text. Which value you can put into the field depends on its type.

| Type of the field | Value to put into it |
|---|---|
| `str` | `""`, which is never freed |
| `?*T`, a `?*` pointer to an interface | `none`, for which `delete` does nothing |
| `[]T` | an empty slice, `alloc [0]T` |
| `*T` | a new object. If you often move the object out of the field, declare the field as `?*T` |

Three other values are also destroyed together with the local object.

- An `own` field that you reach through another `own` field, such as `h.next.name`.
- An element of a slice or a collection in an `own` field, such as `h.parts[0]`.
- A value that you put into an `own` field and then return. The object already owns it and deletes it.

The next example shows the last one.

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

You get this error for `return s;` if the `=` is earlier in the same block and there is no call between the two.

You can still use such a value for other things. Suppose that a local `g` owns `player` and also has a list `all` of heroes. Then `g.player = p; g.all.push(p);` compiles.

You can move an element out of a slice or a collection in the same way as a field.

- For one element, use an assignment: `let p = h.parts[0]; h.parts[0] = none; return p;`.
- In a loop `for i, x in h.parts`, the line `h.parts[i] = none;` does this for `x`.
- To move all heroes to another list, empty the first list after the loop. Write `for x in g.items { out.push(x); } g.items.clear();`.

If you return the value, the assignment or the call that empties the field must come before the `return`. A `defer` does not count here. You also get an error if you store an element outside the object for a short time, as in `current = x; show(); current = none;`.

An object can have only one owner. So you cannot use the same variable for two `own` fields in a literal, as in `Game { player: e, boss: e }`. You also cannot write `g.player = e; g.boss = e;` in the block of a local `g`. The second form is allowed if a later line empties one of the fields, or calls a function that can reach `g`. If the class has a `destruct`, the compiler does not check this, because the `destruct` may empty one of the two fields.

The error in a `catch` is also a local object, because it is deleted at the end of the handler. If you want to use `e.message` after the handler, you get the same compiler error.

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

The next program shows correct versions. Each function moves the value out of the object or copies it.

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

- `name_of` reads the name into `t` and puts `""` into the field. So the caller owns the text, and `main` deletes it.
- `follower` does the same with an object, and puts `none` into the field.
- The `catch` block in `main` makes a copy of the message, because the error is deleted at the end of the handler.

A few details about the assignment that empties the field.

- It must come after the read. It counts until the end of the block in which it is written.
- If you empty the field in each branch of an `if`, that does not count after the `if`.
- You can also store the value somewhere and empty the field after that in the same block, as in `all.push(h.next); h.next = none;`.
- All of this is only needed for a local object. If the object came from `alloc` or from a parameter, your function does not destroy it automatically. So a value that you read from its field is not a reference to a local.

**Objects that are used by other objects.** If other objects store pointers to the parts of an object, create that object with `alloc`. Take a game as an example. The game owns its hero. The list of actors, the camera and the enemies also point to the hero. If the game is a local, `let g = Game { };`, then `g.hero` is a reference to that local. You can pass it to a function, as in `show(g.hero)`, or use it in a loop, as in `for p in [g.hero, g.foe]`. But `g.actors.push(g.hero);` gives an error, because `push` stores the pointer. `c.update();` also gives an error if the camera `c` contains the hero.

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

If the game is on the heap, or if it is a parameter `g: *Game`, all of this compiles.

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

`hero` and `foe` are `own` fields, so each player has one owner: the game. `actors` and `camera` contain plain pointers, and the teardown does nothing with those. This is the usual way to store the state of a program. `main` has one `alloc` and one `defer`, and all functions receive the pointer.

There is one thing to be careful with. Everything that `g` owns is still destroyed together with `g`. If you write `defer delete(g);` and later `return g.hero;`, the program compiles, but the caller receives an object that was already deleted. The compiler does not tell you.

**Loops over a collection.** For the compiler, `m.get(k)` of a map and `l[i]` of a list are function calls. If the collection is a local, a pointer, a slice or a text that you get this way must not leave its block. This follows from the rule for the result of a call. With a loop you get the elements themselves, so this rule does not apply. So use a loop if you want to pass on the elements of a local collection.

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

`gather` and `blocks` each fill a local map and then push its elements into the list of the caller.

You see that `blocks` does not use `values()`. `m.values()` is also a call. For some types of elements, the element could point into the memory of the map itself. This is true for a `[]byte` and an `*int`, because the table of a map consists of bytes and numbers. For such types you get an error if an element from `values()` leaves the block. The loop over the map itself, `for (name, bytes) in by_name`, is allowed.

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

**Values without a name.** A call can return a struct that you do not store in a variable. Such a struct exists until the end of the statement. So `made(1).me().x` is correct. It reads through a pointer to that struct while the struct still exists. But if you store the pointer in a variable, you get an error, because the struct is gone at the next statement. Store the struct itself in a `let` first.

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

`let v = made(1); let p = v.me();` compiles.

This also has an effect on a series of calls, if the type is a struct that can contain a pointer to its own parts. Then each step needs its own `let`. For example, for such a type you write `let c = a * b + d;` as `let t = a * b;` and `let c = t + d;`.

**Copies in an `Arena`.** A `mem.Arena` contains copies of texts and frees them all at once. [Chapter 12]({{% relref "12-memory" %}}) describes it. The copies are freed when the `Arena` is destroyed, so a copy in a local `Arena` is a reference to that local.

```anti refused
//! error: `texts.copy(...)` may hold `&texts`, which a call was given, and the local `texts` ends at line
import anti.mem;

fn title(name: str) -> str
{
	let texts = mem.Arena { };
	return texts.copy(name);
}
```

If a function creates texts for its caller, let the caller pass its own `Arena` to the function:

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

You do not delete the texts one by one. All of them are freed when `texts` is destroyed at the end of `main`.

**Functions that store a part of their argument.** A new object can contain the address of a local. If you pass that object to a function, the function could store the address. The compiler gives an error if the called function stores that part every time it runs.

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

`hold` puts the address of `x` into a new holder. `stash` receives the holder and stores `h.p`, which is the address of `x`. So after `leaks` has returned, `l.seen` would point to a local that no longer exists.

The declaration of a function remains the agreement with its caller. If a function stores the argument itself, the parameter needs `keep`. The compiler looks at the body only to find calls that are certainly wrong. The result is also written into the library file of a module, so you get this error for functions of another module too. This has a consequence. If you change a function so that it stores a part of its argument, a caller in another module may no longer compile.

The message gives the function, the part that it stores and the local. To correct the program, create the local with `alloc`, because such an object exists until its `delete`. Delete it after the last use of the holder. An `int` or another plain value cannot be shared this way on its own, so put it into a field of such an object.

You do not get the error if the function stores a different field. You also do not get it if a statement after the store may remove the pointer again.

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

`note` stores the name of the actor, and not the world. `run` stores the world, but only while it calls `show`, and then writes `none` into the field. So neither function gives an error, although `w` is a local.

The compiler counts a store only if all of these are true.

- It is an ordinary statement of the body, and it always runs. A store in a branch, a loop, a `defer` or a handler does not count. A store after a statement that can leave the function does not count either.
- The compiler knows which function is called. It does not know this for a `pub fn` of a `pub` class that is called through a pointer, because a class in another module can replace that function. It does know it if the class is not `pub`. It also knows it if the object is in a variable of its own class, as `s` in `main`.
- No statement after the store may change an object. Reading something, creating a new object, `io.println` of plain values and an `=` to a number in a variable or a field do not count as a change. Any other `=`, a `delete`, a `destruct` and most calls may change one.

The same rules apply to a function that returns a part of its argument. They then count from the point where that value is created. Every `return` of the function must return the same part of the argument.

**Where the compiler is too strict.** The check does not try to prove in which order things happen. So it gives an error for some programs that contain no mistake.

- If a pointer may lead to one of several places, the compiler assumes that it leads to all of them.
- Suppose that your function takes the address of a local, for a call or for a loop such as `for e in &t`. From then on, the compiler assumes that a pointer in that local may lead anywhere. So you cannot store a reference through such a pointer. That is why `for e in &t { (*e).q = &x; }` gives an error, while `for e in t { e.q = &x; }` is allowed.
- If a local is used in a `defer` or in a function literal, the compiler does not look at the order of its assignments. It assumes that the local can contain every value that the function assigns to it anywhere.
- A function literal cannot return a reference to a local of the function around it.
- If the result of a call may refer to more than 16 locals, you cannot pass that result to another call.

### What the compiler does not find

The compiler checks one function at a time. For the functions that you call, it knows only the declaration and which parts of the arguments they certainly store. So there are mistakes that it cannot see. All of the following code compiles, but afterwards a pointer leads to something that no longer exists. You do not have to remember these lists. Use them when a pointer turns out to be wrong and the compiler gave no error.

**Something that a local object owns.** In these examples `g` is a local object. Its fields `player` and `boss` are `own` fields, and `items` is an `own` list. `e` is a pointer to a new object from `alloc`, and `out` is a list of the caller. When the function returns, `g` is destroyed and deletes everything that it owns. In each case the caller, or something else that still exists, then has a pointer to a deleted object.

- You write `g.player = e;` and then pass on `e` in another way than with `return e;`. Examples are `out.push(e);`, `return e.s;` and `return (e, 1);`.
- You write `return e;`, but the `=` is in another block or there is a call after it. Examples are `if ready { g.player = e; } return e;` and `g.player = e; io.println("added"); return e;`.
- You put `e` into the list or let a function store it, and then return it. Examples are `g.items.push(e); return e;` and `g.set(e); return e;`.
- You swap two `own` fields and return one of the two values, as in `let t = g.player; g.player = g.boss; g.boss = t; return t;`. The compiler sees that `player` gets another value, and concludes that `g` no longer owns `t`. But `boss` now owns it.
- You use a second name for the same object, as in `let u = e; g.player = e; return u;`. Or you read a part of the object first, as in `let n = e.next; g.player = e; return n;`.
- You return an element of the list through a function, as in `for x in g.items { return id(x); }`. Here `id` is a function that returns its own parameter.
- You push the elements to the list of the caller, and a later statement might have emptied `g.items`. An example is `for x in g.items { out.push(x); } return g.items.len();`. The compiler does not know that `len` leaves the list as it is.
  - A pointer or a text in a later local has the same effect, because the compiler thinks that it may lead to the object. So `let s = "done"; io.println(s);` after the loop also hides the mistake.
- You get the element from an iterator that you wrote yourself. Or the element first went through a second list, as in `for x in g.items { g.all.push(x); }` followed by `for y in g.all { out.push(y); }`.
- You store an element in another object through a pointer, as in `let w = world(); for x in g.items { w.hero = x; }`. The world that `w` points to still exists after `g` is gone.
- You put the address of a local into an `own` field through a pointer to that field, as in `let at = &g.player; *at = &n;`. The teardown of `g` then deletes the local `n`, so it frees memory that is not on the heap.
- The object is not a local, but your function deletes it, as in `let g = made(); defer delete(g); return g.hero;`. The compiler knows when a local ends, but not when an object from `alloc` is deleted.

**A reference to a local that is hidden in a value.** In these examples `x` is a local number. `hold(&x)` returns a new object with the address of `x` in its field `p`, as in the example with `stash` above. In each case the address of a local is still stored somewhere after the local is gone.

- You write an iterator whose `next` returns the address of one of its own fields, and you store what the loop gives you. An example is `for p in it { seen = p; }` for a local iterator `it`. The iterators of the library do not do this.
- You write a collection that contains its elements itself and also stores a pointer of the same type. Take a pool with the fields `nodes: [8]Node` and `first: ?*Node`. Its iterator can return `&self.nodes[i]`, an address inside the pool. The compiler thinks that it is a pointer that you put into the pool, such as `first`.
- A function returns its own parameter `p`, which has no `keep`. You write `let g = same(p);` and then store `g`. The compiler does not see that `g` and `p` are the same pointer.
- A function has a parameter of a base class and returns the address of a field that only a derived class has. For example, `part_of(b)` has the parameter `b: *Base`, and `b` leads to a local object of the class `Low`. With `b as? *Low` the function can find `&low.n` and return it in a struct. The compiler looks at the fields of `Base`. If `Base` has no field of the type of `n`, it finds no connection between the result and `b`.
- You use `as?` on the result of a call, and read a text or use a part of a tuple. An example is `if let l = text_of(b.text()) as? *L { return l.t; }` for a local text builder `b`. Another one is `let (b, i) = pair(&x);` followed by `b as? *L`.
- You use a cast that hides what a pointer leads to. An example is a function that receives a `p: *int` and returns a struct with `p as *u32`. It compiles if only one of two `return` statements returns that struct. If every `return` does, you get an error.
- You put a parameter without `keep` into a struct and pass the struct on, as in `use(Pair { a: p, b: p })`. Another example is `store(&h)` for a local `h` that contains the parameter. The called function stores that part inside an `if`, or in another way that leaves the compiler uncertain. If the store is certain, you get an error.
- The called function puts the part into a list. That can be a list that it received, as in `l.push(h.p);`, or a list of its own object, as in `self.parts.push(h.p);`.
- The object with the reference comes out of a list, as in `stash(l[0])` or in `for h in l { stash(h); }`. The same is true if a function literal stores the part.
- You write an iterator whose elements contain the reference, and the loop passes each element to a function that stores it. Take a function `once` that returns such an iterator. If its `next` puts the address in every element and changes only numbers in the iterator, you get an error for `for h in once(&x) { stash(h); }`. The compiler finds nothing in these cases:
  - The iterator is in a local, as in `let it = once(&x); for h in it { stash(h); }`.
  - The iterator contains a pointer to the object with the reference, instead of the reference itself.
  - `next` uses `self` for more than its fields. An example is `return Entry { it: self, p: self.p };`, which gives the loop a pointer to the iterator. Others are `&self.p` and a call such as `self.part.get()`.
  - A function in another module makes the iterator from a struct that contains the reference, as in `for h in repeat(2, held(&x)) { stash(h); }`.
  - `next` also changes a pointer or an object outside the iterator, or only some elements contain the reference.
  - The loop is inside another loop, or its body has a second statement that could change a pointer.
- The called function stores the part only under a condition, as in `if h.live { self.seen = h.p; }`. Or the reference is in the result of a function in which only one of two `return` statements returns it.
- You pass `hold(&x)` to a function whose body the compiler does not know. There are three such cases:
  - a call through an interface or a function value, as `leaves` below shows
  - an `extern fn`
  - a `pub fn` of a `pub` class that is called through a pointer
- The called function stores a pointer to another object, and that object leads back to the one with the reference. An example is `last = a.next;` for two objects that point to each other. `a` contains the address of `x`, and `a.next` contains the address of `a`.
- The called function reads the part through more than four fields in a row, as in `seen = f.e.d.c.b.p;`.
- A later statement could remove the stored pointer, but does not do so. For example, `h.track(hold(&x)); h.next_frame();` compiles if `next_frame` changes a pointer in any object.

**A reference to a later local.** The section [References to locals](#pointers-to-something-that-no-longer-exists) explains that the last local of a block ends first. In these examples `h` is declared before `c`, and the program writes `h.m = &c;`. At the end of the block, a `destruct` or a `defer` reads `c` through `h.m` after `c` has ended. The compiler gives no error in these situations.

- The read is in a function that the compiler does not follow:
  - The `destruct` of `h` calls a function with the pointer, as in `if let k = self.m { k.show(); }`.
  - The `destruct` is in another module.
  - A `defer` passes the pointer to a function in another module, or to a function that passes it on.
- The read depends on a condition:
  - It is inside an `if` that tests something else, such as `if self.open { }`, or after a `return` in such an `if`. This can be in the `destruct` or in a function that a `defer` calls.
  - It is inside an `if` that tests the length of a slice, such as `if self.xs.len > 1 { }`.
- The pointer is removed on some paths only:
  - A `break` leaves a loop before the line `h.m = none;`.
  - The line that removes the pointer is inside an `if`, as in `h.m = &c; if done { h.m = none; }`.
- There is another way to reach `h`:
  - A `defer` reads through a pointer to the object, as in `let q = &h; defer show(q.m);`.
  - The address of `h` is stored in another local, or a function literal uses `h`.
  - The program stores the reference through a pointer to the object, as in `q.m = &c;`.
- The reference takes a longer way into `h`:
  - It goes through a second local, as in `h.p = &s; s.m = &c;`, where `s` is declared before `h`. The same is true if the compiler sees no read through `h.p`.
  - It comes from a call or is a part of a struct, as in `h.m = same(&c);`.
  - It is stored in an element of an array, and the index is not a constant.

This program shows one of these cases: a call through an interface.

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

`leaves` compiles. The compiler does not know which class is behind the `*Watcher`, so it does not know that `watch` stores `h.p`. After the call, the `Last` of the caller contains the address of `x`, which no longer exists. If you write the same function with a parameter of type `*Last`, you get a compiler error.

**Using an object after its `delete`.** The compiler also gives no error if you use an object on the heap after it was deleted. When you delete an object, every pointer to it becomes invalid, and the compiler does not keep track of those pointers. These mistakes compile as well:

- You delete the same object twice.
- Two `own` fields point to the same object, in a form that the check of `own` fields above does not cover.
- A function literal reads an object after it was deleted.
- You use the slice from `items()` or the pointers from `refs()` of a list after a `push`. If the list has to grow, `push` moves the elements to a new block and frees the old one. The slice and the pointers still lead to the old block. [Chapter 16]({{% relref "16-collections#list" %}}) describes how a list grows.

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

`late` compiles. But `end_and_read` deletes the node before it calls `read`, so `read` reads memory that was already freed.

`--memory-checks` finds such mistakes when the program runs and reaches them. This option is on for `anti run` and `anti test`. A dev build without the option, and a release build, do not notice the mistake. They continue with whatever is in the memory.

| Mistake that compiles | What `--memory-checks` does |
|---|---|
| Reading or writing an object after its `delete` | reports a use after free |
| Deleting an object twice | reports a use after free in `anti_rt_delete` |
| Deleting a slice or a struct twice | reports a double free |
| Losing a value because of an `=` into an `own` field, or forgetting a `delete` | reports a leak when the program ends. On Windows, AddressSanitizer has no check for leaks |
| An `own` field that deletes a literal it got through a call, or a local | stops the program at the `free` |
| Using a reference to a local after its block has ended | nothing. The memory checks only look at the heap |

The last row explains why the compiler is so strict about `escaping-local`. If the compiler accepted such a reference, no later check would find the mistake.

### How the compiler implements it

The compiler does this check after it knows the types of everything in the function. It adds nothing to the program. If your program passes the check, the machine code is the same as it would be without the check.

In the next example, `stale` reads an object after its `delete`. The compiler does not check this, so the program does exactly what the source code says.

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

- `anti_rt_delete` runs the teardown of the node and frees its memory with `free`.
- `ptradd` calculates the address of the field `n`, and the `load` reads it. At that moment the memory is already free. The allocator may have used it to keep track of its free blocks. So the `load` reads whatever is there.

In the source of the compiler: `sema_check_escapes` of `src/antic/sema_escape.c` is the check `escaping-local`. The comments marked DESIGN in that file explain its rules. `sema_find_facts` of `src/antic/sema_facts.c` finds out what each function does with the parts of its parameters.

### What it costs

| What | Dev | Release |
|---|---|---|
| Bytes for each value | 0 | 0 |
| Instructions, calls into the runtime, checks | 0 | 0 |
| Atomic operations and locks | 0 | 0 |

The check only takes time while you compile. But if you get an error and change your program, the new code can have a cost. An object on the heap costs one `alloc` and one `delete`. `text.copy` reserves memory and copies the bytes of the text.

### What to watch out for

If you know Java or Python:

- You can use a reference to a local only inside the block of that local. If an object must exist longer, create it with `alloc`.
- A function literal does not keep the objects that it uses alive. If you delete an object, the function literal can still try to read it.

If you know C:

- `return &x` is an error. In C it is at most a warning. You get the same error if you first store the address in a local or in a field that belongs to an outer block.

If you know C++:

- The compiler looks at one function body and at the declarations of the functions it calls. You do not write lifetimes. `keep` is the only word you need for this.
- You cannot turn the check off. If the compiler gives an error for code that is correct, you have to write that code in another way.
