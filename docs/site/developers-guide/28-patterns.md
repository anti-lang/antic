---
title: "Patterns"
description: "Solutions for problems that you meet in many programs, each with a complete program and its cost."
summary: "Nineteen solutions for common problems, each with a complete program: trees, graphs, state machines, listeners, a cache, undo, a parser, a table of commands, a queue of work and more. Then the habits from Java, Python, C and C++ that do not work well in Anti."
date: 2026-12-26T12:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 280
tags: [compilers, programming-languages]
keywords: ["anti", "patterns", "tree", "graph", "state machine", "listener", "cache", "undo", "parser", "closure"]
---

Some problems come up in many programs. A folder contains other folders. A window must be told when a value changes. A user wants to undo a step. A pattern is a known solution for such a problem. This chapter shows nineteen patterns, each with a complete program that you can copy and change.

Every pattern has the same parts. You first read what the problem is, then you see the program, and then you read how it works. At the end there are three points:

- **When to use it**: the situations that the pattern is meant for.
- **Cost**: how much memory and work it takes.
- **Avoid**: a common mistake with this pattern.

The costs mention two kinds of memory. The heap contains the memory that you reserve with `alloc`, and that the program must free again. The stack contains the variables of the functions that are running, and it needs no such work.

| You want to | Pattern |
|---|---|
| keep objects of different types in one list | [A list with objects of different types](#a-list-with-objects-of-different-types) |
| store things inside other things, such as folders | [A tree with parents](#a-tree-with-parents) |
| store things that can refer to each other in any way | [A graph by index](#a-graph-by-index) |
| find an object by its name, and be able to remove it | [An index by name](#an-index-by-name) |
| refer to an object that may be deleted in the meantime | [Using a number instead of a pointer](#using-a-number-instead-of-a-pointer) |
| allow only certain steps, in a certain order | [A state machine](#a-state-machine) |
| run code of the caller for each element | [Passing a function to a function](#passing-a-function-to-a-function) |
| tell other parts of the program that something happened | [Events as values](#events-as-values) and [Listeners](#listeners) |
| avoid computing the same result twice | [A cache](#a-cache) |
| let the user undo a change | [Undo and redo](#undo-and-redo) |
| read a formula or a small language | [A parser for formulas](#a-parser-for-formulas) |
| run a function when the user types its name | [A table of commands](#a-table-of-commands) |
| read settings that have default values | [Settings of a user]({{% relref "14-files-time-system#settings-of-a-user" %}}) in chapter 14 |
| pass many options to a function | [Options in a struct](#options-in-a-struct) |
| divide many tasks over several threads | [A queue of work](#a-queue-of-work) |
| close or free something, even when an error occurs | [A resource that always closes](#a-resource-that-always-closes) |
| build a text from parts | [Building a text](#building-a-text) |
| calculate a total or make a list for each group | [Sort and group](#sort-and-group) |
| use an object of a C library | [An object of a C library](#an-object-of-a-c-library) |
| know which of your habits do not work in Anti | [Habits from other languages](#habits-from-other-languages) |

This chapter often uses two words, own and borrow. An object owns a second object if it deletes that object when it is destroyed itself. An object borrows a second object if it only has a pointer to it, and other code deletes it. [Chapter 25]({{% relref "25-memory-model" %}}) explains both words from the beginning.

If you come from Java or Python, read [Habits from other languages](#habits-from-other-languages) first. It has short tables that show what you do differently in Anti.

## Structures of objects

### A list with objects of different types

A page consists of headings and bills, and later you may add other kinds of parts. You want one list that contains all these parts in the order of the page.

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

The interface `Block` says what every part of a page must be able to do: write itself. `Heading` and `Bill` both implement it. The list `page` contains pointers to `Block`, so it can contain objects of both classes. The loop in `main` calls `block.write`, and the program runs the function of the right class.

The line with `delete_all` deletes all the parts at the end of `main`. If the list is a field of a class, you can write `own parts: List<*Block>` instead. The parts are then deleted together with the object, and you do not have to call `delete_all`.

- When to use it: the kinds contain different data, or you expect to add new kinds later.
- Cost: one block of heap memory for each object, and 16 bytes for each element of the list. For each call, the program looks up the function in a table.
- Avoid asking a part for its type and then choosing what to do. If you add a new kind, you would have to change every place that does this. Add a function to the interface instead.

[Chapter 27]({{% relref "27-designing-programs#enum-or-interface" %}}) compares this pattern with an enum.

### A tree with parents

A folder contains other folders. Each folder also knows in which folder it is, so that it can write its full path.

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

The drawing shows that there are pointers in two directions, and they are different. The pointers down are in the `own` field `children`, so a folder deletes its children when it is destroyed. The pointer up, `parent`, is a normal pointer that owns nothing. If both directions were marked `own`, each folder would delete the other one. The pointer up is safe because a folder deletes its children, so a child is never there longer than its parent.

The function `add` is declared with `keep self`. The word `keep` says that a function stores the address it receives, so that the address is still used after the call. Here the new child stores the address of the folder in its field `parent`.

This has a consequence for the first folder, the root. You must make it with `alloc`. A local variable no longer exists when its block ends, so the compiler does not let you store its address:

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

- When to use it: every thing is inside exactly one other thing. Examples are folders, menus and the parts of a document.
- Cost: one block of heap memory for each node, where a node is one element of the tree. A node with children needs one more block for its list.
- Avoid `own` on the pointer up. Also leave the pointer to the parent out if you do not need it, because you must update it each time a node moves.

### A graph by index

The stations of a metro can be connected in any way, also in a ring. Things that are connected like this are called a graph. No station is inside another station, so you cannot say that one station owns another. In this program the network owns all stations. A station refers to its neighbours by their index in the list of the network.

`Station` contains a `List`, so it must be a class. The network therefore has a list of pointers to stations.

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

A station stores numbers and no pointers to other stations. A ring of stations is therefore no problem. When the network is destroyed, it deletes each station once.

The function `stops` counts the stops between two stations. It first visits the start, then all its neighbours, then the neighbours of those, and continues until it finds the destination. This way of searching is called a breadth-first search. The list `distance` remembers which stations were already visited. If a station cannot be reached, as `Old Town` here, the function returns `none`.

- When to use it: things refer to each other, and you cannot say which one owns which.
- Cost: 8 bytes for each direction of a connection. Each step to a neighbour reads the list of stations once.
- Avoid removing a station from the middle of the list. All stations after it would get another index, so the stored numbers would refer to the wrong stations. If things are often added and removed, use the pattern [Using a number instead of a pointer](#using-a-number-instead-of-a-pointer).

### An index by name

A club must be able to find its members by name, add them and remove them. The names come from input, such as a file, and the memory of that input is freed long before the club is.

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

A map does not copy its keys. It only stores the address and the length of the text, so other code must own that text. In this program the member owns it. `text.copy(name)` makes a copy of the name for the new member, and `self.by_name.set(member.name, member)` uses that same text as the key.

To remove a member, the program first removes the entry from the map. Then it deletes the member, and its name is deleted with it.

The map is a normal field without `own`, and the function `destruct` deletes the members. If the map were marked `own`, it would also delete its keys. Each name would then be deleted twice, once by the map and once by its member. The field `name` is private for another reason. If other code changed the name, the map would still have the old key.

- When to use it: you look objects up by a text, and you also remove them.
- Cost: one block of heap memory for the member and one for its name. Finding a member takes about the same time in a small club as in a large one.
- Avoid an `own` map with copied keys if you remove entries. The function `remove` returns only the value. Nothing points to the copy of the key any more, so its memory can never be freed. If you only add entries, an `own` map is shorter. [Chapter 16]({{% relref "16-collections" %}}) shows this.

### Using a number instead of a pointer

In a game, two towers aim at the same enemy. The first tower destroys the enemy, and the enemy is deleted. If the second tower had a pointer to the enemy, that pointer would now refer to memory that was freed. Reading that memory is a serious mistake, because it can contain anything.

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

A tower stores only a number, the id of its target. Each time the tower needs the enemy, it asks the world with `world.find`. The result is an optional value, because the enemy may be gone. The compiler makes you check for `none`, so you cannot forget to ask whether the enemy still exists. In the output, the first tower hits the troll and the second one finds that its target is gone.

The world never uses the same number twice. An old number can therefore never refer to a new enemy.

- When to use it: an object can be deleted while others still refer to it. Examples are enemies, open documents and the sessions of users.
- Cost: one block of heap memory for each enemy, and a search in the map each time you use the number. If many objects come and go and nothing refers to them by number, use a pool. A pool is faster and reserves no memory for each new object. [Chapter 26]({{% relref "26-choosing-memory#objects-that-are-made-and-destroyed-all-the-time" %}}) shows one.
- Avoid storing the pointer that `find` returned. The next change of the world may delete the enemy, and then the pointer is no longer valid. Store the number and call `find` again.

## Behaviour

### A state machine

A parcel is first packed, then it is on the way, and then it is delivered. At each moment only some events are possible. For example, a parcel that is not on the way cannot be delivered. A program that has a fixed set of states, with rules for going from one to the next, is called a state machine.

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

The enum `State` lists all states and the enum `Event` lists all events. All the rules are in one function, `next`. It receives a state and an event and returns the new state. If the event is not possible in that state, it returns `none`, and the caller decides whether that is an error. The function changes nothing, so a test can call it with every combination of state and event.

The `switch` has no `else`, and that is useful. If you add a state to the enum, the compiler gives an error until you handle the new state in `next`. The block for `Delivered` and `Returned` is empty on purpose. It shows that nothing can happen after these two states.

- When to use it: an object has two or more `bool` fields such as `started` and `finished`. Two such fields give four combinations, but only three of them make sense.
- Cost: 4 bytes for the state. No heap memory is reserved.
- Avoid changing the state in more than one place. All code must use `next`, so that the rules are always checked.

### Passing a function to a function

A callback is a function that you pass to another function, which then calls it. In this program, the function `each_free` of a hall calls a callback for each seat that is free.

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

The loop in `each_free` is written as `for seat in &self.seats`. Because of the `&`, `seat` is the address of the seat in the hall. A change through `seat` therefore changes the hall itself. Without the `&` you would get a copy.

In `main`, the callback is written directly in the call: `fn(seat) { ... }`. Such a function is called a closure. The first closure takes four seats, and it counts down with the variable `wanted` of `main`. A closure can read and change the variables around it. It does not copy them.

This is safe because of one rule: you can write a closure only as an argument of a call. You cannot store it or return it, so it is never used after those variables are gone. The compiler refuses this program, which stores a closure in a field:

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

If you want to keep code and run it later, you have two possibilities:

- Use a field with a function type, and store a named function in it. A named function does not use variables of another function. [A table of commands](#a-table-of-commands) does this.
- If the code also needs data, make an object that implements an interface, as [Listeners](#listeners) does. You put the data in the fields of the object, where a closure would use the variables around it.

The three points of this pattern:

- When to use it: visiting, sorting or filtering elements, and every other case where the function no longer needs your code after it returns.
- Cost: no heap memory. A closure takes 16 bytes on the stack, and 8 bytes for each variable it uses.
- Avoid it if a loop is enough. If you can reach the list directly, a `for` is shorter.

### Events as values

In a game, a player scores a point. Three other parts of the program need to know this: the sound, the screen and the log. The code of the game itself should not have to know these three parts.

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

The class `Match` does not call the other parts. It only adds a small value to the list `events` that says what happened. The loop in `main` takes the events out of the list one by one, and passes each event to `sound`, `screen` and `log`. If you want a fourth part, you add one line to that loop.

None of the parts has a pointer to another part. It can therefore not happen that a part uses an object that was already deleted. It is also good for testing. A test can read the events without playing sound or drawing on the screen.

- When to use it: try this pattern first, before you use listeners. It fits every program with a main loop.
- Cost: 16 bytes for each event. The list keeps its memory and uses it again. `remove(0)` moves all the events after the first one, which costs almost nothing for a handful of events. If there are thousands in each round, go through the list with a `for` and call `clear()` afterwards.
- Avoid pointers in the events, because an event can then refer to an object that was deleted. Use a number that identifies the object.

### Listeners

Sometimes other objects must be told about a change immediately, and there is no main loop that can read events. In that case an object can keep a list of the objects that want to be told. These objects are called its listeners.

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

The function `construct` of `Alarm` is declared with `keep self`, because the address of the new alarm is stored: the oven puts it in its list. The alarm must therefore stay at the same address, and you make it with `alloc`. The call of `oven.listen` is the last line of `construct`. At that point all fields of the alarm have a value.

In `main`, the first `oven.set(200)` is above the limit of `low` but not above the limit of `high`, so you see one message. Then `low` is deleted. The call `oven.set(230)` reaches only `high`, and that is the second message.

The danger of this pattern is a listener that is deleted while the oven still has a pointer to it. The next call of `set` would then call a function of a deleted object. The compiler cannot detect this mistake, and neither can the oven. The memory checks find it when the program runs. This is the start of their report for a version of the program without `unlisten`:

```text
==56990==ERROR: AddressSanitizer: heap-use-after-free on address 0x602000000138
READ of size 8 at 0x602000000138 thread T0
```

The words `heap-use-after-free` say that the program used heap memory after it was freed.

The pattern prevents this mistake. The alarm adds itself to the list in `construct`, and it removes itself in `destruct`. Both happen automatically, so the code that uses an alarm cannot forget them.

The oven must exist longer than its alarms, because each alarm calls the oven when it is destroyed. For this reason `main` makes the oven first. A statement after `defer` runs at the end of the block, and several of them run in reverse order. The oven is therefore deleted last.

- When to use it: the reaction cannot wait, or listeners are added and removed at any time.
- Cost: 16 bytes for each listener, and for each listener one call through a table of functions.
- Avoid adding or removing a listener inside `warmed`. This would change the list while the loop in `set` goes through it, and a dev build then stops the program. Store in a field what you want to do, and do it after the loop.

### A cache

Some results take a long time to get, and the program needs the same result more than once. You can then store the results and use them again. This is called a cache. [Chapter 26]({{% relref "26-choosing-memory#a-cache" %}}) shows a cache with numbers. In this program the results are the contents of files. They take up memory, so an object must own them. The program reads the same small files many times:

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

The function `bytes_of` first looks in the map. Only if it finds nothing there, it reads the file and stores the bytes. In the output you see that the program asked for the file five times, and that it was read once.

The map is marked `own`, so it deletes its keys and its values. A key must therefore be a text that the map may delete. That is why the program stores `text.copy(path)`.

A cache needs a limit, because otherwise it grows as long as the program runs. Here the limit is `MOST_FILES`. When the cache is full, `delete_all` empties the map and frees all the texts and bytes in it. The function `clear()` would only remove the entries. Their memory would then never be freed.

- When to use it: you measured your program, and getting the result is the part that takes the time. [Chapter 21]({{% relref "21-performance#finding-what-is-slow" %}}) shows how to measure.
- Cost: one block of heap memory for each key and one for each result, and three blocks for the map.
- Avoid a cache for a result that can change while the question stays the same. If the content of `page.txt` changes, this cache still returns the old content.

### Undo and redo

A user changes the cells of a sheet, and wants to undo these changes one by one.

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

For each change, the program stores the number of the cell, its value before the change and its value after it. `undo` takes the last change from the list `done`, puts the old value back, and moves the change to the list `undone`. `redo` does the opposite.

When the user makes a new change, `set` empties the list `undone`. The changes in that list were made on an older content of the sheet, so it no longer makes sense to repeat them.

- When to use it: every change goes through one function, as `set` here. It is a good idea to write your program like that even before you need undo.
- Cost: 24 bytes for each change. Cells that do not change cost nothing. The list grows with every change, so set a limit and remove the oldest changes when you reach it.
- Avoid a copy of the whole document for each step, unless the document is small. Also store the value `before` first and change the cell after that. Otherwise `before` contains the new value.

In a drawing program there are different kinds of changes. The user can add a shape, or move one. You then make a class for each kind of change, and all classes implement the same interface. An object of such a class contains the data it needs to do the change and to undo it:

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

`Drawing.run` does a new step and adds it to the list `done`. Both lists are marked `own`, so the drawing deletes the steps in them. After a new step, the steps in `undone` can no longer be repeated, and `delete_all` deletes them.

If you also want a step that deletes a shape, write a third class. It stores the shape and its place in the list, so that it can put the shape back. The rest of the program stays the same.

## Text and commands

### A parser for formulas

A user types the formula `2 * (3 + 4) - 5`, and the program must calculate the result. The program must do `*` before `+` and `-`, and it must do the part in brackets first. Code that finds the structure in a text is called a parser. The parser in this section works by descent. The function for a large part, such as a sum, calls the functions for the smaller parts in it.

First you write down the rules of the formulas. A sum consists of products with `+` or `-` between them. A product consists of atoms with `*` between them. An atom is a number, or a sum in brackets.

```text
sum     = product { ("+" | "-") product }
product = atom { "*" atom }
atom    = number | "(" sum ")"
```

In this notation, `{ }` means that the part can occur any number of times, also zero times. The sign `|` means "or".

Then you write one function for each rule. Each function reads its own part of the text and moves the position `at` past it. The program compares single bytes of the text. `b"+"` is the text `+` as bytes, so `b"+"[0]` is the byte for the plus sign.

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

The order of the operators follows from the way the functions call each other. `sum` calls `product` to get each of its numbers, so every `*` is calculated before the `+` or `-` around it. When `atom` finds an opening bracket, it calls `sum` again. In this way, brackets can contain other brackets.

The last three lines of the output are errors. Each message says at which position the mistake is. The first character has position 1, because that is how people count.

- When to use it: formulas, filters, and small files with their own structure. For a line such as `name = value` you do not need a parser. The functions `text.find` and `text.split` are enough.
- Cost: no heap memory if the text has no mistakes. Each opening bracket adds three function calls to the stack. A text with a million brackets would use up the stack. If you do not trust the people who write the text, count how deep the brackets go and fail at a limit.
- Avoid leaving out the check at the end of `calculate`. Without it, `7 seven` would give the result 7. Also think of results that are too large for an `int`. They stop a dev build, and in a release build they give a wrong number. If you do not trust the text, check the size of the numbers.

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

The array `table` contains a `Command` for each command, with its name, its help text and its function. If you want to add a command, you add one line to the table. The command then also appears in the help, because `main` prints the help texts from the table. All functions in the table must have the same type, which is `fn(*Account, str) may fail`.

The function `parse_cents` checks the number that the user typed before the account is changed. Without this check, `in -900` would take money out of the account. Without the upper limit, the total could become too large for an `int`.

The table is a local variable of `main`, and `run_line` receives it as a parameter, the slice `commands`. You cannot make the table a `const`. A `const` can contain numbers, texts, and structs or arrays of them, but never a function.

- When to use it: you have four commands or more. For three commands, an `if` for each command is shorter.
- Cost: 40 bytes for each command. To find a command, the program compares the name with the entries one after the other.
- Avoid a `Map` for a table of this size. It needs heap memory, and with ten names you gain nothing.

### Options in a struct

A function has six options, and most callers want to change only one of them. In Anti a parameter can have a default value, but you cannot name the parameter in the call. To set the last option, a caller would therefore have to write all the options before it.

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

The solution is a struct with a field for each option, and each field has a default value. The caller writes only the fields that must be different. In the second call of `draw` these are `title` and `line`. If you add an option later, you add a field with a default value, and the existing calls do not change.

- When to use it: a function has three optional parameters or more.
- Cost: each call copies the struct. Here that is 56 bytes on the stack.
- Avoid a default value for something that the caller must decide. If a field has no default, the caller must give it a value, and the compiler checks this.

### Building a text

A program makes a table with many lines and wants the whole table as one text. In Anti you cannot join two texts with `+`. Each `+` would have to reserve memory for a new text, and the old text would still be in memory.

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

A `text.Builder` contains a buffer, which is a block of memory that grows when needed. `add` writes at the end of this buffer. `text()` returns the text that is in it so far. This does not make a copy: the result refers to the memory of the builder. That memory is freed when the builder is destroyed, at the end of `table`. The function therefore returns a copy, and the caller must delete it.

- When to use it: the text has three or more parts, or you add parts in a loop. For one line, `text.format(f"...")` is enough. If you only want to print, use `io.println(f"...")`, which does not build a text at all.
- Cost: the buffer, which doubles its size when it is full, and one block of heap memory for the copy.
- Avoid the copy if you can. Give the function a parameter of the type `*text.Builder` and let it write into that builder. The function `write` in [the first pattern](#a-list-with-objects-of-different-types) does this.

### Sort and group

A list of sales is in no particular order. For a report you want the sales of each city together, with a total for each city.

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

The program first sorts the sales by city. After that, all sales of one city are next to each other, so it is enough to go through the array once. The inner `while` starts at the first sale of a city and stops at the first sale of another city. The slice `sales[first..end]` then contains exactly the sales of one city.

The function that you pass to `sort_by` answers one question: must `a` come before `b`? Here the program sorts by two things. The function first compares the cities. Only if they are equal, it compares the amounts.

- When to use it: you need the elements of each group, or you need the groups in a certain order.
- Cost: `sort_by` moves the elements inside the array and reserves no memory. The groups are not copied.
- Avoid it if you only need the totals. A `Map<str, int>` with `set(city, (get(city) ?? 0) + cents)` calculates them in one loop, without sorting.

## Work and resources

### A queue of work

You have many tasks, and some take longer than others. The computer has more than one processor. You want several threads to work on the tasks until all of them are done.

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

The program counts the prime numbers below 10000. It divides the numbers into ranges of 500, and each range is a task. The program starts three threads that run the function `count`. They are called workers. `main` sends the ranges into a channel, which is a queue that several threads can use safely. Each worker takes a range out of the channel, and takes the next one when it is done. A range that takes long therefore keeps only one worker busy, and the others continue.

`ranges.close()` says that no more ranges will come. When the channel is closed and empty, `recv` returns `none`, and the worker leaves its loop and returns its count. `job.join()` waits until a worker is done and returns that count.

The channel is the only thing that the workers share, so you do not need a lock in your own code. A lock makes sure that only one thread at a time uses some memory. The channel is made with `alloc`, because the threads store its address.

- When to use it: the tasks come in one after the other, or some take much longer than others. If you do the same operation on every element of an array, [`thread.parallel`]({{% relref "13-threads#workers" %}}) is shorter.
- Cost: one thread for each worker. For each task, the program takes a lock and makes a copy. The work of a task should be much more than that. So send ranges, and not single numbers.
- Avoid a second channel that sends results back, unless other code reads it all the time. If both channels are full, every thread waits for another one and the program never continues.

### A resource that always closes

You must close a file whenever you leave the function that uses it. A function can end in many places: at its last line, at a `return`, and at each `try`.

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

Look first at the line `self.file = try fs.open(path, fs.Mode.Write);`. It copies the opened file into the field. This is possible because `fs.File` is a small struct. An object of a class cannot be copied into a field like this.

The function `write_all` contains no code that closes the file. The variable `log` is an object of a class, so it is destroyed at the end of its block, however the block ends. Its function `destruct` then closes the file. This also happens when the `fail` in the middle of the loop ends the function.

The next point is about errors while writing. The function `write` of a file is not marked `may fail`, so you can call it without `try` or `catch`. Writing can still go wrong, for example because the disk is full. The file remembers the first write that failed, and `flush` then fails with that error. A `destruct` cannot fail, so it cannot report such an error to you. That is why the class has the function `finish`, and `write_all` calls it as its last step.

If you use a resource in only one function, you do not need a class. Write a `defer` on the line after the one that opens the resource:

```text
let file = try fs.open(path, fs.Mode.Write);
defer file.close();
```

- When to use the class: you use the resource in more than one place, or it is a field of another object.
- Cost: only the calls that you would also write without the class.
- Avoid other lines between the opening and the `defer`. If a `try` there leaves the function, the resource stays open.

### An object of a C library

You only need this pattern if you call C code. It uses what you learn in [chapter 17]({{% relref "17-c-interop" %}}).

Many C libraries have an `open` function that returns a pointer, and a `close` function to which you must pass that pointer. Such a pointer is called a handle. In C you must remember to call `close` yourself. In Anti you write one class that calls both functions, and then you use the class.

The example uses the file functions of the standard C library, because every computer has them. In your library the functions have other names, but you can use them in the same way.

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

Three parts of the class need an explanation:

- The field `handle` has the type `*byte`, so it always contains a valid address. C may return a null pointer, an address that refers to nothing. For this reason the result of `fopen` has the type `?*byte`, and the null pointer is `none`. `construct` checks this once, so the other functions do not have to check it again.
- `text.to_c` makes a text in the form that C expects, with a zero byte at the end. C reads this text only during the call, so the program deletes it at the end of the function.
- None of the `extern fn` declarations is `pub`. The rest of the program can only use `CFile` and never the C pointer.

The three points of this pattern:

- When to use it: every handle of C that you use in more than one function.
- Cost: 8 bytes for the pointer and 8 bytes that every object of a class has. The calls are the same as without the class.
- Avoid guessing the types. The compiler does not compare your `extern fn` with the C header. If you need more than a few functions, let [`anti bind`]({{% relref "17-c-interop#anti-bind" %}}) write the declarations.

## Habits from other languages

Every language has habits that work well in that language. The tables below show habits that cause problems in Anti, and what to do instead.

### From Java

| Habit | What you do in Anti |
|---|---|
| `new` for every object | You can declare a struct or an object of a class with `let`, without heap memory. Use `alloc` when the object must exist after the function returns, or when it is shared. See [chapter 26]({{% relref "26-choosing-memory" %}}). |
| getters and setters for every field | Use a `pub` field if all code may read and write it. Write a function if there is a rule to check, or if other code may only read the value. |
| an interface for each class, in case you need it later | Write the interface when you write the second class. |
| `throw`, passed on through many functions, with a `catch (Exception e)` somewhere | Every function on the way is marked `may fail`, so you see in the declaration that it can fail. |
| `null` for "nothing" | Use `?T`. A normal `*Bike` is never `none`. |
| a class with only static functions | Write functions in a module. A module is a file, and it needs no class around the functions. |

The first habit costs the most. In Java every object is on the heap, and the garbage collector finds the objects that are no longer used. In Anti, every `alloc` reserves a block that your program must also free.

### From Python

| Habit | What you do in Anti |
|---|---|
| a `dict` as a record, `bike["hire"]` | Use a struct. The compiler reports a wrong field name, and reading a field needs no search. |
| a function that returns a number, `None` or a text | A function returns one type. Use `?int`, or mark the function `may fail`. |
| `a + b` for texts | Use `text.format` or a `Builder`. |
| `except: pass` | Write `catch e { }`, and decide in the block what must happen. A call that can fail does not compile if you do not handle the error. |
| changing a list while a loop goes through it | Store what must change, and change the list after the loop. |

The compiler refuses `a + b` for texts:

```anti refused
//! error: `+` needs numeric operands, found `str`
fn greet(name: str)
{
	let words = "hello " + name;
}
```

It also refuses a call that can fail if you do not handle the error:

```anti refused
//! error: `remove` may fail and its error is not handled
import anti.fs;

fn forget(path: str)
{
	fs.remove(path);
}
```

The compiler does accept a program that adds or removes elements of a list inside a loop over that list. A dev build stops when this happens. The message shows two lines: first the line that changed the list, then the line of the loop.

```text
trap: `l` was changed while `for` walked it: changed at com/example/walkbad.anti:12 at com/example/walkbad.anti:11:2
```

### From C

| Habit | What you do in Anti |
|---|---|
| a result through a pointer, `int read(int *out)` | Return the value. For two values, return a tuple or a struct. |
| -1 or `errno` for an error | Mark the function `may fail`. The caller then cannot forget to handle the error. |
| `goto cleanup` | Use `defer`, or a class with a `destruct`. |
| a pointer and a length as two parameters | Use a slice, which contains both. |
| `char name[64]` for any text | Use `str` to read a text. Use `text.copy` if you want to keep it. |
| global variables for the state of the program | Make an object in `main` and pass it to the functions. Each test can then make its own object. |
| `#define MAX 100` | `const MAX: int = 100;` |

### From C++

| Habit | What you do in Anti |
|---|---|
| returning an object by value | An object of a class is never copied or moved. Return a pointer that you got from `alloc`, or let the caller pass an object that you fill. |
| `unique_ptr` | Use `own` for a field, and `defer delete(x)` in a function. |
| `shared_ptr` when it is not clear who owns the object | Choose one owner. The other objects store a pointer or a number. |
| copy constructors and `operator=` | A struct is always copied as a whole. For a class, write a function `copy` that makes the copy you want. |
| two constructors | Write one `construct`. For the other ways to make an object, write static functions with names. |
| templates that do work at compile time | Generics are only for using the same code with another type. |

The compiler refuses a function that returns an object of a class by value:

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

The standard library of Anti has nothing like `shared_ptr`, which counts how many pointers refer to an object. You will rarely need it if every object has one owner. In the pattern [A graph by index](#a-graph-by-index) the network is the owner. In [Using a number instead of a pointer](#using-a-number-instead-of-a-pointer) the world is the owner.

[Chapter 29]({{% relref "29-a-whole-program" %}}) uses several of these patterns in one program.
