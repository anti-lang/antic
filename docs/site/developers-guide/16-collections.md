---
title: "Collections"
description: "The layout, the growth and the cost of each operation of List, Map and Set."
summary: "The collections of `anti.collection` with their layout and their growth, walking, hashing and its seed, order and equality, and one table with the cost of each operation, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 160
tags: [compilers, programming-languages]
keywords: [collections, List, Map, Set, iteration, hashing]
---

A program seldom knows at the start how many values it will hold. It reads lines, collects scores or counts words, and the number shows while it runs. A collection is an object that holds such values and grows with them. The module `anti.collection` has three: a `List` for a row, a `Map` for finding a value by a name, and a `Set` for telling whether a value was there before.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those six parts first if you are learning the language. The parts after them hold every rule, how the collection is built and its exact cost. The last section holds one table with the cost of each operation.

| You want to | Section |
|---|---|
| keep values in a row, add to it, sort it | [List](#list) |
| find a value by a name or a number | [Map](#map) |
| hold each value once | [Set](#set) |
| visit every element, or let `for` walk a type of your own | [Walking a collection](#walking-a-collection) |
| use a type of your own as a key | [Hashing and its seed](#hashing-and-its-seed) |
| compare two values, or put them in order | [Order and equality](#order-and-equality) |
| compare the costs | [The cost of each operation](#the-cost-of-each-operation) |

Four rules hold in the whole chapter.

- A collection is an object of a class, so nothing copies it. A function takes it as a pointer, `l: *List<int>`.
- It holds its elements by value, and reading one gives a copy. A walk follows the row of a list, and the order in which the elements were added to a map or a set.
- It takes its blocks from the heap and gives them back at its own end. A new one has no block until its first element, and `clear` keeps the blocks.
- It does not delete what its elements point at, unless an `own` field holds the collection. [Chapter 11]({{% relref "11-ownership" %}}) explains `own`.

A program names the classes it uses in the import, `import anti.collection.{List, Map};`. That import makes the name `collection` visible too, so `collection.sort` needs no second one. The module sorts slices as well.

## List

### In short

A `List<T>` is a row of values that grows as you `push`. The type between the brackets says what it holds. `l[i]` reads the element at `i`, counted from 0. `l.get(i)` gives a `?T`, which is `none` where the list has no such element. `l.len()` is the number of elements. A list, a map and a set have the function `len()`. An array, a slice and a `str` have the field `len`, without parentheses.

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

`median` gets the address of the list, so the sort changes the list of `main`. `times.items()` is the row as a slice, which `sort` puts in order in place.

An index past the end stops a dev build. The message names both numbers and a line of the library, not one of yours. Write `times.items()[i]` in place of `times[i]`, run again, and it names your line.

Who ends the list? The block of `main` does, and the memory of the numbers goes with it. A list of objects, `List<*Enemy>`, frees its row and leaves the objects alone, unless an `own` field holds the list.

Use a list when the order matters or when you add and read by position. Use an array for a few values whose number never changes, and a `Map` when you search by a name.

Cost: a list is 104 bytes and one block of the heap. The block doubles when it is full, so a thousand pushes take eight blocks in turn. `push` and `l[i]` move no other element, and `remove(0)` moves them all.

### What you know

`ArrayList` of Java holds references to objects on the heap, and `std::vector` of C++ holds the elements themselves in one block that grows by a factor. C has a pointer, a length and a capacity that the programmer keeps by hand, and `realloc`.

### The feature

`List<T>` of `anti.collection` is a sequence in one block that holds its elements by value.

`let l = List<int> { };` makes an empty list and allocates nothing. A `Map` and a `Set` are made the same way.

A collection is a class value. It lives in a `let` or a field of a class and stays there, and the end of its block frees its memory. A function takes a collection by pointer, `l: *List<int>`. A list that outlives the block is made by `alloc List<int> { }`.

| Operation | Result |
|---|---|
| `l.push(x)` | adds `x` at the end |
| `l.pop()` | takes the last element off, a `?T` |
| `l.insert(i, x)` | puts `x` before the element at `i`. `i` may be `len()` |
| `l.remove(i)` | takes the element at `i` out and gives it |
| `l[i]` | a copy of the element at `i` |
| `l[i] = x`, `l.set(i, x)` | replaces the element at `i` |
| `l.get(i)` | a `?T`, which is `none` outside the list |
| `l.len()` | the number of elements |
| `l.items()` | the elements in place, a `[]T` that is valid until the next change |
| `l.refs()` | an iterator of the addresses of the elements |
| `l.clear()` | removes every element and keeps the room |
| `f"{l}"`, `l.to_text(out)` | the elements as text, `[1, 2, 3]`. A `str` and a `char` stand in quotes, an enum as its number, an object as its own `to_text` and a pointer to an interface as `?`. The text below the table names the others |
| `json.write(out, &l)` | the elements as a JSON array into a sink, by [chapter 24]({{% relref "24-json" %}}) |
| `for x in l` | a walk of the elements |

In the text of a list, a struct prints as `{"x": 1}`, even when it has a `to_text` of its own. A tuple and a slice print as `[2, "a"]`, and an absent `?T` as `none`. An object without a `to_text` prints as the name of its class, such as `app.Enemy`. A map and a set print their elements the same way.

`collection.sort(s)` and `collection.sort_by(s, less)` sort a slice in place. The slice of a list is `l.items()`.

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

Reading gives a copy. `l[i]` and `get` copy the element, so a change to the result does not reach the list. A change in place goes through `refs()`, `items()` or `l[i] = x`.

The checker refuses the following.

```anti refused
//! error: a class value cannot be copied, pass `&x`
import anti.collection.{List};

fn twice()
{
	let a = List<int> { };
	let b = a;
}
```

A collection owns its block, so `=` between two collections would leave two owners of one block.

```anti refused
//! error: unary `&` needs a place
import anti.collection.{List};

fn inside(l: *List<int>) -> *int
{
	return &l[0];
}
```

`l[0]` is a call that gives a copy, and a copy has no address. `&l.items()[0]` is the address in the block, which the next growth frees.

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

A list of objects holds pointers, `List<*Key>`. So does a map of lists, `Map<str, *List<int>>`.

An index outside the list stops a dev build with `index out of bounds: index 5, length 2`. The line that the message names is one of `anti/collection.anti`. A release build checks nothing there, as for an array. `get` tests the index in every build and gives `none`.

The function `third` of the project `scores` reads `scores[3]` from a list of one element. `anti run` prints this on a Mac, with the path shortened:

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

Each of the last five lines is one call, the innermost first. It gives the address, the function, and the file and line where a file is known. Look at the first name with your own module in it, here `third`. Its line is the line of the mistake.

On Windows a trap names no function, and each call is an address alone. Read the list through its slice there, `scores.items()[3]`. The index then stands in your file, and the first line names it: `index out of bounds: index 3, length 1 at com/example/scores.anti:6:24`.

A collection of pointers, such as `List<*Key>`, holds the pointers and owns none of the objects. The end of its block frees the block of the list and deletes no object. Three things delete them:

- An `own` field of a class, `own all: List<*Key>`. The teardown of the object that has the field deletes each key.
- `delete_all(&l)`, which deletes the objects and leaves an empty list that stays in use.
- A `delete` of each object by the program, where something else holds the object as well.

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

An `own` field is the common one. The next program holds a list for each word, and nothing in it calls `delete`.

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

An `own` map deletes its keys too, so the keys are heap text. `text.copy` makes such a text from any other.

A function of a collection that stores its argument marks it `keep`, as `push(self, keep v: T)` does. The safety check `escaping-local` of [chapter 11]({{% relref "11-ownership" %}}) therefore refuses a reference to a local there.

```anti refused
//! error: `&n` refers to the local `n`, which ends at line
import anti.collection.{List};

fn fill(all: *List<*int>)
{
	let n = 5;
	all.push(&n);
}
```

`delete_all` takes a list, a map and a set. The teardown of an `own` field and `delete_all` delete alike. An element is deleted when its type is a pointer, a pointer to an interface, a slice or a `str`, and any other element leaves. Of a map each value and each key goes. The elements go last to first, and each one leaves the collection before its teardown runs.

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

`clear()`, `remove` and a value that `set` replaces delete nothing. On an `own` list `clear()` therefore loses the objects, and `delete_all` empties it.

`remove` of a map gives the value back and never the key. The keys of an `own` map come from `text.copy`, so the copy of the removed key is lost: nothing points to it, and nobody can delete it. For a map whose entries are removed, let the object behind the value hold its own name, and take that name as the key. The map is then a plain field, and the class deletes the values.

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

`delete(guest)` ends the name with the guest, after the entry has left the map.

The teardown of an `own` field and `delete_all` free each `str` as well, the keys of a map among them. Such a collection holds heap text alone, made with `text.copy` for a literal. A program that frees the text of a literal stops or crashes. A map with literals as keys needs no copy when a loop deletes the values alone.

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

Two elements that point at one object are deleted twice. The memory checks of `anti run` stop the program there and report a use after free in `anti_rt_delete`. A build without them may crash or go on with a damaged heap.

### How antic builds it

A `List<int>` is one object of 104 bytes.

| Offset | Field |
|---:|---|
| 0 | the pointer to the table of the class |
| 8 | the block |
| 16 | the number of elements |
| 24 | the number of elements the block has room for |
| 32 | the changes: a count of 8 bytes and the `SourceLocation` of the last change, 64 bytes |

The element at position `i` stands in slot `i` of the block.

The block grows when it is full and another element comes. The new room is the old one doubled, starting from 8. `grow` allocates the new block, copies the elements with `memmove` and frees the old block. A hundred pushes into an empty list allocate five times.

`push` of the copy for `int` in a release build:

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

- The symbol is the copy of the class for `int`. `$3c` and `$3e` are the escaped brackets, as [chapter 10]({{% relref "10-generics" %}}) describes.
- The two loads read the number of elements at offset 16 and the room at offset 24, and the compare decides whether the block grows. The growth stands behind the compare, so a `push` with room makes no call for it.
- The `store` writes the element into its slot.
- The address at offset 32 is the count of the changes, which the function raises by one. A walk compares that count, as "Walking a collection" describes.
- The `memcpy` of 64 bytes writes the place of the call into the changes. The third parameter `%p2` is a hidden argument of `push`, the `SourceLocation` of the call, passed by address.

Between the growth and the store, the function takes the block as a slice of the room, `let slots = self.all();`. Dev mode checks the index against that length. A release build has no test there, as the code above shows.

Where it lives: `List<T>` of `src/std/anti/collection.anti`, with `grow` and `note_change`, which are private to the module.

### What it costs

The counts are the same in dev and in release, apart from the checks of the last rows.

| Cost | Count |
|---|---|
| `size_of(List<int>)` | 104 |
| Bytes per element | `size_of(T)`, in one block with room for up to twice the elements |
| Heap allocations | none for a new list. One per growth, and the old block is freed |
| `push` with room | one compare, one store, two adds and a copy of 64 bytes for the place of the call |
| `pop` | no element moves |
| `insert(i, x)` and `remove(i)` | one `memmove` of the elements behind `i` |
| `l[i]` and `get` | one copy of the bytes of the element |
| `items()` and `refs()` | no copy of an element |
| `sort` and `sort_by` | no allocation. The sort is stable and merges in place |
| `clear` | the length, and the record of the change with its place of 64 bytes. The room stays |
| Calls into the runtime | `anti_rt_alloc_aligned` per growth. `to_text` and `json.write` make one call per element |
| Atomic operations and locks | none |
| Index check of `l[i]`, `set`, `insert` and `remove` | dev mode |
| Overflow checks of the arithmetic inside | dev mode |
| Copies of code | one copy of `List<T>` per element type |

A dev build checks inside a list as well, since a copy of a generic is compiled with the module that uses it.

A list reads by position and adds at the end. A removal at the front moves every element behind it. An array `[N]T` or a slice from `alloc [n]T` has no header of 104 bytes, no record of changes and no walk check. A buffer whose size never changes needs none of them.

### Pitfalls

For a Java programmer:

- A `List<Point>` holds the points themselves and no references. `l[i]` gives a copy, and a change to the copy is lost.
- A `List<*Key>` holds references and frees none of the objects. No collector frees them either.
- A `for` over a list that the body changes stops a dev build with a message. A release build goes on over the new state.

For a C programmer:

- The slice of `items()` and the pointers of `refs()` point into the block. A `push` that grows the list frees that block.
- A release build does not check `l[i]`. `get(i)` checks in every build.
- `f"{l}"` leaves no text that the program frees.

For a C++ programmer:

- `auto b = a;` has no counterpart. `let b = a;` is refused.
- `l[i]` is no reference. `l[i].x = 1` is refused, and a walk of `l.refs()` changes the elements.
- Growth moves every element, and no element address is stable.

## Map

### In short

A `Map<K, V>` holds pairs of a key and a value and finds the value by the key. `m.set(key, value)` writes one, and `m.get(key)` gives a `?V`, which is `none` for a key that the map does not hold. Java calls it a `HashMap` and Python a `dict`.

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

The `else` of the `let` runs when the map does not hold the order, and `continue` goes on with the next one. The second `set` of `tea` replaced its value and kept its place. A map walks in the order in which the keys were added, on every run.

`prices.get(order) ?? 0` gives a value for a missing key in one line. A map has no `prices["tea"]`, so a program always says what a missing key means.

A key of type `str` is a view, and the map does not copy its text. A literal lives for the whole run. A key that the program builds or reads is copied with `text.copy` when its text ends before the map.

Use a map to find something by a key. For pairs that a program only walks and never looks up, a `List` of structs takes one block in place of three.

Cost: a map is 144 bytes and three blocks of the heap. A lookup hashes the key once and compares a few numbers, whatever the size of the map.

### What you know

`HashMap` of Java walks in an order that depends on the hashes, and `LinkedHashMap` keeps insertion order with a linked list beside the table. `std::unordered_map` of C++ allocates one node per entry. C has no map, and a program writes its table by hand or takes a library.

### The feature

`Map<K, V>` of `anti.collection` walks its entries in the order their keys were first added, on every run and every machine. It finds a key by its hash. The key type needs `==` and `hash`. Numbers, `bool`, `char`, `str`, enums, pointers, and the tuples and structs of them have both by default. "Hashing and its seed" below gives the rule for every type.

| Operation | Result |
|---|---|
| `Map<K, V> { }` | an empty map |
| `m.get(k)` | a `?V`, a copy of the value under `k` |
| `m.has(k)` | whether the map holds `k` |
| `m.set(k, v)` | writes `v` under `k` and replaces the value there |
| `m.remove(k)` | removes the entry and gives its value as a `?V` |
| `m.len()` | the number of entries |
| `m.clear()` | removes every entry and keeps the room |
| `m.keys()`, `m.values()` | iterators over copies of the keys and of the values |
| `f"{m}"`, `m.to_text(out)` | the entries as text, `{"Ann": 41, "Bob": 29}` |
| `json.write(out, &m)` | an object for keys of `str`, and an array of pairs for any other |
| `for (k, v) in m` | a walk of the entries, as copies |

A map has no `[]`. A value changes by `set`, and `m.set(k, (m.get(k) ?? 0) + 1)` counts. A `set` of a key that is there may stand in a `for` over the map, since the size stays.

A key that is removed and added again goes to the end of the order. A replaced value keeps its place.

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

A map has no order but the one of its keys. A program that wants the largest value first copies the entries into a list and sorts that.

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

The three words that stand twice keep the order of the map, since the sort is stable. The parts of `text.split` are views of `line`, so the keys stay valid after `delete(words)`.

The checker refuses the following.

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

A union has no default `==`, so it is no key.

```anti refused
//! error: `Map` takes 2 type arguments, found 1
import anti.collection.{Map};

fn make()
{
	let m = Map<int> { };
}
```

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

```anti refused
//! error: the operands of `==` have the types `List<int>` and `Map<int, int>`
import anti.collection.{List, Map};

fn same(l: *List<int>, m: *Map<int, int>) -> bool
{
	return *l == *m;
}
```

### How antic builds it

A `Map<K, V>` holds a table of its entries. The room of the table is three blocks.

| Block | Contents | Bytes |
|---|---|---|
| Entries | the keys with their values, in the order they were added | the room times `size_of((K, V))` |
| Hashes | the marked hash of each entry, or 0 for a removed one | the room times 8 |
| Buckets | two words per bucket: the marked hash and the position of the entry | the buckets times 16 |

The first room holds 8 entries. The number of buckets is a power of two, at least 16 and at least twice the room. A lookup probes the buckets from `hash & (buckets - 1)` in steps of one and compares the stored hash before it compares the key. A walk reads the entries in order and passes over the removed ones.

A removed entry keeps its position with a hash of 0, and its bucket is marked removed. No other entry moves, so the order stays. The room is rebuilt when it is full. It is rebuilt in the same size when a quarter of it holds removed entries, and in twice the size otherwise.

A marked hash is the hash of the key mixed with the seed of the map, with the top bit set. The top bit keeps it apart from 0, an empty bucket, and from 1, a removed one. The map reads the seed once, when it takes its first room.

The object of a map is 144 bytes: the table pointer, eight fields of 8 bytes and the 72 bytes of the changes.

A lookup mixes three times: the key, the seed, and the two together. That is six multiplies for an `int` key. The test of a bucket compares the marked hash, and only a bucket with an equal one reaches the compare of the keys. An empty bucket ends the probe.

Where it lives: `Map<K, V>` of `src/std/anti/collection.anti`. `Table<E>` holds `position`, `append`, `place`, `forget`, `make_room` and `rebuild`. `seeded` of `src/std/anti/lang.anti` mixes a hash with a seed.

### What it costs

The counts are the same in dev and in release, apart from the checks of dev mode in the arithmetic.

| Cost | Count |
|---|---|
| `size_of(Map<int, int>)` | 144 |
| Bytes per entry of room | `size_of((K, V))` and 8, and at least 32 for its two buckets. 56 for `Map<int, int>` |
| Heap allocations | none for a new map. Three blocks per growth, and the old ones are freed. No allocation per entry |
| Growth | by doubling, from a room of 8. Every entry moves into the new block, in its order |
| `get`, `has`, `set`, `remove` | one hash of the key, two mixes for the seed, one probe. `get`, `has` and `remove` of an empty map hash nothing |
| The probe | one compare of 8 bytes per bucket passed, and one compare of the keys per bucket with an equal hash |
| `set` of a new key | a second probe for a free bucket, a copy of the key and the value, and a copy of 64 bytes for the place of the call |
| `remove` | marks the entry and its bucket. No entry moves |
| A walk | every entry written, removed ones included |
| Calls into the runtime | three of `anti_rt_alloc_aligned` per growth, `anti_rt_hash_seed` at the first room, and `anti_rt_hash_bytes` per hash of a `str` key |
| Atomic operations | one load, inside `anti_rt_hash_seed` |
| Locks | none |
| Copies of code | one copy of the map and its table per pair of `K` and `V` |

A walk passes over every entry ever written, removed ones included, until the next rebuild. It gives the same order on every run, which a program that writes its output or a test needs.

### Pitfalls

For a Java programmer:

- `m.get(k)` gives a `?V` and never a null reference. `m.get(k) ?? 0` names the value for a missing key.
- `set` is `put` and gives nothing back.
- A `Map` keeps the order of insertion, as `LinkedHashMap` does.

For a C programmer:

- A `str` key is copied as a view of two words. The map does not copy the bytes, so the text must outlive the entry.
- The value `get` gives is a copy, and `set` writes it back.

For a C++ programmer:

- No `operator[]` exists, and no lookup inserts a default value.
- No pointer and no reference to an entry leaves the map. A growth moves every entry.
- `==` of two maps compares the two objects by identity.

## Set

### In short

A `Set<T>` holds each value once. `s.add(x)` gives `true` when `x` is new and `false` when the set holds it already. `s.has(x)` asks without adding.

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

One call of `add` both asks and adds. The set prints its elements in the order in which they came.

Use a set to drop duplicates or to remember what a program has handled. Use a `Map` when something belongs to each value, such as a count.

Cost: as a map without the values. An `add`, a `has` and a `remove` hash the element once each.

### What you know

`HashSet` and `LinkedHashSet` of Java are maps without values. `std::unordered_set` of C++ allocates a node per element. C has tables written by hand.

### The feature

`Set<T>` of `anti.collection` holds each element once and keeps the order of insertion. It stands on the table of the map.

| Operation | Result |
|---|---|
| `Set<T> { }` | an empty set |
| `s.add(x)` | adds `x` and gives `true`. Gives `false` when the set holds it already |
| `s.remove(x)` | removes `x`, and gives `false` when the set does not hold it |
| `s.has(x)` | whether the set holds `x` |
| `s.len()`, `s.clear()`, `f"{s}"`, `json.write(out, &s)` | as for a list |

The element type needs `==` and `hash`, as the key of a map does. A walk gives copies, and an element of a set never changes in place.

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

The checker refuses the following.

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

### How antic builds it

A `Set<T>` has the blocks, the growth and the probe of a map, with the element in the place of the key and its value.

Where it lives: `Set<T>` of `src/std/anti/collection.anti`, on the table of the map.

### What it costs

| Cost | Count |
|---|---|
| `size_of(Set<int>)` | 144 |
| Bytes per element of room | `size_of(T)` and 8, and at least 32 for its two buckets |
| `add`, `remove`, `has` | one hash, two mixes for the seed, one probe. `remove` and `has` of an empty set hash nothing |
| Heap allocations | none for a new set. Three blocks per growth, and the old ones are freed |
| Atomic operations and locks | one atomic load at the first room, for the seed |
| Checks | none of its own. The checks of dev mode stand in the arithmetic |
| Copies of code | one copy per element type |

### Pitfalls

For a Java programmer:

- No operation combines two sets. A walk of one with `has` of the other does it, as the example shows.

For a C programmer:

- A `Set<str>` compares the bytes of the texts and stores the views. The bytes must outlive the set.

For a C++ programmer:

- `remove` and `add` replace an element.
- `==` of two `Set<T>` values compares the two objects by identity.

## Walking a collection

### In short

`for x in c` visits every element of a collection and gives you a copy of each. To change the elements of a list, walk `l.refs()`, which gives the address of each one. Over a map, `for (k, v) in m` gives the key and the value. The parentheses stand there because a map gives one pair per turn, a tuple. `for i, x in a` without them gives the index and the element of an array or a slice, and of a list through `l.items()`.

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

The first loop changes the workers in the list. The same loop over `workers` would change copies, and the compiler refuses an assignment to `w` there.

Do not `push` to a collection or `remove` from it inside a loop over it. A dev build stops with the line of the change, and a release build goes on with old memory. Collect what must go in a second list, and change the first one after the loop.

A type of your own can stand in a `for` as well. It declares `operator fn iter` or `operator fn next`, as this section shows below.

Cost: a walk allocates nothing. `for x in c` copies each element, and `refs()` copies none.

### What you know

`for (T x : c)` of Java calls `iterator()`, `hasNext()` and `next()`, and a change during the loop throws `ConcurrentModificationException`. The range `for` of C++ calls `begin()` and `end()`, and a change that moves the elements leaves the iterators dangling without a message. C walks with an index or a pointer.

### The feature

`for` walks a range, a slice, an array, a collection or an iterator. [Chapter 4]({{% relref "04-flow" %}}) holds the loop itself. This section holds what a collection adds.

| Form | What the body receives |
|---|---|
| `for x in c` | a copy of each element. The body may not assign to `x` |
| `for p in l.refs()` | the address of each element of a list |
| `for (k, v) in m` | a copy of each key and of each value of a map |
| `for k in m.keys()`, `for v in m.values()` | copies of the keys, and of the values |

A type is walked through two hooks. `operator fn iter` gives an iterator. `operator fn next` of the iterator gives the next element as a `?T`, or its address as a `?*T`, and `none` after the last. A type with `next` is an iterator, and a `for` over a type with `iter` walks the iterator it gives. An iterator is a struct that `iter` returns by value, or an object that `iter` returns by its address, as a `*W`.

A `for` binds what `next` gives inside its `?`. `for x in &c` is refused over a collection and an iterator, since the iterator itself says whether it gives a copy or an address.

A dev build stops the program when a collection changes while a `for` walks it. The message names the loop and the place of the change: `` trap: `l` was changed while `for` walked it: changed at app.anti:10 at app.anti:9:2 ``. A release build makes no such test.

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

`Row` gives an iterator of addresses, so `*c += 2` reaches its cells. `it` stays usable after its first `next`, which is the form for a walk that a program takes step by step.

The checker refuses the following.

```anti refused
//! error: `for i, x` binds the index and the element of a slice or an array, write `for i, x in l.items()`
import anti.collection.{List};

fn numbered(l: *List<int>)
{
	for i, x in l {
	}
}
```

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

### How antic builds it

The checker turns `for x in c` into two calls: `c.iter()` once before the loop, and `next()` before each turn. The iterator is a hidden local of the frame, and no walk of a collection allocates.

The iterator of a list is a `ListWalk<T>` of 40 bytes. It holds a `Watch`, the elements of the list as a slice, as they were when the loop began, and a position. A `Watch` is a pointer to the changes of the collection and the count of changes it saw when the walk began.

Every operation that changes the size of a collection raises the count of its changes and writes its place there. In a dev build the test of the loop compares the two counts before each `next()`.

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

- The first compare is the walk check. Its operands are the count of the list and the count in the `Watch` of the iterator.
- The indirect call is `iter`, dispatched through the table of the list. It writes the 40 bytes of the iterator into the frame.
- `anti_rt_walk_changed` prints the message and ends the program. Its arguments are the text that names the loop, and the file and the line of the last change.
- The call of `next` gives a `?int` in two registers, and the last compare tests its flag.

A release build drops the compare and the call of `anti_rt_walk_changed`, with the other checks of dev mode. The whole-program pass replaces the dispatch of `iter` by a direct call, and opt inlines the two functions into the loop.

A walk of a `Map` steps over the entries in order and passes over the removed ones.

Where it lives: `sema_iterate` and `watch_changes` of `src/antic/sema_expr.c`, `lower_for_hooks` and `walk_check` of `src/antic/lower_stmt.c`, and `anti_rt_walk_changed` of `src/rt/check.c`. `ListWalk<T>` and `MapWalk<K, V>` stand in `src/std/anti/collection.anti`. `Changes` and `Watch` stand in `src/std/anti/lang.anti`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of the iterator of a list, in the frame | 40 | 40, or none after inlining |
| Bytes of the changes in every collection | 72 | 72 |
| Heap allocations of a walk | none | the same |
| Calls per element | `next()` | none after inlining |
| The call of `iter` | one dispatch through the table | one direct call, or none after inlining |
| The walk check | one compare per turn | none |
| `for x in c` | one copy of the element per turn | the same |
| `for p in l.refs()` | no copy | no copy |
| Every `push`, `pop`, `add` and `remove` | one add, and a copy of 64 bytes for the place of the change | the same |
| Atomic operations and locks | none | none |

A release build does not hold the walk check. Without it, a loop over a collection that the body grows reads the block the list had when the loop began. That block is freed by the growth.

The record of the changes is paid in every build, since the fields and the stores stand in the library code. A release build writes the place of each change and never reads it.

`refs()` copies nothing and is the form for elements of many bytes. A loop `for i in 0..l.len()` that reads `l[i]` calls `index` per turn, copies the element and checks the index in dev mode. `items()` gives the whole block of a list as one `[]T`, which a loop over a slice reads.

### Pitfalls

For a Java programmer:

- A release build has no `ConcurrentModificationException`. The check is a tool of dev mode.
- The check sees every operation that adds or removes. `l[i] = x` inside a `for` over `l` passes, and so does `m.set` of a key that the map holds.
- `for x in c` copies each element. For a struct of 200 bytes that is 200 bytes per turn, and `refs()` copies nothing.

For a C programmer:

- The loop has no index. `for i, x in s` exists for a slice and an array, and `items()` gives a list as a slice.
- An address that `refs()` gives points into the block and is valid until the list changes.

For a C++ programmer:

- No `begin()` and `end()` pair exists. An iterator knows its own end, and `next()` gives `none` there.
- A `for` over a set gives copies. The element is the key of its slot, and a change would move it.

## Hashing and its seed

### In short

A hash is a number that is worked out from a value. Equal values give equal hashes, so a map uses it to find the place of a key without a search. You need to know about it when a type of your own is a key. A struct of numbers and texts works as a key without a line of code.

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

Two places are the same key when their `x` and their `y` are equal. A struct that declares its own `operator fn eq` must declare `operator fn hash` as well, over the same fields.

The collections mix a number into each hash that differs from run to run, the seed. It keeps a stranger from choosing keys that make a map slow. The order of a walk never depends on it.

Cost: a hash of a number takes two multiplies. The hash of a struct takes four for each number in it, and that of a text reads all its bytes.

### What you know

Every Java object has `hashCode()`, an `int` of 32 bits, and `String.hashCode()` is the same on every run. C++ has `std::hash<T>` for the built-in types and none for a struct until the program writes one. C has no hash. An attacker who knows the hash of a server's table can pick keys that all land in one bucket.

### The feature

`x.hash()` gives a `u64`. The hash of a value is the same on every run and on every target.

| Type | Hash |
|---|---|
| An integer, a `bool`, a `char`, a float, an enum, a pointer, a function value | the 64 bits of the value through one mixing function |
| A `str` | the bytes, eight at a time |
| A struct, a tuple, an array | the parts in order, each mixed into the hash so far. An array of bytes hashes as a `str` does |
| A `?T` | one fixed number for `none`, and otherwise the hash of the value mixed into that number |
| A class value | what its `operator fn hash` gives |

The two zeros of a float, `0.0` and `-0.0`, are equal and hash alike. `p.hash()` on a pointer to a type with an `operator fn hash` calls that function. A pointer that is a key of a map or an element of a set hashes by its address.

A struct replaces the default with `operator fn hash(self) -> u64` in its body. Two values that are equal must hash alike. A struct that gives `eq` therefore has no default hash, and a type of the program that is a key gives both. A class has a hash only when it gives `operator fn hash`, and a collection has none. A slice and a union have none either, and neither has a value with such a part.

The hashing collections do not use `x.hash()` as it is. Each mixes it with a seed, a `u64` that the runtime draws from the random source of the system when the program starts. `lang.hash_seed()` gives the seed. A collection reads it once, when it takes its first room.

The option `--anti.hash_seed=<n>` of every program fixes the seed. A test that needs the same buckets on every run passes it. [Chapter 15]({{% relref "15-runtime-options" %}}) holds the options of the runtime.

The seed decides the buckets and never the order a program sees. A `Map` walks in insertion order.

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

The program prints the same number for `7.hash()` under every seed, since the seed enters in the collection and not in `hash`.

The checker refuses the following.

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

### How antic builds it

antic writes the default hash inline, from the type. A scalar goes through the finalizer of MurmurHash3. It is a shift by 33 and an `xor`, a multiply, the same again with a second multiplier, and a last shift and `xor`. A value of parts starts at the offset basis of FNV-1a. It takes each part as the mix of the hash so far `xor` the hash of the part.

The hash of a `Point` of two `int` fields in a release build:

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

- The first load reads `x`.
- The lines up to `%0` are one mix: shift, `xor`, multiply by `0xff51afd7ed558ccd`, shift, `xor`, multiply by `0xc4ceb9fe1a85ec53`, shift, `xor`. LLVM prints the two multipliers as signed numbers.
- The `xor` with -3750763034362895579 folds that hash into the start value `0xcbf29ce484222325`. A second mix follows.
- The second load reads `y`, which takes two more mixes.

The function is four mixes, eight multiplies, and no call. The two constants and the start value stand in `src/rt/hash.h`, which antic and the runtime both read. Text hashed by the runtime and a value hashed inline therefore follow one definition.

A `str` is hashed by `anti_rt_hash_bytes` of the runtime, which takes eight bytes at a time through the same mix.

The seed is one atomic word of the runtime. `anti_rt_init` fills it first, from `arc4random_buf`, `getrandom` or `rand_s` by the platform. A system that gives no random bytes gets a seed from its two clocks. A table computes `seeded(h, seed)`, which is the mix of `h` `xor` the mix of the seed, and sets the top bit.

Where it lives: `src/antic/sema_hash.c` and `src/antic/lower_hash.c` for the default, `src/rt/hash.h` and `src/rt/hash.c` for the constants, the bytes and the seed, and `hash_seed` and `seeded` of `src/std/anti/lang.anti`.

### What it costs

antic writes the default hash at the place of `x.hash()` in both modes, so the counts are the same in dev and in release.

| Cost | Count |
|---|---|
| The hash of a scalar | one mix: two multiplies, three shifts and three `xor`, no call |
| The hash of a struct of `n` scalar fields | `2n` mixes, no call |
| The hash of a `str` of `n` bytes | one call of `anti_rt_hash_bytes`, two mixes per 8 bytes or part of 8, and one for the length |
| `operator fn hash` of a type | one call |
| The seed of a program | 8 bytes, drawn once at start |
| Reading the seed | one call of `anti_rt_hash_seed` with one atomic load, when a hashing collection takes its first room |
| A lookup in a hashing collection | the hash of the key and two more mixes for the seed |
| Heap allocations | none |
| Locks | none |

No option turns the seed off. `--anti.hash_seed=<n>` fixes it and gives up the protection: the buckets of every table are then the same on every run.

The default hash is the choice for a type whose `==` is the default, since the two agree by construction. A type with an `operator fn eq` of its own declares `operator fn hash` over the same parts. A fixed seed belongs in a test that needs the same buckets on every run.

### Pitfalls

For a Java programmer:

- A hash is 64 bits and unsigned. `x.hash()` is no `int`.
- A class has no hash of its identity and none of its fields, and no class value is a key. A pointer to an object is one, by its address.
- A struct with an `operator fn eq` and no `operator fn hash` has no hash, and the checker refuses it as a key.

For a C programmer:

- The hash of a struct reads its fields and never its padding. Two structs with equal fields hash alike.
- The hash of a `str` reads the bytes, and the hash of a `*byte` reads the address.

For a C++ programmer:

- A struct has a hash without a line of code. `std::hash` needs a specialization for it.
- `x.hash()` is not seeded. A program that stores hashes in a file may read them back in another run.
- A fixed seed in production gives every user of the program the same buckets.

## Order and equality

### In short

`==` of two structs compares their fields. `<` works on numbers, on `char` and on `str`. To sort anything else, say which of two elements comes first, in a function that you give to `collection.sort_by`.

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

The function compares the minutes first and the age when the minutes are equal. `again` is a second value with the same fields, so `==` holds. In Java `==` would compare two references there.

Two objects of a class are equal only when they are one object, unless the class declares `operator fn eq`. That holds for a list and a map too.

Use `sort_by` for an order that one place needs. Declare `operator fn lt` in the struct when the type has one order everywhere, and `collection.sort` then takes it.

Cost: `==` of a struct compares field after field and stops at the first difference. A sort takes no memory, and it calls your function once per comparison.

### What you know

Java compares references with `==` and values with a function of the class, and orders with `Comparable` or a `Comparator`. C++ has `operator==` and `operator<` that the program writes, and since C++20 a defaulted `operator<=>`. C compares scalars, and `memcmp` compares bytes with the padding.

### The feature

`==` compares values. It has a default on a struct, a tuple, a `?T` and an array. The default compares part by part, each part by its own `==`. A `?T` compares with a plain `T` too, and `none` is equal to no `T`. `!=` is its negation. A struct replaces the default with `operator fn eq(self, o: S) -> bool` in its body. A class compares by identity unless it gives `operator fn eq(self, o: *C) -> bool`.

`<` is built in for the numbers, `char` and `str`. A struct and a class have no default order. `operator fn lt(self, o: S) -> bool` gives a struct `<`, and a class takes `o: *C`, and `>`, `<=` and `>=` follow from it.

`sort` asks for `lt` on the element, and `sort_by` takes a function `less` in its place. Both are stable: elements that are equal keep their order. A `less` that contradicts itself, such as one that always gives `true`, leaves the elements in some order. The sort still ends, and no element is lost.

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

`Version` declares `lt` alone. Its `==` is the default, so it meets `eq + lt`. A map is an object, so `a == b` is false for two maps with the same entries.

The checker refuses the following.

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

A union has no default `==`, since nothing says which of its fields holds the value.

```anti refused
//! error: `==` is not defined on `[]int`
fn same(a: []int, b: []int) -> bool
{
	return a == b;
}
```

```anti refused
//! error: `<` needs numeric, `char` or `str` operands, found `(int, str)`
fn before(a: (int, str), b: (int, str)) -> bool
{
	return a < b;
}
```

```anti refused
//! error: the operands of `==` have the types `Map<int, str>` and `Map<int, int>`
import anti.collection.{Map};

fn same(m: *Map<int, str>, n: *Map<int, int>) -> bool
{
	return *m == *n;
}
```

### How antic builds it

The default `==` is code of the function that uses it. antic writes one compare per part and leaves at the first part that differs. `same` of the example in a release build:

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

- The first two loads and the compare are the field `major` of both values.
- The second pair of loads and the compare are `minor`, at offset 8. The function reaches them only when the first compare held.

`a < b` on a type with `operator fn lt` is a call of that function. A dev build of `before` holds it as a call:

```llvm excerpt=orders target=linux-x86_64 mode=dev
  %v5 = call range(i8 0, 2) i8 (ptr, i64, i64) @orders.Version.lt(ptr %v0, i64 %v2, i64 %v4)
```

`self` is the address of the left operand, and the right one of 16 bytes passes as two integers, by the calling convention of [chapter 5]({{% relref "05-functions" %}}). A release build inlines `lt` into `before`:

```llvm excerpt=orders target=linux-x86_64 mode=release
define internal noundef zeroext range(i8 0, 2) i8 @before(ptr
...
  %v7.not.i = icmp eq i64 %v2.i, %a0.sroa.0.0.copyload
...
  %v17.i = icmp slt i64 %v2.i, %a0.sroa.0.0.copyload
...
  %v30.i = icmp slt i64 %v23.i, %a0.sroa.2.0.copyload
```

- The three compares are `major` equal, `major` less and `minor` less.
- `minor` is read only when the two `major` fields are equal.

`sort_by` sorts runs of 20 elements by insertion and merges runs that double in length. Each merge works in place by rotations, so the sort takes no second block. `sort` is `sort_by` with the `<` of the element.

Where it lives: `sema_equals` and `sema_has_default` of `src/antic/sema_hash.c`, and `src/antic/lower_eq.c`. `sort` and `sort_by` stand in `src/std/anti/collection.anti`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| The default `==` of a struct of `n` scalar fields | up to `n` compares, inline | the same |
| `==` of a class value | a compare of two addresses, or one call of its `eq` | the same, or inlined |
| `a < b` with `operator fn lt` | one call | one call, or inlined |
| `>`, `<=`, `>=` on such a type | one call of `lt` each | the same |
| `sort` of `n` elements | no allocation. A merge in place takes a factor of `log n` more moves than a merge into a second block | the same |
| Heap allocations, atomic operations and locks | none | none |

`==` and `<` insert no check in either mode.

`sort` of a type with `operator fn lt` calls `lt` once per compare, or inlines it. `sort_by(s, less)` calls `less` once per compare, with a copy of each element. A slice of pointers sorts elements of many bytes with less copying. The default `==` compares every field. An `operator fn eq` compares the parts that make the value, and a key of a map that carries data beside its key declares one, as `Name` of "Hashing and its seed" does.

### Pitfalls

For a Java programmer:

- `==` on two structs compares the fields. Two class values compare by identity unless the class gives `eq`, and two pointers always do.
- `sort_by` takes the comparison as a function that says whether its first argument comes first.
- A collection compares by identity. A program that compares the elements of two lists walks them.

For a C programmer:

- The default `==` compares field by field and never the padding, so it differs from `memcmp`.
- Two `str` values compare by their bytes. A slice has no `==`, whatever its elements are.

For a C++ programmer:

- `operator fn lt` gives all four order operators. No `<=>` exists, and `==` stays the default unless `eq` is declared.
- A float field compares by `==` of floats. A struct that holds a NaN is not equal to itself, and `0.0` and `-0.0` are equal and hash alike.
- `sort` is stable and allocates nothing. It is slower by a factor of `log n` in its moves than a sort with a buffer.

## The cost of each operation

The table holds every collection of `anti.collection`. In short: a list reads any position at once, and `push` is as quick in a long list as in a short one. To find a value in a list, or to take out its first element, takes longer as the list grows. A map and a set find a key in about the same number of steps, whatever their size.

Some words of the tables need an explanation. A **bucket** is a place that a map looks at for a key, and the hash of the key says which one comes first. A **probe** is that search, from the first bucket on until the key is found or a bucket is empty. A **sink** is what a text is written into. A load is one read of memory. A count that holds on average over a run of operations is marked "amortized". `n` is the count of elements.

| Collection | Layout | Growth | Read | Add | Remove | Walk |
|---|---|---|---|---|---|---|
| `List<T>` | one block of `T` | doubles from 8 and copies the block | `l[i]`: one copy | `push`: 1 store, amortized. `insert(i)`: moves `n - i` | `pop`: none moved. `remove(i)`: moves `n - i` | in order |
| `Map<K, V>` | three blocks: entries, hashes, buckets | doubles from 8 and rebuilds | 1 hash, 1 probe | 1 hash, 1 probe, 1 append, amortized | marks the entry, none moved | insertion order |
| `Set<T>` | as `Map` | as `Map` | 1 hash, 1 probe | as `Map` | as `Map` | insertion order |

| Operation | Work | Allocations |
|---|---|---|
| `len` | one load | none |
| `clear` | the length and the record of the change. A map and a set zero the buckets as well | none. The room stays |
| `delete_all` | one `delete` per element that `delete` takes, then `clear` | none. The room stays |
| `to_text` | a walk and one call of the runtime per element | the text of one element, freed when it is written |
| `json.write` | a walk and one call of the runtime per element | none but the growth of the sink |
| `==` | one compare of two addresses | none |
