---
title: "Classes"
description: "Classes and the object in memory, construct and destruct, fields and methods, dispatch through interfaces, operators and descriptors."
summary: "Classes and the object in memory, `construct` and `destruct`, fields and methods, interfaces as pointers of two words and the dispatch through them, operators, and the descriptors, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 90
tags: [compilers, programming-languages]
keywords: [classes, objects, constructors, destructors, virtual dispatch, interfaces, vtable, operators, descriptors]
---

Some things in a program are more than data. An account has a balance that only its own functions should change. A connection has to be closed, and a shape is drawn in a way of its own. This chapter describes classes, which hold such things together with their behaviour, and interfaces, which let code work with many types at once.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those six parts first if you are learning the language. The parts after them hold every rule, what the compiler makes of the feature and its exact cost.

| You want to | Section |
|---|---|
| make an object with fields and functions | [Classes and the object in memory](#classes-and-the-object-in-memory) |
| run code when an object starts and when it ends | [construct and destruct](#construct-and-destruct) |
| write the functions of a class, or replace one of its base | [Fields and methods](#fields-and-methods) |
| let one function work with many types | [Interfaces and dispatch](#interfaces-and-dispatch) |
| use `+`, `==`, `<` or `[ ]` on a type of your own | [Operators](#operators) |
| ask an object for its class | [Descriptors](#descriptors) |

Three rules hold in the whole chapter.

- An object is never copied. It stays where it was made, and other code reaches it through a pointer.
- Every object knows its class. One hidden field of 8 bytes in front of the others says which class it is.
- A class has at most one base class and any number of interfaces.

A type that is only data is a struct of [chapter 8]({{% relref "08-structs-enums" %}}). [Chapter 11]({{% relref "11-ownership" %}}) tells which object ends another.

## Classes and the object in memory

### In short

A class describes a kind of object: its fields and the functions that work on them. You make an object with `Account { ... }`. In a `let` it lives until the end of the block. `alloc Account { ... }` makes one on the heap, the memory that a program asks for while it runs. That one lives until you `delete` it.

```anti
//! name: account
import anti.io;

class Account
{
	pub owner: str,
	cents: int = 0,

	pub fn deposit(self, cents: int)
	{
		self.cents += cents;
	}

	pub fn balance(self) -> int
	{
		return self.cents;
	}
}

fn pay_interest(account: *Account, percent: int)
{
	account.deposit(account.balance() * percent / 100);
}

fn main() -> int
{
	let savings = Account { owner: "ann" };
	savings.deposit(20000);
	pay_interest(&savings, 3);
	io.println(f"{savings.owner} has {savings.balance()} cents");
	return 0;
}
```

```text output
ann has 20600 cents
```

`cents` has no `pub`, so only the file that declares `Account` can touch it. Other modules go through `deposit` and `balance`. `&savings` hands over the address, so `pay_interest` changes the one account that exists.

To make an object in a function, return a pointer to it. `return l;` for a local object `l` is refused, since that would be a copy. `return &l;` is refused too, because `l` ends with the function. Write `-> *Account` as the result and `return alloc Account { owner: "ann" };`. The caller then deletes the object.

Use a class for a thing that has an identity, such as an account, a window or a player. Use a struct for values that you copy freely, such as a date or a point.

Cost: the fields and 8 bytes for the hidden field that says the class. An object in a `let` takes nothing from the heap. `alloc` asks the heap for memory once, and `delete` gives it back once.

### What you know

A Java object lives on the heap behind a reference. It starts with a header of 12 or 16 bytes that holds its class and its lock and hash state, and the garbage collector frees it. A C++ object with a virtual function starts with a vtable pointer and lives wherever its variable does. `delete` or the end of its scope frees it. C writes the same thing by hand: a struct whose first member points at a struct of function pointers.

### The feature

An object is a struct whose first field is a pointer to a table, the list of the functions of its class. The fields of the base class come next and those of the class after them, in C layout.

`class Name { }` declares a class. Its body holds fields, constants and functions.

- `class Circle inherits Shape` names the one base in the header. A class without `inherits` has the root `anti.lang.Object` as its base. A base of another module is written `shapes.Shape`.
- `abstract class` is a class with a function that has no body. It has no complete value: no literal, no `alloc`, no variable of its type. It stands behind a pointer, as a base.
- A field is private to its module unless it is `pub`, which makes it visible everywhere. Every function of the module reaches a private field, and a function of another module is refused: "`hp` is private to `game.units`".
- A derived class adds fields after those of its base. It redeclares no field and no function of its chain, apart from a `concrete fn`.

A class is used as a value or behind a pointer, and the program chooses.

- `Circle { r: 2.0 }` makes a class value where it stands. In a `let` it lives in the frame, as a field of a class it lies inline in its owner, and as an element it lies in its array. It stays there: it is never copied, passed or returned, and `&c` hands it on. The literal names fields of the whole chain in any order, and defaults fill the rest. Outside the class it names `pub` fields only.
- Those three places and `alloc` are the only ones. `Circle { }` as an argument, before a dot or in an assignment such as `c = Circle { };` is refused, since the object would have no place to stay.
- `alloc Circle { r: 2.0 }` makes the object on the heap and gives a `*Circle`. `delete(p)` tears it down and frees it. Nothing frees a heap object but `delete`.
- `&c` is a `*Circle`. It converts to `*Shape` and to `*Object` without a cast and without a change of the address, since the base lies at offset 0.
- A value never converts. A `Circle` is no `Shape`, and `&c.super` points at its base part.

A pointer to a class says what the object is at run time.

- `p as? *Box` gives a `?*Box`: the object when its class is `Box` or below it, and `none` otherwise. `if let b = p as? *Box { }` binds it.
- A pointer to an interface takes `as?` as well. A struct behind it gives `none`.
- `as` goes to a base and never down. `p as *Box` on a `*Shape` is refused, and the message names `as? *Box`.
- `as?` goes to a class alone. A target that is an interface or a struct is refused. So is a class that the object cannot be, as one that stands neither above nor below `Shape`.
- `==` on two class pointers compares the identity of the objects.
- `p.type_name()` gives the name of the class with its module path, such as `app.Circle`. A copy of a generic class carries the paths of its arguments, as `anti.collection.List<app.Spot>`. Every class has the three functions of `Object`: `type_name`, `to_text` and `destruct`.

```anti
//! name: objects
import anti.io;

pub abstract class Shape
{
	pub x: f32 = 0.0,
	pub y: f32 = 0.0,
	sides: u8 = 0,

	abstract fn area(self) -> f32;

	pub fn move(self, dx: f32, dy: f32)
	{
		self.x = self.x + dx;
		self.y = self.y + dy;
	}
}

pub class Circle inherits Shape
{
	pub r: f32 = 1.0,
	hits: int = 0,

	concrete fn area(self) -> f32
	{
		self.hits += 1;
		return 3.0 * self.r * self.r;
	}
}

pub class Box inherits Shape
{
	pub w: f32 = 1.0,
	pub h: f32 = 1.0,

	concrete fn area(self) -> f32
	{
		return self.w * self.h;
	}
}

class Dot { }

pub fn fresh(r: f32) -> *Circle
{
	return alloc Circle { r: r };
}

pub fn radius(c: *Circle) -> f32
{
	return c.r;
}

pub fn drop(c: *Circle)
{
	delete(c);
}

pub fn is_box(s: *Shape) -> bool
{
	return s as? *Box != none;
}

fn main() -> int
{
	let c = Circle { r: 2.0, x: 1.0 };
	let b = Box { w: 3.0 };
	let p = fresh(4.0);
	let s: *Shape = p;
	let again = s as? *Circle;
	let maybe = s as? *Box;
	c.move(1.0, 1.0);
	io.println(f"area {c.area()} {b.area()} {s.area()}, x {c.x}, r {radius(p)}, same {s == again}, is_box {is_box(s)} {is_box(&b)}, maybe {maybe == none}, name {s.type_name()}");
	io.println(f"sizes: Dot {size_of(Dot)}, Circle {size_of(Circle)}, Box {size_of(Box)}, *Circle {size_of(*Circle)}");
	drop(p);
	return 0;
}
```
```text output
area 12 3 48, x 2, r 4, same true, is_box false true, maybe true, name objects.Circle
sizes: Dot 8, Circle 40, Box 32, *Circle 8
```

`Dot` has no field and is 8 bytes, its table pointer. `Shape` is the pointer, two `f32` and one `u8`, padded to 24 bytes. `Circle` nests the whole `Shape`, padding included, so `r` stands at offset 24 and `hits` at 32.

The checker refuses each of the following.

```anti refused
//! error: `Shape` is abstract and has no complete value, and a literal needs one
abstract class Shape
{
	abstract fn area(self) -> f32;
}

class Circle inherits Shape
{
	concrete fn area(self) -> f32 { return 3.0; }
}

fn blank() -> f32
{
	let s = Shape { };
	return s.area();
}
```

```anti refused
//! error: `Shape` has the open function `area` and must be `abstract`
class Shape
{
	abstract fn area(self) -> f32;
}
```

```anti refused
//! error: `==` compares pointers of one chain, and `*Circle` and `*Box` share none
class Circle { pub r: int = 1, }

class Box { pub w: int = 1, }

fn same(c: *Circle, b: *Box) -> bool
{
	return c == b;
}
```

```anti refused
//! error: `final` is no mark, a class may be inherited and a `pub` function replaced
final class Dot { pub x: int = 0, }
```

```anti refused
//! error: `protected` is no level, an item or a member is `pub` or private to its module
class Base { protected x: int = 0, }
```

```anti refused
//! error: the literal of `Point` misses the field `x`
class Point { pub x: int, pub y: int = 0, }

fn origin() -> int
{
	let p = Point { };
	return p.y;
}
```

```anti refused
//! error: `x` is already a field of `Base`
class Base { pub x: int = 0, }

class Derived inherits Base { pub x: int = 1, }
```

```anti refused
//! error: expected `Base`, found `Derived`
class Base { pub x: int = 0, }

class Derived inherits Base { pub y: int = 0, }

fn slice(d: *Derived) -> int
{
	let b: Base = *d;
	return b.x;
}
```

```anti refused
//! error: inherits belongs in the class header: class Circle inherits Shape
class Shape { pub x: int = 0, }

class Circle { pub r: int = 0, inherits Shape, }
```

### How antic builds it

A class is a struct in the IR. Its first field is `super`, the base, and the root is one pointer named `table`.

```ir excerpt=objects target=linux-x86_64 mode=release
type anti.lang.Object = struct { table: ptr }
...
type objects.Shape = struct { super: anti.lang.Object, x: f32, y: f32, sides: i8 }
type objects.Circle = struct { super: objects.Shape, r: f32, hits: i64 }
...
fn objects.fresh(%0: f32) -> ptr {
b0:
    %1 = call ptr @malloc(size_of objects.Circle)
    %2 = eq i8 %1, 0
    branch %2, b1, b2
b1:
    call void @anti_rt_out_of_memory(size_of objects.Circle)
    unreachable
b2:
    %3 = addr @objects.Circle.table:written
    store ptr %3, %1 !table
    %4 = ptradd %1, offset_of objects.Circle.r
    store f32 %0, %4
```

- The three `type` lines are the whole layout: the table pointer, then the fields of each class down the chain.
- `alloc Circle { r: r }` is a call of `malloc` with the size of the class. A null result ends the program in `anti_rt_out_of_memory`, which is why `alloc` gives a `*Circle` and no `?*Circle`.
- `store ptr %3, %1 !table` writes the address of the table of `Circle` into the first 8 bytes. That store is what makes the memory an object.
- The stores that follow write the named field and then every default of the chain.

The table is one read-only global per class. Its entries are pointers.

```llvm excerpt=objects target=linux-x86_64 mode=dev
define hidden noundef i64 @objects.main() noinline #0 {
...
  %s0 = alloca [40 x i8], align 8
...
  store ptr @objects.Circle.table$3awritten, ptr
...
<{ ptr @objects.Circle.descriptor$3awritten, ptr @anti_lang_Object_type_name, ptr @anti_lang_Object_to_text, ptr @objects.Circle.destroy,
```

The last line is cut from the global `@objects.Circle.table$3awritten`, the table `objects.Circle.table:written` with its `:` escaped, which holds 6 pointers.

- Entry 0 points at the descriptor of the class, which the section on descriptors describes.
- Entries 1 to 3 are the three functions of `Object`. `destroy` is the teardown that the compiler writes for each class. `type_name` and `to_text` are the root's, in the runtime.
- Entries 4 and 5, at the end of the line, are `Circle.area` and `Shape.move`, the functions with `self` of the chain in the order of their declaration.

`%s0` is the local `c`, 40 bytes in the frame of `main`. A class value is its bytes, with no header before them and no allocation, and the literal stores the same table pointer into it.

```asm excerpt=objects target=linux-x86_64 mode=release keep=functions
<objects.fresh>:
...
movl $0x28, %edi
callq 0x17 <objects.fresh+0x17>
testq %rax, %rax
je 0x5e <objects.fresh+0x5e>
leaq (%rip), %rcx
movq %rcx, (%rax)
vmovaps -0x10(%rbp), %xmm2
vcmpunordss %xmm2, %xmm2, %xmm0
vbroadcastss (%rip), %xmm1
vblendvps %xmm0, %xmm1, %xmm2, %xmm0
vmovss %xmm0, 0x18(%rax)
...
<objects.is_box>:
movq (%rdi), %rax
movq (%rax), %rax
cmpq $0x1, 0x20(%rax)
jle 0x20 <objects.is_box+0x20>
movq 0x28(%rax), %rax
```

`fresh` asks `malloc` for `0x28` bytes, 40, and tests the result. It stores the address of the table at offset 0 and `r` at offset `0x18`, which is 24. The heap is memory a view reaches, so `vcmpunordss` and `vblendvps` give a NaN in `r` the canonical bits before the store. The stores of the defaults follow.

`is_box` is `s as? *Box != none` on a `*Shape`. It loads the table, then entry 0, the descriptor. The descriptor holds the depth of the class in its chain at offset `0x20` and an array of its ancestors at `0x28`. `Box` has depth 2, so the test reads ancestor 2 of the object's class and compares it with the descriptor of `Box`. The cost is the same for a chain of any length.

A dev build adds one test before a dispatch and an `as?`. A table pointer of zero ends the program in `anti_rt_table_check_failed` with the class name and the place. Both builds test the pointer before the teardown of an object and end the program in `anti_rt_table_unset`. Memory that came from C may have such a pointer. So has an object that C code cleared: an `extern fn` can take or give a `?*Circle`.

Where it lives: `lower_class_record` and `table_of` of `src/antic/lower_desc.c` write the tables and the descriptors. `lower_init_function` of `src/antic/lower_class.c` writes the stores of a new object. `anti_rt_delete` and `checked_object` of `src/rt/object.c`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of an object | 8 for the table pointer, then the fields of the chain in C layout: `Dot` 8, `Circle` 40 | the same |
| Bytes per class in read-only data | a table of 8 bytes per entry, 4 entries before the first function of the program, and a descriptor of 80 | the same |
| A class value as a local or a field | no allocation, one store of the table pointer, one store per field, one direct call per field that holds an object | the same, or inlined |
| `alloc T { }` | one `malloc`, one test, the same stores | the same |
| `delete(p)` | one call of `anti_rt_delete` | the same |
| `&d` to a base pointer | nothing | nothing |
| `p as? *T` | six loads and two compares, and the test of the table | five loads and two compares |
| Locks, atomic operations | 0 | 0 |
| Checks inserted | the zero table before `as?`, a dispatch and a teardown | the zero table before a teardown |

Two fields as a struct and as a class value show what the class adds to a local. Each function below makes one and reads a field.

```anti
//! name: valuecost
class P { pub x: int = 0, pub y: int = 0, }

struct Q { x: int, y: int }

export fn make_class(a: int) -> int
{
	let p = P { x: a };
	return p.x;
}

export fn make_struct(a: int) -> int
{
	let q = Q { x: a, y: 0 };
	return q.x;
}
```

```asm excerpt=valuecost target=linux-x86_64 mode=release
<make_class>:
movq %rdi, %rax
retq
...
<make_struct>:
movq %rdi, %rax
retq
```

Both functions are the move of the argument into the result. Nothing takes the address of the object in `make_class`, so opt drops the stores of the table pointer and of the fields.

The choice between a class and the other forms:

- A struct of [chapter 8]({{% relref "08-structs-enums" %}}) costs its fields. A function that makes one and reads it is free of memory traffic, as `make_struct` shows.
- A class value adds 8 bytes and the store of its table pointer. It brings private fields, a base class, `construct`, `destruct`, dispatch and the descriptor that `as?` and `type_name` read.
- A class on the heap adds a `malloc` and a `delete` to that. It is the form for an object whose life does not follow a block, or whose class the code that holds it does not know.
- Many small values of one kind in a loop are a struct. A thing with identity, behaviour and a life of its own is a class.

### Pitfalls

For a Java programmer:

- `let c = Circle { };` is a value in the frame. `let d = c;` is refused, and `let d = &c;` names the same object. `alloc` gives the object that a Java reference would name.
- Nothing collects a heap object. Each `alloc` has one `delete`.
- An object has 8 bytes before its fields, the table pointer, and no lock word and no hash.

For a C programmer:

- The table pointer is the first field of every class, and a `memset` over an object clears it. No class goes into the header of a library. C code can receive the address of an object and has no declaration of its fields.
- `as` on a class pointer goes to a base alone, at no cost. `as?` goes down and tests the class of the object.

For a C++ programmer:

- A class value is never passed or copied, so nothing slices.
- Every class has a table, also one with no function. A type without behaviour is a struct.
- `==` on two class pointers compares the objects by identity, and no class changes that.

## construct and destruct

### In short

`construct` runs when an object is made, and `destruct` when it ends. Together they pair two actions that belong together, such as open and close or take and give back. The compiler calls `destruct` for you on every way out of the block.

A booking takes a seat in a hall and gives it back at its end.

```anti
//! name: booking
import anti.io;

struct Hall { free: int }

class Booking
{
	hall: *Hall,

	fn construct(self, keep hall: *Hall) may fail
	{
		if hall.free == 0 {
			fail "the hall is full";
		}
		hall.free -= 1;
		self.hall = hall;
	}

	fn destruct(self) { self.hall.free += 1; }
}

fn visit(keep hall: *Hall) may fail
{
	let mine = try Booking(hall);
	io.println(f"seated, {hall.free} left");
	let friend = try Booking(hall);
	io.println(f"friend seated, {hall.free} left");
}

fn main() -> int
{
	let hall = alloc Hall { free: 1 };
	defer delete(hall);
	visit(hall) catch e {
		io.println(f"sorry, {e.message}");
	};
	io.println(f"afterwards {hall.free} free");
	return 0;
}
```

```text output
seated, 0 left
sorry, the hall is full
afterwards 1 free
```

A class with a `construct` is made with parentheses, `Booking(hall)`. This one may fail, so each call has a `try`. When the second booking fails, `visit` ends early, and the first booking still gives its seat back.

`keep` marks a pointer that a function stores for later, as `construct` does here. A pointer that you hand to a `keep` parameter leads to something that lives on. That is most often an object from `alloc`, as `hall` is. The address of a local is refused there, also when both would end together.

Leave `construct` out when defaults and a literal do the job. Use `defer` of [chapter 4]({{% relref "04-flow" %}}) for a cleanup that belongs to one place and not to a type.

Cost: one direct call for each `construct` and each `destruct` of the class and its bases. A class without a `destruct` that owns nothing costs nothing at the end of a block.

### What you know

A constructor of C++ runs the constructors of the bases and members first. A destructor runs in the reverse order, also during the unwinding of an exception. A constructor of Java calls `super(...)` as its first statement, and Java has no destructor: `close` is called by hand or by `try` with resources. C writes `init` and `free` functions and calls them by hand.

### The feature

A class with a `construct` is made by `Circle(...)` alone, and one without a `construct` by the literal `Circle { ... }` alone. `alloc` stands before either form. The defaults fill the fields first, then `construct` runs.

- A `construct` without parameters runs for `Circle()`, and for the literal of a class below that has no `construct` of its own. Such a literal still names each field of the base that has no default. When the `construct` of the base takes parameters or may fail, the class below needs a `construct` of its own.
- `fn construct(self, args)` takes arguments, and the class is then made with `Circle(args)` as a value or `alloc Circle(args)` on the heap.
- A `construct` without `pub` is private to its module, so functions of that module alone make the class, and a class of another module that runs or calls it is refused: "`construct` is private to `game.units`". A module keeps it private to hand its objects out through functions of its own.
- A `construct` that can fail is written `may fail`. It leaves with `fail` and succeeds at its end. The call takes a handler like any failing call. A failure tears down what was built before it, and a failed `alloc` frees the object.
- A `construct` that stores the address of its object somewhere is written `construct(keep self)`. `alloc` alone makes such an object, since the object has to outlive the block.
- A class has one `construct`. Another way to make an object is a static function with a name.
- A `construct` runs the one of its base where its first statement is `self.super.construct(args)`. `try` forwards a failure of the base, and no handler goes on after it.
- A class whose base has a `construct` with parameters has one that makes this call. A `construct` over any other base may leave the call out. The fields of the base then keep their defaults, and it sets each field without one itself.
- Every path that succeeds assigns each field that has no default. An inline class field and an array of a class take `T { }` or `T()` for each value where the class allows it, so a `construct` leaves them alone.

`fn destruct(self)` is the destructor. It cannot fail, and it never calls the one of its base, since the compiler chains them.

`delete(p)` tears a heap object down in this order:

1. `destruct` of the class,
2. the `own` fields of [chapter 11]({{% relref "11-ownership" %}}), in reverse order of declaration, each with its own teardown,
3. the inline class fields, in reverse order of declaration,
4. the same three steps for each base, up the chain,
5. the memory of the object.

A local of a class whose chain declares `destruct` or owns something is torn down at the end of its block, on every exit, which does the first four. The `destruct` of a base runs after the fields of the class below it are gone, so a call there reaches the functions of the base. `as?` and `type_name()` see the base as well. An interface pointer that the program made before the `delete` still leads to the functions of the class below, so a `destruct` calls nothing through a kept one. A call that reaches an abstract function of the base ends the program with the name of the function. `destruct` is never called by name: `delete` is the call that runs it. The `destruct` of a class does not run on an object whose `construct` failed. What was built before the failure is torn down: every field already set, and each base whose `construct` finished, with its `destruct`.

```anti
//! name: build
import anti.io;
import anti.lang;

class Base
{
	pub id: int = 7,

	fn construct(self)
	{
		io.println("construct Base");
	}

	fn destruct(self)
	{
		io.println("destruct Base");
	}
}

class Part
{
	pub tag: int = 0,

	fn destruct(self)
	{
		io.println(f"destruct Part {self.tag}");
	}
}

class Named inherits Base
{
	pub name: str,
	pub part: Part,
	own buffer: ?*Part = none,

	fn construct(self, keep name: str) may fail
	{
		self.super.construct();
		if name.len == 0 {
			fail "a name is not empty";
		}
		self.name = name;
		self.part.tag = 1;
		self.buffer = alloc Part { tag: 2 };
		io.println("construct Named");
	}

	fn destruct(self)
	{
		io.println("destruct Named");
	}
}

pub class Meter
{
	pub total: int = 0,

	fn construct(self, start: int)
	{
		self.total = start;
	}

	fn destruct(self)
	{
		self.total = 0;
	}
}

pub fn meter(start: int) -> *Meter
{
	return alloc Meter(start);
}

pub fn end(m: *Meter)
{
	delete(m);
}

fn scoped()
{
	let n = Named("local") catch fatal;
	io.println("end of scope");
}

fn main() -> int
{
	let p = alloc Named("heap") catch fatal;
	delete(p);
	io.println("--");
	scoped();
	io.println("--");
	let bad = alloc Named("") catch e {
		io.println(f"failed: {e.message}");
		return 0;
	};
	delete(bad);
	return 1;
}
```
```text output
construct Base
construct Named
destruct Named
destruct Part 2
destruct Part 1
destruct Base
--
construct Base
construct Named
end of scope
destruct Named
destruct Part 2
destruct Part 1
destruct Base
--
construct Base
destruct Part 0
destruct Base
failed: a name is not empty
```

The third run constructs `Base` and fails in `Named`. The `destruct` of `Named` does not run, since its `construct` did not finish. What was built before it is torn down in reverse order: the fields of `Named` first, of which `part` holds a `Part` and `buffer` holds `none`, and then the base, whose `construct` finished, so `destruct Base` runs. A field of `self` that the `construct` set before its `fail` goes the same way. What a `construct` holds in a local at its `fail` is released by a `defer` with a flag, as [chapter 4]({{% relref "04-flow" %}}) shows.

The checker refuses each of the following.

```anti refused
//! error: `Size` has one `construct`, and every other maker is a static function
class Size
{
	pub w: int = 0,

	fn construct(self, w: int) { self.w = w; }

	fn construct(self) { }
}
```

```anti refused
//! error: `construct` of `Size` returns `none` before it sets `w`
class Size
{
	pub w: int,

	fn construct(self, w: int)
	{
		if w > 0 {
			self.w = w;
		}
	}
}
```

```anti refused
//! error: `Square` must call the `construct` of `Shape`
class Shape
{
	pub side: int = 0,

	fn construct(self, side: int) { self.side = side; }
}

class Square inherits Shape
{
	fn construct(self) { }
}
```

```anti refused
//! error: `self.super.construct` is called at the top of the body of `construct`
class Base
{
	pub id: int = 0,

	fn construct(self, id: int) { self.id = id; }
}

class Derived inherits Base
{
	pub extra: int = 0,

	fn construct(self, id: int)
	{
		self.extra = id;
		self.super.construct(id);
	}
}
```

```anti refused
//! error: `Size.construct` may fail and its error is not handled
class Size
{
	pub w: int = 0,

	fn construct(self, w: int) may fail
	{
		if w < 0 {
			fail "negative";
		}
		self.w = w;
	}
}

fn make() -> int
{
	let s = Size(1);
	return s.w;
}
```

```anti refused
//! error: `Size` has no `construct`, write `Size { ... }`
class Size { pub w: int = 0, }

fn make() -> int
{
	let s = Size(1);
	return s.w;
}
```

```anti refused
//! error: `Size` has a `construct`, write `Size(...)`
class Size
{
	pub w: int = 0,

	fn construct(self, w: int) { self.w = w; }
}

fn make() -> int
{
	let s = Size { w: 1 };
	return s.w;
}
```

```anti refused
//! error: `destruct` is never called directly, use `delete`
class Handle
{
	pub fd: int = 0,

	fn destruct(self) { }
}

fn close(h: *Handle)
{
	h.destruct();
}
```

```anti refused
//! error: `destruct` cannot fail
class Size
{
	pub w: int = 0,

	fn destruct(self) may fail { }
}
```

### How antic builds it

`alloc Meter(start)` is the allocation and the stores of the last section, with a direct call of `construct` at the end.

```ir excerpt=build target=linux-x86_64 mode=release
fn build.meter(%0: i64) -> ptr {
b0:
    %1 = call ptr @malloc(size_of build.Meter)
...
    %3 = addr @build.Meter.table:written
    store ptr %3, %1 !table
    %4 = ptradd %1, offset_of build.Meter.total
    store i64 0, %4
    call void @build.Meter.construct(%1, %0)
    ret ptr %1
}
fn build.end(%0: ptr nonnull deref(size_of build.Meter)) {
b0:
    %1 = addr @build.Meter.descriptor:written
    call void @anti_rt_delete(%0, %1)
```

`construct` is an ordinary function with `self` as its first parameter. It is called directly: the class of a new object is known where it is made. The default 0 of `total` is stored before the call, although this `construct` overwrites it.

`delete(m)` is one call, `anti_rt_delete` with the object and the descriptor of its static class. The runtime reads the table of the object, which may belong to a derived class, and calls entry 3. That entry holds a function the compiler writes for every class, here `Named.destroy` of the same program.

```ir excerpt=build target=linux-x86_64 mode=release
fn build.Named.destroy(%0: ptr) {
b0:
    call void @build.Named.destruct(%0)
    %1 = ptradd %0, offset_of build.Named.buffer
    %2 = load ptr %1
    %3 = addr @build.Part.descriptor:written
    call void @anti_rt_delete(%2, %3)
    store ptr 0, %1
    %4 = ptradd %0, offset_of build.Named.part
...
    call void @build.Part.destroy(%4)
    %8 = call ptr @llvm.launder.invariant.group.p0(%0)
    %9 = addr @build.Base.table:written
    store ptr %9, %8 !table
    call void @build.Base.destruct(%8)
```

- The two `destruct` calls are the chain, both direct. The one of the class comes first, and the one of the base after the fields of the class are gone.
- The `own` field `buffer` goes through `anti_rt_delete`, which tears the `Part` down and frees its memory.
- The inline field `part` is torn down in place by the `destroy` function of its class.
- Before the `destruct` of the base the object gets the table of `Base`, so a call there reaches the functions of `Base`. A base without a `destruct` gets no such store.

The same function serves a local. At the end of the block of `scoped`, the compiler calls the teardown of `n` with no free at the end.

Where it lives: `lower_run_construct` of `src/antic/lower_class.c` calls the chain of `construct`. `teardown_level`, `level_tables` and `lower_destroy_owned` of `src/antic/lower_owning.c` write the teardown of each class and of locals. `anti_rt_delete` and `anti_rt_destroy` of `src/rt/object.c`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A `construct` | one direct call per class of the chain that declares one | the same, or inlined |
| `alloc T(args)` | one `malloc`, the stores, the calls of `construct` | the same |
| A failed `alloc T(args)` | one `free` and the path of the error | the same |
| `delete(p)` | one `anti_rt_delete`, one indirect call of the class teardown, one direct call per `destruct` of the chain, one `free` | the same |
| Each `own` pointer field | one `anti_rt_delete` | the same |
| Each inline class field | one direct call of its teardown | the same |
| Each base with a `destruct` | one store of a table | the same |
| The end of a block with a class local that owns something | the teardown without the `free` | the same |
| Heap allocations of a class value | 0 | 0 |
| Checks inserted | a test of the table pointer before each teardown, in `anti_rt_delete` or in place. Zero ends the program with the name of the class | the same |

A class whose chain declares no `destruct` and owns nothing has no teardown at the end of a block. Its local costs nothing there.

The choice among the forms that make and end an object:

- A literal with defaults runs no function of the class. It costs the stores of the fields.
- A `construct` without parameters runs for every `Circle()` and for every literal of a class below without one, as one direct call. It suits an invariant that every object needs.
- `Circle(args)` with a `construct` that takes them is the one constructor of the class. A second way to make an object is a static function with a name, which returns the pointer of an `alloc`.
- `destruct` runs for every value of the class, at `delete` or at the end of a block. A cleanup that belongs to one place in one function, and not to every value, is a `defer` of [chapter 4]({{% relref "04-flow" %}}).

### Pitfalls

For a Java programmer:

- `destruct` runs at a known point: at `delete`, or at the end of the block of a value. No finalizer runs later.
- A `construct` with arguments is called as `Circle(2.0)`, without `new`. `alloc Circle(2.0)` is the heap form.
- A base `construct` with parameters is called by the derived one as its first statement, and the compiler refuses a class that leaves the call out.

For a C programmer:

- `delete(p)` frees what the object owns through its `own` fields. A second `delete` of such a field is a double free.
- `alloc T { }` never gives null, so no test follows it.

For a C++ programmer:

- A failed `construct` runs the destructor of each base whose `construct` completed and tears down the fields already set, as in C++. The destructor of the failing class itself does not run. A `defer` with a flag releases what the failing path holds in a local.
- The teardown runs `destruct` of the class, then its fields, then its base, as C++ does. All `own` fields go before the inline ones, each group in reverse order of declaration. C++ takes all members in one reverse order.
- No copy constructor and no move constructor exist. A class value is never copied. A thing that is copied is a struct.

## Fields and methods

### In short

A function in the body of a class takes `self`, the object it works on, and reaches the fields as `self.name`. A class can build on another one with `inherits`. It then has the fields and functions of its base, and it replaces a function by writing `concrete fn`. `concrete` is what Java writes as `@Override`, and here it is required. It needs no `pub`, since the function stays as visible as the one it replaces.

```anti
//! name: payroll
import anti.io;

class Employee
{
	pub name: str,
	pub salary: int,

	pub fn pay(self) -> int
	{
		return self.salary / 12;
	}
}

class Manager inherits Employee
{
	pub bonus: int = 0,

	concrete fn pay(self) -> int
	{
		return self.super.pay() + self.bonus;
	}
}

fn print_pay(who: *Employee)
{
	io.println(f"{who.name} gets {who.pay()}");
}

fn main() -> int
{
	let ann = Employee { name: "ann", salary: 36000 };
	let bob = Manager { name: "bob", salary: 48000, bonus: 500 };
	print_pay(&ann);
	print_pay(&bob);
	return 0;
}
```

```text output
ann gets 3000
bob gets 4500
```

`print_pay` knows only `Employee`, and still the call reaches the `pay` of `Manager` for `bob`. `self.super.pay()` calls the function of the base.

Use a base class when the new class is a special case of the old one and shares its fields. For types that share only what they can do, use an interface.

Cost: reading a field is one read of memory. A call through a pointer such as `who` first looks up the function in the class of the object, which takes two reads of memory. A call on the variable itself, `bob.pay()`, goes straight to the function.

### What you know

A method of Java is virtual unless it is `private`, `static` or `final`, and the virtual machine removes the dispatch where it sees one target. A member function of C++ is direct unless it is declared `virtual`. In both, `this` is implicit, and a field is named without it. C passes the struct as an explicit first argument.

### The feature

A function of a class body takes `self`, a `*Class`, as its first parameter. A field is always written `self.x`: a bare `x` in a body is a local, a parameter, a constant of the class or an item of the module.

- `pub fn` has an entry in the table of the class and is visible everywhere.
- `fn` without a marker is private to the module. It has an entry in the table as well, so a class of the same module replaces it with `concrete fn`, which stays private. A class of another module may use its name for a function of its own, and the two stand apart.
- `abstract fn f(self) -> R;` has no body and an entry in the table at either level. It takes `self`, since an object reaches it through its table. A class with one is an `abstract class`. A private one is filled in its own module alone, so a class of another module that leaves it open is not inherited there.
- `concrete fn f(self)` replaces an inherited entry and keeps the level of the function it replaces. The word is required: a function that matches an inherited one without it is refused, and so is a `concrete fn` that matches nothing.
- A function without `self` is static and is called as `Circle.unit()`.
- `const NAME: T = e;` is a constant of the class. Inside the class its bare name `UNIT` reaches it: in another constant, the type and the default of a field and every function. Outside the class, and in a class that inherits it, it is `Shape.UNIT`. A local or a parameter of the same name wins, and the constant hides an item of the module of the same name. `self.UNIT` is refused.
- `self.super.f(args)` calls the body of the base, directly.
- `let f = c.scaled;` is refused: a function of a value is no function value, since it would outlive its statement. `c.scaled()` calls it, and a closure that calls it is the value.

A field takes a default, `pub r: f32 = 1.0`, a constant expression that every literal applies when it omits the field. A field that holds an object of a class starts as `Part { }` or `Part()` when it has no default of its own. Its default may be a literal, `part: Part = Part { tag: 3 }`. Where the `construct` of `Part` takes parameters, the literal of the outer class gives the field, as `Car { part: Part(3) }`. An outer class with a `construct` of its own has no literal, so it cannot hold such a `Part`. No class can where the `construct` of `Part` may fail. An `own` pointer holds the part in both cases. `own` is a marker of [chapter 11]({{% relref "11-ownership" %}}). Every object has its own fields. What one module shares stands in a module variable of [chapter 3]({{% relref "03-values" %}}).

`v.f(args)` looks in the class, then up its chain. A free function of the module is called as `f(&v)`.

The form `Ticket.price(p)` names the class and passes the object by hand. It is a direct call of the function that `Ticket` has, also when `p` points at an object of a class below that replaces it. `p.price()` reaches the function of the object's own class.

```anti
//! name: tickets
import anti.io;

class Ticket
{
	pub cents: int = 1000,

	pub fn price(self) -> int { return self.cents; }
}

class ChildTicket inherits Ticket
{
	concrete fn price(self) -> int { return self.cents / 2; }
}

fn show(ticket: *Ticket)
{
	io.println(f"to pay {ticket.price()}, full price {Ticket.price(ticket)}");
}

fn main() -> int
{
	let adult = Ticket { };
	let child = ChildTicket { };
	show(&adult);
	show(&child);
	return 0;
}
```

```text output
to pay 1000, full price 1000
to pay 500, full price 1000
```

Write `p.price()` unless you mean the function of one class and no other. An abstract function has no body, so a call such as `Shape.area(p)` is refused.

The members of a field are reached through the field, as in `car.engine.start()`. `use` is no form of a field and is refused.

A type is declared at module level. A type that one class alone uses is a private item of its module.

```anti
class Engine
{
	pub power: int = 90,

	pub fn start(self) -> int { return self.power; }
}

class Base
{
	pub fn describe(self) -> int { return 1; }
}

struct Wheel { size: int }

class Car inherits Base
{
	pub engine: Engine,
	spare: Wheel = Wheel { size: 16 },

	concrete fn describe(self) -> int
	{
		return self.super.describe() + self.spare.size;
	}
}

fn drive(c: *Car) -> int
{
	return c.engine.start() + c.engine.power + c.describe();
}
```

`Car` reaches `start` and `power` through its field `engine`. `Wheel` is private to the module. `self.super.describe()` calls the body of `Base`.

```anti
//! name: calls
import anti.io;

pub abstract class Shape
{
	pub scale: f32 = 1.0,
	const UNIT: f32 = 1.0;

	abstract fn area(self) -> f32;

	pub fn scaled(self) -> f32
	{
		return self.area() * self.scale;
	}

	fn doubled(self) -> f32
	{
		return 2.0 * self.scale;
	}
}

pub class Circle inherits Shape
{
	pub r: f32 = 1.0,

	concrete fn area(self) -> f32
	{
		return 3.0 * self.square();
	}

	fn square(self) -> f32
	{
		return self.r * self.r;
	}

	pub fn unit() -> *Circle
	{
		return alloc Circle { r: Shape.UNIT };
	}
}

pub class Box inherits Shape
{
	pub w: f32 = 1.0,
	pub h: f32 = 1.0,

	concrete fn area(self) -> f32
	{
		return self.w * self.h;
	}
}

pub abstract class Counter
{
	pub count: int = 0,

	abstract fn step(self) -> int;
}

pub class Up inherits Counter
{
	concrete fn step(self) -> int
	{
		self.count += 1;
		return self.count;
	}
}

pub fn any_area(s: *Shape) -> f32
{
	return s.area();
}

pub fn twice(s: *Shape) -> f32
{
	return s.doubled();
}

pub fn circle_area(c: *Circle) -> f32
{
	return c.area();
}

pub fn advance(c: *Counter) -> int
{
	return c.step();
}

fn main() -> int
{
	let c = Circle.unit();
	c.r = 2.0;
	c.scale = 0.5;
	let b = Box { w: 3.0, h: 4.0 };
	let u = Up { };
	let first = advance(&u);
	io.println(f"area {any_area(c)} {any_area(&b)} {circle_area(c)}, scaled {c.scaled()} {c.scaled()}, twice {twice(&b)}, step {first} {advance(&u)}");
	delete(c);
	return 0;
}
```
```text output
area 12 12 12, scaled 6 6, twice 2, step 1 2
```

The checker refuses each of the following.

```anti refused
//! error: unknown name `r`
class Circle
{
	pub r: f32 = 1.0,

	pub fn twice(self) -> f32 { return r * 2.0; }
}
```

```anti refused
//! error: `Loud.speak` replaces `Animal.speak` and needs `concrete`
class Animal
{
	pub fn speak(self) -> int { return 1; }
}

class Loud inherits Animal
{
	pub fn speak(self) -> int { return 2; }
}
```

```anti refused
//! error: `Loud.run` is `concrete` and replaces nothing
class Animal { pub legs: int = 4, }

class Loud inherits Animal
{
	concrete fn run(self) -> int { return 2; }
}
```

```anti refused
//! error: `abstract fn make` takes `self` as its first parameter
abstract class Shape
{
	abstract fn make() -> int;
}
```

```anti refused
//! error: `Wheel` stands in the body of `Car`, and a type is declared at module level
class Car
{
	struct Wheel { size: int }

	spare: int = 16,
}
```

A private function of a class of a library is reported as private to the module that declares it, in the module that calls it.

```anti refused
//! error: expected `*Engine`, found `*Car`
class Engine
{
	pub fn start(self) -> int { return 1; }
}

class Car { pub engine: Engine, }

fn engine_of(c: *Car) -> *Engine
{
	return c;
}
```

### How antic builds it

A field is an offset in the struct of the class, read as a struct field is. A call takes one of two forms.

```ir excerpt=calls target=linux-x86_64 mode=dev
fn calls.any_area(%0: ptr nonnull deref(size_of calls.Shape)) -> f32 {
b0:
    %1 = load ptr %0 !table
    %2 = eq i8 %1, 0
    branch %2, b1, b2
b1:
    %3 = addr @calls.37
    call void @anti_rt_table_check_failed(%3, 27)
    unreachable
b2:
    %4 = mul i64 4, size_of ptr
    %5 = ptradd %1, %4
    %6 = load ptr %5 !entry
    %7 = call f32 %6 via @calls.fn.0(%0) table @calls.Shape.descriptor:written 4
    ret f32 %7
}
fn calls.twice(%0: ptr nonnull deref(size_of calls.Shape)) -> f32 {
...
    %4 = mul i64 6, size_of ptr
```

`any_area` calls `s.area()` on a `*Shape`. A function with `self` stands in the table, so the call goes through it.

- `load ptr %0 !table` reads the table pointer from the object.
- The compare with 0 and the block `b1` are the dev check of the last section.
- `4 * size_of ptr` is the offset of the entry. `area` is the first function with `self` that the chain declares. The descriptor and the three functions of the root come before it.
- `load ptr %5 !entry` reads the function, and the call passes the object as `self`. The words after the arguments record the class and the slot for the whole-program pass.

`twice` calls the private function `doubled`, which stands in the table as well. The call takes the same form, at entry 6.

A release build runs the whole-program pass over the IR of every module. A call through a table becomes direct when every table that can stand behind the static class holds one function at that slot.

```asm excerpt=calls target=linux-x86_64 mode=release keep=functions
<calls.any_area>:
...
movq (%rdi), %rax
jmpq *0x20(%rax)
...
<calls.twice>:
vmovss 0x8(%rdi), %xmm0
vaddss %xmm0, %xmm0, %xmm0
...
<calls.circle_area>:
vmovss 0x10(%rdi), %xmm0
vmulss %xmm0, %xmm0, %xmm0
vmulss (%rip), %xmm0, %xmm0
retq
...
<calls.advance>:
movq 0x8(%rdi), %rax
incq %rax
movq %rax, 0x8(%rdi)
retq
```

- `any_area` keeps its dispatch, since `Circle` and `Box` both fill `area`. It loads the table and calls through the entry at `0x20`, which is 4 times 8. The call is the last thing the function does, so it is a jump.
- `twice` has the body of `doubled` in place, since no class replaces it.
- `circle_area` calls `area` on a `*Circle`. No class below `Circle` replaces it, so the call is direct, and `opt` inlines `area` and the private `square` into three instructions.
- `advance` calls `step` on a `*Counter`, an abstract class. `Up` is the only class of the program that fills `step`, so the pass binds the call to `Up.step`, and the increment stands in place.

This step of the pass runs in release mode alone, by `whole_program` of `src/antic/whole.c`. A dev build compiles one module at a time and keeps every call through a table.

Where it lives: `lower_load_table` of `src/antic/lower_expr.c` loads the table and writes the dev check. `devirtualise` of `src/antic/whole.c`. `docs/notes/whole-program.md` holds the choices of the pass.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A field read or write | one load or store at a constant offset | one instruction |
| A call of a static function | one direct call | one direct call, or inlined |
| A call of a function with `self` through a pointer | two loads, one test of the table, one indirect call | two loads and one indirect call, or a direct call when one function fills the slot |
| A call of a function with `self` on a value | one direct call, since the class of a value is known | the same, or inlined |
| Bytes per function with `self` | 8 in the table of every class of the chain below | the same |
| Heap allocations, calls into the runtime | 0 | 0 |
| Checks inserted | the zero table before a dispatch | none |

The choice among the forms of a function:

- A static function is a direct call in every build, and `opt` may inline it.
- A function with `self`, private or `pub`, is an entry of the table. Through a pointer it is two loads and an indirect call in dev mode. A release build keeps that wherever more than one class fills the entry. It is the form for behaviour that a derived class changes.
- A free function of the module with the object as its first parameter is a direct call and reaches every member, the private ones included. It suits an operation that the class does not need to own.
- A closure of [chapter 5]({{% relref "05-functions" %}}) that calls `c.scaled()` is a function value with a context of its own.

### Pitfalls

For a Java programmer:

- `self` is written, in the parameter list and before every field.
- A function is private unless it says `pub`. Java's default is visible in the package.
- Replacing a function takes `concrete`. A function with the name of an inherited one and no `concrete` is an error, where Java overrides without a word.
- A constant of the base is `Shape.UNIT` in a derived class. Java reaches an inherited `static final` field by its bare name.

For a C programmer:

- The first parameter `self` is the struct pointer a C function would take. `Ticket.price(&t)` passes it by hand, as a C call does. It calls the function of `Ticket` directly, where `p.price()` on a pointer goes through the table.

For a C++ programmer:

- Every function with `self` is virtual, also a private one, though only a `pub` one can be replaced outside its module. No word marks it. A release build finds the direct calls itself.
- A release build may bind a call through an abstract class to its one implementation. Adding a second implementation brings the dispatch back.

## Interfaces and dispatch

### In short

An interface lists functions that a type must have, and nothing else. A class or a struct says `implements` and gives each of them. A function that takes a pointer to the interface then works with every such type, also with one that is written later.

```anti
//! name: checkout
import anti.io;

interface Discount
{
	fn apply(self, cents: int) -> int;
}

struct Percent implements Discount
{
	off: int,

	pub fn apply(self, cents: int) -> int { return cents - cents * self.off / 100; }
}

class Voucher implements Discount
{
	cents: int,

	pub fn apply(self, cents: int) -> int
	{
		let off = self.cents;
		self.cents = 0;
		return cents - off;
	}
}

fn to_pay(cents: int, first: *Discount, second: *Discount) -> int
{
	return second.apply(first.apply(cents));
}

fn main() -> int
{
	let sale = Percent { off: 10 };
	let voucher = Voucher { cents: 500 };
	io.println(f"first order {to_pay(4000, &sale, &voucher)}");
	io.println(f"second order {to_pay(4000, &sale, &voucher)}");
	return 0;
}
```

```text output
first order 3100
second order 3600
```

`to_pay` names neither `Percent` nor `Voucher`. `&sale` becomes a `*Discount` by itself, because `Percent` implements it. The voucher counts once, since `apply` empties it.

Use an interface when the types are mixed at run time. When each call works with one known type, a generic with a constraint of [chapter 10]({{% relref "10-generics" %}}) calls the function directly.

Cost: an interface adds nothing to an object. A pointer to one is 16 bytes: the address of the object, and the address of a list with the functions of its type. A call reads the function from that list. With a single implementing type in the program, a release build calls it directly.

### What you know

A Java class implements any number of interfaces, and a call through an interface reference searches the class for the method, with caches in front. A C++ class inherits more than one base, each with its own vtable pointer inside the object. A pointer to a second base points into the middle of the object, and a thunk adjusts `this` on a virtual call. C has no interfaces, and a struct of function pointers with a context pointer stands in.

### The feature

An interface is a list of functions. Each takes `self` and has no body, and an interface holds nothing else: no field, no constant and no function with a body.

`implements Drawable, Named` in the header of a class or a struct names its interfaces, after `inherits` when the class has a base. The type gives each function of them as a `pub fn` of the same name and signature.

- The functions of an interface are public. None of them takes `pub`, and a private function of the type fills no entry.
- A class implements what its base implements. A class below replaces such a function with `concrete fn`, as any other.
- Two interfaces that declare one function with one signature share it. Two signatures of one name are refused.
- A pointer to an interface is two words: the object, and a table of the functions of the interface for the type of that object.
- `&c` converts to `*Drawable` where one is expected, or with `as`. A pointer to one interface does not convert to a pointer to another.
- `?*Drawable` holds `none` in the same two words. `delete(d)` runs the teardown of the object and frees it, whatever its type is.
- `==` on two pointers to one interface compares the objects.

A pointer to an interface has no element: `*d` and `d[i]` are refused. C has no interface, so an `export fn` takes none.

```anti
//! name: faces
import anti.io;

pub interface Drawable
{
	fn draw(self) -> int;
	fn above(self, other: int) -> bool;
}

pub interface Named
{
	fn rank(self) -> int;
}

pub class Circle implements Drawable, Named
{
	pub r: int = 1,
	pub layer: int = 0,

	pub fn draw(self) -> int
	{
		return self.r * 2;
	}

	pub fn above(self, other: int) -> bool
	{
		return self.layer > other;
	}

	pub fn rank(self) -> int
	{
		return self.r + 100;
	}
}

pub struct Square implements Drawable
{
	side: int,

	pub fn draw(self) -> int
	{
		return self.side * 4;
	}

	pub fn above(self, other: int) -> bool
	{
		return false;
	}
}

pub fn render(d: *Drawable) -> int
{
	return d.draw();
}

pub fn rank_of(n: *Named) -> int
{
	return n.rank();
}

pub fn either(c: *Circle, s: *Square, round: bool) -> int
{
	let d: *Drawable = s;
	if round {
		d = c;
	}
	return render(d);
}

pub fn rank_of_circle(c: *Circle) -> int
{
	return rank_of(c);
}

fn main() -> int
{
	let c = Circle { r: 5, layer: 2 };
	let s = Square { side: 3 };
	let d: *Drawable = &c;
	let e: *Drawable = &c;
	io.println(f"render {render(d)} {either(&c, &s, false)}, rank {rank_of_circle(&c)}, direct {c.draw()}, above {d.above(1)} {d.above(5)}, same {d == e}");
	io.println(f"sizes: pointer {size_of(*Drawable)}, Circle {size_of(Circle)}, Square {size_of(Square)}");
	return 0;
}
```
```text output
render 10 12, rank 105, direct 10, above true false, same true
sizes: pointer 16, Circle 24, Square 8
```

`Circle` is its table pointer and its two fields, and `Square` is its one field. An interface adds nothing to an object.

The checker refuses each of the following.

```anti refused
//! error: `Circle` implements `Drawable` and gives no `pub fn draw` of the signature `fn() -> int`
interface Drawable
{
	fn draw(self) -> int;
}

class Circle implements Drawable
{
	pub r: int = 1,
}
```

```anti refused
//! error: `Point` is no interface
class Point { pub x: int = 0, }

class Circle implements Point { }
```

```anti refused
//! error: `Circle` implements `Drawable` twice
interface Drawable
{
	fn draw(self) -> int;
}

class Circle implements Drawable, Drawable
{
	pub fn draw(self) -> int { return 1; }
}
```

```anti refused
//! error: `Step` and `Flag` declare `go` with two signatures, and `Both` implements both
interface Step
{
	fn go(self) -> int;
}

interface Flag
{
	fn go(self) -> bool;
}

class Both implements Step, Flag
{
	pub fn go(self) -> int { return 1; }
}
```

### How antic builds it

A pointer to an interface is a struct of two pointers, whatever the interface is.

```ir excerpt=faces target=linux-x86_64 mode=release
type interface pointer = struct { object: ptr, table: ptr }
...
type faces.Circle = struct { super: anti.lang.Object, r: i64, layer: i64 }
...
fn faces.render(%0: agg interface pointer) -> i64 {
b0:
    %1 = load ptr %0
    %2 = ptradd %0, size_of ptr
    %3 = load ptr %2
    %4 = mul i64 2, size_of ptr
    %5 = ptradd %3, %4
    %6 = load ptr %5 !entry
    %7 = call i64 %6 via @faces.fn.0(%1) table @faces.Drawable.interface:written 2
    ret i64 %7
...
    %1 = load ptr %0 !table
    %2 = mul i64 8, size_of ptr
    %3 = ptradd %1, %2
    %4 = load ptr %3 !entry
    store ptr %0, %5
```

- `render` loads the object and the table, and calls entry 2 of the table with the object. The function that it reaches is `Circle.draw` itself. No code stands between the two.
- `rank_of_circle` makes a pointer to an interface from a `*Circle`. The object may be of a class below `Circle`, so its own table names the table for `Named`, at entry 8 here.
- For a struct the table is a constant, since a struct has no type below it.

Each type has one table per interface it implements.

```llvm excerpt=faces target=linux-x86_64 mode=dev
@faces.Circle.table$3awritten = hidden constant
...
@faces.Circle.faces.Drawable.table$3awritten = hidden constant
...
@faces.Square.faces.Drawable.table$3awritten = hidden constant
```

Entry 0 of such a table is the teardown of the class, which `delete` calls. It is null for a struct, which has no teardown. Entry 1 is the descriptor of the type. The functions of the interface follow, in the order of its declaration. The table of the class ends with one entry per interface, which points at that table.

```asm excerpt=faces target=linux-x86_64 mode=release keep=functions
<faces.either>:
testb $0x1, %dl
je
movq (%rdi), %rax
movq 0x38(%rax), %rax
jmpq *0x10(%rax)
leaq
movq %rsi, %rdi
jmpq *0x10(%rax)
...
<faces.rank_of_circle>:
movq 0x8(%rdi), %rax
addq $0x64, %rax
retq
```

- `render` is inlined into `either`, which jumps through entry 2 at `0x10` of the table. The `Circle` gives its table for `Drawable` through its own, and the `Square` by its address.
- `Circle` is the only type that implements `Named`, so the whole-program pass binds `n.rank()` in `rank_of` to `Circle.rank`. `opt` then inlines it into one load and one add.

Where it lives: `src/antic/lower_interface.c` writes the tables, the conversion and the call. `devirtualise` of `src/antic/whole.c` binds the calls.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes per implemented interface, per object | 0 | 0 |
| Bytes per implemented interface, per type | 16 and 8 per function, and 8 in the table of a class | the same, less what nothing reaches |
| A pointer to an interface | 16 bytes, passed in two registers. On windows-x86_64 it passes as a pointer to a copy | the same |
| `&c` to a pointer to an interface | two loads for a class, an address for a struct | the same, or folded |
| A call through a pointer to an interface | one load, one indirect call | the same, in registers |
| The same call with one implementing type in the program | the same as above | a direct call, or inlined |
| Heap allocations, calls into the runtime | 0 | 0 |
| Checks inserted | the zero table, at the conversion of a class pointer | none |

A call through a pointer to an interface loads one word less than a call through a class pointer. The pointer holds the table already, and the conversion paid for it.

Three routes to one function show where the dispatch stays. `Square` and `Disc` both implement `Shape`, so the whole-program pass cannot bind a call through `Shape`.

```anti
//! name: routes
pub interface Shape
{
	fn area(self) -> int;
}

pub class Square implements Shape
{
	pub side: int = 1,

	pub fn area(self) -> int
	{
		return self.side * self.side;
	}
}

pub class Disc implements Shape
{
	pub r: int = 1,

	pub fn area(self) -> int
	{
		return 3 * self.r * self.r;
	}
}

fn area_of<S: Shape>(s: S) -> int
{
	return s.area();
}

pub fn by_copy(q: *Square) -> int
{
	return area_of(q);
}

pub fn by_face(q: *Square, d: *Disc, round: bool) -> int
{
	let s: *Shape = q;
	if round {
		s = d;
	}
	return s.area();
}

pub fn by_class(q: *Square) -> int
{
	return q.area();
}
```

```asm excerpt=routes target=linux-x86_64 mode=release keep=functions
<routes.by_copy>:
movq 0x8(%rdi), %rax
imulq %rax, %rax
retq
...
<routes.by_face>:
testb $0x1, %dl
cmovneq %rsi, %rdi
movq (%rdi), %rax
movq 0x28(%rax), %rax
jmpq *0x10(%rax)
...
<routes.by_class>:
movq 0x8(%rdi), %rax
imulq %rax, %rax
retq
```

- `by_face` is the interface call: the load of the table and the jump through entry 2. Before it stands the conversion, which loads the table of the class and its entry for `Shape`.
- `by_copy` calls the copy `area_of<*Square>`, which `opt` inlined. The copy knows its type and calls `Square.area` as `by_class` does.
- `by_class` calls `area` on a `*Square`. No class below `Square` replaces it, so the call is direct and the body stands in place.

The choice among the forms that call one of a set of implementations:

- A pointer to the interface, `*Shape`, is an indirect call per use. Code that holds objects of more than one type in one list takes this form. A release build binds the call when one type of the program fills the entry.
- A generic with an interface constraint, `area_of<S: Shape>`, makes one copy per type and calls the function of that type. It costs the code of each copy.
- A call on the class itself is direct and may be inlined. Code that knows the class takes this form.

### Pitfalls

For a Java programmer:

- An interface has no default methods, no constants and no base interface. A function that many types share is a function of the module that takes the interface.
- `==` compares two pointers to one interface, and not a pointer to an interface with one to the object.

For a C programmer:

- A `*Drawable` is two words. A cast to `*byte` is refused. `delete(d)` ends the object.

For a C++ programmer:

- No vtable pointer of the interface stands in the object, and no `this` is adjusted. The pointer carries the table instead.
- Implementing one interface twice, directly or through the chain, is refused.
- A release build of a whole program devirtualises across modules.

## Operators

### In short

`operator fn` lets your own type work with `+`, `==`, `<` and a few more. The function has a fixed name for each: `add` for `+`, `eq` for `==`, `lt` for `<`. `index` gives a type the brackets, as in `board[i]`.

```anti
//! name: films
import anti.io;

struct Duration
{
	minutes: int,

	operator fn add(self, o: Duration) -> Duration
	{
		return Duration { minutes: self.minutes + o.minutes };
	}

	operator fn lt(self, o: Duration) -> bool
	{
		return self.minutes < o.minutes;
	}
}

fn main() -> int
{
	let films = [Duration { minutes: 95 }, Duration { minutes: 128 }, Duration { minutes: 110 }];
	let total = Duration { minutes: 0 };
	let longest = films[0];
	for film in films {
		total = total + film;
		if film > longest {
			longest = film;
		}
	}
	io.println(f"{total.minutes / 60} h {total.minutes % 60} min in all, longest {longest.minutes} min");
	return 0;
}
```

```text output
5 h 33 min in all, longest 128 min
```

`film > longest` works because `lt` gives all four comparisons of order. A `Duration` and an `int` do not add up by mistake, since `add` takes a `Duration`.

A struct has `==` without any of this, which compares its fields. Give an operator to a type only where a reader expects it, as for an amount or a vector. A named function is clearer for the rest.

Cost: one direct call, the same as for a function with a name. A release build often puts the body in place of the call.

### What you know

C++ overloads nearly every operator, as a member or as a free function, and finds the function by the types of both operands. Java overloads none: `a.add(b)` and `a.equals(b)` are the forms, and `==` on two references compares identity. C has no operators on structs beside `=`.

### The feature

`operator fn` in the body of a struct or a class maps an operator to a function with a fixed name, a hook. It is `pub`.

| Operator | Hook in a struct `T` | Note |
|---|---|---|
| `a + b`, `a - b`, `a * b`, `a / b` | `add`, `sub`, `mul`, `div`, each `(self, o: T) -> T` | |
| `-a` | `neg(self) -> T` | one operand |
| `a == b` | `eq(self, o: T) -> bool` | `!=` is its negation |
| `a < b` | `lt(self, o: T) -> bool` | `>` swaps the operands, `<=` and `>=` negate |

Only the type of the left operand is looked up. `a + b` is `a.add(b)`, and the hook is also an ordinary function under that name. No other operator has a hook: `%`, the operators on bits, `!`, `=`, `&&`, `||`, `.`, a call and `as` keep the one meaning they have.

A class takes `eq` and `lt` with `o: *T`, since an object is passed by its address. It takes none of `add sub mul div neg`, since a class value is never returned.

The same word declares the language hooks `hash`, `index`, `set_index`, `iter` and `next`, which makes twelve names in all. `index` and `set_index` give a type the brackets, as the end of this part shows. "Walking a collection" and "Hashing and its seed" of [chapter 16]({{% relref "16-collections#walking-a-collection" %}}) cover the other three.

A struct without `eq` has a default `==` that compares the fields in order, and one without `hash` a default hash over the same fields. Both need every field to have the same. A class has neither: `==` on two objects without an `eq` is their identity, and an object without a `hash` has none. No type has a default `<`, so a type that a constraint asks to be ordered declares `lt`. `==` on two class pointers is always the identity of the objects and calls nothing.

Equal values hash alike. A struct that gives `eq` alone has no default hash, so the two never disagree, and it gives `hash` beside it when it needs one.

```anti
//! name: ops
import anti.io;
import anti.text;

export struct Vec2
{
	x: int,
	y: int,

	operator fn add(self, o: Vec2) -> Vec2
	{
		return Vec2 { x: self.x + o.x, y: self.y + o.y };
	}

	operator fn neg(self) -> Vec2
	{
		return Vec2 { x: -self.x, y: -self.y };
	}

	operator fn lt(self, o: Vec2) -> bool
	{
		return self.x * self.x + self.y * self.y < o.x * o.x + o.y * o.y;
	}
}

class Name
{
	pub text: str = "",
	pub uses: int = 0,

	operator fn eq(self, o: *Name) -> bool
	{
		return self.text == o.text;
	}

	operator fn hash(self) -> u64
	{
		return self.text.hash();
	}
}

class Token
{
	pub id: int = 0,
}

export struct Money
{
	cents: i64,

	operator fn add(self, o: Money) -> Money
	{
		return Money { cents: self.cents + o.cents };
	}

	operator fn lt(self, o: Money) -> bool
	{
		return self.cents < o.cents;
	}
}

fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

export fn sum(a: *Vec2, b: *Vec2) -> int
{
	let c = *a + *b;
	return c.x + c.y;
}

export fn same(a: *Vec2, b: *Vec2) -> bool
{
	return *a == *b;
}

export fn pay(a: Money, b: Money) -> Money
{
	return a + b;
}

fn main() -> int
{
	let a = Vec2 { x: 1, y: 2 };
	let b = Vec2 { x: 3, y: 4 };
	let c = a + b;
	let d = -a;
	c = c + a;
	let n = Name { text: "id", uses: 1 };
	let m = Name { text: "id", uses: 2 };
	let t = Token { id: 1 };
	let u = Token { id: 1 };
	let total = pay(Money { cents: 150 }, Money { cents: 275 });
	let top = largest(Money { cents: 5 }, Money { cents: 9 });
	io.println(f"c {c.x} {c.y}, d {d.x} {d.y}, sum {sum(&a, &b)}, same {same(&a, &b)} {a == a}, order {a < b} {a >= b} {a.lt(b)}, names {n == m} {n != m} {n.hash() == m.hash()}, pointers {&n == &m}, tokens {t == t} {t == u}, money {total.cents} {top.cents}");
	return 0;
}
```
```text output
c 5 8, d -1 -2, sum 10, same false true, order true false true, names true false true, pointers false, tokens true false, money 425 9
```

`n == m` calls the `eq` of `Name`, which compares the texts and ignores `uses`. `&n == &m` compares two addresses. `Token` gives no `eq`, so `t == u` is false for two objects with the same `id`.

The checker refuses each of the following.

```anti refused
//! error: `operator fn` takes one of `eq lt hash add sub mul div neg index set_index iter next`
struct Vec2
{
	x: int,

	operator fn plus(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x }; }
}
```

```anti refused
//! error: `<` is not defined on `Vec2`. A struct or a class has no default order and declares `operator fn lt`
struct Vec2 { x: int }

fn before(a: Vec2, b: Vec2) -> bool
{
	return a < b;
}
```

```anti refused
//! error: expected `Vec2`, found an integer literal
struct Vec2
{
	x: int,

	operator fn add(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x }; }
}

fn shifted(a: Vec2) -> Vec2
{
	return 1 + a;
}
```

```anti refused
//! error: `+=` does not apply to `Vec2`
struct Vec2
{
	x: int,

	operator fn add(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x }; }
}

fn grow(a: *Vec2, by: Vec2)
{
	*a += by;
}
```

```anti refused
//! error: a class takes no `operator fn add`, since a class value is never returned
class Purse
{
	pub cents: int = 0,

	operator fn add(self, o: Purse) -> Purse { return Purse { cents: self.cents + o.cents }; }
}
```

```anti refused
//! error: `operator fn eq` is written `operator fn eq(self, o: Vec2) -> bool`
struct Vec2
{
	x: int,

	operator fn eq(self, o: Vec2) -> int { return 1; }
}
```

```anti refused
//! error: an `operator fn` stands in the body of a struct or a class
struct Money { cents: i64 }

operator fn eq(a: Money, b: Money) -> bool { return a.cents == b.cents; }
```

`e[i]` on a type with `operator fn index` is the call `e.index(i)`. The brackets take one index, and a grid takes a tuple, `e[(x, y)]`. `e[i] = v` on a type with `operator fn set_index` is the call `e.set_index(i, v)`. The checker holds the two hooks to these rules.

- `operator fn index(self, i: I) -> V` takes one index of any type and gives a value. It cannot fail, since the brackets have no place for a handler.
- `operator fn set_index(self, i: I, v: V)` takes the index of `index` and then the element that `index` gives, and returns nothing. So `e[i] = e[i]` holds for every type that has both.
- A type with `index` alone is read-only through the brackets.
- A compound assignment, `e[i] += v`, is refused, since it would compute `e` and `i` once for the read and once for the write. `e[i] = e[i] + v` is the form that says what runs.
- The brackets reach the hook of a class through a pointer to it as well, as `b[(2, 2)]` on a `*Board` below.

```anti
//! name: cells
import anti.io;

pub class Board
{
	cells: [9]int = [0; 9],

	operator fn index(self, at: (int, int)) -> int
	{
		return self.cells[at.1 * 3 + at.0];
	}

	operator fn set_index(self, at: (int, int), v: int)
	{
		self.cells[at.1 * 3 + at.0] = v;
	}
}

struct Pair
{
	a: int,
	b: int,

	operator fn index(self, i: int) -> int
	{
		if i == 0 {
			return self.a;
		}
		return self.b;
	}
}

pub fn corner(b: *Board) -> int
{
	return b[(2, 2)];
}

pub fn put(b: *Board, v: int)
{
	b[(0, 2)] = v;
}

fn main() -> int
{
	let b = Board { };
	b[(1, 1)] = 5;
	b[(2, 2)] = b[(1, 1)] + 1;
	put(&b, 9);
	let p = Pair { a: 7, b: 8 };
	io.println(f"centre {b[(1, 1)]}, corner {corner(&b)}, low left {b[(0, 2)]}, pair {p[0]} {p[1]}");
	return 0;
}
```

```text output
centre 5, corner 6, low left 9, pair 7 8
```

The checker refuses each of the following.

```anti refused
//! error: `+=` takes no `operator fn set_index`, and `e[i] = e[i] + v` writes it
class Board
{
	cells: [9]int = [0; 9],

	operator fn index(self, at: (int, int)) -> int { return self.cells[at.1 * 3 + at.0]; }

	operator fn set_index(self, at: (int, int), v: int) { self.cells[at.1 * 3 + at.0] = v; }
}

fn bump(b: *Board)
{
	b[(0, 0)] += 1;
}
```

```anti refused
//! error: `Pair` has no `operator fn set_index`, which `e[i] = v` calls
struct Pair
{
	a: int,
	b: int,

	operator fn index(self, i: int) -> int { return self.a; }
}

fn clear()
{
	let p = Pair { a: 1, b: 2 };
	p[0] = 0;
}
```

```anti refused
//! error: `operator fn index` is written `operator fn index(self, i: I) -> V`
class Board
{
	n: int = 0,

	operator fn index(self) -> int { return self.n; }
}
```

```anti refused
//! error: `operator fn set_index` is written `operator fn set_index(self, i: int, v: int)`, as `index` reads
class Board
{
	n: int = 0,

	operator fn index(self, i: int) -> int { return self.n; }

	operator fn set_index(self, i: int, v: str) { }
}
```

### How antic builds it

An operator on a type with the hook runs as a call of its function, the same call that `a.add(b)` makes. Nothing is looked up at run time: the type of the left operand chose the function at compile time, and the call is direct.

```ir excerpt=ops target=linux-x86_64 mode=release
export fn ops.sum(%0: ptr nonnull deref(size_of ops.Vec2), %1: ptr nonnull deref(size_of ops.Vec2)) -> i64 {
b0:
    %2 = slot ops.Vec2
    lifestart %2
    %3 = call agg @ops.Vec2.add(%0, %1)
    memcopy %2, %3, ops.Vec2
...
export fn ops.same(%0: ptr nonnull deref(size_of ops.Vec2), %1: ptr nonnull deref(size_of ops.Vec2)) -> i8 zeroext range 0, 2 {
b0:
    %2 = copy i8 1
    %3 = load i64 %0
    %4 = load i64 %1
    %5 = eq i8 %3, %4
    branch %5, b3, b2
...
export fn ops.pay(%0: agg ops.Money, %1: agg ops.Money) -> agg ops.Money {
b0:
    %2 = call agg @ops.Money.add(%0, %1)
```

- `*a + *b` in `sum` is a direct call of `Vec2.add` with the two addresses. `memcopy` puts the result into the local `c`.
- `*a == *b` in `same` calls nothing. `Vec2` gives no `eq`, so the default stands in place: it compares `x`, leaves when the two differ, and then compares `y`.
- `a + b` on two `Money` in `pay` is a call of `Money.add`.

`==` on two objects of a class without `eq`, as `t == u` in `main`, is one compare of the two addresses. The default `hash` mixes the fields of a struct in the order in which `==` compares them.

```asm excerpt=ops target=linux-x86_64 mode=release
<sum>:
movq 0x8(%rsi), %rax
addq (%rsi), %rax
addq (%rdi), %rax
addq 0x8(%rdi), %rax
retq
...
<pay>:
leaq (%rdi,%rsi), %rax
retq
```

`pay` is one instruction: the call of `add` on the struct is inlined and the two values travel in registers. `sum` has `Vec2.add` inlined too. It reads the four fields and adds them, and no `Vec2` is left.

The brackets of a type with the hooks are calls in the same way. An `operator fn` of a class body has `self`, so `b[(2, 2)]` on a `*Board` is a call through the table of the class. It is entry 4, the first function of `Board`.

```ir excerpt=cells target=linux-x86_64 mode=release
fn cells.corner(%0: ptr nonnull deref(size_of cells.Board)) -> i64 {
b0:
    %1 = slot (int, int)
    store i64 2, %1
    %2 = ptradd %1, offset_of (int, int)._1
    store i64 2, %2
    %3 = load ptr %0 !table
    %4 = mul i64 4, size_of ptr
    %5 = ptradd %3, %4
    %6 = load ptr %5 !entry
    %7 = call i64 %6 via @cells.fn.0(%0, %1) table @cells.Board.descriptor:written 4
```

The call passes the object and the tuple. `b[(0, 2)] = v` in `put` is the call of entry 5, `set_index`, with the tuple and the value after it. `Board` is the one class of the program that fills both entries, so a release build binds the two calls and inlines them.

```llvm excerpt=cells target=linux-x86_64 mode=release keep=functions
define hidden noundef i64 @cells.corner(
b0:
  %v19.i = getelementptr inbounds nuw i8, ptr %p0, i64 72
  %v21.i = load i64, ptr %v19.i, align 8
  ret i64 %v21.i
...
define hidden void @cells.put(
b0:
  %v19.i = getelementptr inbounds nuw i8, ptr %p0, i64 56
  store i64 %p1, ptr %v19.i, align 8
```

- `corner` is one load. Cell `(2, 2)` is element 8 of the array, at 8 bytes after the table pointer and 64 into the cells, offset 72.
- `put` is one store at offset 56, element 6, cell `(0, 2)`.
- A dev build keeps the dispatch with its test of the table and the bounds check of `self.cells[at.1 * 3 + at.0]` inside the hook.

`p[0]` on a `Pair` is a direct call of `Pair.index`, as `a + b` on a `Money` is one of `Money.add`.

Where it lives: `src/antic/sema_operator.c` finds the function of an operator. `lower_equals` of `src/antic/lower_eq.c` and `lower_hash` of `src/antic/lower_hash.c` write the defaults, and `sema_has_default` of `src/antic/sema_hash.c` decides which types have one.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| An operator on a struct | one direct call | inlined where `opt` chooses, one instruction in `pay` |
| `eq` or `lt` on an object | one direct call | inlined where `opt` chooses |
| Default `==` of a struct | one compare per number, a loop over an array, one call of the runtime for a `str` | the same |
| `==` on two class pointers, and on two objects without `eq` | a compare of two addresses | the same |
| `e[i]` and `e[i] = v` through the hooks | one call of `index` or `set_index`, through the table for a hook of a class behind a pointer | the same, or one load or store where the call is bound and inlined, as in `corner` |
| Heap allocations | 0 | 0 |
| Checks inserted | those of the arithmetic inside the function | none |

The choice among the forms of an operator:

- A type that is added is a struct, since a class takes no `add`. A struct result has no table pointer, and `pay` is one instruction.
- A named function, `a.plus(b)`, costs the same call as the operator. It suits an operation that no operator symbol names, or a second form beside the operator.
- Brackets on a type of the program cost the call of its hook, the same call that a function of another name costs. They suit a type whose reader expects them, as a grid of cells, and a function with a name suits every other access.
- The default `==` and hash cost nothing to write and compare every field. A type whose equality leaves a field out, as `Name` leaves `uses`, declares both `eq` and `hash`.

### Pitfalls

For a Java programmer:

- `==` on two objects is their identity, as in Java, until the class gives `eq`. `==` on two pointers is always the identity.
- `Object` has no `equals` and no `hashCode`. A class that needs them gives the hooks `eq` and `hash`, and a class without `hash` is no key of a map.

For a C programmer:

- `a + b` on a struct compiles only when the module of the struct declares `operator fn add` for it.

For a C++ programmer:

- The right operand does not choose the function. `1 + v` is refused where `v + 1` may compile.
- A compound assignment does not follow from the binary operator. `a = a + b` is the form.
- `<=`, `>`, `>=` and `!=` are derived from `lt` and `eq`, and no `operator fn` declares them.

## Descriptors

### In short

This section is about asking an object for its class. A pointer to a base class may point at an object of any class below it. Each class has a descriptor, a small record with its name and its base classes, and every object leads to the one of its class. `v as? *Truck` gives the object as a `*Truck` when it is one, and `none` when it is not. `type_name()` gives the name of the class for a message.

```anti
//! name: toll
import anti.io;

class Vehicle
{
	pub plate: str,
}

class Truck inherits Vehicle
{
	pub tonnes: int,
}

fn toll(v: *Vehicle) -> int
{
	if let truck = v as? *Truck {
		return 500 + truck.tonnes * 100;
	}
	return 250;
}

fn main() -> int
{
	let car = Vehicle { plate: "AB-12" };
	let truck = Truck { plate: "XY-99", tonnes: 12 };
	let passing: [2]*Vehicle = [&car, &truck];
	for v in passing {
		io.println(f"{v.plate} pays {toll(v)} as {v.type_name()}");
	}
	return 0;
}
```

```text output
AB-12 pays 250 as toll.Vehicle
XY-99 pays 1700 as toll.Truck
```

Inside the `if let`, `truck` is a `*Truck`, so its field `tonnes` is in reach.

Ask for the class when one case is special. When every class has an answer of its own, give the base a function that each class replaces, and no caller has to ask.

Cost: an object carries nothing extra for this. The descriptor stands once in the program for each class. It takes 80 bytes, the name, and 8 bytes for the class itself and for each class above it. `as?` takes a few reads of memory and two comparisons, however many classes stand above.

### What you know

Java keeps the name, the fields and the methods of every class at run time. C++ keeps `type_info` and what `dynamic_cast` needs, and no list of members. C keeps nothing.

### The feature

Every class has a descriptor, a read-only record with its name, its size and its chain of bases. Two things of the language read it. `as?` asks whether an object is of a class, and `type_name` of `Object` gives the name with the module path. The default `to_text` writes that name.

```anti
//! name: kinds
import anti.collection.{List};
import anti.io;

class Shape { pub x: int = 0, }

class Circle inherits Shape { pub r: int = 1, }

class Ring inherits Circle { pub inner: int = 0, }

fn describe(s: *Shape)
{
	io.print(s.type_name());
	if let c = s as? *Circle {
		io.print(f" with radius {c.r}");
	}
	io.println("");
}

fn main() -> int
{
	let shapes = List<*Shape> { };
	shapes.push(alloc Shape { });
	shapes.push(alloc Circle { r: 2 });
	shapes.push(alloc Ring { r: 5, inner: 4 });
	for s in shapes {
		describe(s);
	}
	collection.delete_all(&shapes);
	return 0;
}
```

```text output
kinds.Shape
kinds.Circle with radius 2
kinds.Ring with radius 5
```

An object of a class may stand in a text, as in `f"{room}"`. That calls `to_text`, and the one of `Object` writes the name of the class. A class with something better to say replaces it with a `concrete fn to_text(self, out: *Sink)`. A `Sink` is the place the text goes to, such as the screen or a file. An `f"..."` stands as an argument alone, so the small function `put` takes one and writes it to the sink.

```anti
//! name: rooms
import anti.io;

class Room
{
	pub number: int = 0,
}

class Suite inherits Room
{
	pub beds: int = 2,

	concrete fn to_text(self, out: *Sink)
	{
		put(out, f"suite {self.number} with {self.beds} beds");
	}
}

fn put(out: *Sink, words: Format)
{
	words.write(out);
}

fn main() -> int
{
	let small = Room { number: 4 };
	let large = Suite { number: 9 };
	let rooms: [2]*Room = [&small, &large];
	for room in rooms {
		io.println(f"free: {room}");
	}
	return 0;
}
```

```text output
free: rooms.Room
free: suite 9 with 2 beds
```

The loop holds each room as a `*Room`, and `to_text` still reaches the class of the object, as any call through a pointer does.

The name of a class serves a log or a message. A program that acts on the class of an object asks with `as?`, or gives the base a function that each class fills.

The descriptor of a class does not list its fields. `anti.json` saves and loads an object by its fields, through a record of its own that only a program with JSON carries. [Chapter 24]({{% relref "24-json" %}}) describes both.

### How antic builds it

The descriptor is a constant of the module that declares the class.

```ir excerpt=kinds target=linux-x86_64 mode=release
type anti.rt.Descriptor = struct { name: ptr, name_length: i64, parent: ptr, size: i64, depth: i64, ancestors: ptr, field_count: i64, fields: ptr, type_arg_count: i64, type_args: ptr }
```

- It has 10 words, 80 bytes. Entry 0 of the table of the class points at it.
- `name` and `name_length` are the text that `type_name` gives.
- `depth` and `ancestors` serve `as?`. The array of ancestors starts at `Object` and ends with the class itself.
- `field_count` is 0 for a class. A struct has a descriptor too, whose fields `to_text` of a collection reads. [Chapter 8]({{% relref "08-structs-enums" %}}) counts it.

Where it lives: `src/antic/lower_desc.c` writes the descriptors, and `struct anti_descriptor` of `src/rt/object.h` declares one for the C code of the runtime. `src/rt/object.c` reads the name.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Read-only bytes per class | a descriptor of 80, the name, and 8 per class of the chain | the same for a class that is reached |
| Bytes per object | 0 | 0 |
| `type_name()` | one call through the table | the same, or direct |

The choice among the forms that act on a class the code does not name:

- A function of the base or of an interface is two loads and an indirect call. A new class brings its own function, and no caller changes. Code that knows what it calls takes this form.
- `as?` names each class at the place that asks. It suits one case that a single class has.
- A generic copy of [chapter 10]({{% relref "10-generics" %}}) knows the type at compile time and reads its fields as any code does, at a constant offset.

### Pitfalls

For a Java programmer:

- A program cannot list the fields or the functions of a class. Code names the field that it reads.

For a C programmer:

- The descriptor is ordinary read-only data of the program. The header of a library declares neither a class nor its descriptor.

For a C++ programmer:

- `as?` does not search. It compares one entry of the ancestor array, at a cost that does not grow with the hierarchy.
