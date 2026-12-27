---
title: "Collections"
description: "List, Map and Set: how to use them, how they are stored in memory, how they grow and what each operation costs."
summary: "The three collections of `anti.collection`: `List`, `Map` and `Set`. How they are stored and how they grow, how a loop goes through them, how hashing works, and how values are compared and sorted. A table at the end shows the cost of each operation."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 160
tags: [compilers, programming-languages]
keywords: [collections, List, Map, Set, iteration, hashing]
---

A program often does not know at the start how many values it must store. It reads lines, collects scores or counts words, and only finds out the number while it runs. A collection is an object that stores such values and grows when you add more. The module `anti.collection` has three collections:

- A `List` stores values in a row.
- A `Map` finds a value by its key, for example a price by the name of a product.
- A `Set` stores each value once, so you can check whether you have seen a value before.

Each section starts with a part "In short". It says what the feature is for, and shows a small program and its cost. If you are learning the language, read those six parts first. The parts after them contain all the rules, explain how the collection is built and give its exact cost. The last section has a table with the cost of each operation.

| You want to | Section |
|---|---|
| store values in a row, add values, sort them | [List](#list) |
| find a value by a name or a number | [Map](#map) |
| store each value only once | [Set](#set) |
| go through all elements, or use `for` with your own type | [Going through a collection](#going-through-a-collection) |
| use your own type as a key | [Hashing and its seed](#hashing-and-its-seed) |
| compare two values, or put values in order | [Order and equality](#order-and-equality) |
| compare the costs | [The cost of each operation](#the-cost-of-each-operation) |

Four rules apply to the whole chapter:

- A collection is an object of a class, so it is never copied. You pass it to a function as a pointer, such as `l: *List<int>`.
- A collection stores the values themselves, and reading an element gives you a copy. A loop goes through a list from the first element to the last. It goes through a map or a set in the order in which the elements were added.
- A collection reserves blocks of heap memory and frees them when it is destroyed. The heap is the memory that a program reserves while it runs. A new collection has no block until you add the first element. The function `clear` removes the elements but keeps the blocks.
- If the elements are pointers, the collection does not delete the objects they point to. It only does that if the collection is an `own` field. [Chapter 11]({{% relref "11-ownership" %}}) explains `own`.

You name the classes that you use in the import: `import anti.collection.{List, Map};`. After this import you can also use the name `collection`, so you can write `collection.sort` without a second import. The functions for sorting work on slices, so you can use them without a collection too.

## List

### In short

A `List<T>` is a row of values. It grows when you add a value with `push`. The type between the brackets is the type of the values. You use a list in this way:

- `l[i]` reads the element at position `i`. The first position is 0.
- `l.get(i)` also reads an element, but returns a `?T`. The result is `none` if the list has no element at that position.
- `l.len()` returns the number of elements. For a list, a map and a set, `len()` is a function. For an array, a slice and a `str`, `len` is a field, so you write it without parentheses.

```anti
//! name: middle
import anti.collection.{List};
import anti.io;

fn median(times: *List<int>) -> ?int
{
	if times.len() == 0 {
		return none;
	}
	collection.sort(times.items());
	return times[times.len() / 2];
}

fn main() -> int
{
	let times = List<int> { };
	for t in [62, 48, 55, 71, 50] {
		times.push(t);
	}
	let slowest = times.remove(3);
	io.println(f"without {slowest}: {times}");
	if let m = median(&times) {
		io.println(f"sorted {times}, median {m}");
	}
	return 0;
}
```

```text output
without 71: [62, 48, 55, 50]
sorted [48, 50, 55, 62], median 55
```

The program removes the slowest time at position 3 with `remove`, which returns the element. Then `median` receives the address of the list, so its sort also changes the list in `main`. `times.items()` gives the elements of the list as a slice, and `sort` puts them in order at the place where they are.

If you use an index past the end of the list, a dev build stops the program. The message shows the index and the length. It names a line of the library and not a line of your program. To see your own line, write `times.items()[i]` instead of `times[i]` and run the program again.

The list is a variable of `main`, so it is destroyed at the end of `main`, and the memory of its numbers is freed. A list of pointers to objects, such as `List<*Enemy>`, frees only its own row of pointers. The objects still exist after that, unless the list is an `own` field.

Use a list if the order of the values matters, or if you add and read values by position. If you have a few values and their number never changes, use an array. If you search by name, use a `Map`.

Cost: a list takes 104 bytes, plus one block of heap memory for the elements. When the block is full, the list replaces it with one that is twice as large. If you add a thousand elements, the list uses eight blocks one after the other. `push` and `l[i]` do not move the other elements, but `remove(0)` moves all of them.

### Compared with Java, C and C++

In Java, an `ArrayList` contains references to objects on the heap. In C++, a `std::vector` contains the elements themselves in one block, which grows by a factor. In C, you store a pointer, a length and a capacity yourself, and you call `realloc`.

### All the rules

`List<T>` of `anti.collection` is a sequence of elements. All elements are stored next to each other in one block.

`let l = List<int> { };` makes an empty list and reserves no memory. You make a `Map` and a `Set` in the same way.

A collection is an object of a class. You declare it with `let` or as a field of a class, and it stays at that place. Its memory is freed at the end of its block, or together with the object that contains it. You pass a collection to a function as a pointer, `l: *List<int>`. If a list must exist after its block ends, make it with `alloc List<int> { }`.

| Operation | What it does |
|---|---|
| `l.push(x)` | adds `x` at the end |
| `l.pop()` | removes the last element and returns it as a `?T` |
| `l.insert(i, x)` | puts `x` before the element at `i`. `i` may also be `len()` |
| `l.remove(i)` | removes the element at `i` and returns it |
| `l[i]` | returns a copy of the element at `i` |
| `l[i] = x`, `l.set(i, x)` | replaces the element at `i` |
| `l.get(i)` | returns a `?T`, which is `none` if there is no element at `i` |
| `l.len()` | returns the number of elements |
| `l.items()` | returns the elements as a `[]T` without copying them. The slice is valid until the list changes |
| `l.refs()` | goes through the addresses of the elements, for use in a `for` |
| `l.clear()` | removes all elements and keeps the memory for new ones |
| `f"{l}"`, `l.to_text(out)` | writes the elements as text, such as `[1, 2, 3]`. A `str` and a `char` are in quotes, an enum is its name, an object is written by its own `to_text`, and a pointer to an interface is `?`. The text below the table describes the other types |
| `json.write(out, &l)` | writes the elements as a JSON array, see [chapter 24]({{% relref "24-json" %}}) |
| `for x in l` | goes through the elements |

When you print a list, a struct in it looks like `{"x": 1}`, even if the struct has its own `to_text`. A tuple and a slice look like `[2, "a"]`, and a `?T` without a value is `none`. An object without a `to_text` is printed as the name of its class, such as `app.Enemy`. A map and a set print their elements in the same way.

`collection.sort(s)` and `collection.sort_by(s, less)` sort a slice without making a new one. To sort a list, pass `l.items()`.

```anti
//! name: lists
import anti.io;
import anti.collection.{List};

struct Point
{
	x: int,
	y: int,
}

fn show(label: str, l: *List<int>)
{
	io.println(f"{label}: {l}, {l.len()} elements");
}

fn main() -> int
{
	let l = List<int> { };
	for i in 0..5 {
		l.push(i * i);
	}
	show("pushed", &l);
	l.insert(1, 100);
	let gone = l.remove(3);
	l[0] = 7;
	show("changed", &l);
	let last = l.pop() ?? -1;
	let far = l.get(99) ?? -1;
	io.println(f"removed {gone}, popped {last}, get(99) {far}, l[1] {l[1]}");

	collection.sort(l.items());
	show("sorted", &l);
	let even = List<int> { };
	for x in l {
		if x % 2 == 0 {
			even.push(x);
		}
	}
	show("even", &even);

	let points = List<Point> { };
	points.push(Point { x: 1, y: 2 });
	points.push(Point { x: 3, y: 4 });
	for p in points.refs() {
		p.x *= 10;
	}
	io.println(f"x of the points: {points[0].x} {points[1].x}, size of a list: {size_of(List<int>)}");
	return 0;
}
```

```text output
pushed: [0, 1, 4, 9, 16], 5 elements
changed: [7, 100, 1, 9, 16], 5 elements
removed 4, popped 16, get(99) -1, l[1] 100
sorted: [1, 7, 9, 100], 4 elements
even: [100], 1 elements
x of the points: 10 30, size of a list: 104
```

The last lines of `main` show the difference between a copy and an address. `l[i]` and `get` return a copy of the element. If you change that copy, the list does not change. To change an element in the list, use `refs()`, `items()` or `l[i] = x`. In the program, the loop over `points.refs()` multiplies the `x` of each point in the list.

The compiler does not accept the programs below. The first one tries to copy a list.

```anti refused
//! error: a class value cannot be copied, pass `&x`
import anti.collection.{List};

fn twice()
{
	let a = List<int> { };
	let b = a;
}
```

A collection owns its block of memory. If `=` made a copy, two collections would own the same block.

```anti refused
//! error: unary `&` needs a place
import anti.collection.{List};

fn inside(l: *List<int>) -> *int
{
	return &l[0];
}
```

`l[0]` calls a function that returns a copy, and a copy has no address. You can write `&l.items()[0]`, which is the address of the element inside the block. Be careful with it: the list frees that block the next time it grows.

A struct has no order until you define one, so `sort` does not accept a list of these structs:

```anti refused
//! error: `P` has no `lt`, which `sort` needs for `T`. A struct or a class has no default order and declares `operator fn lt`
import anti.collection.{List};

struct P
{
	x: int,
}

fn order(l: *List<P>)
{
	collection.sort(l.items());
}
```

A list copies its elements, and an object of a class cannot be copied. The compiler therefore refuses this list:

```anti refused
//! error: `List<T>` copies `T` in `push`, so `Key` is no type argument of it, write `List<*Key>`
import anti.collection.{List};

class Key
{
	pub tag: int = 0,
}

fn keys() -> int
{
	let l = List<Key> { };
	return l.len();
}
```

For objects, use a list of pointers, such as `List<*Key>`. In the same way, a map with a list for each key is a `Map<str, *List<int>>`.

If you use an index outside the list, a dev build stops with a message such as `index out of bounds: index 5, length 2`. The line in this message is a line of `anti/collection.anti`. A release build does not check the index, and it does not check the index of an array either. `get` checks the index in every build and returns `none`.

In the next example, the function `third` in the project `scores` reads `scores[3]` from a list with one element. On a Mac, `anti run` prints this. The path is shortened here:

```text
trap: index out of bounds: index 3, length 1 at anti/collection.anti:266:23
module 0 9410e8470d41a6a2bec276b863f2fca7ed9883a6ad9d487fafc74f029a9ccdf3 0x0000000104120000 scores
module 1 - 0x00000001864a5000 /usr/lib/dyld
0x0000000104121d38 0+0x1d38 anti.collection.List<int>.index anti/collection.anti:266
0x00000001041209a0 0+0x9a0 com.example.scores.third com/example/scores.anti:6
0x0000000104120a84 0+0xa84 com.example.scores.main com/example/scores.anti:13
0x0000000104129a70 0+0x9a70 main
0x00000001864c54e4 1+0x204e4 start
```

The last five lines are the function calls that were active, with the most recent call first. Each line shows the address, the function, and the file and line if they are known. Look for the first line that contains the name of your own module. Here that is `third`, and its line number is where the mistake is.

On Windows this message does not show the names of the functions, only an address for each call. In that case, read the list through its slice: `scores.items()[3]`. The index is then in your own file, and the first line of the message names it: `index out of bounds: index 3, length 1 at com/example/scores.anti:6:24`.

A list of pointers, such as `List<*Key>`, does not own the objects. At the end of its block, the list frees its own memory and deletes no object. There are three ways to delete the objects:

- Make the list an `own` field of a class, `own all: List<*Key>`. When the object with this field is destroyed, it deletes every element.
- Call `delete_all(&l)`. This deletes the objects and leaves an empty list that you can use again.
- Call `delete` for each object yourself. You need this if other code also uses the objects.

```anti
//! name: pointers
import anti.io;
import anti.collection.{List};

class Key
{
	pub tag: int = 0,

	fn destruct(self)
	{
		io.println(f"destruct Key {self.tag}");
	}
}

fn main() -> int
{
	let a = alloc Key { tag: 1 };
	defer delete(a);
	let b = alloc Key { tag: 2 };
	{
		let keys = List<*Key> { };
		keys.push(a);
		keys.push(b);
		io.println(f"{keys.len()} pointers of {size_of(*Key)} bytes each");
	}
	io.println("the list is gone");
	delete(b);
	return 0;
}
```

```text output
2 pointers of 8 bytes each
the list is gone
destruct Key 2
destruct Key 1
```

The output shows that the inner block ends and the list is gone, but the two objects still exist. The program deletes them itself after that.

Most of the time you will use an `own` field. The next program has a list of page numbers for each word, and it never calls `delete`.

```anti
//! name: groups
import anti.collection.{List, Map};
import anti.io;
import anti.text;

class Index
{
	own pages: Map<str, *List<int>>,

	pub fn add(self, word: str, page: int)
	{
		if let list = self.pages.get(word) {
			list.push(page);
			return;
		}
		let list = alloc List<int> { };
		list.push(page);
		self.pages.set(text.copy(word), list);
	}
}

fn main() -> int
{
	let index = Index { };
	index.add("cat", 1);
	index.add("dog", 2);
	index.add("cat", 4);
	for (word, list) in index.pages {
		io.println(f"{word}: {list}");
	}
	return 0;
}
```

```text output
cat: [1, 4]
dog: [2]
```

A map in an `own` field also deletes its keys. The keys must therefore be texts in heap memory. `text.copy` makes such a text from any other text.

If a function of a collection stores its argument, the parameter is marked with `keep`, as in `push(self, keep v: T)`. The compiler then does not let you pass the address of a local variable, because that variable stops existing at the end of its block. This check is called `escaping-local`, and [chapter 11]({{% relref "11-ownership" %}}) explains it.

```anti refused
//! error: `&n` refers to the local `n`, which ends at line
import anti.collection.{List};

fn fill(all: *List<*int>)
{
	let n = 5;
	all.push(&n);
}
```

You can pass a list, a map or a set to `delete_all`. It deletes elements by the same rules as an `own` field does when its object is destroyed. An element is deleted if its type is a pointer, a pointer to an interface, a slice or a `str`. Other elements are only removed. In a map this applies to every value and every key. The last element is deleted first. Each element is removed from the collection before its own teardown runs, which is the work done when it is destroyed.

```anti
import anti.collection.{List, delete_all};

class Key
{
	pub tag: int = 0,
}

fn drop_all(l: *List<*Key>)
{
	delete_all(l);
}
```

`clear()` and `remove` delete no objects, and neither does `set` when it replaces a value. If you call `clear()` on an `own` list, nothing points to the objects any more, and their memory is never freed. Use `delete_all` to empty such a list.

A map has one more case to think about. `remove` returns the value, but not the key. In an `own` map the key is a copy that you made with `text.copy`. After `remove`, nothing points to that copy, so nobody can delete it. If you remove entries from a map, store the name in the object itself and use that name as the key. The map is then a normal field without `own`, and the class deletes the values in its `destruct`.

```anti
//! name: guests
import anti.collection.{Map};
import anti.io;
import anti.text;

class Guest
{
	own name: str,
}

class Hotel
{
	guests: Map<str, *Guest>,

	pub fn arrive(self, name: str)
	{
		if self.guests.has(name) {
			return;
		}
		let guest = alloc Guest { name: text.copy(name) };
		self.guests.set(guest.name, guest);
	}

	pub fn leave(self, name: str)
	{
		if let guest = self.guests.remove(name) {
			delete(guest);
		}
	}

	fn destruct(self)
	{
		for guest in self.guests.values() {
			delete(guest);
		}
	}
}

fn main() -> int
{
	let hotel = Hotel { };
	hotel.arrive("ann");
	hotel.arrive("bob");
	hotel.leave("ann");
	io.println(f"{hotel.guests.len()} guest");
	return 0;
}
```

```text output
1 guest
```

In `leave`, the program first removes the entry from the map. Then `delete(guest)` deletes the guest together with its name.

An `own` field and `delete_all` also free each `str`, and that includes the keys of a map. Such a collection may therefore only contain texts in heap memory. For a literal, which is a text written in the source code, use `text.copy`. If a program frees the text of a literal, it stops or crashes. You can keep literals as keys if you only delete the values, with a loop. The next program shows both ways:

```anti
import anti.collection.{Map, delete_all};
import anti.text;

class Key
{
	pub tag: int = 0,
}

fn main() -> int
{
	let copied = Map<str, *Key> { };
	copied.set(text.copy("ann"), alloc Key { });
	delete_all(&copied);

	let named = Map<str, *Key> { };
	named.set("ann", alloc Key { });
	for key in named.values() {
		delete(key);
	}
	named.clear();
	return 0;
}
```

If two elements point to the same object, the object is deleted twice. The memory checks of `anti run` stop the program when this happens. They report a use after free in `anti_rt_delete`. Without these checks the program may crash, or continue with damaged heap memory.

### How the compiler implements it

A `List<int>` is an object of 104 bytes. It has these fields. The offset is the distance in bytes from the start of the object:

| Offset | Field |
|---:|---|
| 0 | the address of the table of functions that belongs to the class |
| 8 | the address of the block with the elements |
| 16 | the number of elements |
| 24 | the number of elements that fit in the block |
| 32 | the record of changes: a count of 8 bytes, and the `SourceLocation` of the last change, which is its place in the source and takes 64 bytes |

A slot is the place for one element in the block. The element at position `i` is in slot `i`.

If the block is full and you add another element, the list needs a larger block. The first block has room for 8 elements, and each new block has room for twice as many as the one before. The function `grow` reserves the new block, copies the elements with `memmove`, a C function that copies memory, and frees the old block. If you add a hundred elements to an empty list, it reserves memory five times.

The excerpt below is LLVM IR, a language close to machine code that the compiler produces. It shows `push` for `int` in a release build. Names that start with `%` are values. `%p0` is the address of the list and `%p1` is the new element. `load` reads from memory, `store` writes to it, and `getelementptr` calculates an address. Where you see `...`, some lines are left out.

```llvm excerpt=lists target=linux-x86_64 mode=release
define internal void @"anti.collection.List$3cint$3e.push"(ptr
b0:
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 16
  %v3 = load i64, ptr %v1, align 8
  %v5 = getelementptr inbounds nuw i8, ptr %p0, i64 24
  %v7 = load i64, ptr %v5, align 8
  %v10 = icmp eq i64 %v3, %v7
...
  store i64 %p1, ptr %v33, align 8
...
  %v45 = getelementptr inbounds nuw i8, ptr %p0, i64 32
...
  call void @llvm.memcpy.p0.p0.i64(ptr noundef nonnull align 1 dereferenceable(64) %v7.i6, ptr noundef nonnull align 8 dereferenceable(64) %p2, i64 64, i1 false)
```

- The name in the first line belongs to the copy of the class for `int`. `$3c` and `$3e` stand for the brackets `<` and `>`, as [chapter 10]({{% relref "10-generics" %}}) explains.
- The first `load` reads the number of elements at offset 16, and the second one reads the room at offset 24. The room is the number of elements that fit in the block. `icmp eq` compares the two. If they are equal, the block is full and the list must grow. If there is room, `push` makes no call for that.
- The `store` writes the element into its slot.
- `%v45` is the address at offset 32, where the count of changes is. The function adds one to this count. A loop over the list compares it, as "Going through a collection" explains.
- The `memcpy` copies 64 bytes into the record of changes. They describe the place in the source where `push` was called. This is the `SourceLocation`, a hidden argument of `push`, and `%p2` is its address.

Before the store, the function takes the whole block as a slice, `let slots = self.all();`. In a dev build the index is checked against the length of that slice. A release build has no such check, so you do not find one in the excerpt.

In the source of the compiler: `List<T>` of `src/std/anti/collection.anti`, with `grow` and `note_change`, which are private to the module.

### What it costs

The numbers are the same in a dev build and in a release build. The only difference is the checks, which the table marks. Atomic operations and locks let several threads use the same memory safely. They take extra time, so each table in this chapter says whether they are used.

| Cost | How much |
|---|---|
| `size_of(List<int>)` | 104 |
| Bytes for each element | `size_of(T)`. The block has room for up to twice the number of elements |
| Heap memory reserved | none for a new list. One block each time the list grows, and the old block is freed |
| `push` when there is room | one comparison, one store, two additions, and a copy of 64 bytes for the place of the call |
| `pop` | moves no element |
| `insert(i, x)` and `remove(i)` | one `memmove`. `insert` moves the element at `i` and all elements after it, and `remove` moves only the elements after it |
| `l[i]` and `get` | one copy of the element |
| `items()` and `refs()` | copy no element |
| `sort` and `sort_by` | reserve no memory. Equal elements keep their order, and the merging happens inside the slice |
| `clear` | writes the length, and the record of the change with its place of 64 bytes. The memory is kept |
| Calls to the runtime, the C code in every Anti program | `anti_rt_alloc_aligned` each time the list grows. `to_text` and `json.write` make one call for each element |
| Atomic operations and locks | none |
| Index check of `l[i]`, `set`, `insert` and `remove` | only in a dev build |
| Overflow checks, which find a result that is too large for its type, in the arithmetic inside the list | only in a dev build |
| Copies of the code | one copy of `List<T>` for each element type |

A dev build also makes its checks inside the code of the list. This is because the copy of a generic class is compiled together with the module that uses it.

A list is good at reading by position and at adding elements at the end. Removing the first element moves all the others. If the size never changes, use an array `[N]T` or a slice from `alloc [n]T` instead. These have no object of 104 bytes, no record of changes and no check in a loop.

### What to watch out for

For a Java programmer:

- A `List<Point>` contains the points themselves, not references. `l[i]` returns a copy, and a change to that copy does not change the list.
- A `List<*Key>` contains references, but it does not free the objects. Anti has no garbage collector, so your program must free them.
- If you add or remove elements inside a `for` over a list, a dev build stops with a message. A release build continues with the changed list.

For a C programmer:

- The slice from `items()` and the pointers from `refs()` point into the block of the list. If `push` makes the list grow, that block is freed.
- A release build does not check the index of `l[i]`. `get(i)` checks it in every build.
- When you use `f"{l}"`, there is no text that you must free.

For a C++ programmer:

- Nothing in Anti corresponds to `auto b = a;` for a list. The compiler refuses `let b = a;`.
- `l[i]` is not a reference. The compiler refuses `l[i].x = 1`. To change the elements, use a loop over `l.refs()`.
- When a list grows, all its elements move. The address of an element is therefore not stable.

## Map

### In short

A `Map<K, V>` stores pairs of a key and a value, and finds the value when you give it the key. `m.set(key, value)` stores a pair. `m.get(key)` returns a `?V`, which is `none` if the map does not contain the key. In Java this is a `HashMap`, and in Python a `dict`.

```anti
//! name: prices
import anti.collection.{Map};
import anti.io;

fn main() -> int
{
	let prices = Map<str, int> { };
	prices.set("tea", 180);
	prices.set("cake", 350);
	prices.set("soup", 420);
	prices.set("tea", 200);

	let total = 0;
	for order in ["cake", "tea", "juice", "tea"] {
		let price = prices.get(order) else {
			io.println(f"we have no {order}");
			continue;
		};
		total += price;
	}
	io.println(f"to pay {total}, from {prices}");
	return 0;
}
```

```text output
we have no juice
to pay 750, from {"tea": 200, "cake": 350, "soup": 420}
```

The map does not contain `juice`. For that order, `prices.get` returns `none`, so the `else` runs, and `continue` goes on with the next order. The second `set` of `tea` replaced the old price, and `tea` stayed at the first place. A loop over a map visits the keys in the order in which you added them, every time you run the program.

You can also write `prices.get(order) ?? 0`, which gives 0 if the key is missing. A map has no `prices["tea"]`. In this way you always write what must happen if a key is missing.

If the key is a `str`, the map stores only the address and the length of the text. It does not copy the text. A text that is written in the source code exists as long as the program runs, so it needs no copy. If your program builds or reads the text, and the text is freed before the map, make a copy with `text.copy`.

Use a map if you want to find something by a key. If you only go through all the pairs and never search, use a `List` of structs, which needs one block of memory instead of three.

Cost: a map takes 144 bytes and three blocks of heap memory. To find a key, it calculates a number from the key once and compares a few numbers. This takes about the same time in a large map as in a small one.

### Compared with Java, C and C++

In Java, the order of a `HashMap` depends on the hashes. A `LinkedHashMap` keeps the order of insertion, with a linked list next to its table. In C++, `std::unordered_map` reserves memory for each entry. C has no map, so you write one yourself or use a library.

### All the rules

`Map<K, V>` of `anti.collection` keeps its entries in the order in which their keys were first added. This order is the same in every run and on every machine. The map finds a key by its hash, a number that is calculated from the key. The type of the key therefore needs `==` and `hash`. Numbers, `bool`, `char`, `str`, enums and pointers have both, and so do tuples and structs of these types. The section "Hashing and its seed" below has the rule for every type.

| Operation | What it does |
|---|---|
| `Map<K, V> { }` | makes an empty map |
| `m.get(k)` | returns a copy of the value for `k`, as a `?V` |
| `m.has(k)` | says whether the map contains `k` |
| `m.set(k, v)` | stores `v` for `k`, and replaces the value if there is one |
| `m.remove(k)` | removes the entry and returns its value as a `?V` |
| `m.len()` | returns the number of entries |
| `m.clear()` | removes all entries and keeps the memory |
| `m.keys()`, `m.values()` | go through copies of the keys or of the values, for use in a `for` |
| `f"{m}"`, `m.to_text(out)` | writes the entries as text, `{"Ann": 41, "Bob": 29}` |
| `json.write(out, &m)` | writes a JSON object if the keys are `str`, and an array of pairs for other keys |
| `for (k, v) in m` | goes through copies of the entries |

You cannot use `[]` with a map. To change a value, call `set`. For example, `m.set(k, (m.get(k) ?? 0) + 1)` counts how often `k` occurs. Inside a `for` over the map you may call `set` for a key that is already there, because the number of entries stays the same.

If you remove a key and add it again, it goes to the end of the order. If you replace a value, the key stays at its place.

```anti
//! name: maps
import anti.io;
import anti.collection.{Map};

fn main() -> int
{
	let ages = Map<str, int> { };
	ages.set("Ann", 41);
	ages.set("Bob", 29);
	ages.set("Cy", 35);
	ages.set("Ann", 42);
	let bob = ages.remove("Bob") ?? -1;
	ages.set("Bob", 30);
	let dee = ages.get("Dee") ?? -1;
	let cy = ages.has("Cy");
	io.println(f"{ages}, removed {bob}, Dee {dee}, has Cy {cy}");
	for (name, age) in ages {
		io.println(f"{name} is {age}");
	}

	let squares = Map<int, int> { };
	for i in 0..100 {
		squares.set(i, i * i);
	}
	let sum = 0;
	for k in squares.keys() {
		sum += k;
	}
	let nine = squares.get(9) ?? -1;
	io.println(f"keys add up to {sum}, 9 squared is {nine}, {squares.len()} entries");
	io.println(f"size of a map: {size_of(Map<int, int>)}");
	return 0;
}
```

```text output
{"Ann": 42, "Cy": 35, "Bob": 30}, removed 29, Dee -1, has Cy true
Ann is 42
Cy is 35
Bob is 30
keys add up to 4950, 9 squared is 81, 100 entries
size of a map: 144
```

In the output you see that Bob is now last, because he was removed and added again. Ann has a new age but is still first.

A map can only give you its entries in the order of insertion. If you want the largest value first, copy the entries into a list and sort the list.

```anti
//! name: words
import anti.collection.{List, Map};
import anti.io;
import anti.text;

struct Count
{
	word: str,
	n: int,
}

fn main() -> int
{
	let line = "the cat saw the dog and the dog saw the cat";
	let counts = Map<str, int> { };
	let words = text.split(line, " ");
	for word in words {
		counts.set(word, (counts.get(word) ?? 0) + 1);
	}
	delete(words);

	let ranked = List<Count> { };
	for (word, n) in counts {
		ranked.push(Count { word: word, n: n });
	}
	collection.sort_by(ranked.items(), fn(a, b) {
		return a.n > b.n;
	});
	for c in ranked {
		io.println(f"{c.word:<4}{c.n:>3}");
	}
	return 0;
}
```

```text output
the   4
cat   2
saw   2
dog   2
and   1
```

The words `cat`, `saw` and `dog` all occur twice. They are in the same order as in the map, because the sort does not change the order of equal elements. The program deletes `words` before it uses the map. This is safe because the parts that `text.split` makes are views of `line`, so the keys refer to the text of `line`.

The compiler does not accept the programs below. In the first one, the key is a union:

```anti refused
//! error: `C` has no `eq`, which `Map` needs for `K`
import anti.collection.{Map};

union C
{
	n: int,
	f: f64,
}

fn make()
{
	let m = Map<C, int> { };
}
```

The fields of a union share the same memory. A union has no default `==`, so it cannot be a key.

A map needs two types, one for the keys and one for the values:

```anti refused
//! error: `Map` takes 2 type arguments, found 1
import anti.collection.{Map};

fn make()
{
	let m = Map<int> { };
}
```

In a loop over a map, `v` is a copy. Changing it would not change the map, so the compiler refuses it. Use `m.set` instead:

```anti refused
//! error: `v` is a copy that the iterator of `m` gives, so a change reaches no element
import anti.collection.{Map};

fn zero(m: *Map<str, int>)
{
	for (k, v) in m {
		v = 0;
	}
}
```

You also cannot compare two collections of different types:

```anti refused
//! error: the operands of `==` have the types `List<int>` and `Map<int, int>`
import anti.collection.{List, Map};

fn same(l: *List<int>, m: *Map<int, int>) -> bool
{
	return *l == *m;
}
```

### How the compiler implements it

A `Map<K, V>` contains a table with its entries. The table uses three blocks of memory. The word "room" in this section means the number of entries that fit before the table must grow.

| Block | What it contains | Bytes |
|---|---|---|
| Entries | the keys with their values, in the order in which they were added | the room times `size_of((K, V))` |
| Hashes | the marked hash of each entry, or 0 for an entry that was removed | the room times 8 |
| Buckets | two words of 8 bytes for each bucket: the marked hash, and the position of the entry | the number of buckets times 16 |

A bucket is a place where the map looks for a key. The first room is for 8 entries. The number of buckets is a power of two, such as 16, 32 or 64. It is at least 16, and at least twice the room.

A marked hash is the hash of the key, mixed with the seed of the map, with its highest bit set to 1. The seed is a random number, which the section "Hashing and its seed" explains. In a bucket, 0 means that it is empty, and 1 means that its entry was removed. Because the highest bit is set, a marked hash is never 0 or 1. The map reads the seed once, when it reserves its first room.

To find a key, the map calculates `hash & (buckets - 1)`. The word `hash` stands for the marked hash, and the `&` keeps only its last bits. The result is the number of the first bucket to look at. If the key is not there, it looks at the next bucket, one after the other. It first compares the stored hash, and only then the key. A loop over the map reads the entries in order and skips the removed ones.

When you remove an entry, it stays at its position with a hash of 0, and its bucket is marked as removed. The other entries do not move, so the order stays the same.

A removed entry still takes up a place. If all places are used and you add a key, the map therefore makes a new table. It copies only the entries that were not removed. If at least a quarter of the places had a removed entry, the new table has the same size. Otherwise it is twice as large.

The object of a map is 144 bytes. It contains the address of the table of functions, eight fields of 8 bytes, and the 72 bytes of the record of changes.

To find a key, the map mixes three times: the key, the seed, and the two together. For an `int` key this takes six multiplications. In each bucket the map compares the marked hash. It only compares the keys if the marked hash is equal. The search ends at an empty bucket.

In the source of the compiler: `Map<K, V>` of `src/std/anti/collection.anti`. `Table<E>` contains `position`, `append`, `place`, `forget`, `make_room` and `rebuild`. `seeded` of `src/std/anti/lang.anti` mixes a hash with a seed.

### What it costs

The numbers are the same in a dev build and in a release build, except that a dev build checks the arithmetic. A "probe" is the search through the buckets.

| Cost | How much |
|---|---|
| `size_of(Map<int, int>)` | 144 |
| Bytes for each entry that fits | `size_of((K, V))`, plus 8, plus at least 32 for its two buckets. This is 56 for `Map<int, int>` |
| Heap memory reserved | none for a new map. Three blocks each time the map makes a new table, and the old ones are freed. An entry has no block of its own |
| Growth | the room starts at 8 and doubles. It keeps its size if at least a quarter of the entries were removed. Every entry moves to the new block, and the order stays the same |
| `get`, `has`, `set`, `remove` | one hash of the key, two mixes for the seed, one probe. In an empty map, `get`, `has` and `remove` calculate no hash |
| The probe | one comparison of 8 bytes for each bucket, and one comparison of the keys for each bucket with an equal hash |
| `set` of a new key | a second probe to find a free bucket, a copy of the key and the value, and a copy of 64 bytes for the place of the call |
| `remove` | marks the entry and its bucket. No entry moves |
| A loop over the map | reads every entry that was written, also the removed ones |
| Calls to the runtime | `anti_rt_alloc_aligned` three times for each new table, `anti_rt_hash_seed` for the first room, and `anti_rt_hash_bytes` for each hash of a `str` key |
| Atomic operations | one load, inside `anti_rt_hash_seed` |
| Locks | none |
| Copies of the code | one copy of the map and its table for each pair of `K` and `V` |

A loop reads every entry that was ever written, also the removed ones, until the map makes a new table. In return, the order is the same in every run. You need that for a test, and for a program that writes its output from a map.

### What to watch out for

For a Java programmer:

- `m.get(k)` returns a `?V` and never a null reference. With `m.get(k) ?? 0` you say which value to use for a missing key.
- `set` does the same as `put`, but returns nothing.
- A `Map` keeps the order of insertion, like a `LinkedHashMap`.

For a C programmer:

- For a `str` key, the map stores the address and the length. It does not copy the bytes, so the text must exist longer than the entry.
- `get` returns a copy of the value. To change the value in the map, call `set`.

For a C++ programmer:

- There is no `operator[]`, and searching for a key never adds a default value.
- You cannot get a pointer or a reference to an entry. When the map grows, all entries move.
- `==` on two maps says whether they are the same object. It does not compare the entries.

## Set

### In short

A `Set<T>` stores each value only once. `s.add(x)` returns `true` if `x` is new, and `false` if the set already contains it. `s.has(x)` says whether the set contains `x`, without adding it.

```anti
//! name: visitors
import anti.collection.{Set};
import anti.io;

fn main() -> int
{
	let seen = Set<str> { };
	let again = 0;
	for name in ["ann", "bob", "ann", "cas", "bob", "ann"] {
		if !seen.add(name) {
			again += 1;
		}
	}
	io.println(f"{seen.len()} visitors {seen}, {again} came again");
	let dee = seen.has("dee");
	io.println(f"was dee there: {dee}");
	return 0;
}
```

```text output
3 visitors ["ann", "bob", "cas"], 3 came again
was dee there: false
```

In the loop, one call of `add` does two things: it checks whether the name is there, and it adds the name if it is new. When you print the set, the elements are in the order in which they were added.

Use a set to remove duplicates, or to remember which values your program has already handled. If you want to store something with each value, such as a count, use a `Map`.

Cost: the same as a map without values. `add`, `has` and `remove` each calculate the hash of the element once.

### Compared with Java, C and C++

In Java, `HashSet` and `LinkedHashSet` are maps without values. In C++, `std::unordered_set` reserves memory for each element. In C you write such a table yourself.

### All the rules

`Set<T>` of `anti.collection` stores each element once and keeps the order of insertion. It uses the same table as the map.

| Operation | What it does |
|---|---|
| `Set<T> { }` | makes an empty set |
| `s.add(x)` | adds `x` and returns `true`. Returns `false` if the set already contains it |
| `s.remove(x)` | removes `x`. Returns `false` if the set does not contain it |
| `s.has(x)` | says whether the set contains `x` |
| `s.len()`, `s.clear()`, `f"{s}"`, `json.write(out, &s)` | the same as for a list |

The type of the elements needs `==` and `hash`, like the key of a map. A loop gives you copies of the elements. You can never change an element inside a set.

```anti
//! name: sets
import anti.io;
import anti.collection.{Set};

fn main() -> int
{
	let a = Set<str> { };
	a.add("red");
	a.add("green");
	a.add("blue");
	let twice = a.add("red");
	let b = Set<str> { };
	b.add("blue");
	b.add("black");
	let both = Set<str> { };
	for x in a {
		if b.has(x) {
			both.add(x);
		}
	}
	io.println(f"add again {twice}, in both {both}");

	let h = Set<int> { };
	for i in 0..10 {
		h.add(i % 4);
	}
	let gone = h.remove(3);
	let sum = 0;
	for x in h {
		sum += x;
	}
	io.println(f"set of {h.len()}, sum {sum}, removed {gone}, has 3 {h.has(3)}");

	io.println(f"size of a set: {size_of(Set<int>)}");
	return 0;
}
```

```text output
add again false, in both ["blue"]
set of 3, sum 3, removed true, has 3 false
size of a set: 144
```

The first loop in `main` finds the elements that are in both `a` and `b`. The program adds ten numbers to `h`, but they have only four different values, so three are left after the `remove`.

The compiler does not accept a program that changes an element in a loop, because `x` is a copy:

```anti refused
//! error: `x` is a copy that the iterator of `s` gives, so a change reaches no element
import anti.collection.{Set};

fn zero(s: *Set<int>)
{
	for x in s {
		x = 0;
	}
}
```

### How the compiler implements it

A `Set<T>` has the same blocks as a map. It grows and searches in the same way. Where the map stores a key with its value, the set stores the element.

In the source of the compiler: `Set<T>` of `src/std/anti/collection.anti`, which uses the table of the map.

### What it costs

| Cost | How much |
|---|---|
| `size_of(Set<int>)` | 144 |
| Bytes for each element that fits | `size_of(T)`, plus 8, plus at least 32 for its two buckets |
| `add`, `remove`, `has` | one hash, two mixes for the seed, one probe. In an empty set, `remove` and `has` calculate no hash |
| Heap memory reserved | none for a new set. Three blocks each time the set grows, and the old ones are freed |
| Atomic operations and locks | one atomic load for the seed, when the set reserves its first room |
| Checks | none of its own. A dev build checks the arithmetic |
| Copies of the code | one copy for each element type |

### What to watch out for

For a Java programmer:

- There is no function that combines two sets. Use a loop over one set and call `has` of the other, as the example shows.

For a C programmer:

- A `Set<str>` compares the bytes of the texts, but it only stores their address and length. The bytes must exist longer than the set.

For a C++ programmer:

- To replace an element, call `remove` and then `add`.
- `==` on two `Set<T>` values says whether they are the same object.

## Going through a collection

### In short

Walking a collection means going through its elements one by one with a `for`. There are four forms:

- `for x in c` gives you a copy of each element of a collection.
- `for x in l.refs()` gives you the address of each element of a list, so that you can change the element.
- `for (k, v) in m` gives you the key and the value of each entry of a map. You need the parentheses because the map gives one pair at a time, which is a tuple.
- `for i, x in a`, without parentheses, gives you the index and the element of an array or a slice. For a list, use `l.items()`.

```anti
//! name: raise
import anti.collection.{List, Map};
import anti.io;

struct Worker
{
	name: str,
	team: str,
	pay: int,
}

fn main() -> int
{
	let workers = List<Worker> { };
	workers.push(Worker { name: "ann", team: "build", pay: 3000 });
	workers.push(Worker { name: "bob", team: "sales", pay: 2800 });
	workers.push(Worker { name: "cas", team: "build", pay: 2500 });

	for w in workers.refs() {
		w.pay += 100;
	}
	let teams = Map<str, int> { };
	for w in workers {
		teams.set(w.team, (teams.get(w.team) ?? 0) + w.pay);
	}
	for (team, pay) in teams {
		io.println(f"{team} costs {pay}");
	}
	return 0;
}
```

```text output
build costs 5700
sales costs 2900
```

The first loop uses `refs()`, so it changes the workers in the list. A loop over `workers` itself would give you copies, and the compiler does not let you assign to `w` there.

Do not call `push` or `remove` for a collection inside a loop over that collection. A dev build stops and shows the line of the change. A release build continues, and may use memory that was already freed. Store the elements that you want to remove in a second list, and change the first list after the loop.

You can also use a type of your own in a `for`. The type then declares `operator fn iter` or `operator fn next`, which this section explains below.

Cost: a loop reserves no memory. `for x in c` copies each element, and `refs()` copies none.

### Compared with Java, C and C++

In Java, `for (T x : c)` calls `iterator()`, `hasNext()` and `next()`. If the collection changes during the loop, it throws a `ConcurrentModificationException`. In C++, the range `for` calls `begin()` and `end()`. If a change moves the elements, the iterators are no longer valid and you get no message. In C you use an index or a pointer.

### All the rules

A `for` can go through a range, a slice, an array, a collection or an iterator. An iterator is a value that gives the elements one by one. [Chapter 4]({{% relref "04-flow" %}}) explains the loop itself. This section explains the rules for collections.

| Form | What you get in the body of the loop |
|---|---|
| `for x in c` | a copy of each element. You cannot assign to `x` |
| `for p in l.refs()` | the address of each element of a list |
| `for (k, v) in m` | a copy of each key and each value of a map |
| `for k in m.keys()`, `for v in m.values()` | copies of the keys, or of the values |

To use your own type in a `for`, you write one or both of these functions:

- `operator fn iter` returns an iterator. A `for` over a type with `iter` uses the iterator that it returns.
- `operator fn next` returns the next element as a `?T`, or its address as a `?*T`. After the last element it returns `none`. A type with `next` is an iterator.

An iterator can be a struct that `iter` returns by value. It can also be an object of which `iter` returns the address, as a `*W`.

In the body of the loop you get the value without the `?`, because the loop has already checked for `none`. The compiler refuses `for x in &c` for a collection or an iterator. The iterator itself decides whether you get a copy or an address.

A dev build stops the program if a collection changes while a `for` goes through it. The message names the collection in the loop and the place of the change: `` trap: `l` was changed while `for` walked it: changed at app.anti:10 at app.anti:9:2 ``. A release build does not check this.

```anti
//! name: walks
import anti.io;
import anti.collection.{List, Map, Set};

struct Countdown
{
	left: int,

	operator fn iter(self) -> Countdown
	{
		return *self;
	}

	operator fn next(self) -> ?int
	{
		if self.left == 0 {
			return none;
		}
		self.left -= 1;
		return self.left;
	}
}

class Row
{
	cells: [3]int = [0; 3],

	operator fn iter(self) -> Cells
	{
		return Cells { row: self };
	}
}

struct Cells
{
	row: *Row,
	at: int = 0,

	operator fn next(self) -> ?*int
	{
		if self.at == 3 {
			return none;
		}
		self.at += 1;
		return &self.row.cells[self.at - 1];
	}
}

fn sum(l: *List<int>) -> int
{
	let total = 0;
	for x in l {
		total += x;
	}
	return total;
}

fn main() -> int
{
	let l = List<int> { };
	for i in 1..5 {
		l.push(i);
	}
	for p in l.refs() {
		*p *= 10;
	}
	let s = Set<int> { };
	s.add(5);
	s.add(6);
	let in_set = 0;
	for x in s {
		in_set += x;
	}
	io.println(f"list {sum(&l)}, set {in_set}");

	let stock = Map<str, int> { };
	stock.set("nuts", 3);
	stock.set("bolts", 8);
	for (name, n) in stock {
		io.println(f"{name}: {n}");
	}

	let row = Row { };
	for c in row {
		*c += 2;
	}
	let cells = 0;
	for c in row {
		cells += *c;
	}
	let down = Countdown { left: 3 };
	for n in down {
		io.println(f"countdown {n}");
	}
	let it = Countdown { left: 4 }.iter();
	let first = it.next() ?? -1;
	io.println(f"cells {cells}, next gave {first}");
	return 0;
}
```

```text output
list 100, set 11
nuts: 3
bolts: 8
countdown 2
countdown 1
countdown 0
cells 6, next gave 3
```

The iterator of `Row` returns addresses, so `*c += 2` changes the cells of the row itself. At the end, the program calls `iter()` and `next()` without a `for`. The variable `it` can be used again after the first `next`. Use this form if you want to take the elements step by step yourself.

The compiler does not accept the programs below. The form with an index works for a slice and an array, but not for a list:

```anti refused
//! error: `for i, x` binds the index and the element of a slice or an array, write `for i, x in l.items()`
import anti.collection.{List};

fn numbered(l: *List<int>)
{
	for i, x in l {
	}
}
```

A struct without `iter` or `next` cannot be used in a `for`:

```anti refused
//! error: `for` walks a range, a slice, an array, a collection or an iterator, found `S`
struct S
{
	n: int,
}

fn each(s: S)
{
	for x in s {
	}
}
```

You cannot write `&` before a collection in a `for`:

```anti refused
//! error: `for x in &e` walks an array or a slice, and `*List<int>` gives its elements through `operator fn next`
import anti.collection.{List};

fn zero(l: *List<int>)
{
	for x in &l {
		*x = 0;
	}
}
```

### How the compiler implements it

The compiler changes `for x in c` into two calls. It calls `c.iter()` once before the loop, and `next()` before each round. The iterator is a hidden local variable on the stack, so a loop over a collection reserves no heap memory.

The iterator of a list is a `ListWalk<T>` of 40 bytes. It contains three things: a `Watch`, the elements as a slice and a position. The slice is the one that the list had when the loop started. The `Watch` contains the address of the record of changes of the list, and the count of changes at the start of the loop.

Every operation that changes the size of a collection adds one to this count and stores the place of the call. In a dev build, the loop compares the two counts before each call of `next()`. If they are different, the collection was changed.

The excerpt is LLVM IR of a dev build. It shows the loop in the function `sum` of the example:

```llvm excerpt=walks target=linux-x86_64 mode=dev
define hidden noundef i64 @walks.sum(ptr noundef nonnull dereferenceable(104) %p0)
...
  %v17 = icmp ne i64 %v15, %v16
...
  call void (ptr, ptr) %v34(ptr sret([40 x i8]) align 8 %a0, ptr %v35)
...
  call void (ptr, i64, ptr, i64, i64) @anti_rt_walk_changed(ptr
...
  %v65 = call { i64, i64 } (ptr) @anti.collection.ListWalk$3cint$3e.next(ptr %v64)
...
  %v76 = icmp ne i8 %v75, 0
```

- The first `icmp ne` checks whether two values are different. The values are the count of the list and the count in the `Watch` of the iterator.
- The first `call` is `iter`. Its address `%v34` was read from the table of functions of the list. The function writes the 40 bytes of the iterator to the stack.
- `anti_rt_walk_changed` prints the message and ends the program. Its arguments are the text that names the loop, and the file and line of the last change.
- The call of `next` returns a `?int` in two registers, which are storage places inside the processor. One of them is a flag that says whether there is a value, and the last `icmp` checks it.

A release build leaves out the comparison and the call of `anti_rt_walk_changed`, like the other checks of a dev build. It analyses the whole program, so it can replace the search in the table by a direct call of `iter`. After that, the optimizer `opt` puts the code of both functions directly into the loop, which is called inlining.

A loop over a `Map` goes through the entries in order and skips the removed ones.

In the source of the compiler: `sema_iterate` and `watch_changes` of `src/antic/sema_expr.c`, `lower_for_hooks` and `walk_check` of `src/antic/lower_stmt.c`, and `anti_rt_walk_changed` of `src/rt/check.c`. `ListWalk<T>` and `MapWalk<K, V>` are in `src/std/anti/collection.anti`. `Changes` and `Watch` are in `src/std/anti/lang.anti`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| Size of the iterator of a list, on the stack | 40 bytes | 40 bytes, or none after inlining |
| Size of the record of changes in every collection | 72 bytes | 72 bytes |
| Heap memory reserved by a loop | none | the same |
| Calls for each element | `next()` | none after inlining |
| The call of `iter` | one call through the table of functions | one direct call, or none after inlining |
| The check for changes | one comparison in each round | none |
| `for x in c` | one copy of the element in each round | the same |
| `for p in l.refs()` | no copy | no copy |
| Every `push`, `pop`, `add` and `remove` | one addition, and a copy of 64 bytes for the place of the change | the same |
| Atomic operations and locks | none | none |

A release build does not check for changes. If the body of the loop makes the collection grow, the loop still reads the block that the list had at the start. That block was freed when the list grew.

Every build stores the record of changes, because the code for it is part of the library. A release build stores the place of each change but never reads it.

If the elements are large, use `refs()`, because it copies nothing. A loop `for i in 0..l.len()` that reads `l[i]` is more expensive. It calls `index` in each round, copies the element, and checks the index in a dev build. With `items()` you get all elements of a list as one `[]T`, and you can use a loop over a slice.

### What to watch out for

For a Java programmer:

- A release build has nothing like `ConcurrentModificationException`. Only a dev build checks for changes.
- The check finds every operation that adds or removes an element. It does not stop at `l[i] = x` inside a `for` over `l`, or at `m.set` for a key that is already in the map.
- `for x in c` copies each element. For a struct of 200 bytes, that is 200 bytes in each round. `refs()` copies nothing.

For a C programmer:

- A loop over a collection gives you no index. `for i, x in s` works for a slice and an array, and `items()` gives you a list as a slice.
- An address from `refs()` points into the block of the list. It is valid until the list changes.

For a C++ programmer:

- There is no pair of `begin()` and `end()`. The iterator knows where it ends, and `next()` returns `none` there.
- A `for` over a set gives you copies. The place of an element in the set depends on its value, so a change would have to move it.

## Hashing and its seed

### In short

A hash is a number that is calculated from a value. Equal values have equal hashes. A map uses the hash of a key to know where to look, so it does not have to search through all entries. You need to know about hashes when you use your own type as a key. If your type is a struct of numbers and texts, it works as a key without any extra code.

```anti
//! name: robot
import anti.collection.{Set};
import anti.io;

struct Place { x: int, y: int }

fn main() -> int
{
	let visited = Set<Place> { };
	let at = Place { x: 0, y: 0 };
	visited.add(at);
	for step in ['r', 'u', 'l', 'd', 'l'] {
		switch step {
			'r' => at.x += 1,
			'l' => at.x -= 1,
			'u' => at.y += 1,
			else => at.y -= 1,
		}
		if !visited.add(at) {
			io.println(f"back at {at.x} {at.y}");
		}
	}
	io.println(f"{visited.len()} places");
	return 0;
}
```

```text output
back at 0 0
5 places
```

A robot starts at 0, 0 and takes five steps. The set contains the places where it has been. Two places are the same key if their `x` and their `y` are equal, so the program notices that the robot is back at the start.

You can decide yourself when two values of a struct are equal, by declaring `operator fn eq`. If you want to use that struct as a key, you must also declare `operator fn hash`. Both functions must use the same fields.

The collections mix each hash with a number that is different each time you run the program. This number is called the seed. Without it, an attacker could choose keys that all end up in the same place, and that would make the map slow. The seed never changes the order of a loop.

Cost: the hash of a number takes two multiplications. The hash of a struct takes four for each number in it. The hash of a text reads all its bytes.

### Compared with Java, C and C++

In Java, every object has `hashCode()`, which returns an `int` of 32 bits, and `String.hashCode()` is the same in every run. C++ has `std::hash<T>` for the built-in types, but not for a struct until you write it. C has no hash. If an attacker knows how the table of a server calculates its hashes, they can choose keys that all end up in one bucket.

### All the rules

`x.hash()` returns a `u64`. The hash of a value is the same in every run and on every platform.

| Type | How the hash is made |
|---|---|
| An integer, a `bool`, a `char`, a float, an enum, a pointer, a function value | the 64 bits of the value go through one function that mixes the bits |
| A `str` | the bytes, eight at a time |
| A struct, a tuple, an array | the parts in order. Each part is mixed into the hash so far. An array of bytes has the same hash as a `str` with those bytes |
| A `?T` | a fixed number for `none`. Otherwise the hash of the value, mixed into that number |
| An object of a class | the result of its `operator fn hash` |

A float has two zeros, `0.0` and `-0.0`. They are equal and have the same hash.

A pointer has two cases. If its type has an `operator fn hash`, `p.hash()` calls that function. But when the pointer is a key of a map or an element of a set, the collection uses the hash of the address.

You can replace the hash of a struct by declaring `operator fn hash(self) -> u64` in it. Two equal values must always have the same hash. For that reason, a struct with its own `eq` no longer has a default hash. To use such a struct as a key, you must declare both functions.

These types have no hash:

- a class, unless it declares `operator fn hash`
- a collection
- a slice and a union, and every value that contains one

The collections do not use `x.hash()` directly. They mix it with the seed, which is a `u64`. The runtime gets this number from the random source of the operating system when the program starts. `lang.hash_seed()` returns the seed. A collection reads it once, when it reserves its first room.

Every Anti program accepts the option `--anti.hash_seed=<n>`, which sets the seed to a fixed number. Use it for a test that needs the same buckets in every run. [Chapter 15]({{% relref "15-runtime-options" %}}) explains the options of the runtime.

The seed decides in which bucket an entry is, but you never see that in the order. A loop over a `Map` always follows the order of insertion.

```anti
//! name: hashes
import anti.io;
import anti.collection.{Map};

export struct Point
{
	x: int,
	y: int,
}

struct Name
{
	text: str,
	shown: str,

	operator fn eq(self, o: Name) -> bool
	{
		return self.text == o.text;
	}

	operator fn hash(self) -> u64
	{
		return self.text.hash();
	}
}

export fn point_hash(p: *Point) -> u64
{
	return (*p).hash();
}

fn main() -> int
{
	let p = Point { x: 3, y: 4 };
	let q = Point { x: 3, y: 4 };
	let same = p.hash() == q.hash();
	let tuple = (3, 4).hash() == p.hash();
	io.println(f"equal points hash alike: {same}, a tuple of the same parts: {tuple}");
	io.println(f"7.hash() is {7.hash()}");

	let a = Name { text: "ann", shown: "Ann" };
	let b = Name { text: "ann", shown: "ANN" };
	let seen = Map<Name, int> { };
	seen.set(a, 1);
	seen.set(b, 2);
	let found = seen.get(a) ?? 0;
	io.println(f"two names with one key: count {seen.len()}, value {found}");
	return 0;
}
```

```text output
equal points hash alike: true, a tuple of the same parts: true
7.hash() is 8360697188923789789
two names with one key: count 1, value 2
```

`p` and `q` have equal fields, so their hashes are equal. A tuple with the same parts also has the same hash. The struct `Name` uses only the field `text` for `eq` and `hash`. For the map, `a` and `b` are therefore the same key, and the second `set` replaces the value.

The program prints the same number for `7.hash()` with every seed, because only the collection uses the seed and `hash` does not.

The compiler does not accept the programs below. `operator fn hash` must return a `u64`:

```anti refused
//! error: `operator fn hash` is written `operator fn hash(self) -> u64`
struct S
{
	n: int,

	operator fn hash(self) -> int
	{
		return self.n;
	}
}
```

This struct declares its own `eq` but no `hash`, so it cannot be a key:

```anti refused
//! error: `K` has no `hash`, which `Map` needs for `K`
import anti.collection.{Map};

struct K
{
	n: int,

	operator fn eq(self, o: K) -> bool
	{
		return self.n == o.n;
	}
}

fn counts() -> int
{
	let m = Map<K, int> { };
	return m.len();
}
```

### How the compiler implements it

The compiler writes the code for the default hash directly at the place where you use it. Each number goes through a series of steps that mixes its bits. The steps are the finalizer of MurmurHash3, a known hash function:

1. Shift the number 33 bits to the right, and combine the result with the number by `xor`. This operation compares two numbers bit by bit, and gives a 1 where the bits are different.
2. Multiply by a fixed number.
3. Do the shift and the `xor` again.
4. Multiply by a second fixed number.
5. Do the shift and the `xor` a last time.

For a value with more than one part, such as a struct, the hash begins with a fixed start value. This is the offset basis of FNV-1a, another known hash function. For each part, the compiler combines the hash so far with the hash of the part by `xor`, and mixes the result.

The excerpt shows the hash of a `Point` with two `int` fields in a release build. In this LLVM IR, `lshr` is a shift to the right, and `mul` is a multiplication.

```llvm excerpt=hashes target=linux-x86_64 mode=release
define internal noundef i64 @point_hash(ptr
b0:
  %v1 = load i64, ptr %p0, align 8
  %v4 = lshr i64 %v1, 33
  %v7 = xor i64 %v4, %v1
  %v9 = mul i64 %v7, -49064778989728563
  %v12 = lshr i64 %v9, 33
  %v15 = xor i64 %v12, %v9
  %v17 = mul i64 %v15, -4265267296055464877
  %v20 = lshr i64 %v17, 33
  %0 = xor i64 %v17, %v20
  %v25 = xor i64 %0, -3750763034362895579
...
  %v51 = load i64, ptr %v49, align 8
...
  ret i64 %v98
```

- The first `load` reads `x`.
- The lines up to `%0` are one mix: shift, `xor`, multiply by `0xff51afd7ed558ccd`, shift, `xor`, multiply by `0xc4ceb9fe1a85ec53`, shift, `xor`. LLVM prints the two fixed numbers as negative numbers, because it shows them with a sign.
- The `xor` with -3750763034362895579 combines that hash with the start value `0xcbf29ce484222325`. A second mix follows.
- The second `load` reads `y`, which takes two more mixes.

The whole function has four mixes with eight multiplications, and it calls no other function. The two fixed numbers and the start value are in `src/rt/hash.h`. Both the compiler and the runtime read them from there, so they calculate hashes by the same definition.

For a `str`, the program calls `anti_rt_hash_bytes` of the runtime. It reads eight bytes at a time and uses the same mix.

The seed is one number in the runtime, which is read with an atomic operation, so that threads can read it safely. `anti_rt_init` sets it before anything else. It uses `arc4random_buf`, `getrandom` or `rand_s`, depending on the operating system. If the system gives no random bytes, the seed is made from its two clocks. To use the seed, a table calls `seeded(h, seed)`. This mixes the seed, combines the result with `h` by `xor`, and mixes again. The table then sets the highest bit.

In the source of the compiler: `src/antic/sema_hash.c` and `src/antic/lower_hash.c` for the default hash, and `src/rt/hash.h` and `src/rt/hash.c` for the constants, the bytes and the seed. `hash_seed` and `seeded` are in `src/std/anti/lang.anti`.

### What it costs

In both builds, the code for the default hash is at the place of `x.hash()`. The numbers are therefore the same in a dev build and in a release build. A "scalar" is a single value, such as a number or a pointer.

| Cost | How much |
|---|---|
| The hash of a scalar | one mix: two multiplications, three shifts and three `xor`, no call |
| The hash of a struct with `n` scalar fields | `2n` mixes, no call |
| The hash of a `str` of `n` bytes | one call of `anti_rt_hash_bytes`, two mixes for every 8 bytes or part of 8, and one for the length |
| `operator fn hash` of a type | one call |
| The seed of a program | 8 bytes, set once at the start |
| Reading the seed | one call of `anti_rt_hash_seed` with one atomic load, when a map or a set reserves its first room |
| Finding a key in a map or a set | the hash of the key and two more mixes for the seed |
| Heap memory reserved | none |
| Locks | none |

You cannot switch the seed off. With `--anti.hash_seed=<n>` you give it a fixed value, but then you lose the protection. The buckets of every table are then the same in every run. Use a fixed seed only in a test that needs this.

If your type uses the default `==`, also use the default hash, because the two always agree. If your type declares its own `operator fn eq`, declare `operator fn hash` over the same parts.

### What to watch out for

For a Java programmer:

- A hash has 64 bits and no sign. The type of `x.hash()` is not `int`.
- An object of a class has no default hash, neither of its address nor of its fields, and it cannot be a key. A pointer to an object can be a key, and its address is used.
- A struct with its own `operator fn eq` but without `operator fn hash` has no hash. The compiler refuses it as a key.

For a C programmer:

- The hash of a struct uses its fields and never the unused bytes between them. Two structs with equal fields have the same hash.
- The hash of a `str` uses its bytes, but the hash of a `*byte` uses the address.

For a C++ programmer:

- A struct has a hash without extra code. With `std::hash` you would have to write a specialization.
- `x.hash()` does not use the seed. You can store hashes in a file and use them in another run.
- If you give your users a program with a fixed seed, all of them have the same buckets.

## Order and equality

### In short

`==` on two structs compares their fields. `<` works for numbers, for `char` and for `str`. To sort other values, you write a function that says which of two elements comes first, and pass it to `collection.sort_by`.

```anti
//! name: podium
import anti.collection.{List};
import anti.io;

struct Runner
{
	name: str,
	minutes: int,
	age: int,
}

fn main() -> int
{
	let runners = List<Runner> { };
	runners.push(Runner { name: "ann", minutes: 52, age: 41 });
	runners.push(Runner { name: "bob", minutes: 47, age: 29 });
	runners.push(Runner { name: "cas", minutes: 52, age: 23 });
	collection.sort_by(runners.items(), fn(a, b) {
		if a.minutes != b.minutes {
			return a.minutes < b.minutes;
		}
		return a.age < b.age;
	});
	for r in runners {
		io.println(f"{r.name} {r.minutes}");
	}
	let again = Runner { name: "bob", minutes: 47, age: 29 };
	io.println(f"bob won: {runners[0] == again}");
	return 0;
}
```

```text output
bob 47
cas 52
ann 52
bob won: true
```

The function compares the minutes first. If they are equal, it compares the ages, so `cas` comes before `ann`. The variable `again` is a separate value with the same fields as the first runner, and `==` says that the two are equal. In Java, `==` would compare two references here.

Two objects of a class are only equal if they are the same object, unless the class declares `operator fn eq`. This also applies to a list and a map.

Use `sort_by` if you need an order in one place. If your type has one natural order everywhere, declare `operator fn lt` in the struct. You can then sort it with `collection.sort`.

Cost: `==` on a struct compares one field after the other and stops at the first difference. A sort reserves no memory. It calls your function once for each comparison.

### Compared with Java, C and C++

In Java, `==` compares references, and a function of the class compares values. For the order you use `Comparable` or a `Comparator`. In C++ you write `operator==` and `operator<`, and since C++20 the compiler can write `operator<=>` for you. C compares single values, and `memcmp` compares bytes, including the unused bytes between the fields.

### All the rules

`==` compares values, and `!=` is the opposite. The rules for `==` are:

- A struct, a tuple, a `?T` and an array have a default `==`. It compares part by part, and each part with its own `==`.
- You can compare a `?T` with a normal `T`. `none` is not equal to any `T`.
- A struct can replace the default with `operator fn eq(self, o: S) -> bool` in its body.
- For a class, `==` says whether the two are the same object, unless the class declares `operator fn eq(self, o: *C) -> bool`.

`<` is built in for numbers, `char` and `str`. A struct and a class have no default order. With `operator fn lt(self, o: S) -> bool` you define `<` for a struct. For a class the parameter is `o: *C`. The compiler then also accepts `>`, `<=` and `>=`, which use the same function.

`sort` needs elements with `lt`. `sort_by` uses the function `less` that you pass to it. Both are stable, which means that equal elements keep their order. If `less` contradicts itself, for example because it always returns `true`, the order of the result is not defined. The sort still ends, and no element is lost.

```anti
//! name: orders
import anti.io;
import anti.collection.{List, Map};
import anti.text;

export struct Version
{
	major: int,
	minor: int,

	operator fn lt(self, o: Version) -> bool
	{
		if self.major != o.major {
			return self.major < o.major;
		}
		return self.minor < o.minor;
	}
}

fn newest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

export fn same(a: *Version, b: *Version) -> bool
{
	return *a == *b;
}

export fn before(a: *Version, b: *Version) -> bool
{
	return *a < *b;
}

fn main() -> int
{
	let l = List<Version> { };
	l.push(Version { major: 2, minor: 1 });
	l.push(Version { major: 1, minor: 9 });
	l.push(Version { major: 2, minor: 0 });
	collection.sort(l.items());
	let low = l.get(0) ?? Version { major: 0, minor: 0 };
	let top = newest(l[0], l[2]);
	let line = text.format(f"lowest {low.major}.{low.minor}, newest {top.major}.{top.minor}");
	io.println(line);
	delete(line);
	collection.sort_by(l.items(), fn(v: Version, w: Version) -> bool {
		return v.minor < w.minor;
	});
	let t = "";
	for v in l {
		line = text.format(f"{t} {v.major}.{v.minor}");
		if t.len > 0 {
			delete(t);
		}
		t = line;
	}
	line = text.format(f"by minor:{t}");
	io.println(line);
	delete(line);
	delete(t);

	let a = Map<str, int> { };
	let b = Map<str, int> { };
	io.println(f"two empty maps equal: {a == b}, a map and itself: {a == a}");
	return 0;
}
```

```text output
lowest 1.9, newest 2.1
by minor: 2.0 2.1 1.9
two empty maps equal: false, a map and itself: true
```

`Version` declares only `lt`, and it still has the default `==`. You can therefore use it with a generic function that needs both, which is written as `eq + lt`. The last line shows that a map is an object. `a == b` is false for two different maps, even if their entries are the same.

The compiler does not accept the programs below. This struct has no `operator fn lt`:

```anti refused
//! error: `<` is not defined on `S`. A struct or a class has no default order and declares `operator fn lt`
struct S
{
	n: int,
}

fn before(a: S, b: S) -> bool
{
	return a < b;
}
```

This struct contains a union:

```anti refused
//! error: `==` is not defined on `S`, whose field `u` has no `eq`
union U
{
	a: int,
	b: f64,
}

struct S
{
	u: U,
}

fn same(a: S, b: S) -> bool
{
	return a == b;
}
```

A union has no default `==`, because the compiler cannot know which of its fields is in use.

A slice has no `==`:

```anti refused
//! error: `==` is not defined on `[]int`
fn same(a: []int, b: []int) -> bool
{
	return a == b;
}
```

A tuple has no `<`:

```anti refused
//! error: `<` needs numeric, `char` or `str` operands, found `(int, str)`
fn before(a: (int, str), b: (int, str)) -> bool
{
	return a < b;
}
```

Two maps with different types cannot be compared:

```anti refused
//! error: the operands of `==` have the types `Map<int, str>` and `Map<int, int>`
import anti.collection.{Map};

fn same(m: *Map<int, str>, n: *Map<int, int>) -> bool
{
	return *m == *n;
}
```

### How the compiler implements it

The compiler writes the code for the default `==` directly into the function that uses it. This code makes one comparison for each part and stops at the first part that is different. The excerpt shows the function `same` of the example in a release build, as LLVM IR:

```llvm excerpt=orders target=linux-x86_64 mode=release
define internal noundef zeroext range(i8 0, 2) i8 @same(ptr
b0:
  %v1 = load i64, ptr %p0, align 8
  %v3 = load i64, ptr %p1, align 8
  %v6 = icmp eq i64 %v1, %v3
...
  %v16 = load i64, ptr %v12, align 8
  %v18 = load i64, ptr %v14, align 8
  %v21 = icmp eq i64 %v16, %v18
```

- The first two `load` lines read the field `major` of both values, and `icmp eq` compares them.
- The second pair of `load` lines and the last `icmp` do the same for `minor`, which is at offset 8. The function only gets there if the first fields were equal.

If a type has `operator fn lt`, `a < b` is a call of that function. In a dev build of `before` you see this call:

```llvm excerpt=orders target=linux-x86_64 mode=dev
  %v5 = call range(i8 0, 2) i8 (ptr, i64, i64) @orders.Version.lt(ptr %v0, i64 %v2, i64 %v4)
```

`self` is passed as the address of the left operand. The right operand has 16 bytes, and it is passed as two integers. This follows the calling convention that [chapter 5]({{% relref "05-functions" %}}) explains, which is the rule for how arguments are passed. In a release build, the code of `lt` is copied into `before`, so there is no call:

```llvm excerpt=orders target=linux-x86_64 mode=release
define internal noundef zeroext range(i8 0, 2) i8 @before(ptr
...
  %v7.not.i = icmp eq i64 %v2.i, %a0.sroa.0.0.copyload
...
  %v17.i = icmp slt i64 %v2.i, %a0.sroa.0.0.copyload
...
  %v30.i = icmp slt i64 %v23.i, %a0.sroa.2.0.copyload
```

- The three comparisons are: `major` is equal, `major` is less, and `minor` is less.
- The function reads `minor` only if the two `major` fields are equal.

`sort_by` first sorts groups of 20 elements by insertion. Then it merges two groups at a time into one that is twice as long, until everything is sorted. Each merge moves the elements inside the slice, so the sort needs no second block of memory. `sort` is `sort_by` with the `<` of the element.

In the source of the compiler: `sema_equals` and `sema_has_default` of `src/antic/sema_hash.c`, and `src/antic/lower_eq.c`. `sort` and `sort_by` are in `src/std/anti/collection.anti`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| The default `==` of a struct with `n` scalar fields | up to `n` comparisons, without a call | the same |
| `==` on objects of a class | a comparison of two addresses, or one call of its `eq` | the same, or inlined |
| `a < b` with `operator fn lt` | one call | one call, or inlined |
| `>`, `<=`, `>=` on such a type | one call of `lt` each | the same |
| `sort` of `n` elements | reserves no memory. A merge inside the slice moves elements `log n` times more often than a merge into a second block | the same |
| Heap memory reserved, atomic operations and locks | none | none |

`==` and `<` add no check in either build.

`sort` calls `operator fn lt` once for each comparison, or its code is inlined. `sort_by(s, less)` calls `less` once for each comparison, with a copy of each element. If your elements are large, sort a slice of pointers, because less data is copied.

The default `==` compares every field. If some fields are not part of what makes two values equal, declare an `operator fn eq` that leaves them out. You need this for the key of a map that also contains other data, as `Name` in "Hashing and its seed" does.

### What to watch out for

For a Java programmer:

- `==` on two structs compares the fields. On two objects of a class, it says whether they are the same object, unless the class declares `eq`. On two pointers, it always compares the addresses.
- The function that you pass to `sort_by` returns whether its first argument comes first.
- `==` on two lists says whether they are the same list. To compare the elements, write a loop.

For a C programmer:

- The default `==` compares the fields and never the unused bytes between them. This is different from `memcmp`.
- Two `str` values are compared by their bytes. A slice has no `==`, whatever the type of its elements is.

For a C++ programmer:

- `operator fn lt` gives you all four operators for order. There is no `<=>`. `==` stays the default unless you declare `eq`.
- A float field is compared with the `==` of floats. A struct that contains a NaN, the float for "not a number", is therefore not equal to itself. `0.0` and `-0.0` are equal and have the same hash.
- `sort` is stable and reserves no memory. In return, it moves elements `log n` times more often than a sort that uses a buffer.

## The cost of each operation

The tables below show the cost of every collection of `anti.collection`. The main points are:

- A list reads an element at any position directly. `push` takes as long in a long list as in a short one.
- Finding a value in a list, or removing its first element, takes longer when the list is longer.
- A map and a set need about the same number of steps to find a key, whatever their size is.

The tables use these words:

- **Bucket**: a place where a map looks for a key. The hash of the key says which bucket comes first.
- **Probe**: the search through the buckets. It starts at the first bucket, and ends when the key is found or a bucket is empty.
- **Sink**: the object that a text is written to.
- **Load**: one read of memory.
- **Amortized**: the cost is an average over many operations. One operation can cost more, for example when the collection grows.
- `n` is the number of elements.

| Collection | In memory | Growth | Read | Add | Remove | Order of a loop |
|---|---|---|---|---|---|---|
| `List<T>` | one block of `T` | starts at 8, doubles, and copies the block | `l[i]`: one copy | `push`: 1 store, amortized. `insert(i)`: moves `n - i` elements | `pop`: moves none. `remove(i)`: moves `n - i - 1` elements | by position |
| `Map<K, V>` | three blocks: entries, hashes, buckets | starts at 8, doubles, and makes a new table | 1 hash, 1 probe | 1 hash, 1 probe, 1 new entry at the end, amortized | marks the entry, moves none | order of insertion |
| `Set<T>` | the same as `Map` | the same as `Map` | 1 hash, 1 probe | the same as `Map` | the same as `Map` | order of insertion |

| Operation | Work | Heap memory reserved |
|---|---|---|
| `len` | one load | none |
| `clear` | writes the length and the record of the change. A map and a set also set their buckets to zero | none. The collection keeps its memory |
| `delete_all` | one `delete` for each element that `delete` accepts, then `clear` | none. The collection keeps its memory |
| `to_text` | a loop with one call to the runtime for each element | the text of one element, which is freed after it is written |
| `json.write` | a loop with one call to the runtime for each element | none, except when the sink grows |
| `==` | one comparison of two addresses | none |
