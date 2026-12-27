---
title: "Choosing memory"
description: "How to store your data for each kind of problem: local variables, fields, alloc, own, lists, an `Arena` and pools, with examples that count the memory."
summary: "Two questions that tell you how to store something, tried on eight cases. One section for each way, with its cost and its limits. Six problems solved in two or three ways with the reserved blocks counted. How several objects use one object, loops that reserve no memory, and the common mistakes."
date: 2026-12-26T09:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 260
tags: [compilers, programming-languages]
keywords: [memory, alloc, own, List, Arena, pool, allocation]
---

You want to store something, and you have a choice. You can write a `let`, an `alloc` or a `List`, among others. This chapter helps you choose.

[Chapter 25]({{% relref "25-memory-model" %}}) explains how memory works, and this chapter uses its terms. A frame is the memory that one call of a function uses for its local variables. The heap is the memory that a program asks for while it runs, with `alloc` or through a library function. One piece of it is a block. To allocate is to reserve such a block. A view is a slice or a `str` that refers to data which belongs to something else.

## Two questions

Ask two questions about the data you want to store. The first is: what shape does the data have? The answer is a type. The second is: who uses the data, and for how long? The answer is a place to store it.

You can combine every type with every place. For example, you can store a `List<str>` in a local variable, in a field, or on the heap with `alloc`.

### What the data looks like

Read this table from the top and stop at the first line that describes your data.

