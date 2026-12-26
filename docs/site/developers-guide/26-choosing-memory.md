---
title: "Choosing memory"
description: "Which form of memory to take for which problem: locals, fields, alloc, own, lists, an `Arena` and pools, with counted examples."
summary: "Two questions that lead to a form, tried on eight cases, one section per form with its cost and its limits, six problems solved in two or three ways with counted allocations, one owner for a thing with several users, loops that allocate nothing, and the common mistakes."
date: 2026-12-26T09:00:00+01:00
lastmod: 2026-12-26T09:00:00+01:00
draft: true
weight: 260
tags: [compilers, programming-languages]
keywords: [memory, alloc, own, List, Arena, pool, allocation]
---

You are about to write a `let`, an `alloc` or a `List`, and you wonder which. This chapter answers that. [Chapter 25]({{% relref "25-memory-model" %}}) explains how memory works: the frame, the heap, the memory of the whole run, and when each thing ends. Here you choose.

## Two questions

Ask two things about what you want to store. **What shape is it?** The answer is a type. **Who holds it, and for how long?** The answer is a place. The two go together freely. A `List<str>` may stand in a `let`, in a field or behind an `alloc`.

### The shape

Go down the table and stop at the first line that fits.

| What you have | The shape | Section |
|---|---|---|
| things that appear and end many times a second | a pool: a row made up front, and a count | [Things that come and go](#things-that-come-and-go) |
| things that lead to each other: a tree, a family | one object for each, with pointers between them | [A tree](#a-tree) |
| values that you find by a key | a `Map`, or a `Set` for keys alone | [A collection](#a-collection) |
| only the last hundred of a row that goes on | a ring: a row of fixed length and a count | [The last ones of a row](#the-last-ones-of-a-row) |
| a row that grows | a `List` | [A collection](#a-collection) |
| one text, or the parts of one text that you already have | a `str`, a `[]str` or a `text.Builder` | [Texts](#texts) |
| a row whose length you learn once, while the program runs | `alloc [n]T` | [A row of a computed length](#a-row-of-a-computed-length) |
| a short row whose length you know while you write | an array `[N]T` | [An array in the frame](#an-array-in-the-frame) |
| one thing | its own type, `T` | |

### The holder

Go down this table in the same way.

| Who uses it | Where it goes | Section |
|---|---|---|
| two threads or more | an `Atomic` for one number, a `Locked` for data that all of them change, a `Channel` for jobs handed from one to another. Each comes from `alloc` | [Things that threads share](#things-that-threads-share) |
| two objects or more, which store its address | with one owner. The others hold a plain pointer | [One object, several users](#one-object-several-users) |
| functions all over the program | in an object that `main` makes and passes on. One number, one flag or a small struct of numbers may be a module variable | [Something the whole program uses](#something-the-whole-program-uses) |
| one object, as long as that object lives | in a field. An `own` field when it may be absent or replaced | [An inline field](#an-inline-field), [An own field](#an-own-field) |
| the caller of the function that makes it | in the `return`: a number, a struct, a new text, or the pointer of an `alloc` | [Texts](#texts), [An object from alloc](#an-object-from-alloc) |
| one function, and those it calls | in a `let` | [A local](#a-local) |

The second line needs a choice of yours. **Ask who decides that the thing is gone.** That one is the owner.

### Eight cases

| The case | Its shape | Who holds it | What you write |
|---|---|---|---|
| lines of a file, sorted and printed | parts of a text | one function | the bytes and `text.split` in two `let`, each with `defer delete` |
| enemies that appear and die 50 times a second | many that come and go | one object, the game | a field with a pool |
| settings read from a file | one thing | the whole program | `let settings = Settings(path) catch fatal;` in `main`, then `&settings` to each function |
| an image that three windows show | one thing | three objects | `own image: *Image` in the program object, which comes from `alloc`, and `?*Image` in each window |
| a family tree, also with two parents | things that lead to each other | several objects | `own all: List<*Person>` in one object, and plain pointers between the persons |
| a counter of eight threads | one thing | threads | `alloc thread.Atomic<int> { }` |
| a text that a function returns | a text | the caller | `return text.format(f"...");`, and the caller deletes it |
| a buffer used in each turn of a loop | a text | one function | a `text.Builder` in a `let` above the loop, `clear()` in each turn |

Two forms stand outside the tables. A [`mem.Arena`](#memarena) holds many small copies that all end together. [Memory that C gave](#memory-that-c-gave) goes back to C.

How many there will be matters too. One allocation is nothing to think about. One per element of a million is.

## The forms

### A local

Use a `let` for everything that one block needs: a number, a struct, a list you fill and read, an object with a `destruct`. This is the normal case, also for objects of a class.

```anti
//! name: ticket
import anti.collection.{List};
import anti.io;

struct Item { name: str, cents: int }

fn main() -> int
{
	let items = List<Item> { };
	items.push(Item { name: "tea", cents: 180 });
	items.push(Item { name: "cake", cents: 350 });
	let sum = 0;
	for item in items {
		sum += item.cents;
	}
	io.println(f"{items.len()} items, {sum} cents");
	return 0;
}
```

```text output
2 items, 530 cents
```

`items`, `sum` and `item` are locals. The list gives its block back at the end of `main`, and no line says so.

- **Cost.** Nothing for the local itself. The list takes one block when the first item comes.
- **Not when** the thing must outlive the block, or when a `keep` parameter wants its address. The compiler refuses both.
- **When you outgrow it.** To hand a struct to the caller, return it. To hand out an object of a class, make it with [`alloc`](#an-object-from-alloc). Or let the caller make the object and pass its address: `fn fill(items: *List<Item>)`. That last form allocates least, and the caller keeps the choice.

### An array in the frame

Use `[N]T` for a few values whose number you know while you write, such as the days of a week.

```anti
//! name: week
import anti.io;

fn warmest(days: []int) -> int
{
	let best = 0;
	for i, degrees in days {
		if degrees > days[best] {
			best = i;
		}
	}
	return best;
}

fn main() -> int
{
	let week = [12, 14, 13, 17, 15, 11, 9];
	let day = warmest(week[0..week.len]);
	io.println(f"day {day + 1} with {week[day]} degrees");
	return 0;
}
```

```text output
day 4 with 17 degrees
```

`warmest` takes a slice, so it works for a row of any length and copies no element.

- **Cost.** None beyond its bytes.
- **Not when** it is large. All frames of a thread share a few megabytes, and a worker has less. In `main`, stay below 100 kilobytes, which is about 12,000 `int`. In a worker, stay below 10 kilobytes.
- **When you outgrow it.** Take `alloc [n]T` or a `List`. The functions that take a slice need no change.

### An inline field

Put a part into its object when every object has it. `pub engine: Engine` is the engine itself, made with the car and ended with it.

```anti
//! name: inline
import anti.collection.{List};
import anti.io;

class Engine
{
	pub power: int = 90,
}

class Car
{
	pub engine: Engine,
	pub seats: List<str>,

	pub fn seat(self, keep name: str) { self.seats.push(name); }
}

fn main() -> int
{
	let car = Car { };
	car.engine.power += 10;
	car.seat("ann");
	car.seat("bob");
	io.println(f"{car.engine.power} and {car.seats}, {size_of(Car)} bytes");
	return 0;
}
```

```text output
100 and ["ann", "bob"], 128 bytes
```

- **Cost.** No allocation, and no address to follow. The object is as large as its parts together.
- **Not when** the part may be absent, is of the same type as the object, or is shared with others. A struct holds no object of a class, so its holder has to be a class.
- **When you outgrow it.** Change the field to `own engine: *Engine` or `own engine: ?*Engine`. `car.engine.power` reads the same for a `*Engine`.

### Something the whole program uses

One number, one flag or a small struct of numbers may be a module variable: `pub let verbose: bool = false;` outside every function. It allocates nothing and is there for the whole run.

Everything larger, and everything with a text from outside, goes into an object that `main` makes. Settings from a file are the usual example. They hold texts and are read once, and many functions use them.

```anti
//! name: settings
import anti.fs;
import anti.io;
import anti.text;

class Settings
{
	pub port: int = 80,
	pub own title: str = "",

	fn construct(self, path: str) may fail
	{
		let bytes = try fs.read_file(path);
		defer delete(bytes);
		let whole = try text.from_bytes(bytes);
		let lines = text.split(whole, "\n");
		defer delete(lines);
		for line in lines {
			let at = text.find(line, "=") else { continue; };
			let value = line[at + 1..line.len];
			if line[0..at] == "port" {
				self.port = try text.parse_int(value);
			} else if line[0..at] == "title" {
				delete(self.title);
				self.title = text.copy(value);
			}
		}
	}
}

fn greet(settings: *Settings)
{
	io.println(f"{settings.title} on port {settings.port}");
}

fn main() -> int
{
	fs.write_file("shop.conf", b"title=Tea shop\nport=8080") catch fatal;
	let settings = Settings("shop.conf") catch fatal;
	fs.remove("shop.conf") catch fatal;
	greet(&settings);
	return 0;
}
```

```text output
Tea shop on port 8080
```

`construct` runs when you write `Settings("shop.conf")`, and here it may fail. It copies the title, because the bytes of the file end with the `construct`. `settings` ends with `main`, and its title with it.

- **Cost.** No allocation for the object, and one for the title.
- **Not a module variable**, because an object of a class cannot stand in one, and so no `List` and no `Map` either. A function that takes `*Settings` also says in its signature what it reads, and a test can hand it other settings.
- **When you outgrow it.** When other objects store the address, make the settings with `alloc`, as the next section does.

### An object from alloc

Use `alloc` when a thing outlives the function that makes it, or when other objects store its address. Write the end right below the line that receives it, `defer delete(p);`.

```anti
//! name: world
import anti.io;

class Player
{
	pub name: str,
	pub gold: int = 0,
}

class Camera
{
	target: ?*Player = none,

	pub fn follow(self, keep who: *Player) { self.target = who; }

	pub fn show(self)
	{
		if let who = self.target {
			io.println(f"{who.name} with {who.gold} gold");
		}
	}
}

fn main() -> int
{
	let player = alloc Player { name: "ann" };
	defer delete(player);
	let camera = Camera { };
	camera.follow(player);
	player.gold += 30;
	camera.show();
	return 0;
}
```

```text output
ann with 30 gold
```

The camera stores the address of the player, and says so with `keep`. A `let player = Player { ... };` is refused at that call. The compiler cannot know how long the camera keeps the address.

An object that a function makes for its caller has the same form. The function ends with `return alloc Player { ... };`, and the caller writes the `defer delete`.

- **Cost.** One call of the allocator to make it and one to end it.
- **Not when** one block uses the thing and nobody stores its address. Then a `let` does the same with less.
- **When you outgrow it.** When a second `delete` seems to be needed somewhere, the thing wants an owner. Put it in an [`own` field](#an-own-field) of the object that decides about it.

### Things that threads share

Two threads must not write to the same plain value. Use an `Atomic` for a number, a `Locked` for anything larger, and a `Channel` for values that move from one thread to another. Take each from `alloc`. A worker keeps its address, and a local could end first.

Eight jobs here add to one count.

```anti
//! name: counter
import anti.io;
import anti.thread;

worker fn count(sum: *thread.Atomic<int>) -> int
{
	for i in 0..1000 { sum.add(1); }
	return 0;
}

fn main() -> int
{
	let sum = alloc thread.Atomic<int> { };
	defer delete(sum);
	let jobs = [thread.start(count, sum), thread.start(count, sum), thread.start(count, sum), thread.start(count, sum),
		thread.start(count, sum), thread.start(count, sum), thread.start(count, sum), thread.start(count, sum)];
	for job in jobs { job.join(); }
	io.println(f"{sum.load()}");
	return 0;
}
```

```text output
8000
```

`main` owns the count, and the workers use it without owning it. So `main` waits with `join` for every job before its block ends and the `defer` runs. A `return` between `start` and `join` would delete what a job still uses. With `let sum = thread.Atomic<int> { };` and `&sum`, the compiler refuses the `start`.

- **Cost.** One allocation for a `Locked` or an `Atomic`, four for a `Channel` (the object and its three blocks), and none for a `with`, a `send` or a `recv` in a release build. A `List` inside a `Locked` still takes its own blocks as it grows.
- **Not when** the threads can work apart. `thread.parallel` gives each worker its own part of a slice and collects the results, and nothing is shared.

[Chapter 13]({{% relref "13-threads" %}}) shows a `Locked` and a `Channel` at work.

### An own field

Use `own` before a pointer field when the object decides about the thing behind it, and an inline field will not do. The part may be absent, it may be replaced, or its class may differ from object to object.

```anti
//! name: hands
import anti.io;

class Tool
{
	pub name: str,
}

class Worker
{
	own tool: ?*Tool = none,

	pub fn take(self, keep tool: *Tool)
	{
		// The same tool again: `delete` would end the one we keep.
		if self.tool == tool {
			return;
		}
		delete(self.tool);
		self.tool = tool;
	}

	pub fn work(self)
	{
		let tool = self.tool else {
			io.println("nothing to do");
			return;
		};
		io.println(f"work with a {tool.name}");
	}
}

fn main() -> int
{
	let bob = Worker { };
	bob.work();
	bob.take(alloc Tool { name: "hammer" });
	bob.take(alloc Tool { name: "saw" });
	bob.work();
	return 0;
}
```

```text output
nothing to do
work with a saw
```

`take` deletes the old tool before it stores the new one. `=` into an `own` field deletes nothing by itself. `delete` of `none` does nothing, so the first `take` works too.

- **Cost.** One allocation per part, and 8 bytes in the object.
- **Not when** another object owns the thing already. Two owners delete it twice.
- **Not on a fixed array.** `own lines: [100]str` is refused. Write `own lines: []str` and fill it with `alloc [100]str`.
- **When you outgrow it.** For many parts take an `own` list of pointers. For parts that never differ in class take a list of structs.

### A row of a computed length

Use `alloc [n]T` when you learn the length once and it never changes. Examples are the pixels of a picture and the cells of a board whose size the user picks.

```anti
//! name: board
import anti.io;

class Board
{
	pub width: int,
	pub height: int,
	own cells: []int,

	pub fn at(self, x: int, y: int) -> *int
	{
		return &self.cells[y * self.width + x];
	}
}

fn board(width: int, height: int) -> *Board
{
	return alloc Board { width: width, height: height, cells: alloc [width * height]int };
}

fn main() -> int
{
	let b = board(40, 30);
	defer delete(b);
	*b.at(39, 29) = 5;
	*b.at(39, 29) += 1;
	io.println(f"{*b.at(39, 29)} in a board of {b.width * b.height}");
	return 0;
}
```

```text output
6 in a board of 1200
```

`at` gives the address of one cell, and the star in `*b.at(39, 29) = 5` writes to the cell behind it.

One block holds all 1200 cells, row after row. A list of 30 rows, each a list of its own, takes 30 objects and many more blocks.

- **Cost.** One allocation, whatever `n` is. Every element starts with its default.
- **Not when** the row grows. A slice has no `push`.
- **When you outgrow it.** Take a `List<T>`. Code that reads the slice reads `items()` of the list in the same way.

It works for objects of a class too. `alloc [100]Enemy` is one block with a hundred enemies, and one `delete` ends them all. A `List<Enemy>` does not exist, since a list copies its elements. The compiler says to write `List<*Enemy>`.

### A collection

Use a `List` for a row that grows, a `Map` to find a value by a name, and a `Set` to know whether a value came before. You write no size and no growth. [Chapter 16]({{% relref "16-collections" %}}) has all their functions.

The choice that matters is what the elements are.

| The elements | Take | Who ends them |
|---|---|---|
| numbers, small structs, views of texts | `List<int>`, `List<Item>`, `List<str>` | nobody, they own nothing |
| objects that this list decides about | `own all: List<*Enemy>` in a class | the object with the field |
| objects that another object owns | `List<*Enemy>` without `own` | the other object |
| texts that the list must keep | `own names: List<str>`, filled with `text.copy` | the object with the field |

`own` stands on a field of a class alone. A list in a `let` that holds the only pointers to its objects needs `collection.delete_all(&all);` in a `defer`.

A word count needs no copies while the text is there. The keys are views into it:

```anti
//! name: words
import anti.collection.{Map};
import anti.io;
import anti.text;

fn main() -> int
{
	let words = text.split("a rose is a rose", " ");
	defer delete(words);
	let counts = Map<str, int> { };
	for word in words {
		counts.set(word, (counts.get(word) ?? 0) + 1);
	}
	for (word, n) in counts {
		io.println(f"{word} {n}");
	}
	return 0;
}
```

```text output
a 2
rose 2
is 1
```

When the counts must outlive the text, the map owns copies of its keys. Mind one trap. `set` on a key that is there already keeps the old key, so the new copy stays yours to delete.

```anti
import anti.collection.{Map};
import anti.text;

class Words
{
	own counts: Map<str, int>,

	pub fn add(self, word: str)
	{
		let key = text.copy(word);
		if let n = self.counts.get(key) {
			self.counts.set(key, n + 1);
			delete(key);
			return;
		}
		self.counts.set(key, 1);
	}
}
```

`own all: List<*Ship>` stands in the fleet of [One object, several users](#one-object-several-users), with a function that adds one and a function that ends one.

Enemies that come and go many times a second belong in a [pool](#things-that-come-and-go).

- **Cost.** An empty collection allocates nothing. A list takes a new block each time it is full, twice as large as the last. A thousand `push` take 8 blocks in turn.
- **Not when** the number is fixed. An array or one `alloc [n]T` is smaller and has no growth.
- **When you outgrow it.** When finding an element in a list takes the time, add a `Map` beside it. When the growth itself is in the way, make a [pool](#things-that-come-and-go).

### The last ones of a row

A chat window shows the last lines alone. `remove(0)` on a `List` gives such a row, and moves every other element one place down each time. For a dozen lines that does no harm. For many, take a **ring**: a row of fixed length, where the newest element takes the place of the oldest.

```anti
//! name: ring
import anti.io;
import anti.text;

class Chat
{
	own lines: []str,
	count: int = 0,

	fn construct(self, most: int) { self.lines = alloc [most]str; }

	pub fn say(self, line: str)
	{
		let slot = &self.lines[self.count % self.lines.len];
		let fresh = text.copy(line);
		delete(*slot);
		*slot = fresh;
		self.count += 1;
	}

	pub fn print(self)
	{
		let first = 0;
		if self.count > self.lines.len {
			first = self.count - self.lines.len;
		}
		for i in first..self.count {
			io.println(self.lines[i % self.lines.len]);
		}
	}
}

fn main() -> int
{
	let chat = Chat(3);
	for line in ["hi", "hello", "tea?", "yes", "bye"] {
		chat.say(line);
	}
	chat.print();
	return 0;
}
```

```text output
tea?
yes
bye
```

`count % len` is the next place, and it starts again at 0 after the last one. The ring copies each line and deletes the one that it replaces. The places start as `""`, which may be deleted too.

- **Cost.** One allocation for the row, and one per text. A ring of numbers or structs allocates nothing after its start.
- **Not when** you need all elements. A ring forgets.

### `mem.Arena`

Use a `mem.Arena` for many small texts or rows that all end at one moment, such as the names of one document. Copy into it and forget the copies. The `Arena` ends them all.

An `Arena` often stands in the object that uses its copies, so both end together.

```anti
import anti.collection.{List};
import anti.mem;

class Names
{
	texts: mem.Arena,
	pub all: List<str>,

	pub fn add(self, name: str) { self.all.push(self.texts.copy(name)); }
}
```

`all` has no `own`, because the `Arena` ends the texts. With `own` both would free them. The class is needed for another reason too. With the `Arena` and the list as two locals of `main`, the compiler refuses the `push`, since the text could outlive its `Arena`.

- **Cost.** One block of 4096 bytes for as many small copies as fit.
- **Not when** single copies must go early. An `Arena` gives nothing back before its end. One that lives as long as the program and takes copies in a loop grows without end.
- **When you outgrow it.** Give the `Arena` a shorter life: one per document, one per level, one per request.

An `Arena` takes texts and slices of values. It makes no objects of a class.

### Texts

A `str` is an address and a length, so ask where its letters lie.

| The text | Where its letters lie | Take it when |
|---|---|---|
| a literal, `"ann"` | in the program, for the whole run | you know it while you write |
| a view: `s[0..3]`, `text.trim(s)`, a part of `text.split` | inside the longer text | the longer text lives longer than the view |
| a copy: `text.copy(s)`, `text.format(f"...")` | in a block of its own | it must outlive what it came from |
| a copy in an `Arena` | in a block of the `Arena` | many of them end together |
| a `text.Builder` | in the block of the builder | you put it together from parts |

Many programs need none of the copies. To print or to write a text into a file, hand the `f"..."` over as it is. It allocates nothing.

A function may return a view of a text that it got, or a new text. The two look alike in the signature, so say in a comment which one it is.

```anti
//! name: greeting
import anti.io;
import anti.text;

class Person
{
	pub own name: str = "",

	pub fn rename(self, name: str)
	{
		// Copy first: `name` may be a part of the old name.
		let fresh = text.copy(name);
		delete(self.name);
		self.name = fresh;
	}
}

// A view into `line`. Nobody deletes it.
fn first_word(line: str) -> str
{
	let end = text.find(line, " ") ?? line.len;
	return line[0..end];
}

// A new text, which the caller deletes.
fn badge(name: str, number: int) -> str
{
	return text.format(f"{name} no. {number}");
}

fn main() -> int
{
	let ada = Person { };
	ada.rename(first_word("ada lovelace"));
	let label = badge(ada.name, 7);
	defer delete(label);
	io.println(label);
	return 0;
}
```

```text output
ada no. 7
```

The person keeps the name for longer than `main` knows, so `rename` copies it. The `""` of a new person may be deleted too.

A field for a text has two honest forms. `own name: str` with a copy works for every text, and costs one block. `keep name: str` in a plain field costs nothing, and asks the caller for a text that lives long enough. Take the first unless you know that the texts are literals.

### Memory that C gave

A C library that gives you memory also has a function that takes it back. Call that function, and never `delete`. Put the pointer in a class of your own, and its `destruct` makes the call for you. `let p = Pixels(4) catch fatal;` runs the `construct`, which may fail here.

```anti
import anti.c;

extern fn calloc(count: c.size_t, size: c.size_t) -> ?*byte;
extern fn free(p: ?*byte);

class Pixels
{
	room: ?*byte = none,
	len: int = 0,

	fn construct(self, len: int) may fail
	{
		self.room = calloc(len as c.size_t, 1 as c.size_t);
		if self.room == none {
			fail "no memory for the pixels";
		}
		self.len = len;
	}

	pub fn all(self) -> []byte { return []byte { ptr: self.room, len: self.len }; }

	fn destruct(self) { free(self.room); }
}
```

Here `calloc` and `free` of the C library stand for the two functions of a library. The field has no `own`, since `own` would call `delete`. The slice of `all` gives the memory a length, so a dev build checks each index.

- **Not when** the memory belongs to C and C ends it, such as a text that a C function lends. Read it, or copy it with `text.copy(text.from_c(p))`.

[Chapter 17]({{% relref "17-c-interop" %}}) shows how to call C.

## Six problems, counted

A choice is easier to judge with numbers. Each problem below is solved in two or three ways, and the tables count the requests for memory. The counts are of release builds on macos-arm64, and hold what the code of the example asks for. What the system asks for before `main` and at the first print is left out. The bytes are the sum of all requests.

### Many small records

A program reads a thousand measurements of 24 bytes each. The struct can lie in the list itself. The other way is a list of pointers, with each record in a block of its own.

```anti
//! name: records
import anti.collection.{List};
import anti.io;

struct Reading
{
	hour: int,
	low: f64,
	high: f64,
}

fn main() -> int
{
	let all = List<Reading> { };
	for hour in 0..1000 {
		all.push(Reading { hour: hour, low: (hour % 7) as f64, high: 20.0 });
	}
	for r in all.refs() {
		r.high -= r.low;
	}
	let sum = 0.0;
	for r in all {
		sum += r.high;
	}
	io.println(f"{all.len()} readings, mean {sum / 1000.0:.2}");
	return 0;
}
```

```text output
1000 readings, mean 17.00
```

| Form | Requests | Bytes |
|---|---:|---:|
| `List<Reading>` of structs | 8 | 48,960 |
| `own` `List<*Reading>`, with `alloc` per record | 1,008 | 40,320 |
| one `alloc [1000]Reading` | 1 | 24,000 |

The list asks for more bytes in all, because each of its 8 blocks counts. At the end it holds the last one alone, 24,576 bytes.

Take the list of structs. The records lie side by side, and nothing needs an end. `refs()` gives the address of each record for a change in place. Take one `alloc [n]` when you know the number before you start.

Take pointers when the elements are objects of a class, or when something stores their addresses. A list that grows moves its structs, and an address of one is then wrong.

### A tree

Each node of a tree has parts of its own type, so a node cannot hold them inline. The plain form is an `own` pointer for each branch.

```anti
//! name: tree
import anti.io;

class Leaf
{
	pub word: str,
	pub own left: ?*Leaf = none,
	pub own right: ?*Leaf = none,
}

class Tree
{
	own root: ?*Leaf = none,

	pub fn add(self, keep word: str)
	{
		let made = alloc Leaf { word: word };
		let at = self.root else {
			self.root = made;
			return;
		};
		while true do {
			if word < at.word {
				let next = at.left else {
					at.left = made;
					return;
				};
				at = next;
			} else {
				let next = at.right else {
					at.right = made;
					return;
				};
				at = next;
			}
		}
	}

	pub fn print(self) { walk(self.root); }
}

fn walk(leaf: ?*Leaf)
{
	if let l = leaf {
		walk(l.left);
		io.print(f" {l.word}");
		walk(l.right);
	}
}

fn main() -> int
{
	let tree = Tree { };
	for word in ["pear", "fig", "plum", "apple", "kiwi"] {
		tree.add(word);
	}
	io.print("words:");
	tree.print();
	io.println("");
	return 0;
}
```

```text output
words: apple fig kiwi pear plum
```

One `Tree` ends, and every leaf below it ends too. No line says how.

The tree makes one request for each leaf. A thousand leaves of 40 bytes took 1,000 requests and 40,000 bytes.

**A link back to the parent** is a plain pointer, without `own`. The parent owns the child, and the child uses the parent.

```anti
import anti.collection.{List};

class Folder
{
	pub name: str,
	pub parent: ?*Folder = none,
	own inside: List<*Folder>,

	pub fn add(keep self, keep name: str) -> *Folder
	{
		let made = alloc Folder { name: name, parent: self };
		self.inside.push(made);
		return made;
	}
}
```

`made` stores the address of the folder it stands in, so `add` says `keep self`. For the same reason the top folder comes from `alloc`. The parent is there as long as the child, since the end of the parent ends the child.

**A node with two parents** cannot be owned by either, because both would delete it. Then one list owns all nodes, and every link is a plain pointer.

```anti
//! name: family
import anti.collection.{List};
import anti.io;

class Person
{
	pub name: str,
	pub mother: ?*Person = none,
	pub father: ?*Person = none,
	pub children: List<*Person>,

	fn destruct(self) { io.println(f"  {self.name} ends"); }
}

class Family
{
	own all: List<*Person>,

	pub fn add(self, keep name: str, keep mother: ?*Person, keep father: ?*Person) -> *Person
	{
		let made = alloc Person { name: name, mother: mother, father: father };
		self.all.push(made);
		if let m = mother { m.children.push(made); }
		if let f = father { f.children.push(made); }
		return made;
	}
}

fn main() -> int
{
	let family = alloc Family { };
	defer delete(family);
	let ann = family.add("ann", none, none);
	let bob = family.add("bob", none, none);
	let cas = family.add("cas", ann, bob);
	if let m = cas.mother {
		io.println(f"{cas.name} has mother {m.name} with {m.children.len()} child");
	}
	return 0;
}
```

```text output
cas has mother ann with 1 child
  cas ends
  bob ends
  ann ends
```

No person owns another, so the order in which they end does no harm, as long as no `destruct` follows a link. The person behind it may be gone already. Names read from a file need a copy: `own name: str` in `Person`, and `name: text.copy(name)` in `add`. A person who leaves the family early is the case of [One object, several users](#one-object-several-users).

**A deep tree** has one limit. The end of a leaf calls the end of the leaf below it, and each call has a frame. `walk` calls itself in the same way. Words in random order give a depth of a few dozen. Words that arrive sorted give a chain, where each leaf is one level deeper than the last. A chain of a million nodes overflowed the stack at its end, in a release build on a Mac. One of 100,000 did so under `anti run`.

So use a `List` for a long row. Or end the chain in a loop, in the `destruct` of the object that holds it:

```anti
class Node
{
	pub n: int,
	pub own next: ?*Node = none,
}

class Chain
{
	pub own first: ?*Node = none,

	fn destruct(self)
	{
		while true do {
			let node = self.first else { break; };
			self.first = node.next;
			node.next = none;
			delete(node);
		}
	}
}
```

`node.next = none;` takes the rest of the chain out of the node, so `delete(node)` ends one node and no more.

### A buffer that is used again

A loop makes a line of text on every turn, writes it somewhere and needs it no more.

```anti
//! name: frames
import anti.io;
import anti.text;

fn frame(line: *text.Builder, n: int) -> int
{
	line.clear();
	line.add(f"frame {n}");
	return line.len();
}

fn main(args: []str) -> int
{
	let frames = 100;
	if args.len > 1 {
		frames = text.parse_int(args[1]) catch fatal;
	}
	let line = text.Builder { };
	let letters = 0;
	for n in 0..frames {
		letters += frame(&line, n);
	}
	io.println(f"{frames} frames, {letters} letters");
	return 0;
}
```

```text output
100 frames, 790 letters
```

| Form, for 1000 turns | Requests |
|---|---:|
| `text.format` and `delete` on every turn | 1,000 |
| a `text.Builder` made inside the loop | 1,000 |
| one before the loop, with `clear()` on every turn | 1 |

`clear()` forgets the letters and keeps the room. A `List`, a `Map` and a `Set` do the same. So move the `let` of a buffer above the loop, and clear it at the start of each turn. It is often the cheapest improvement a program can get.

### A cache

A cache keeps results, so that a slow function runs once per question. The easy form is a `Map` from question to answer. Its problem is that nothing ever leaves it.

```anti
//! name: cache
import anti.collection.{Map};
import anti.io;

const MOST: int = 64;

fn slow(n: int) -> int
{
	let sum = 0;
	for i in 0..n {
		sum += i * i;
	}
	return sum;
}

class Cache
{
	known: Map<int, int>,
	pub misses: int = 0,

	pub fn answer(self, n: int) -> int
	{
		if let found = self.known.get(n) {
			return found;
		}
		if self.known.len() == MOST {
			self.known.clear();
		}
		self.misses += 1;
		let made = slow(n);
		self.known.set(n, made);
		return made;
	}
}

fn main() -> int
{
	let cache = Cache { };
	let sum = 0;
	for i in 0..10000 {
		sum += cache.answer(1 + i % 50);
	}
	io.println(f"sum {sum}, computed {cache.misses} times");
	return 0;
}
```

```text output
sum 104125000, computed 50 times
```

| Form, for 1000 different questions | Requests | Bytes |
|---|---:|---:|
| a `Map` without a limit | 24 | 114,336 |
| a `Map` that is cleared at 64 entries | 12 | 6,768 |
| an array of 64 slots, `slots[n % 64]` | 0 | 0 |

A cache needs a limit from the start. The one above throws everything away when it is full, which is crude and works. The array of slots allocates nothing. Each question has one slot, and a new answer replaces the old one there. [Chapter 25]({{% relref "25-memory-model#memory-of-the-whole-run" %}}) has such a cache.

When the answers are objects or texts, the cache owns them. Hold the map in an `own` field, and empty it with `collection.delete_all(&self.known)`. `clear()` would lose them. Two things follow.

- An answer that you handed out ends when the cache is emptied. The caller uses it at once, or copies it.
- An `own` map deletes its keys too. So make a key of type `str` with `text.copy`, and only for a key that is not there yet. [A collection](#a-collection) shows how.

### Texts read from a file

A program reads a file of a thousand lines and keeps the lines. The whole file is one block already. So the lines can be views into it.

```anti
//! name: lines_of_file
import anti.collection;
import anti.fs;
import anti.io;
import anti.text;

class Lines
{
	own bytes: []byte,
	pub all: []str,

	fn construct(self, path: str) may fail
	{
		self.bytes = try fs.read_file(path);
		let whole = try text.from_bytes(self.bytes);
		self.all = text.split(whole, "\n");
	}

	fn destruct(self) { delete(self.all); }
}

fn main() -> int
{
	fs.write_file("fruit.txt", b"plum\napple\nfig") catch fatal;
	let lines = Lines("fruit.txt") catch fatal;
	fs.remove("fruit.txt") catch fatal;
	collection.sort_by(lines.all, fn(a, b) { return a < b; });
	for line in lines.all {
		io.println(f"{line.len} {line}");
	}
	return 0;
}
```

```text output
5 apple
3 fig
4 plum
```

`sort_by` moves the views and copies no letter. The bytes and the views stand in one object, so they end together. When one function does all the work, two locals with `defer delete` do the same without a class. `all` has no `own`. An `own []str` would delete each text, and these are parts of `bytes`. So `destruct` deletes the slice alone. A file that ends with a newline gives one empty text at the end.

| Form, for 1000 lines after the file is read | Requests | What it needs |
|---|---:|---|
| views into the file, from `text.split` | 1 | the whole file stays in memory |
| each line copied into a `mem.Arena`, and a list | 11 | the file may go |
| each line copied with `text.copy`, in an `own` list | 1,009 | the file may go, and each line may go alone |

The lines had six or seven letters. Each row counts the one request of `text.split`. Take the views when you need most of the file. Take the `Arena` when you keep a little of a large file, such as one name per line. Take the copies when lines come and go one by one.

### Things that come and go

Shots, sparks, enemies: things appear and end all the time, and never more than some number at once. Take a **pool**, an array made up front with a count of the things alive.

```anti
//! name: shots
import anti.io;

const MOST: int = 64;

struct Shot { x: int = 0, left: int = 0 }

struct Shots
{
	room: [MOST]Shot = [Shot { }; MOST],
	live: int = 0,

	fn fire(self, x: int) -> bool
	{
		if self.live == MOST {
			return false;
		}
		self.room[self.live] = Shot { x: x, left: 5 + x % 7 };
		self.live += 1;
		return true;
	}

	fn step(self)
	{
		let i = 0;
		while i < self.live do {
			let shot = &self.room[i];
			shot.x += 1;
			shot.left -= 1;
			if shot.left > 0 {
				i += 1;
				continue;
			}
			self.live -= 1;
			self.room[i] = self.room[self.live];
		}
	}
}

fn main() -> int
{
	let shots = Shots { };
	let fired = 0;
	let most = 0;
	for turn in 0..250 {
		for k in 0..4 {
			if shots.fire(4 * turn + k) {
				fired += 1;
			}
		}
		shots.step();
		if shots.live > most {
			most = shots.live;
		}
	}
	io.println(f"{fired} fired, at most {most} at once, {shots.live} left");
	return 0;
}
```

```text output
1000 fired, at most 28 at once, 28 left
```

The first `live` places hold the shots that exist. A shot that ends gives its place to the last one:

```text
live 5     [ a ][ b ][ c ][ d ][ e ][   ][   ]
b ends     [ a ][ e ][ c ][ d ][   ][   ][   ]     live 4
```

The loop does not step `i` after a swap, since the shot that moved in has not had its turn.

| Form, for 1000 shots | Requests |
|---|---:|
| `alloc` per shot, `delete` at its end, in a `List<*Shot>` | 1,003 |
| the pool | 0 |

The swap changes the order. Where the order matters, move the later things down by one place. A pool of large things, or of thousands, belongs in one block of `alloc [n]T` in place of the frame. And a shot has no lasting address, so nobody may store one.

**The swap copies an element, so it is for structs.** With a class the compiler says "a class value cannot be copied, pass `&x`". For a class, make all objects first and swap their pointers.

```anti
import anti.collection.{List};

class Enemy { pub hp: int = 0, }

class Wave
{
	own all: List<*Enemy>,
	pub live: int = 0,

	fn construct(self, most: int)
	{
		for i in 0..most {
			self.all.push(alloc Enemy { });
		}
	}

	pub fn appear(self, hp: int)
	{
		if self.live < self.all.len() {
			self.all[self.live].hp = hp;
			self.live += 1;
		}
	}

	pub fn end(self, i: int)
	{
		self.live -= 1;
		let dead = self.all[i];
		self.all[i] = self.all[self.live];
		self.all[self.live] = dead;
	}
}
```

The dead enemy moves behind the live ones and waits there. No `destruct` runs at its death, so `appear` has to set every field again. The addresses last, but one may lead to an enemy that has begun a new life.

## One object, several users

A ship stands in the list of the fleet, on the radar and in the hands of its captain. In Python all three hold it, and it goes when the last one lets go. Rust and C++ can count the users, with `Rc` and `shared_ptr`. Anti has no such count.

So choose one owner. Ask who decides that the ship is gone. The radar does not, and the captain does not. The fleet does. The fleet owns the ship, and the others **borrow** it: they hold a plain pointer, and never delete. An image that three windows show is the same case. The program object owns the image, and each window borrows it.

One rule keeps the borrowers right. **The owner tells them before it deletes.**

```anti
//! name: fleet
import anti.collection.{List};
import anti.io;

class Ship
{
	pub name: str,

	fn destruct(self) { io.println(f"  {self.name} is gone"); }
}

class Radar
{
	pub target: ?*Ship = none,

	pub fn forget(self, ship: *Ship)
	{
		if self.target == ship {
			self.target = none;
		}
	}
}

class Fleet
{
	own ships: List<*Ship>,
	pub radar: Radar,

	pub fn launch(self, keep name: str) -> *Ship
	{
		let ship = alloc Ship { name: name };
		self.ships.push(ship);
		return ship;
	}

	pub fn sink(self, ship: *Ship)
	{
		self.radar.forget(ship);
		for i, s in self.ships.items() {
			if s == ship {
				self.ships.remove(i);
				break;
			}
		}
		delete(ship);
	}
}

fn main() -> int
{
	let fleet = alloc Fleet { };
	defer delete(fleet);
	fleet.launch("Argo");
	let beagle = fleet.launch("Beagle");
	fleet.radar.target = beagle;
	fleet.sink(beagle);
	io.println(f"radar empty: {fleet.radar.target == none}");
	return 0;
}
```

```text output
  Beagle is gone
radar empty: true
  Argo is gone
```

Every way to end a ship goes through `sink`, which tells the radar, takes the ship off the list and deletes it. The local `beagle` holds an old address after that call, and `main` leaves it alone.

The fleet itself comes from `alloc`. `launch` returns a pointer, and the compiler does not know whether it leads to a ship on the heap or into the fleet. If the fleet is a local, it assumes the worse case. [A pointer from a method of a local](#refused-by-the-compiler) shows the message.

This works while the borrowers are few and the owner knows them. With many borrowers, hold a number in place of a pointer.

```anti
//! name: harbor
import anti.collection.{List};
import anti.io;

struct Ship { name: str, afloat: bool = true }

class Harbor
{
	ships: List<Ship>,

	pub fn launch(self, keep name: str) -> int
	{
		self.ships.push(Ship { name: name });
		return self.ships.len() - 1;
	}

	pub fn sink(self, at: int) { self.ships.items()[at].afloat = false; }

	pub fn find(self, at: int) -> ?Ship
	{
		let ship = self.ships.get(at) else { return none; };
		if !ship.afloat {
			return none;
		}
		return ship;
	}
}

fn main() -> int
{
	let harbor = Harbor { };
	let argo = harbor.launch("Argo");
	let beagle = harbor.launch("Beagle");
	harbor.sink(beagle);
	for at in [argo, beagle] {
		if let ship = harbor.find(at) {
			io.println(f"{at}: {ship.name}");
		} else {
			io.println(f"{at}: no such ship");
		}
	}
	return 0;
}
```

```text output
0: Argo
1: no such ship
```

A place in the list is a number that anybody may store. It stays right when the list grows and moves. A user asks the harbor each time and gets a `?Ship`, so the compiler makes it handle a ship that is gone.

A place is never removed, only marked, because `remove` would shift the places behind it. A place that you use again needs a second number, a count of its uses, that the user stores beside the place. Otherwise an old number finds the new ship. The files, sounds and jobs of the library work in that way.

Take pointers for a few users with a clear end. Take places for many users, or for things that you save to a file.

## A loop that allocates nothing

A game computes a picture sixty times a second. An allocation in that loop takes a time that nobody can promise, and memory that runs out there ends the game in the middle.

So split the program in two. Before the loop, make everything. In the loop, use what is there.

| In the loop, leave out | Make before the loop |
|---|---|
| `alloc` for each thing that appears | a pool with room for the most there can be |
| `text.format` | a `text.Builder` with `clear()`, or an `f"..."` handed on directly |
| a new `List` or `Map` on each turn | one, with `clear()` on each turn |
| `push` without a limit | a pool, or a list that has reached its size |
| `text.split` | a loop with `text.find` over the text |
| `fs.read_file` | `fs.open` once, and `read` into an array |

A `List` has no function that reserves places in advance. Two ways replace it. Take `alloc [n]T` and a count, as the pool does. Or `push` the most elements there can be before the loop and call `clear()`, which keeps the room.

[A frame]({{% relref "22-graphics#a-frame" %}}) of chapter 22 does this for a game with a window.

### See that it is true

Skip this part until you have such a loop. The memory checks can print how often a program asked for memory. So run the loop for a hundred turns and for a hundred thousand, and compare.

The program of [A buffer that is used again](#a-buffer-that-is-used-again) takes the number of turns as an argument. Set two options of the checks for one run, here in a shell of macOS:

```sh
ASAN_OPTIONS=print_stats=1:atexit=1 anti run -- 100
ASAN_OPTIONS=print_stats=1:atexit=1 anti run -- 100000
```

Each run writes a long report at its end. Read the first line that starts with `Stats:`, and leave the rest:

```text
100 frames, 790 letters
Stats: 0M malloced (0M for red zones) by 260 calls

100000 frames, 1088890 letters
Stats: 0M malloced (0M for red zones) by 260 calls
```

Both runs asked 260 times. The other 99,900 turns added none, so the loop allocates nothing. With `text.format` in `frame` the second run made 100,259 calls, one more for each turn.

The difference between two runs is what counts.

## Common mistakes

Each of these has a message or a report. Read it for the first line that names a file of yours.

### Refused by the compiler

**Putting a local into something that keeps it.** Every `push` keeps.

```anti refused
//! error: `&ann` refers to the local `ann`, which ends at line
import anti.collection.{List};

class Player { pub name: str, }

fn main() -> int
{
	let ann = Player { name: "ann" };
	let all = List<*Player> { };
	all.push(&ann);
	return 0;
}
```

Write `let ann = alloc Player { name: "ann" };` with `defer delete(ann);`, and push `ann`.

**A pointer from a method of a local, stored again.** `add` returns a person of the heap. It was given the address of `family`, so for the compiler the pointer may lead into `family`.

```anti refused
//! error: `ann` may hold `&family`, which a call was given, and the local `family` ends at line
import anti.collection.{List};

class Person { pub mother: ?*Person = none, }

class Family
{
	own all: List<*Person>,

	pub fn add(self, keep mother: ?*Person) -> *Person
	{
		let made = alloc Person { mother: mother };
		self.all.push(made);
		return made;
	}
}

fn main() -> int
{
	let family = Family { };
	let ann = family.add(none);
	family.add(ann);
	return 0;
}
```

Make the owner with `let family = alloc Family { };` and `defer delete(family);`. Nothing else changes.

**A literal in an `own` field.** The object would free memory of the program itself.

```anti refused
//! error: an `own` place holds heap text, write `text.copy("zed")`
class Player
{
	pub own name: str = "",
}

fn main() -> int
{
	let p = Player { name: "zed" };
	return 0;
}
```

### Found by anti run

These compile. The memory checks find them in a run that reaches them.

| Mistake | The report starts with | The mend |
|---|---|---|
| no `delete` for an `alloc` | `LeakSanitizer: detected memory leaks` | `defer delete(p);` below the `alloc`, or an `own` field |
| `self.tool = new;` over an old tool in an `own` field | `LeakSanitizer: detected memory leaks` | `delete(self.tool);` before the `=`, after a test that the new one is another |
| a `try` that fails between `alloc` and `return p` | `LeakSanitizer: detected memory leaks` | `check(n) catch e { delete(p); fail e; };` in place of the `try` |
| `clear()`, `remove` or `set` on an `own` list, which drops the pointer | `LeakSanitizer: detected memory leaks` | `collection.delete_all(&l)`, or `delete` what `remove` gives |
| one object in two `own` fields | `heap-use-after-free` in `anti_rt_delete` | one `own`, and a plain pointer in the other |
| the old text deleted before the new one is copied from it | `heap-use-after-free` in a function of yours | `text.copy` first, `delete` after |
| `items()`, `refs()` or `text()` used after the next change | `heap-use-after-free` in a function of yours | take the view after the change |
| `delete` of a part, `delete(row[1..3])` | `attempting free on address which was not malloc()-ed` | `delete(row)`, the slice that `alloc` gave |

A leak report names the line of the `alloc`, not the line where the `delete` is missing.

### Found by nobody

- **An `Arena` or a list that only grows.** Every block has an owner, so no report comes. Watch the memory of a program that runs for long, and give each growing thing a limit.
- **Any mistake on a path that no test takes.** Write the test.
