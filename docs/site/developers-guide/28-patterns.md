---
title: "Patterns"
description: "Ready answers to problems that come back in many programs, each a complete program with its cost."
summary: "Nineteen small programs for returning problems: trees, graphs, state machines, listeners, a cache, undo, a parser, a table of commands, a queue of work and more. Then the habits of Java, Python, C and C++ that do not fit Anti."
date: 2026-12-26T12:00:00+01:00
lastmod: 2026-12-26T12:00:00+01:00
draft: true
weight: 280
tags: [compilers, programming-languages]
keywords: ["anti", "patterns", "tree", "graph", "state machine", "listener", "cache", "undo", "parser", "closure"]
---

Some problems come back in every second program. A folder holds folders. A window wants to know when a value changes. A user wants to undo. This chapter has an answer for each, as a complete program that you can copy and change.

Every pattern has the same parts: the problem, the program, how it works, and then three lines. "Take it" says when it fits. "Cost" says what it uses. "Avoid" names the mistake that people make with it.

| You want to | Pattern |
|---|---|
| keep objects of different types in one list | [A list of several kinds](#a-list-of-several-kinds) |
| store things inside things, such as folders | [A tree with parents](#a-tree-with-parents) |
| store things that refer to each other in any way | [A graph by index](#a-graph-by-index) |
| find an object by its name, and remove it again | [An index by name](#an-index-by-name) |
| point to something that may be gone | [A number in place of a pointer](#a-number-in-place-of-a-pointer) |
| allow only certain steps, in a certain order | [A state machine](#a-state-machine) |
| run the caller's code for each element | [A callback during the call](#a-callback-during-the-call) |
| tell others that something happened | [Events as values](#events-as-values) and [Listeners](#listeners) |
| not compute the same thing twice | [A cache](#a-cache) |
| take a change back | [Undo and redo](#undo-and-redo) |
| read a formula or a small language | [A parser by descent](#a-parser-by-descent) |
| run a function by its name | [A table of commands](#a-table-of-commands) |
| read settings that have defaults | [Settings of a user]({{% relref "14-files-time-system#settings-of-a-user" %}}) in chapter 14 |
| pass many options to a function | [Options in a struct](#options-in-a-struct) |
| let several threads work through a pile | [A queue of work](#a-queue-of-work) |
| close or free something, whatever happens | [A resource that always closes](#a-resource-that-always-closes) |
| put a text together from parts | [Building a text](#building-a-text) |
| total or list things per group | [Sort and group](#sort-and-group) |
| use an object of a C library | [A handle of C](#a-handle-of-c) |
| know which of your habits to drop | [Habits from other languages](#habits-from-other-languages) |

Two words come back often. An object **owns** another when it deletes it at its own end. It **borrows** another when it only points to it, and somebody else deletes it. [Chapter 25]({{% relref "25-memory-model" %}}) explains both from the start.

If you come from Java or Python, read [Habits from other languages](#habits-from-other-languages) first. Those tables are short, and they save the most time.

## Structures of objects

### A list of several kinds

A page consists of headings, bills, and later of other parts. One list has to hold them all, in order.

```anti
//! name: blocks
import anti.collection.{List};
import anti.io;
import anti.text;

interface Block
{
	/// Write the block to the end of `out`.
	fn write(self, out: *text.Builder);
}

class Heading implements Block
{
	pub words: str,

	pub fn write(self, out: *text.Builder)
	{
		out.add(f"== {self.words} ==\n");
	}
}

struct Line
{
	what: str,
	cents: int,
}

class Bill implements Block
{
	lines: List<Line>,

	pub fn add(self, keep what: str, cents: int)
	{
		self.lines.push(Line { what: what, cents: cents });
	}

	pub fn write(self, out: *text.Builder)
	{
		for line in self.lines {
			out.add(f"{line.what:<8}{line.cents:>6}\n");
		}
	}
}

fn main() -> int
{
	let page = List<*Block> { };
	defer collection.delete_all(&page);
	page.push(alloc Heading { words: "Table 4" });
	let bill = alloc Bill { };
	bill.add("soup", 420);
	bill.add("tea", 200);
	page.push(bill);

	let out = text.Builder { };
	for block in page {
		block.write(&out);
	}
	io.print(out.text());
	return 0;
}
```

```text output
== Table 4 ==
soup       420
tea        200
```

An interface names what every part can do. The list holds pointers to the interface, so it does not care which class is behind each. `delete_all` deletes the parts at the end of `main`. In a class, a field `own parts: List<*Block>` does the same without a line.

- Take it when the kinds carry different data, or when new kinds will come.
- Cost: one block of the heap per object, and 16 bytes per element of the list. A call goes through a table of functions.
- Avoid asking a part for its type and acting on the answer. A new kind then needs a change in every such place. Add a function to the interface.

[Chapter 27]({{% relref "27-designing-programs#enum-or-interface" %}}) compares this with an enum.

### A tree with parents

A folder holds folders, and each knows the folder it is in.

```anti
//! name: folders
import anti.collection.{List};
import anti.io;
import anti.text;

class Folder
{
	pub name: str,
	parent: ?*Folder = none,
	own children: List<*Folder>,

	/// Make a folder inside this one and give it. It stays this folder's.
	pub fn add(keep self, keep name: str) -> *Folder
	{
		let child = alloc Folder { name: name, parent: self };
		self.children.push(child);
		return child;
	}

	/// Write the names from the root down to this folder.
	pub fn write_path(self, out: *text.Builder)
	{
		if let parent = self.parent {
			parent.write_path(out);
			out.add("/");
		}
		out.add(self.name);
	}

	/// The number of folders here and below.
	pub fn count(self) -> int
	{
		let sum = 1;
		for child in self.children {
			sum += child.count();
		}
		return sum;
	}
}

fn main() -> int
{
	let root = alloc Folder { name: "music" };
	defer delete(root);
	root.add("jazz");
	let rock = root.add("rock");
	let live = rock.add("live");

	let path = text.Builder { };
	live.write_path(&path);
	io.println(f"{path.text()}, one of {root.count()} folders");
	return 0;
}
```

```text output
music/rock/live, one of 4 folders
```

```text
        own            own
music ------> rock ---------> live
  ^            |  ^             |
  +------------+  +-------------+
     parent           parent
```

The two directions are not equal. The way down is `own`, so a folder ends its children. The way up is a plain pointer. If both owned, each would delete the other. The pointer up is safe, because a child never outlives the folder that owns it.

`add` writes `keep self`, since the child stores the address of the folder. That has a result for the root. It must come from `alloc`, because a root in a local variable is refused:

```anti refused
//! error: `&root` refers to the local `root`, which ends at line
import anti.collection.{List};

class Folder
{
	pub name: str,
	parent: ?*Folder = none,
	own children: List<*Folder>,

	pub fn add(keep self, keep name: str)
	{
		self.children.push(alloc Folder { name: name, parent: self });
	}
}

fn main() -> int
{
	let root = Folder { name: "music" };
	root.add("jazz");
	return 0;
}
```

- Take it for anything that is inside one other thing: folders, menus, parts of a document.
- Cost: one block per node, and one more for the list of a node that has children.
- Avoid `own` on the way up. And leave the parent out when nothing asks for it, since it is one more pointer to keep right when a node moves.

### A graph by index

Stations of a metro are joined in any direction, in rings too. No station is inside another, so there is no natural owner among them. The network owns them all, and a station names its neighbours by their index in that list. A station holds a `List`, so it is a class, and the network holds it by pointer.

```anti
//! name: metro
import anti.collection.{List};
import anti.io;

class Station
{
	pub name: str,
	next: List<int>,
}

class Network
{
	own stations: List<*Station>,

	/// Add a station and give its index.
	pub fn add(self, keep name: str) -> int
	{
		self.stations.push(alloc Station { name: name });
		return self.stations.len() - 1;
	}

	/// Join the stations `a` and `b` in both directions.
	pub fn join(self, a: int, b: int)
	{
		self.stations[a].next.push(b);
		self.stations[b].next.push(a);
	}

	/// The number of stops from `from` to `to`, or `none` without a way.
	pub fn stops(self, from: int, to: int) -> ?int
	{
		let distance = List<?int> { };
		for i in 0..self.stations.len() {
			distance.push(none);
		}
		let queue = List<int> { };
		distance[from] = 0;
		queue.push(from);
		let done = 0;
		while done < queue.len() do {
			let here = queue[done];
			done += 1;
			let so_far = distance[here] ?? 0;
			if here == to {
				return so_far;
			}
			for there in self.stations[here].next {
				if distance[there] == none {
					distance[there] = so_far + 1;
					queue.push(there);
				}
			}
		}
		return none;
	}
}

fn main() -> int
{
	let metro = Network { };
	let harbour = metro.add("Harbour");
	let market = metro.add("Market");
	let museum = metro.add("Museum");
	let airport = metro.add("Airport");
	let old_town = metro.add("Old Town");
	metro.join(harbour, market);
	metro.join(market, museum);
	metro.join(museum, harbour);
	metro.join(museum, airport);
	for to in [airport, old_town] {
		let name = metro.stations[to].name;
		if let stops = metro.stops(harbour, to) {
			io.println(f"{name}: {stops} stops");
		} else {
			io.println(f"{name}: no way");
		}
	}
	return 0;
}
```

```text output
Airport: 2 stops
Old Town: no way
```

The network owns all stations, in one list. A station names its neighbours by their index in that list and not by a pointer. So a ring is no problem, and at the end each station is deleted once. `stops` walks outward from the start, one ring of neighbours after the other. This walk is called a breadth-first search.

- Take it when things refer to each other and nobody can say who owns whom.
- Cost: 8 bytes per direction of a connection, and a step through the list for each hop.
- Avoid removing a station from the middle of the list. Every index behind it would then name another station. When things come and go, take the pattern [A number in place of a pointer](#a-number-in-place-of-a-pointer).

### An index by name

A club finds its members by name, adds them and removes them. The names come from input that does not live long.

```anti
//! name: members
import anti.collection.{Map};
import anti.io;
import anti.text;

class Member
{
	own name: str,
	pub visits: int = 0,
}

/// The members of a club. The keys are the names in the members themselves.
class Club
{
	by_name: Map<str, *Member>,

	/// The member called `name`, which is made when there is none.
	pub fn member(self, name: str) -> *Member
	{
		if let known = self.by_name.get(name) {
			return known;
		}
		let member = alloc Member { name: text.copy(name) };
		self.by_name.set(member.name, member);
		return member;
	}

	/// Remove the member called `name`, and give whether there was one.
	pub fn remove(self, name: str) -> bool
	{
		let member = self.by_name.remove(name) else { return false; };
		delete(member);
		return true;
	}

	fn destruct(self)
	{
		for member in self.by_name.values() {
			delete(member);
		}
	}
}

fn main() -> int
{
	let club = Club { };
	for name in ["ann", "bob", "ann", "cas", "ann"] {
		club.member(name).visits += 1;
	}
	let gone = club.remove("bob");
	let ann = club.member("ann");
	io.println(f"bob removed: {gone}, ann came {ann.visits} times");
	return 0;
}
```

```text output
bob removed: true, ann came 3 times
```

```text
by_name:   key ---------+
           value --+    |
                   v    v
             Member    name: "ann"     the member owns this text
```

A map does not copy its keys. So the name needs an owner, and that is the member. The key is a view of the name in the member. When a member goes, first its entry leaves the map and then the member is deleted, name and all.

The map is a plain field, and `destruct` deletes the members. An `own` map would delete its keys as well, and then each name would be deleted twice. The name is private, because a change of it would leave the map with a wrong key.

- Take it when objects are looked up by a text and also removed.
- Cost: one block for the member and one for its name. A lookup takes the same time in a small and in a large club.
- Avoid an `own` map with copied keys when entries are removed. `remove` gives back the value alone. The copy of the key is then out of reach, and its memory is lost. For a map that only grows, that form is shorter, as [chapter 16]({{% relref "16-collections" %}}) shows.

### A number in place of a pointer

A tower aims at an enemy. Another tower removes that enemy. A pointer in the first tower would now lead to memory that belongs to nobody, and reading it is a grave mistake.

```anti
//! name: tickets_by_id
import anti.collection.{List, Map};
import anti.io;

class Enemy
{
	pub name: str,
	pub health: int,
}

class World
{
	own enemies: Map<int, *Enemy>,
	last_id: int = 0,

	/// Add an enemy and give its id, which no other enemy ever gets.
	pub fn add(self, keep name: str, health: int) -> int
	{
		self.last_id += 1;
		self.enemies.set(self.last_id, alloc Enemy { name: name, health: health });
		return self.last_id;
	}

	pub fn find(self, id: int) -> ?*Enemy
	{
		return self.enemies.get(id);
	}

	/// Take `damage` from the enemy `id`, which goes away at 0.
	pub fn hit(self, id: int, damage: int)
	{
		let enemy = self.find(id) else { return; };
		enemy.health -= damage;
		if enemy.health <= 0 {
			self.enemies.remove(id);
			delete(enemy);
		}
	}
}

struct Tower
{
	target: int,
}

fn main() -> int
{
	let world = World { };
	let troll = world.add("troll", 10);
	let towers = [Tower { target: troll }, Tower { target: troll }];
	for tower in towers {
		if let enemy = world.find(tower.target) {
			io.println(f"hit the {enemy.name}");
			world.hit(tower.target, 12);
		} else {
			io.println("the target is gone, look for another");
		}
	}
	return 0;
}
```

```text output
hit the troll
the target is gone, look for another
```

The tower holds a number, the id. To use it, it asks the world, and the answer may be `none`. So the question "is it still there?" cannot be forgotten. The world hands out each number once. An old number therefore never names a new enemy.

- Take it when an object can go away while others still refer to it: enemies, open documents, sessions of users.
- Cost: one block per enemy, and a lookup in the map for each use. When many come and go and nobody refers to them by number, a pool of [chapter 26]({{% relref "26-choosing-memory" %}}) is faster and allocates nothing.
- Avoid storing the pointer that `find` gave. It is good until the next change of the world. Keep the number and ask again.

## Behaviour

### A state machine

A parcel is packed, then on the way, then delivered. Some events make sense in one state and not in another.

```anti
//! name: parcel
import anti.io;

enum State { Packed, OnTheWay, Delivered, Returned }

enum Event { PickedUp, HandedOver, Refused }

/// The state after `event`, or `none` when it cannot happen in `state`.
fn next(state: State, event: Event) -> ?State
{
	switch state {
		State.Packed => {
			if event == Event.PickedUp {
				return State.OnTheWay;
			}
		},
		State.OnTheWay => {
			if event == Event.HandedOver {
				return State.Delivered;
			}
			if event == Event.Refused {
				return State.Returned;
			}
		},
		State.Delivered, State.Returned => { },
	}
	return none;
}

fn main() -> int
{
	let state = State.Packed;
	for event in [Event.PickedUp, Event.HandedOver, Event.Refused] {
		let after = next(state, event) else {
			io.println(f"{event} makes no sense when {state}");
			continue;
		};
		io.println(f"{state} -> {after}");
		state = after;
	}
	return 0;
}
```

```text output
Packed -> OnTheWay
OnTheWay -> Delivered
Refused makes no sense when Delivered
```

The two enums name all states and all events. One function, `next`, holds every rule. It changes nothing, so a test can call it for each pair. `none` means "not in this state", and the caller decides whether that is an error.

There is no `else` in the `switch`. A new state is then a compile error until `next` says what happens in it. The arm for `Delivered` and `Returned` is empty on purpose, and says that these are the ends.

- Take it when you find two or more `bool` fields such as `started` and `finished`. Four combinations exist, and only three make sense.
- Cost: 4 bytes for the state, and no memory from the heap.
- Avoid changing the state in more than one place. Everybody calls `next`.

### A callback during the call

A callback is a function that you hand to another one, which calls it. Here a hall calls the caller's code for each free seat.

```anti
//! name: visit
import anti.io;

struct Seat
{
	row: int,
	number: int,
	taken: bool = false,
}

class Hall
{
	seats: [6]Seat = [Seat { row: 0, number: 0 }; 6],

	pub fn construct(self)
	{
		for i in 0..6 {
			self.seats[i] = Seat { row: i / 3 + 1, number: i % 3 + 1 };
		}
	}

	/// Call `f` for each free seat.
	pub fn each_free(self, f: fn(*Seat))
	{
		for seat in &self.seats {
			if !seat.taken {
				f(seat);
			}
		}
	}
}

fn main() -> int
{
	let hall = Hall();
	let wanted = 4;
	hall.each_free(fn(seat) {
		if wanted > 0 {
			seat.taken = true;
			wanted -= 1;
		}
	});
	hall.each_free(fn(seat) { io.println(f"row {seat.row}, seat {seat.number} is free"); });
	return 0;
}
```

```text output
row 2, seat 2 is free
row 2, seat 3 is free
```

`for seat in &self.seats` gives the address of each seat, because of the `&`. So a change through `seat` changes the hall and not a copy.

The function in the braces is written on the spot, and it uses `wanted` of `main` directly. Such a function is called a closure. It reads and changes the variables around it, and it does not copy them. That is safe because of one rule: a closure stands as an argument alone. It cannot be stored or returned, so it never outlives those variables.

```anti refused
//! error: a function literal stands as an argument
class Button
{
	pub run: fn(int),
}

fn main() -> int
{
	let count = 0;
	let button = Button { run: fn(n) { count += n; } };
	return count;
}
```

For code that is kept for later there are two forms. A field of a function type holds a named function, which has no variables around it. [A table of commands](#a-table-of-commands) uses that. When the kept code needs data, make it an object behind an interface, as [Listeners](#listeners) does. The fields of the object take the place of the variables around a closure.

- Take it to walk, to sort, to filter: whenever the called function is done with your code at the end of the call.
- Cost: nothing from the heap. The closure itself is 16 bytes in the frame, and 8 for each variable it uses.
- Avoid it where a loop does the work. For one list that you can reach, `for` is shorter.

### Events as values

A game changes its state, and three parts must hear of it: the sound, the screen and the log. The game should not know about any of them.

```anti
//! name: events
import anti.collection.{List};
import anti.io;

enum What { Scored, Won }

struct Event
{
	what: What,
	player: int,
}

class Match
{
	points: [2]int = [0; 2],
	events: List<Event>,

	pub fn score(self, player: int)
	{
		self.points[player] += 1;
		self.events.push(Event { what: What.Scored, player: player });
		if self.points[player] == 3 {
			self.events.push(Event { what: What.Won, player: player });
		}
	}

	/// Take the oldest event out, or give `none`.
	pub fn next_event(self) -> ?Event
	{
		if self.events.len() == 0 {
			return none;
		}
		return self.events.remove(0);
	}
}

fn sound(event: Event)
{
	if event.what == What.Scored {
		io.println("sound: beep");
	}
}

fn screen(event: Event)
{
	switch event.what {
		What.Scored => io.println(f"screen: a point for player {event.player}"),
		What.Won => io.println(f"screen: player {event.player} wins"),
	}
}

fn log(event: Event)
{
	io.println(f"log: {event.what as int} {event.player}");
}

fn main() -> int
{
	let game = Match { };
	for player in [0, 1, 0, 0] {
		game.score(player);
	}
	while true do {
		let event = game.next_event() else { break; };
		sound(event);
		screen(event);
		log(event);
	}
	return 0;
}
```

```text output
sound: beep
screen: a point for player 0
log: 0 0
sound: beep
screen: a point for player 1
log: 0 1
sound: beep
screen: a point for player 0
log: 0 0
sound: beep
screen: a point for player 0
log: 0 0
screen: player 0 wins
log: 1 0
```

The match writes down what happened, as small values in a list. The loop takes each one out and hands it to every part. A fourth part is one more line there. Nobody holds a pointer to anybody, so nothing can be left pointing at an object that is gone. A test reads the events and needs neither sound nor screen.

- Take this first, before listeners. Any program with a main loop can use it.
- Cost: 16 bytes per event, in a list that keeps its room. `remove(0)` moves the events behind it, which is nothing for a handful. For thousands per turn, walk the list and `clear()` it.
- Avoid putting pointers into the events, because that brings the problem back. Use a number that names the thing.

### Listeners

Sometimes the others must hear of it at once, and there is no main loop to ask. Then an object keeps a list of who wants to know.

```anti
//! name: listeners
import anti.collection.{List};
import anti.io;

interface Listener
{
	fn warmed(self, degrees: int);
}

/// Tells its listeners about every new temperature. It owns none of them.
class Oven
{
	listeners: List<*Listener>,

	pub fn listen(self, keep who: *Listener)
	{
		self.listeners.push(who);
	}

	pub fn unlisten(self, who: *Listener)
	{
		for i in 0..self.listeners.len() {
			if self.listeners[i] == who {
				self.listeners.remove(i);
				return;
			}
		}
	}

	pub fn set(self, degrees: int)
	{
		for who in self.listeners {
			who.warmed(degrees);
		}
	}
}

class Alarm implements Listener
{
	oven: *Oven,
	limit: int,

	pub fn construct(keep self, keep oven: *Oven, limit: int)
	{
		self.oven = oven;
		self.limit = limit;
		oven.listen(self);
	}

	pub fn warmed(self, degrees: int)
	{
		if degrees > self.limit {
			io.println(f"alarm: {degrees} is over {self.limit}");
		}
	}

	fn destruct(self)
	{
		self.oven.unlisten(self);
	}
}

fn main() -> int
{
	let oven = alloc Oven { };
	defer delete(oven);
	let low = alloc Alarm(oven, 180);
	let high = alloc Alarm(oven, 220);
	defer delete(high);
	oven.set(200);
	delete(low);
	oven.set(230);
	return 0;
}
```

```text output
alarm: 200 is over 180
alarm: 230 is over 220
```

`keep self` in the `construct` says that somebody stores the address of the new alarm: the oven does. So an alarm must stay at one address, and it comes from `alloc`. The `listen` stands last, when the fields have their values.

The danger is a listener that ends while the oven still points to it. If nobody told the oven, the next `set` calls a function of a deleted object. Neither the compiler nor the oven can see that. A run with the memory checks does, and this is the start of its report for a program without `unlisten`:

```text
==56990==ERROR: AddressSanitizer: heap-use-after-free on address 0x602000000138
READ of size 8 at 0x602000000138 thread T0
```

So the pattern ties the two ends together. The alarm enters itself in its `construct` and removes itself in its `destruct`. No caller can forget either.

The oven must live longer than its alarms, because each alarm calls it at the end. `main` makes the oven first and deletes it last. A `defer` runs in the reverse order, which gives exactly that.

- Take it when the reaction cannot wait, or when the listeners come and go on their own.
- Cost: 16 bytes per listener and one call through a table for each.
- Avoid adding or removing a listener inside `warmed`. The list would change while `set` walks it, and a dev build stops the program there. Note the wish in a field and do it after the walk.

### A cache

Some answers take long to get, and the same question comes again. Keep the answers. The simple case, with numbers, is in [chapter 26]({{% relref "26-choosing-memory" %}}). Here the answers are texts, so somebody has to own them. A program reads small files again and again:

```anti
//! name: cache
import anti.collection.{Map};
import anti.fs;
import anti.io;
import anti.text;

const MOST_FILES: int = 100;

/// The bytes of files that were read before.
class Files
{
	own known: Map<str, []byte>,
	pub reads: int = 0,

	/// The bytes of the file `path`, which may fail. They stay the cache's. Use
	/// them before the next call, which may empty the cache.
	pub fn bytes_of(self, path: str) -> []byte may fail
	{
		if let found = self.known.get(path) {
			return found;
		}
		let data = try fs.read_file(path);
		self.reads += 1;
		if self.known.len() == MOST_FILES {
			collection.delete_all(&self.known);
		}
		self.known.set(text.copy(path), data);
		return data;
	}
}

fn main() -> int
{
	fs.write_file("page.txt", b"welcome") catch fatal;
	let files = Files { };
	let sum = 0;
	for i in 0..5 {
		let data = files.bytes_of("page.txt") catch fatal;
		sum += data.len;
	}
	io.println(f"{sum} bytes given, {files.reads} file read");
	fs.remove("page.txt") catch fatal;
	return 0;
}
```

```text output
35 bytes given, 1 file read
```

`bytes_of` looks in the map first and reads only when it finds nothing. The `own` map deletes its keys and its values, so the key is a copy that the map may delete. The limit belongs to the pattern, since a map without one grows as long as the program runs. A full cache is emptied with `delete_all`, which frees what it holds. `clear()` would lose it.

- Take it after you have measured that getting the answer is what takes the time. [Chapter 21]({{% relref "21-performance#finding-what-is-slow" %}}) shows how.
- Cost: a block for each key and each answer, and three blocks for the map.
- Avoid caching an answer that depends on more than the question. When `page.txt` changes, this cache keeps giving the old text.

### Undo and redo

A user changes cells of a sheet and wants to go back, step by step.

```anti
//! name: undo
import anti.collection.{List};
import anti.io;

struct Change
{
	cell: int,
	before: int,
	after: int,
}

class Sheet
{
	cells: [3]int = [0; 3],
	done: List<Change>,
	undone: List<Change>,

	pub fn set(self, cell: int, value: int)
	{
		self.done.push(Change { cell: cell, before: self.cells[cell], after: value });
		self.undone.clear();
		self.cells[cell] = value;
	}

	/// Take the last change back, and give whether there was one.
	pub fn undo(self) -> bool
	{
		let change = self.done.pop() else { return false; };
		self.cells[change.cell] = change.before;
		self.undone.push(change);
		return true;
	}

	/// Do again what `undo` took back last, and give whether there was any.
	pub fn redo(self) -> bool
	{
		let change = self.undone.pop() else { return false; };
		self.cells[change.cell] = change.after;
		self.done.push(change);
		return true;
	}
}

fn show(what: str, sheet: *Sheet)
{
	io.println(f"{what:<6}{sheet.cells[0]} {sheet.cells[1]} {sheet.cells[2]}");
}

fn main() -> int
{
	let sheet = Sheet { };
	sheet.set(0, 5);
	sheet.set(1, 7);
	sheet.set(0, 6);
	show("set", &sheet);
	sheet.undo();
	sheet.undo();
	show("undo", &sheet);
	sheet.redo();
	show("redo", &sheet);
	return 0;
}
```

```text output
set   6 7 0
undo  5 0 0
redo  5 7 0
```

Each change is written down with the value before and the value after. `undo` moves the last change from one list to the other, and `redo` moves it back. A new change empties the second list, since what was undone no longer follows from what is there.

- Take it when every change passes through one function. That is worth arranging even before you need undo.
- Cost: 24 bytes per change, and nothing for the cells that did not change. The list grows with every change, so drop the oldest ones past a limit.
- Avoid a copy of the whole document per step, unless the document is small. And write `before` down before you change the cell, or it holds the new value.

A drawing has changes of several kinds: a shape is added, or one is moved. Then each kind is a class behind an interface, and it holds what it needs to go both ways:

```anti
//! name: drawing
import anti.collection.{List};
import anti.io;

struct Shape
{
	x: int,
	y: int,
}

interface Step
{
	fn redo(self, shapes: *List<Shape>);
	fn undo(self, shapes: *List<Shape>);
}

class Added implements Step
{
	shape: Shape,

	pub fn redo(self, shapes: *List<Shape>) { shapes.push(self.shape); }

	pub fn undo(self, shapes: *List<Shape>) { shapes.pop(); }
}

class Moved implements Step
{
	index: int,
	right: int,

	pub fn redo(self, shapes: *List<Shape>) { shapes.items()[self.index].x += self.right; }

	pub fn undo(self, shapes: *List<Shape>) { shapes.items()[self.index].x -= self.right; }
}

class Drawing
{
	pub shapes: List<Shape>,
	own done: List<*Step>,
	own undone: List<*Step>,

	/// Do `step` and keep it. The drawing deletes it.
	pub fn run(self, keep step: *Step)
	{
		step.redo(&self.shapes);
		self.done.push(step);
		collection.delete_all(&self.undone);
	}

	pub fn undo(self)
	{
		let step = self.done.pop() else { return; };
		step.undo(&self.shapes);
		self.undone.push(step);
	}

	pub fn redo(self)
	{
		let step = self.undone.pop() else { return; };
		step.redo(&self.shapes);
		self.done.push(step);
	}
}

fn main() -> int
{
	let drawing = Drawing { };
	drawing.run(alloc Added { shape: Shape { x: 1, y: 1 } });
	drawing.run(alloc Moved { index: 0, right: 5 });
	io.println(f"moved to {drawing.shapes[0].x}");
	drawing.undo();
	io.println(f"back at {drawing.shapes[0].x}");
	drawing.undo();
	io.println(f"{drawing.shapes.len()} shapes");
	drawing.redo();
	drawing.redo();
	io.println(f"again at {drawing.shapes[0].x}");
	return 0;
}
```

```text output
moved to 6
back at 1
0 shapes
again at 6
```

`run` does a new step and keeps it, and the two lists own their steps. A step that was undone and can no longer be redone is deleted by `delete_all`. For "delete a shape", write a third class that keeps the shape and its place. Nothing else changes.

## Text and commands

### A parser by descent

A user types `2 * (3 + 4) - 5`, and the program must compute it. The `*` binds stronger than the `+`, and brackets change the order.

First write the rules down. A sum is products with `+` or `-` between them. A product is atoms with `*` between them. An atom is a number, or a sum in brackets.

```text
sum     = product { ("+" | "-") product }
product = atom { "*" atom }
atom    = number | "(" sum ")"
```

`{ }` means "any number of times" and `|` means "or". Then each rule becomes one function, which reads its part and steps over it. `b"+"` is the text `+` as bytes, so `b"+"[0]` is the one byte of it:

```anti
//! name: calculator
import anti.io;
import anti.text;

class Parser
{
	line: str,
	at: int = 0,

	/// The next byte that is no space, or 0 at the end.
	fn peek(self) -> byte
	{
		while self.at < self.line.len && self.line[self.at] == b" "[0] do {
			self.at += 1;
		}
		if self.at == self.line.len {
			return 0;
		}
		return self.line[self.at];
	}

	/// Step over `wanted` and give true, or stay and give false.
	fn accept(self, wanted: byte) -> bool
	{
		if self.peek() != wanted {
			return false;
		}
		self.at += 1;
		return true;
	}

	/// sum = product { ("+" | "-") product }
	fn sum(self) -> int may fail
	{
		let value = try self.product();
		while true do {
			if self.accept(b"+"[0]) {
				let right = try self.product();
				value += right;
			} else if self.accept(b"-"[0]) {
				let right = try self.product();
				value -= right;
			} else {
				return value;
			}
		}
	}

	/// product = atom { "*" atom }
	fn product(self) -> int may fail
	{
		let value = try self.atom();
		while self.accept(b"*"[0]) do {
			let right = try self.atom();
			value *= right;
		}
		return value;
	}

	/// atom = number | "(" sum ")"
	fn atom(self) -> int may fail
	{
		if self.accept(b"("[0]) {
			let value = try self.sum();
			if !self.accept(b")"[0]) {
				fail f"expected `)` at position {self.at + 1}";
			}
			return value;
		}
		self.peek();
		let start = self.at;
		while self.at < self.line.len && is_digit(self.line[self.at]) do {
			self.at += 1;
		}
		if self.at == start {
			fail f"expected a number at position {start + 1}";
		}
		return try text.parse_int(self.line[start..self.at]);
	}
}

fn is_digit(b: byte) -> bool
{
	return b >= b"0"[0] && b <= b"9"[0];
}

/// The value of the whole of `line`, which may fail.
fn calculate(line: str) -> int may fail
{
	let parser = Parser { line: line };
	let value = try parser.sum();
	parser.peek();
	if parser.at != line.len {
		fail f"expected the end at position {parser.at + 1}";
	}
	return value;
}

fn main() -> int
{
	for line in ["2 + 3 * 4", "2 * (3 + 4) - 5", "2 * (3 + 4", "7 seven", "4 + * 2"] {
		let value = calculate(line) catch e {
			io.println(f"{line}: {e.message}");
			continue;
		};
		io.println(f"{line} = {value}");
	}
	return 0;
}
```

```text output
2 + 3 * 4 = 14
2 * (3 + 4) - 5 = 9
2 * (3 + 4: expected `)` at position 11
7 seven: expected the end at position 3
4 + * 2: expected a number at position 5
```

The order of the operators comes out by itself. `sum` calls `product`, so the `*` is done before the `+` sees the result. An atom in brackets calls `sum` again, and that is how brackets work to any depth.

The position in each error counts from 1, as a person does.

- Take it for formulas, filters, and small files with a structure of their own. For a line such as `name = value`, `text.find` and `text.split` are enough.
- Cost: nothing from the heap when the text is right. Each open bracket takes three calls deep, so an input of a million brackets would use up the stack. Count the depth and fail when strangers write the input.
- Avoid skipping the check for the end. Without it, `7 seven` gives 7. A result past the range of `int` stops a dev build and is a wrong number in a release build. Check the size of the numbers when strangers write the input.

### A table of commands

The user types a word, and the program runs the function that belongs to it.

```anti
//! name: commands
import anti.io;
import anti.text;

/// The most cents that one command moves.
const MOST_CENTS: int = 100_000_000;

struct Account
{
	cents: int,
}

struct Command
{
	name: str,
	help: str,
	run: fn(*Account, str) may fail,
}

/// The cents that a user typed, which may fail.
fn parse_cents(typed: str) -> int may fail
{
	let cents = try text.parse_int(typed);
	if cents < 1 || cents > MOST_CENTS {
		fail f"type a number from 1 to {MOST_CENTS}";
	}
	return cents;
}

fn put_in(account: *Account, rest: str) may fail
{
	let cents = try parse_cents(rest);
	account.cents += cents;
}

fn take_out(account: *Account, rest: str) may fail
{
	let cents = try parse_cents(rest);
	if cents > account.cents {
		fail f"there are only {account.cents} cents";
	}
	account.cents -= cents;
}

fn show(account: *Account, rest: str) may fail
{
	if rest.len != 0 {
		fail "`show` takes nothing after it";
	}
	io.println(f"{account.cents} cents");
}

fn run_line(commands: []Command, account: *Account, line: str) may fail
{
	let at = text.find(line, " ") ?? line.len;
	let name = line[0..at];
	let rest = text.trim(line[at..line.len]);
	for command in commands {
		if command.name == name {
			try command.run(account, rest);
			return;
		}
	}
	fail f"`{name}` is no command";
}

fn main() -> int
{
	let table = [
		Command { name: "in", help: "in <cents>    put money in", run: put_in },
		Command { name: "out", help: "out <cents>   take money out", run: take_out },
		Command { name: "show", help: "show          tell what is there", run: show },
	];
	let commands = table[0..table.len];
	for command in commands {
		io.println(command.help);
	}
	let account = Account { cents: 0 };
	for line in ["in 500", "out 120", "show", "out 900", "in lots", "in -900", "dance"] {
		run_line(commands, &account, line) catch e { io.println(f"{line}: {e.message}"); };
	}
	return 0;
}
```

```text output
in <cents>    put money in
out <cents>   take money out
show          tell what is there
380 cents
out 900: there are only 380 cents
in lots: the text is not an integer
in -900: type a number from 1 to 100000000
dance: `dance` is no command
```

The table holds the name, the help text and the function of each command, side by side. A new command is one line, and it shows up in the help by itself. Every function in the table has the same type: `fn(*Account, str) may fail`.

`parse_cents` stands between the user and the account. Without its limits, `in -900` would take money out, and a huge number would overflow the sum.

The table is a local of `main`. A `const` holds numbers, texts and structs or arrays of them, and never a function. So `run_line` takes the table as a parameter.

- Take it from the fourth command on. For three, an `if` for each is shorter.
- Cost: 40 bytes per command, and a comparison of the name with each entry.
- Avoid a `Map` for a table of this size. It costs heap memory and gains nothing for ten names.

### Options in a struct

A function has six options, and most callers want to set one of them. Anti has default values for parameters. It has no named arguments, so to set the last option a caller would have to write all the others.

```anti
//! name: options
import anti.io;

struct Frame
{
	width: int = 20,
	corner: str = "+",
	line: str = "-",
	title: str = "",
}

fn draw(frame: Frame)
{
	io.print(frame.corner);
	io.print(frame.title);
	for i in frame.title.len..frame.width - 2 {
		io.print(frame.line);
	}
	io.println(frame.corner);
}

fn main() -> int
{
	draw(Frame { });
	draw(Frame { title: " Prices ", line: "=" });
	return 0;
}
```

```text output
+------------------+
+ Prices ==========+
```

Put the options in a struct whose fields have defaults. The literal names what it sets and leaves the rest out. A new option is a new field with a default, and no caller changes.

- Take it from the third optional parameter on.
- Cost: a copy of the struct per call, here 56 bytes in the frame.
- Avoid a default for something the caller has to decide. A field without a default must be named, and the compiler checks that.

### Building a text

A program makes a table of many lines. Anti has no `+` for texts, because each `+` would make a new text and leave the old one behind.

```anti
//! name: table_text
import anti.io;
import anti.text;

struct Score
{
	name: str,
	points: int,
}

/// The scores as a table. The caller deletes the text.
fn table(scores: []Score) -> str
{
	let out = text.Builder { };
	out.add("name      points\n");
	for score in scores {
		out.add(f"{score.name:<8}{score.points:>8}\n");
	}
	return text.copy(out.text());
}

fn main() -> int
{
	let scores = [Score { name: "ann", points: 1200 }, Score { name: "bob", points: 85 }];
	let made = table(scores[0..scores.len]);
	defer delete(made);
	io.print(made);
	return 0;
}
```

```text output
name      points
ann         1200
bob           85
```

A `text.Builder` is a buffer that grows. `add` writes at its end. `text()` shows what is there, as a view of the buffer. The view ends with the builder, so a text that leaves the function is a copy.

- Take it for three or more parts, or for any loop. For one line, `text.format(f"...")` is enough. To print, `io.println(f"...")` needs no text at all.
- Cost: the buffer, which grows by doubling, and one block for the copy.
- Avoid the copy when you can. Let the function take a `*text.Builder` and write into it, as `write` in [the first pattern](#a-list-of-several-kinds) does.

### Sort and group

Sales come in any order. The report wants them per city, with a total for each.

```anti
//! name: grouped
import anti.collection.{List};
import anti.io;

struct Sale
{
	city: str,
	cents: int,
}

fn main() -> int
{
	let sales = [
		Sale { city: "Oslo", cents: 500 },
		Sale { city: "Bonn", cents: 200 },
		Sale { city: "Oslo", cents: 900 },
		Sale { city: "Bonn", cents: 350 },
		Sale { city: "Oslo", cents: 100 },
	];
	collection.sort_by(sales[0..sales.len], fn(a, b) {
		if a.city != b.city {
			return a.city < b.city;
		}
		return a.cents > b.cents;
	});
	let first = 0;
	while first < sales.len do {
		let end = first;
		let sum = 0;
		while end < sales.len && sales[end].city == sales[first].city do {
			sum += sales[end].cents;
			end += 1;
		}
		io.println(f"{sales[first].city}: {end - first} sales, {sum} cents");
		for sale in sales[first..end] {
			io.println(f"    {sale.cents:>5}");
		}
		first = end;
	}
	return 0;
}
```

```text output
Bonn: 2 sales, 550 cents
      350
      200
Oslo: 3 sales, 1500 cents
      900
      500
      100
```

After the sort, all sales of one city stand next to each other. One walk is then enough. The inner loop runs to the end of the group, and `first..end` is the group itself, as a slice.

The function given to `sort_by` answers one question: does `a` come before `b`? Sorting by two things means asking about the first, and about the second only when the first is equal.

- Take it when you need the members of each group, or the groups in order.
- Cost: nothing is copied into groups. The sort allocates nothing and moves the elements in place.
- Avoid it for totals alone. A `Map<str, int>` with `set(city, (get(city) ?? 0) + cents)` gives them in one walk without a sort.

## Work and resources

### A queue of work

A pile of tasks takes unequal time, and the computer has more than one processor. Several threads should take tasks until the pile is gone.

```anti
//! name: work_queue
import anti.collection.{List};
import anti.io;
import anti.thread;

const WORKERS: int = 3;

fn is_prime(n: int) -> bool
{
	if n < 2 {
		return false;
	}
	let d = 2;
	while d * d <= n do {
		if n % d == 0 {
			return false;
		}
		d += 1;
	}
	return true;
}

/// The numbers from `first` up to `end`.
struct Range
{
	first: int,
	end: int,
}

/// Count the primes of each range that comes, until the queue is closed.
worker fn count(ranges: *thread.Channel<Range>) -> int
{
	let found = 0;
	while true do {
		let range = ranges.recv() else { break; };
		for n in range.first..range.end {
			if is_prime(n) {
				found += 1;
			}
		}
	}
	return found;
}

fn main() -> int
{
	let ranges = alloc thread.Channel<Range>(8);
	defer delete(ranges);
	let jobs = List<thread.Job<int>> { };
	for i in 0..WORKERS {
		jobs.push(thread.start(count, ranges));
	}
	for first in 0..10000 by 500 {
		ranges.send(Range { first: first, end: first + 500 });
	}
	ranges.close();
	let found = 0;
	for job in jobs {
		found += job.join();
	}
	io.println(f"{found} primes below 10000");
	return 0;
}
```

```text output
1229 primes below 10000
```

The channel is the pile. Each worker takes the next range as soon as it is done with the last one, so a slow range holds up one worker and not the others. `close` says that nothing more comes, and `recv` then gives `none`. Each worker returns what it found, and `join` waits for it and gives the number.

The workers share nothing but the channel. That is why there is no lock in the program. The channel comes from `alloc`, because the threads hold its address.

- Take it when tasks arrive over time, or when each takes a different time. For one operation on every element of an array, [`thread.parallel`]({{% relref "13-threads#workers" %}}) is shorter.
- Cost: a thread per worker, and a lock and a copy per task. A task should be much more work than that, so send ranges and not single numbers.
- Avoid a second channel that brings results back, unless somebody empties it all the time. When both channels are full, everybody waits for everybody.

### A resource that always closes

A file must be closed on every way out of a function, and there are many: the end, a `return`, and each `try`.

```anti
//! name: closed
import anti.fs;
import anti.io;
import anti.text;

const PATH: str = "patterns-log.txt";

/// Writes lines to a file, which it closes when it ends.
class Log
{
	file: fs.File,
	pub lines: int = 0,

	pub fn construct(self, path: str) may fail
	{
		self.file = try fs.open(path, fs.Mode.Write);
	}

	pub fn line(self, words: str)
	{
		self.file.write(text.to_bytes(words));
		self.file.write(b"\n");
		self.lines += 1;
	}

	/// Hand everything to the system, and report the first write that failed.
	pub fn finish(self) may fail
	{
		try self.file.flush();
	}

	fn destruct(self)
	{
		self.file.close();
	}
}

fn write_all(names: []str) may fail
{
	let log = try Log(PATH);
	for name in names {
		if name.len == 0 {
			fail f"name {log.lines + 1} is empty";
		}
		log.line(name);
	}
	try log.finish();
}

fn main() -> int
{
	let bad = ["ann", "", "cas"];
	write_all(bad[0..bad.len]) catch e { io.println(e.message); };
	let good = ["ann", "bob"];
	write_all(good[0..good.len]) catch fatal;
	let data = fs.read_file(PATH) catch fatal;
	defer delete(data);
	io.println(f"{data.len} bytes in the file");
	fs.remove(PATH) catch fatal;
	return 0;
}
```

```text output
name 2 is empty
8 bytes in the file
```

`self.file = try fs.open(...)` works because an `fs.File` is a struct, a small handle, so `=` copies it. An object of a class could not be put into the field like that.

`write_all` never mentions closing. A class object ends when its block ends, whichever way that happens, and its `destruct` closes the file. Even the `fail` in the middle of the loop goes through it.

A call may stand alone on its line when its function is not marked `may fail`. `write` of a file is such a function, although a disk can be full. The file remembers the first write that went wrong, and `flush` fails with it. A `destruct` cannot fail, so it cannot report that. So `finish` does, and `write_all` calls it as its last step.

For a resource that you use in one function only, write no class. Put a `defer` on the line after the opening:

```text
let file = try fs.open(path, fs.Mode.Write);
defer file.close();
```

- Take the class when the resource is used in more than one place, or when it is a field of something.
- Cost: nothing that you would not pay by hand.
- Avoid `defer` far from the opening. Between the two lines, a `try` would leave the resource open.

### A handle of C

Skip this pattern unless you call C. It builds on [chapter 17]({{% relref "17-c-interop" %}}).

A C library gives a pointer from an `open` function and wants it back in a `close` function. C programmers have to remember both. Wrap the pair in a class once.

The example takes the files of the C library itself, since every computer has them. Your library has other names and the same shape.

```anti
//! name: c_handle
import anti.c;
import anti.io;
import anti.text;

extern fn fopen(path: ?*byte, mode: ?*byte) -> ?*byte;
extern fn fputs(words: ?*byte, file: ?*byte) -> c.int;
extern fn ftell(file: ?*byte) -> c.long;
extern fn fclose(file: ?*byte) -> c.int;
extern fn remove(path: ?*byte) -> c.int;

/// A file of the C library, closed when the object ends.
class CFile
{
	handle: *byte,

	pub fn construct(self, path: str) may fail
	{
		let c_path = text.to_c(path);
		defer delete(c_path);
		let handle = fopen(c_path.ptr, "w".ptr) else {
			fail f"C cannot open `{path}`";
		};
		self.handle = handle;
	}

	pub fn put(self, words: str)
	{
		let c_words = text.to_c(words);
		defer delete(c_words);
		fputs(c_words.ptr, self.handle);
	}

	pub fn position(self) -> int
	{
		return ftell(self.handle) as int;
	}

	fn destruct(self)
	{
		fclose(self.handle);
	}
}

fn write(path: str) may fail
{
	let file = try CFile(path);
	file.put("hello ");
	file.put("from Anti");
	io.println(f"{file.position()} bytes written");
}

fn main() -> int
{
	write("patterns-c.txt") catch fatal;
	remove("patterns-c.txt".ptr);
	write("no-such-dir/patterns-c.txt") catch e { io.println(e.message); };
	return 0;
}
```

```text output
15 bytes written
C cannot open `no-such-dir/patterns-c.txt`
```

- The field is a `*byte` and not a `?*byte`. C may give a null pointer, and `construct` checks that in one place. After it, no function has to ask.
- `text.to_c` makes the text that C wants, which ends in a zero byte. C reads it during the call, so it is deleted right after.
- No `extern fn` is `pub`. The rest of the program sees `CFile` and never the pointer.

The three lines:

- Take it for every handle of C that lives longer than one function.
- Cost: 8 bytes for the pointer and 8 for the class, and the calls that you would write anyway.
- Avoid guessing the types. Nothing compares your `extern fn` with the header of C. For more than a few functions, let [`anti bind`]({{% relref "17-c-interop#anti-bind" %}}) write them.

## Habits from other languages

Each language teaches habits that are good there. These are the ones that work against you in Anti.

### From Java

| Habit | In Anti |
|---|---|
| `new` for every object | A `let` of a struct or a class needs no heap. Take `alloc` when the object must outlive the function or be shared. See [chapter 26]({{% relref "26-choosing-memory" %}}). |
| getters and setters for every field | A `pub` field, when anybody may read and write it. A function, when there is a rule or when others may only read. |
| an interface for each class, in case | An interface when the second class exists. |
| `throw` through many levels, a `catch (Exception e)` somewhere | `may fail` in each signature on the way. The reader sees what can fail. |
| `null` for "nothing" | `?T`. A plain `*Bike` is never `none`. |
| a class of static functions | Functions of a module. A module is a file, and needs no class around it. |

The first habit costs the most. In Java each object lies on the heap, and the collector finds the dead ones. In Anti each `alloc` is a block that somebody has to end.

### From Python

| Habit | In Anti |
|---|---|
| a `dict` as a record, `bike["hire"]` | A struct. The compiler finds a wrong name, and a field costs no lookup. |
| a function that gives back a number or `None` or a text | One type, `?int`, or `may fail`. |
| `a + b` for texts | `text.format` or a `Builder`. |
| `except: pass` | `catch e { }` with a decision in it. A failing call that nobody handles does not compile. |
| changing a list while walking it | Collect what has to change, and change it after the walk. |

The third and the fourth are refused by the compiler:

```anti refused
//! error: `+` needs numeric operands, found `str`
fn greet(name: str)
{
	let words = "hello " + name;
}
```

```anti refused
//! error: `remove` may fail and its error is not handled
import anti.fs;

fn forget(path: str)
{
	fs.remove(path);
}
```

The last one compiles, and a dev build stops at it. The message names the line of the change and the line of the walk:

```text
trap: `l` was changed while `for` walked it: changed at com/example/walkbad.anti:12 at com/example/walkbad.anti:11:2
```

### From C

| Habit | In Anti |
|---|---|
| a result through a pointer, `int read(int *out)` | Give the value back. Two values are a tuple or a struct. |
| -1 or `errno` for an error | `may fail`, which a caller cannot overlook. |
| `goto cleanup` | `defer`, or a class with `destruct`. |
| a pointer and a length as two parameters | A slice, which is both. |
| `char name[64]` for any text | `str` to read a text, `text.copy` to keep one. |
| global variables for the state of the program | An object that `main` makes and passes on. Tests then make their own. |
| `#define MAX 100` | `const MAX: int = 100;` |

### From C++

| Habit | In Anti |
|---|---|
| returning an object by value | A class object is never copied or moved. Give a pointer from `alloc`, or let the caller pass the object to fill in. |
| `unique_ptr` | `own` on a field, `defer delete(x)` in a function. |
| `shared_ptr` when the owner is unclear | Decide on an owner, and let the others borrow or hold a number. |
| copy constructors and `operator=` | A struct is copied whole. For a class write a function `copy` that says what a copy is. |
| two constructors | One `construct`, and static functions with names for the other ways. |
| templates that do work at compile time | Generics are for "the same code for another type" alone. |

```anti refused
//! error: a class value cannot be copied, pass `&x`
class Bike
{
	pub number: int,
}

fn make(number: int) -> Bike
{
	return Bike { number: number };
}
```

Anti has no counted pointer like `shared_ptr` in its library. It is seldom missed once each object has one owner. In the pattern [A graph by index](#a-graph-by-index) the network is the owner, and in [A number in place of a pointer](#a-number-in-place-of-a-pointer) the world is.

[Chapter 29]({{% relref "29-a-whole-program" %}}) puts several of these patterns into one program.