| What you have | The type to use | Section |
|---|---|---|
| things that appear and disappear many times a second | a pool: an array made in advance, and a count | [Objects that are made and destroyed all the time](#objects-that-are-made-and-destroyed-all-the-time) |
| things that refer to each other, such as a tree or a family | one object for each, with pointers between them | [A tree](#a-tree) |
| values that you look up by a key | a `Map`, or a `Set` if you only need the keys | [A collection](#a-collection) |
| a row that keeps growing, of which you need only the last hundred | a ring: a row of a fixed length and a count | [Keeping only the most recent elements](#keeping-only-the-most-recent-elements) |
| a row that grows | a `List` | [A collection](#a-collection) |
| one text, or parts of one text that you already have | a `str`, a `[]str` or a `text.Builder` | [Texts](#texts) |
| a row whose length you learn once, while the program runs | `alloc [n]T` | [An array whose length is known only at run time](#an-array-whose-length-is-known-only-at-run-time) |
| a short row whose length you know when you write the program | an array `[N]T` | [An array in the frame](#an-array-in-the-frame) |
| one value or object | its own type, `T` | |

### Who uses it

Read the second table in the same way.

| Who uses it | Where you store it | Section |
|---|---|---|
| two or more threads | in an `Atomic` for one number, a `Locked` for data that all threads change, or a `Channel` for jobs that one thread passes to another. You make each of them with `alloc` | [Data that threads share](#data-that-threads-share) |
| two or more objects, which store its address | in one object that owns it. The others have a plain pointer | [One object, several users](#one-object-several-users) |
| functions in the whole program | in an object that `main` makes and passes to the functions. One number, one flag or a small struct of numbers can be a module variable | [Something the whole program uses](#something-the-whole-program-uses) |
| one object, for as long as that object exists | in a field. Use an `own` field if it can be missing or can be replaced | [An inline field](#an-inline-field), [An own field](#an-own-field) |
| the caller of the function that makes it | you `return` it: a number, a struct, a new text, or the pointer that `alloc` gives | [Texts](#texts), [An object from alloc](#an-object-from-alloc) |
| one function, and the functions it calls | in a local variable, with `let` | [A local](#a-local) |

In the second line you have to choose which object is the owner. Ask yourself which object decides that the thing is no longer needed. That object should own it, because the owner is the one that deletes it.

### Eight cases

Here the two questions are answered for eight cases.

| The case | Its shape | Who uses it | What you write |
|---|---|---|---|
| lines of a file that you sort and print | parts of a text | one function | two local variables, for the bytes and for the result of `text.split`, each with a `defer delete` |
| enemies that appear and die 50 times a second | many things that come and go | one object, the game | a field with a pool |
| settings that you read from a file | one object | the whole program | `let settings = Settings(path) catch fatal;` in `main`, and then you pass `&settings` to each function |
| an image that three windows show | one object | three objects | `own image: *Image` in one object for the whole program, made with `alloc`, and `?*Image` in each window |
| a family tree, in which a person can have two parents | things that refer to each other | many objects | `own all: List<*Person>` in one object, and plain pointers between the persons |
| a counter for eight threads | one number | threads | `alloc thread.Atomic<int> { }` |
| a text that a function returns | a text | the caller | `return text.format(f"...");`, and the caller deletes it |
| a buffer that you use in each turn of a loop | a text | one function | a `text.Builder` declared with `let` above the loop, and `clear()` in each turn |

Two special ways are not in the tables. A [`mem.Arena`](#memarena) stores many small copies that you free at the same moment. And [memory that you get from a C library](#memory-from-a-c-library) must be given back to that library.

It also matters how often you allocate. One allocation takes so little time that you can ignore it. A million allocations, one for each element of a large row, are worth avoiding.

## The ways to store something

### A local

Declare a variable with `let` for everything that only one block needs. It can be a number, a struct, a list that you fill and read, or an object with a `destruct`. That function runs when the object is destroyed. This is what you do most of the time, also for objects of a class.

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

The program has three local variables: `items`, `sum` and `item`. The list reserves heap memory for its elements. That memory is freed when `items` is destroyed at the end of `main`, and you write nothing for it.

- **Cost.** The local variable itself costs nothing extra. The list reserves one block when you add the first item.
- **When not to use it.** Do not use a local variable if the data must exist after the end of the block. You also cannot pass its address to a parameter that is marked with `keep`. That word means that the function stores the address for later. The compiler gives an error for both.
- **When you need more.** If the caller needs a struct, return it, because the caller gets a copy. If the caller needs an object of a class, make the object with [`alloc`](#an-object-from-alloc).

There is another way to give the caller an object. The caller makes the object and passes its address to your function, as in `fn fill(items: *List<Item>)`. This allocates the least, and the caller can decide where to store the object.

### An array in the frame

Use an array `[N]T` for a few values if you know their number when you write the program. An example is the days of a week.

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

The array `week` has seven elements and is stored in the frame of `main`. The parameter of `warmest` is a slice. So you can call the function for a row of any length, and no element is copied.

- **Cost.** Only the bytes of the array.
- **When not to use it.** Do not store a large array this way. All frames of a thread together may use only a few megabytes, and a worker has less. In `main`, stay below 100 kilobytes, which is about 12,000 `int`. In a worker, stay below 10 kilobytes.
- **When you need more.** Use `alloc [n]T` or a `List`. You do not have to change the functions that have a slice as a parameter.

### An inline field

If every object needs a certain part, store that part directly in the object. This is called an inline field. With `pub engine: Engine`, the engine is stored inside the car. It is made together with the car and destroyed together with it.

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

`Car { }` makes the engine and the list as well, so the program can use them at once. The size of 128 bytes includes both. It does not include the elements of the list, because these are in a block on the heap.

- **Cost.** No allocation, and the program does not have to follow an address to reach the part. The object is as large as all its parts together.
- **When not to use it.** Use another way if the part can be missing, has the same type as the object, or is used elsewhere. A struct cannot contain an object of a class. So if you want to store such an object in a field, the outer type must be a class.
- **When you need more.** Change the field to `own engine: *Engine` or `own engine: ?*Engine`. With `*Engine` you can still write `car.engine.power`.

### Something the whole program uses

One number, one flag or a small struct of numbers can be a module variable. An example is `pub let verbose: bool = false;` outside every function. It reserves no heap memory and exists for the whole run.

For anything larger, make an object in `main` and pass it to the functions that need it. Do the same for everything that contains a text from outside the program. Settings from a file are a common example. They contain texts, the program reads them once, and many functions use them.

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

The program first writes a small settings file, so that you can run the example as it is. When you write `Settings("shop.conf")`, the function `construct` of the class runs. It reads the file, so here it can fail. It makes a copy of the title with `text.copy`, because the bytes of the file are deleted at the end of `construct`.

`main` passes the address of `settings` to `greet`. At the end of `main`, `settings` is destroyed. Its title is destroyed with it, because the field is marked with `own`.

- **Cost.** No allocation for the object, and one for the title.
- **Why this is not a module variable.** An object of a class cannot be a module variable, and neither can a `List` or a `Map`. Passing the object also has two advantages. The parameter `*Settings` tells the reader what the function uses, and a test can pass other settings.
- **When you need more.** If other objects store the address of the settings, make the settings with `alloc`. The next section shows how.

### An object from alloc

Use `alloc` in two cases. In the first, the object must exist after the function that makes it has returned. In the second, other objects store its address. Write `defer delete(p);` directly below the line where you get the pointer, so you cannot forget to free it.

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

The camera stores the address of the player in its field `target`. So the parameter of `follow` is marked with `keep`. If you wrote `let player = Player { ... };` and passed `&player`, the compiler would give an error at that call. It cannot know how long the camera will use the address.

`main` changes the gold after the call of `follow`. The camera shows the new value of 30, because it uses the same player.

A function can make an object for its caller in the same way. It ends with `return alloc Player { ... };`, and the caller writes the `defer delete`.

- **Cost.** One call of the allocator to make the object and one to free it.
- **When not to use it.** Do not use it if only one block needs the object and nobody stores its address. Then use `let`, which needs less code and no allocation.
- **When you need more.** If you start to need a second `delete` for the same object somewhere, give the object an owner. Store it in an [`own` field](#an-own-field) of the object that decides when it is no longer needed.

### Data that threads share

Two threads must never write to the same ordinary variable at the same time. For a number, use an `Atomic`. For anything larger, use a `Locked`. To pass values from one thread to another, use a `Channel`.

Make each of these with `alloc`. The worker uses its address, and a local variable could be destroyed before the worker is done.

In this program, eight jobs add to the same count.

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

`main` owns the count and deletes it with the `defer`. The workers only use it. So `main` has to wait until every worker is done, and it does that with `join` for each job. If you put a `return` between `start` and `join`, the count would be deleted while a job still uses it.

The compiler prevents one mistake here. If you write `let sum = thread.Atomic<int> { };` and pass `&sum`, it gives an error at the `start`.

- **Cost.** One allocation for a `Locked` or an `Atomic`. A `Channel` needs four: the object itself and three blocks. In a release build, which is the build that you give to others, a `with`, a `send` or a `recv` allocates nothing. A `List` inside a `Locked` still reserves blocks when it grows.
- **When not to use it.** You do not need it if each thread can work on its own part of the data. Then use `thread.parallel`. It gives each worker a part of a slice and collects the results, so the threads share nothing.

[Chapter 13]({{% relref "13-threads" %}}) shows programs with a `Locked` and a `Channel`.

### An own field

Write `own` before a pointer field if the object decides when the thing behind the pointer is deleted. Use it when you cannot store the part directly in the object. There are three reasons for that:

- The part can be missing.
- The part can be replaced by another one.
- The class of the part differs from object to object.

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

A `Worker` starts without a tool. So the first call of `work` prints "nothing to do". Then the worker takes a hammer, and after that a saw.

Look at the function `take`. An `=` to an `own` field does not delete the old object. So `take` deletes the old tool itself, before it stores the new one. This also works the first time, because `delete` of `none` does nothing. If the worker gets the tool it already has, `take` returns at once. Otherwise it would delete the tool that it needs to keep.

The hammer is deleted when the worker takes the saw. The saw is deleted when `bob` is destroyed at the end of `main`.

- **Cost.** One allocation for each part, and 8 bytes in the object.
- **When not to use it.** Do not use it if another object already owns the thing. With two owners, it would be deleted twice.
- **Not for an array of a fixed length.** The compiler gives an error for `own lines: [100]str`. Write `own lines: []str`, and fill the field with `alloc [100]str`.
- **When you need more.** For many parts, use an `own` list of pointers. If all parts have the same type, a list of structs is better.

### An array whose length is known only at run time

Use `alloc [n]T` if your program learns the length once and the length then stays the same. Examples are the pixels of a picture, or the cells of a board whose size the user chooses.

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

All 1200 cells are in one block, one row after the other. So the cell at column `x` and row `y` has the index `y * self.width + x`. If you used a list of 30 rows, with a list for each row, you would have 30 more objects and many more blocks.

The function `at` returns the address of one cell. With the star in `*b.at(39, 29) = 5`, the program writes to the cell at that address.

- **Cost.** One allocation, whatever `n` is. Every element starts with the default value of its type.
- **When not to use it.** Do not use it if the row has to grow. A slice has no `push`.
- **When you need more.** Use a `List<T>`. Code that reads the slice can read `items()` of the list in the same way.

You can also use this for objects of a class. `alloc [100]Enemy` reserves one block with a hundred enemies, and one `delete` destroys them all. You cannot write `List<Enemy>`, because a list copies its elements and an object cannot be copied. The compiler then tells you to write `List<*Enemy>`.

### A collection

The library has three collections. Use a `List` for a row that grows. Use a `Map` to find a value by its key, for example by a name. Use a `Set` to know whether you have seen a value before. You do not have to give a size, because they grow by themselves. [Chapter 16]({{% relref "16-collections" %}}) describes all their functions.

You do have to decide what the elements are, because that determines who deletes them.

| The elements are | Use | Who deletes them |
|---|---|---|
| numbers, small structs, views of texts | `List<int>`, `List<Item>`, `List<str>` | nobody, because they own nothing |
| objects that belong to this list | `own all: List<*Enemy>` in a class | the object that has the field |
| objects that belong to another object | `List<*Enemy>` without `own` | the other object |
| texts that must stay as long as the list | `own names: List<str>`, filled with `text.copy` | the object that has the field |

You can only write `own` before a field of a class. Suppose a list is a local variable, and it has the only pointers to its objects. Then you delete the objects yourself, with `collection.delete_all(&all);` in a `defer`.

The next program counts how often each word appears in a text. It needs no copies of the words. The keys of the map are views, which means that they refer to the letters of the original text.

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

This works because the text exists longer than the map. If you need the counts after the text is gone, the map must own copies of its keys. You then have to be careful with `set`. If a key is already in the map, `set` keeps the old key. So the map does not use your new copy, and you must delete it yourself. The function `add` does that:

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

[One object, several users](#one-object-several-users) has an example with `own all: List<*Ship>` in a fleet. There, one function adds a ship and another function deletes one.

If you have enemies that appear and disappear many times a second, use a [pool](#objects-that-are-made-and-destroyed-all-the-time) instead of a list.

- **Cost.** An empty collection reserves no memory. Each time a list is full, it reserves a new block that is twice as large. For a thousand `push`, a list reserves 8 blocks, one after the other.
- **When not to use it.** Do not use it if the number of elements is fixed. An array or one `alloc [n]T` is smaller and never has to grow.
- **When you need more.** If your program spends too much time searching a list, add a `Map` beside it. If the growing itself is the problem, use a [pool](#objects-that-are-made-and-destroyed-all-the-time).

### Keeping only the most recent elements

Sometimes you only need the last elements of a row. For example, a chat window shows only the last lines. You could use a `List` and call `remove(0)` for each new line. But `remove(0)` moves every other element one place down. For a dozen lines that does not matter.

For many lines, use a ring. A ring is a row of a fixed length. When it is full, the newest element replaces the oldest one.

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

The program adds five lines to a ring for three lines, so only the last three are printed.

`count` is the total number of lines that were added. The expression `count % len` is the remainder of a division, so it goes 0, 1, 2 and then starts again at 0. It is the place for the next line.

The ring makes a copy of each line and deletes the line it replaces. At the start every place contains `""`, and you are allowed to delete that too.

- **Cost.** One allocation for the row, and one for each text. If the elements are numbers or structs, a ring allocates nothing after it is made.
- **When not to use it.** Do not use it if you need all elements, because a ring loses the old ones.

### `mem.Arena`

Use a `mem.Arena` for many small texts or rows that you can all free at the same moment. An example is the names in one document. You copy each text into the `Arena` and never delete the copies yourself. When the `Arena` is destroyed, it frees all of them.

It is often useful to store the `Arena` in the same object as the pointers to its copies. Then both are destroyed together.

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

The function `add` copies a name into the `Arena` and stores the address of that copy in the list. The field `all` is not marked with `own`, because the `Arena` already frees the texts. With `own` they would be freed twice.

You also need the class for another reason. If the `Arena` and the list were two local variables of `main`, the compiler would give an error for the `push`. The reason is that the text could be used after its `Arena` is gone.

- **Cost.** One block of 4096 bytes for as many small copies as fit in it.
- **When not to use it.** Do not use it if you have to free some of the copies earlier. An `Arena` frees nothing until it is destroyed. So if it exists as long as the program and you copy into it in a loop, it keeps growing.
- **When you need more.** Let the `Arena` exist for a shorter time. For example, make one for each document, for each level of a game or for each request.

You can copy texts and slices of values into an `Arena`. You cannot make objects of a class in it.

### Texts

A `str` contains an address and a length. The letters themselves are stored somewhere else. So for each text you have to know where its letters are, and how long they stay there.

| The text | Where its letters are | Use it when |
|---|---|---|
| a literal, `"ann"` | in the program, for the whole run | you know the text when you write the program |
| a view: `s[0..3]`, `text.trim(s)`, a part of `text.split` | inside the longer text | the longer text exists longer than the view |
| a copy: `text.copy(s)`, `text.format(f"...")` | in its own block | the text must exist longer than the text it came from |
| a copy in an `Arena` | in a block of the `Arena` | you free many texts at the same moment |
| a `text.Builder` | in the block of the builder | you put a text together from parts |

Many programs need no copies at all. If you want to print a text or write it to a file, pass the `f"..."` directly to the function. This allocates nothing.

If your function returns a text, it can return a view of a text it got, or a new text. The caller must delete a new text, but must not delete a view. The declaration `-> str` is the same for both. So write a comment that says which one it is.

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

In this program, `first_word` returns a view. The result refers to the letters of `line`, so nobody deletes it. `badge` returns a new text, so `main` deletes it with a `defer`.

The person must keep the name for as long as the person exists. `rename` does not know how long the text of its caller exists, so it makes a copy. Then it deletes the old name. For a new person the old name is `""`, and you are allowed to delete that too.

There are two correct ways to declare a field for a text. The first is `own name: str` with a copy. It works for every text and costs one block. The second is a plain field, filled from a parameter `keep name: str`. It costs nothing, but the caller must pass a text that exists long enough. Use the first way unless you know that the texts are literals.

### Memory from a C library

Some C libraries give you a pointer to memory that they have reserved. Such a library also has a function to free that memory. Call that function, and never use `delete` for this memory.

Put the pointer in a class of your own. The `destruct` of the class then calls the function that frees the memory, so you cannot forget it. You use the class below with `let p = Pixels(4) catch fatal;`. This runs `construct`, which can fail here.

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

In this example, `calloc` and `free` of the C library play the role of the two library functions. The field `room` is not marked with `own`, because `own` would call `delete`.

The function `all` returns the memory as a slice. A slice contains a length, so a dev build, the build that `anti run` makes, can check every index.

- **When not to use it.** Do not use it if the memory belongs to C and C frees it. An example is a text that a C function only lets you read. Read it at once, or make a copy with `text.copy(text.from_c(p))`.

[Chapter 17]({{% relref "17-c-interop" %}}) shows how to call C functions.

## Six problems, counted

It is easier to choose when you can compare numbers. Below, each problem is solved in two or three ways. The tables show how often each solution requests memory from the allocator, and for some problems also how many bytes.

The numbers are from release builds on macos-arm64, which is a Mac with an Apple processor. They include only what the code of the example requests. The memory that the system requests before `main` and at the first print is not included. The bytes are the sum of all requests.

### Many small records

A program reads a thousand measurements of 24 bytes each. You can store the structs directly in the list. Or you can store pointers in the list, and allocate a block for each record. This program does the first.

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

| How the records are stored | Requests | Bytes |
|---|---:|---:|
| `List<Reading>` of structs | 8 | 48,960 |
| `own` `List<*Reading>`, with `alloc` for each record | 1,008 | 40,320 |
| one `alloc [1000]Reading` | 1 | 24,000 |

The list of structs requests more bytes in total. That is because it reserves a new block 8 times while it grows, and all of these blocks are counted. But the old blocks are freed. At the end the list has only the last block, of 24,576 bytes.

In most cases the list of structs is the best choice. The records are next to each other in memory, and you do not have to delete them one by one. In the example, `refs()` returns the address of each record, so the loop can change the record inside the list. If you know the number of records before you start, use one `alloc [n]`.

Use a list of pointers if the elements are objects of a class, or if something else stores their addresses. When a list grows, it copies its structs to a new block. The old address of a struct is then no longer valid.

### A tree

Each node of a tree refers to other nodes of the same type. So a node cannot contain them directly, and it needs pointers. The usual way is one `own` pointer for each branch.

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

The function `add` starts at the root. It goes left if the new word comes before the word of the leaf, and otherwise right. When it finds an empty place, it stores the new leaf there.

At the end of `main`, the `Tree` is destroyed. It owns the root, and every leaf owns the leaves directly below it. So all leaves are destroyed too, and you write no code for that.

The tree requests one block for each leaf. A tree with a thousand leaves of 40 bytes made 1,000 requests, for 40,000 bytes.

**A link back to the parent.** Sometimes a node must also know its parent. Use a plain pointer for that, without `own`. The parent owns the child, and the child only uses the parent.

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

The new folder `made` stores the address of the folder it is in, which is `self`. So the function `add` must say `keep self`. This also means that the top folder must be made with `alloc`. The pointer to the parent stays valid as long as the child exists, because the parent destroys its children when it is destroyed.

**A node with two parents.** If a node has two parents, neither of them can own it, because then both would delete it. Instead, one list owns all nodes, and every link between the nodes is a plain pointer.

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

The output shows that the persons are destroyed in the reverse order: the last one in the list goes first. No person owns another person, so this order causes no problem.

There is one condition. A `destruct` must not use a link to another person, because that person may already be gone. Two more things can be needed in a real program:

- If you read the names from a file, each person needs a copy. Declare `own name: str` in `Person`, and write `name: text.copy(name)` in `add`.
- If a person can be removed earlier, the other persons may still point to them. [One object, several users](#one-object-several-users) shows how to handle that.

**A deep tree.** There is a limit to how deep a tree can be. When a leaf is destroyed, it also destroys the leaf below it. This is a call inside a call, and each call needs a frame on the stack. The function `walk` calls itself in the same way.

If the words arrive in random order, the tree is only a few dozen levels deep. If they arrive in sorted order, each leaf is one level deeper than the last, and the tree becomes one long chain. A chain of a million nodes used up the stack when it was destroyed, in a release build on a Mac. With `anti run`, this already happened with 100,000 nodes.

So use a `List` for a long row. If you do need a chain, destroy it in a loop. Write that loop in the `destruct` of the object that owns the chain:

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

Look at the line `node.next = none;`. It removes the rest of the chain from the node. So `delete(node)` destroys only this one node, and the loop continues with the next.

### A buffer that is used again

In this problem, a loop makes a line of text in every turn. It writes the line somewhere, and after that it does not need the line any more. The program below uses the same `text.Builder` in every turn.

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

| How the text is made, for 1000 turns | Requests |
|---|---:|
| `text.format` and `delete` in every turn | 1,000 |
| a `text.Builder` that is made inside the loop | 1,000 |
| a `text.Builder` before the loop, with `clear()` in every turn | 1 |

`clear()` removes the letters but keeps the reserved memory. So the next turn can use the same memory. `clear()` of a `List`, a `Map` and a `Set` works in the same way.

So declare a buffer above the loop, and clear it at the start of each turn. This small change is often the cheapest way to improve a program.

### A cache

A cache stores results, so that a slow function runs only once for each question. You can use a `Map` from the question to the answer. The problem is that such a map only grows, because nothing is ever removed from it. The cache below has a limit of 64 answers.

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

The program asks for 10,000 answers, but there are only 50 different questions. So the slow function ran 50 times.

| How the answers are stored, for 1000 different questions | Requests | Bytes |
|---|---:|---:|
| a `Map` without a limit | 24 | 114,336 |
| a `Map` that is cleared at 64 entries | 12 | 6,768 |
| an array of 64 slots, `slots[n % 64]` | 0 | 0 |

Give every cache a limit from the start. The cache above removes all its answers when it is full. That is not the best method, but it is short and it works.

The array of slots in the last line of the table allocates nothing. The slot for a question is `n % 64`, so there is only one place where its answer can be. A new answer replaces the old one in that slot. [Chapter 25]({{% relref "25-memory-model#data-that-exists-as-long-as-the-program-runs" %}}) has an example of such a cache.

If the answers are objects or texts, the cache has to own them. Store the map in an `own` field, and empty it with `collection.delete_all(&self.known)`. With `clear()` you would lose the pointers, and the answers would never be freed. There are two more things to think about:

- When the cache is emptied, its answers are deleted. A caller that got an answer earlier can then no longer use it. So the caller must use an answer at once, or copy it.
- An `own` map deletes its keys too. So if the key is a `str`, make a copy of it with `text.copy`, but only if the key is not yet in the map. [A collection](#a-collection) shows how.

### Texts read from a file

A program reads a file of a thousand lines and needs the lines later. After reading, the whole file is already in one block of memory. So the lines can be views, which refer to the letters in that block.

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

The function `sort_by` sorts the views and copies no letters. The bytes and the views are in the same object, so they are destroyed together. If one function does all the work, you need no class. Two local variables with `defer delete` are enough.

The field `all` is not marked with `own`. An `own []str` would delete every text in it, but here the texts are parts of `bytes` and must not be deleted. So the `destruct` deletes only the slice. One more detail: if a file ends with a newline, the last text is empty.

| How the lines are stored, for 1000 lines after the file is read | Requests | What this means for the file |
|---|---:|---|
| views of the file, from `text.split` | 1 | the whole file must stay in memory |
| each line copied into a `mem.Arena`, and a list | 11 | you can free the bytes of the file |
| each line copied with `text.copy`, in an `own` list | 1,009 | you can free the bytes of the file, and also each line separately |

The lines had six or seven letters. Each number includes the one request of `text.split`.

Use views if you need most of the file. Use the `Arena` if you need only a small part of a large file, such as one name from each line. Use separate copies if lines are added and removed one by one.

### Objects that are made and destroyed all the time

In a game, shots, sparks and enemies appear and disappear all the time. But there is a largest number that can exist at once. For such things, use a pool. A pool is an array that you make in advance, with a count of the elements that are in use.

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

The first `live` places of the array contain the shots that exist now. To add a shot, `fire` writes it in the next free place and increases `live`. When a shot disappears, `step` decreases `live` and copies the last shot to the empty place:

```text
live 5     [ a ][ b ][ c ][ d ][ e ][   ][   ]
b ends     [ a ][ e ][ c ][ d ][   ][   ][   ]     live 4
```

The program does not increase `i` after this copy. The shot that is now in place `i` came from the end of the row, so the loop has not handled it yet.

| How the shots are stored, for 1000 shots | Requests |
|---|---:|
| `alloc` for each shot and `delete` when it disappears, in a `List<*Shot>` | 1,003 |
| the pool | 0 |

There are three things to know before you use a pool:

- The copy changes the order of the elements. If the order matters, move all later elements down by one place instead.
- If the elements are large, or if there are thousands of them, do not store the pool in the frame. Reserve one block for it with `alloc [n]T`.
- A shot does not stay at the same address. So no other part of the program may store the address of a shot.

**A pool of objects.** The program copies an element, so this works only for structs. For a class, the compiler says "a class value cannot be copied, pass `&x`". In that case, make all objects in advance, store pointers to them, and swap the pointers.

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

When an enemy dies, `end` swaps it with the last enemy that is alive. The object still exists, and `appear` uses it again later. No `destruct` runs when an enemy dies, so `appear` must set every field to a new value.

The address of an enemy stays the same here. But if you store such an address, the same object may later be used for a new enemy.

## One object, several users

In many programs, more than one object uses the same thing. For example, a ship is in the list of the fleet, it is shown on the radar, and its captain uses it. In Python, all three refer to the ship. It is freed when none of them refers to it any more. In Rust and C++ you can count the users with `Rc` and `shared_ptr`. Anti has no such count.

In Anti you choose one owner. Ask yourself which object decides that the ship is gone. It is not the radar or the captain, but the fleet. So the fleet owns the ship. The others borrow it: they have a plain pointer to it and never delete it.

An image that three windows show is the same kind of problem. One object for the whole program owns the image, and each window borrows it.

When the owner deletes the ship, the borrowers still have its address. So there is one rule: the owner tells the borrowers before it deletes the object.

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

To delete one ship, the program always calls the function `sink`. It does three things. It tells the radar to forget the ship, it removes the ship from the list, and it deletes the ship. After that call, the local variable `beagle` still contains the old address, so `main` does not use it again. The ships that are left, here the Argo, are deleted together with the fleet.

The fleet itself is made with `alloc`, and the reason is the function `launch`. It returns a pointer, and the compiler does not know where that pointer leads. It could be to a ship on the heap, or to something inside the fleet. If the fleet is a local variable, the compiler assumes that it leads into the fleet. The second example of [Mistakes the compiler finds](#mistakes-the-compiler-finds) shows the error you then get.

This works well if there are only a few borrowers and the owner knows all of them. If there are many, let them store a number instead of a pointer.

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

The number is the place of the ship in the list. Everybody can store it, and it stays correct when the list grows and moves its elements. To use a ship, you call `find` with the number. The result is a `?Ship`, so the compiler makes you handle the case that the ship is gone.

The function `sink` does not remove the ship from the list. It only marks it as no longer afloat. With `remove`, all ships behind it would move to another place, and their numbers would be wrong.

You may want to use the place of a ship that is gone for a new ship. Then an old number would find the new ship. To prevent that, count how often each place was used, and let the user store this count beside the number. The library does this for its files, sounds and jobs.

So use pointers if there are a few users and it is clear when they stop. Use numbers if there are many users, or if you save the objects to a file.

## A loop that allocates nothing

A game computes a picture sixty times a second. You cannot predict how long an allocation takes, so allocating in this loop can delay a picture. And if the memory runs out in the loop, the game stops in the middle.

So divide the program into two parts. Before the loop, reserve everything you need. In the loop, use only what you already have.

| Avoid this in the loop | Make this before the loop |
|---|---|
| `alloc` for each thing that appears | a pool with space for the largest number that can exist |
| `text.format` | a `text.Builder` with `clear()`, or pass an `f"..."` directly |
| a new `List` or `Map` in each turn | one, with `clear()` in each turn |
| `push` without a limit | a pool, or a list that no longer has to grow |
| `text.split` | a loop that searches the text with `text.find` |
| `fs.read_file` | open the file once with `fs.open`, and `read` into an array |

A `List` has no function that reserves space in advance. You can do it in two other ways. Use `alloc [n]T` and a count, as in a pool. Or `push` the largest number of elements before the loop and then call `clear()`, which keeps the reserved memory.

[A frame]({{% relref "22-graphics#a-frame" %}}) in chapter 22 does this for a game with a window.

### How to check it

You can skip this part until you have written such a loop. It shows how to test that the loop really allocates nothing.

The memory checks look for mistakes with memory while a program runs, and `anti run` turns them on. They can also print how often a program requested memory. So run your loop for a hundred turns and for a hundred thousand turns, and compare the two numbers.

The program in [A buffer that is used again](#a-buffer-that-is-used-again) accepts the number of turns as an argument. You turn on two options of the memory checks for one run. In a shell on macOS you write it like this:

```sh
ASAN_OPTIONS=print_stats=1:atexit=1 anti run -- 100
ASAN_OPTIONS=print_stats=1:atexit=1 anti run -- 100000
```

Each run prints a long report at its end. You only need the first line that starts with `Stats:`. This is what it looks like for the two runs, together with the output of the program:

```text
100 frames, 790 letters
Stats: 0M malloced (0M for red zones) by 260 calls

100000 frames, 1088890 letters
Stats: 0M malloced (0M for red zones) by 260 calls
```

Both runs made 260 requests. The second run had 99,900 more turns, but they added no request. So the loop allocates nothing. When `frame` used `text.format` instead, the second run made 100,259 requests, because each turn added one.

The number 260 itself does not matter, because the program and the checks also need memory outside the loop. Only the difference between the two runs counts.

## Common mistakes

For each of these mistakes you get an error from the compiler or a report from the memory checks. In a report, look for the first line that names one of your own files.

### Mistakes the compiler finds

**Storing the address of a local variable in something that keeps it.** A list keeps what you add to it, so every `push` has a `keep` parameter.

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

To fix this, write `let ann = alloc Player { name: "ann" };` with `defer delete(ann);`, and call `push` with `ann`.

**Storing a pointer that a method of a local object returned.** Here `add` returns a person that is on the heap. But `add` also gets the address of `family`, because every method gets the address of its object. So the compiler has to assume that the returned pointer leads to something inside `family`.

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

To fix this, make the owner with `let family = alloc Family { };` and `defer delete(family);`. You do not have to change anything else.

**A literal in an `own` field.** The object would delete its text when it is destroyed. But a literal is part of the program itself and cannot be freed.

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

To fix this, store a copy with `text.copy("zed")`, as the message says.

### Mistakes anti run finds

The compiler accepts these mistakes. The memory checks find them, but only if the program reaches the line while it runs.

| Mistake | The report starts with | How to fix it |
|---|---|---|
| no `delete` for an `alloc` | `LeakSanitizer: detected memory leaks` | write `defer delete(p);` below the `alloc`, or use an `own` field |
| `self.tool = new;` while an `own` field still has an old tool | `LeakSanitizer: detected memory leaks` | write `delete(self.tool);` before the `=`. First test that the new tool is not the same one |
| a `try` that fails between `alloc` and `return p` | `LeakSanitizer: detected memory leaks` | replace the `try` with `check(n) catch e { delete(p); fail e; };` |
| `clear()`, `remove` or `set` on an `own` list, which loses the old pointer | `LeakSanitizer: detected memory leaks` | call `collection.delete_all(&l)`, or `delete` what `remove` returns |
| one object in two `own` fields | `heap-use-after-free` in `anti_rt_delete` | mark only one field with `own`, and use a plain pointer in the other |
| the old text is deleted before the new text is copied from it | `heap-use-after-free` in one of your functions | first call `text.copy`, then `delete` |
| the result of `items()`, `refs()` or `text()` is used after the next change | `heap-use-after-free` in one of your functions | get the view after the change |
| `delete` of a part of a row, `delete(row[1..3])` | `attempting free on address which was not malloc()-ed` | write `delete(row)`, with the slice that `alloc` returned |

A report about a leak names the line with the `alloc`. It cannot name the line where the `delete` is missing.

### Mistakes that nothing finds

- **An `Arena` or a list that only grows.** Every block has an owner, so the checks do not report a leak. If your program runs for a long time, watch how much memory it uses. Give everything that grows a limit.
- **A mistake in code that no test runs.** The checks only see the lines that run. So write a test for that code.
