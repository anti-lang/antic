---
title: "JSON"
description: "Saving a value as JSON and loading it back, with what each kind of field becomes and a form of your own."
summary: "`anti.json`: writing a class or a struct with everything it owns as one line of JSON, and reading it back. What each kind of field becomes, what a changed class does with an old text, which types have no text, and a form of your own, each with how it works and what it costs."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 240
tags: [compilers, programming-languages]
keywords: [JSON, anti.json, save, load, Custom, Writer, Reader]
---

A program that saves its data has to turn objects into text and text into objects. JSON is a form of text for that. It has objects in `{ }`, arrays in `[ ]`, texts, numbers, `true`, `false` and `null`. A person can read it, and so can nearly every language.

`anti.json` writes a value with everything it owns as one line of JSON, and builds a new value from such a line. The class says nothing about it. The names of the fields are the names of the members. A type that wants another form gives it with two functions.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those two parts first if you are learning the language. The parts after them hold every rule.

| You want to | Section |
|---|---|
| save an object and load it again | [Saving and loading](#saving-and-loading) |
| keep a saved game or a document in a file | [A saved game in a file](#a-saved-game-in-a-file) |
| know what a list, an enum or a pointer becomes | [What each field becomes](#what-each-field-becomes) |
| read an old file after you changed a class | [A text of another version](#a-text-of-another-version) |
| read what another program or a web service wrote | [JSON of another program](#json-of-another-program) |
| find out why a text does not load | [A read that fails](#a-read-that-fails) |
| write a value in another way, such as a date as one text | [A form of its own](#a-form-of-its-own) |

Three rules hold in the whole chapter. An object is written where it is owned, and a pointer that owns nothing is written as `null`. A write cannot fail, and a read can. What a read gives you is yours to delete.

[Chapter 11]({{% relref "11-ownership" %}}) describes `own`, which says who deletes an object. A `mem.Arena` is a store for texts that all end together, as [chapter 12]({{% relref "12-memory" %}}) describes.

## Saving and loading

### In short

`json.write` writes an object into a text or a file. `json.read<T>` makes a new `T` from such a text. Everything the object owns goes along.

```anti
//! name: todo
import anti.collection.{List};
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

class Task
{
	pub title: str = "",
	pub done: bool = false,
}

class Todo
{
	pub own tasks: List<*Task>,
}

fn main() -> int
{
	let todo = Todo { };
	todo.tasks.push(alloc Task { title: "buy tea" });
	todo.tasks.push(alloc Task { title: "call bob", done: true });
	let saved = text.Builder { };
	json.write(&saved, &todo);
	io.println(saved.text());

	let texts = mem.Arena { };
	let back = json.read<Todo>(saved.text(), &texts) catch fatal;
	defer delete(back);
	for task in back.tasks {
		io.println(f"{task.title}, done: {task.done}");
	}
	return 0;
}
```

```text output
{"$type": "todo.Todo", "tasks": [{"$type": "todo.Task", "title": "buy tea", "done": false}, {"$type": "todo.Task", "title": "call bob", "done": true}]}
buy tea, done: false
call bob, done: true
```

`$type` names the class of each object, so the reader knows what to make. `back` is a new object that you delete. Its titles stand in `texts`, so `texts` must live as long as `back`.

Use JSON for data that must survive a change of your program, or that another program reads. A handful of settings that a person edits is better kept as lines of `name = value`, as [chapter 14]({{% relref "14-files-time-system#settings-of-a-user" %}}) shows.

Cost: a write walks the object once and allocates nothing itself. A read makes one block of the heap for each object, each text and each slice. An object carries no extra byte for JSON.

### What you know

Java serializes with a library such as Jackson, which finds the fields at run time by reflection and takes annotations for the rest. C++ has no reflection, so a library asks for a function per class or for a macro that lists the fields. C writes and parses by hand.

### The feature

`json.write(out, value)` writes the value behind `value` into the sink `out`, as one line without a newline. `out` is a `text.Builder`, `io.out()`, an open `fs.File` or any other `lang.Sink`. A write does not fail.

`json.read<T>(s, texts)` builds a new `T` on the heap from the text `s` and gives a `*T`, which the program deletes. It may fail. `texts` is a `*mem.Arena` that holds the texts of the new value.

```anti
//! name: level
import anti.collection.{List, Map};
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

enum Mode { Easy, Hard, }

class Enemy
{
	pub hp: int = 10,
	pub x: f64 = 0.0,

	pub fn name(self) -> str { return "enemy"; }
}

class Boss inherits Enemy
{
	pub armour: int = 5,

	concrete fn name(self) -> str { return "boss"; }
}

class Level
{
	pub title: str = "",
	pub mode: Mode = Mode.Easy,
	pub own enemies: List<*Enemy>,
	pub scores: Map<str, int>,
	pub best: ?int = none,
	size: (int, int) = (0, 0),
}

fn main() -> int
{
	let level = Level { title: "cave", mode: Mode.Hard, size: (40, 30) };
	level.enemies.push(alloc Enemy { hp: 3 });
	level.enemies.push(alloc Boss { hp: 90 });
	level.scores.set("ann", 120);
	let out = text.Builder { };
	json.write(&out, &level);
	io.println(out.text());

	let texts = mem.Arena { };
	let back = json.read<Level>(out.text(), &texts) catch fatal;
	defer delete(back);
	io.println(f"{back.title}, {back.mode}, {back.scores}");
	for e in back.enemies {
		io.println(f"{e.name()} {e.hp}");
	}
	return 0;
}
```

```text output
{"$type": "level.Level", "title": "cave", "mode": "Hard", "enemies": [{"$type": "level.Enemy", "hp": 3, "x": 0}, {"$type": "level.Boss", "hp": 90, "x": 0, "armour": 5}], "scores": {"ann": 120}, "best": null, "size": [40, 30]}
cave, Hard, {"ann": 120}
enemy 3
boss 90
```

- The fields stand in the order of their declaration, those of the base first. Private fields are written and read as the others are.
- `$type` names the type of an object with its module path. The list holds pointers to `Enemy`, and the second object comes back as a `Boss`.
- `read` asks for `$type` in the object at the top, of a class or of a struct, and in each object of a class behind a pointer. A type with [a form of its own](#a-form-of-its-own) needs none. A text written by hand needs it there: `{"$type": "level.Level", "title": "cave"}`.
- The value may be of any type with a text and need be no class: `json.read<List<int>>("[4, 5]", &texts)` gives a list.

### A saved game in a file

An open file is a sink, so `json.write` writes straight into it. `load` reads the file, makes the game and gives the bytes of the file back. The new game holds none of them.

```anti
//! name: savegame
import anti.c;
import anti.collection.{List};
import anti.fs;
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const PATH: str = "savegame-dir/game.json";

class Player
{
	pub name: str = "",
	pub gold: int = 0,
	pub lives: int = 3,
}

class Game
{
	pub level: int = 1,
	pub own players: List<*Player>,
}

fn write_game(path: str, game: *Game) may fail
{
	let f = try fs.open(path, fs.Mode.Write);
	defer f.close();
	json.write(&f, game);
	try f.flush();
}

/// Write the game beside the old one, and put it in its place when it is whole.
fn save(path: str, game: *Game) may fail
{
	let part = text.format(f"{path}.new");
	defer delete(part);
	try write_game(part, game);
	try fs.rename(part, path);
}

fn load(path: str, texts: *mem.Arena) -> *Game may fail
{
	let data = try fs.read_file(path);
	defer delete(data);
	let s = try text.from_bytes(data);
	return try json.read<Game>(s, texts);
}

fn main() -> int
{
	mkdir("savegame-dir".ptr, 448);
	let game = Game { level: 4 };
	game.players.push(alloc Player { name: "ann", gold: 120 });
	save(PATH, &game) catch fatal;

	let texts = mem.Arena { };
	let back = load(PATH, &texts) catch fatal;
	defer delete(back);
	for p in back.players {
		io.println(f"level {back.level}: {p.name} has {p.gold} gold and {p.lives} lives");
	}

	game.level = 5;
	mkdir("savegame-dir/game.json.new".ptr, 448);
	save(PATH, &game) catch e {
		let kept = load(PATH, &texts) catch fatal;
		defer delete(kept);
		io.println(f"not saved, and level {kept.level} is still there");
	};
	rmdir("savegame-dir/game.json.new".ptr);

	let old = r#"{"$type": "savegame.Game", "level": 2, "players": [{"$type": "savegame.Player", "name": "bob"}]}"#;
	fs.write_file(PATH, text.to_bytes(old)) catch fatal;
	let older = load(PATH, &texts) catch fatal;
	defer delete(older);
	for p in older.players {
		io.println(f"level {older.level}: {p.name} has {p.gold} gold and {p.lives} lives");
	}
	fs.remove(PATH) catch fatal;
	rmdir("savegame-dir".ptr);
	return 0;
}
```

```text output
level 4: ann has 120 gold and 3 lives
not saved, and level 4 is still there
level 2: bob has 0 gold and 3 lives
```

The second text was written before `Player` had `gold` and `lives`. It still loads, and the two fields get their defaults. `mkdir` makes the directory of the example, as [chapter 14]({{% relref "14-files-time-system#the-lines-of-a-file" %}}) describes. A write into a file may fail at any byte, and `flush` tells you.

`fs.Mode.Write` empties a file that is there before the first byte goes in. So `save` writes a second file and gives it the name of the first once it is whole. A full disk or a crash then leaves the player the old game. The promise does not cover a loss of power. A `save` that fails may leave the second file behind, and the next `save` overwrites it. The program shows it with a directory in the place of the second file, which makes the write fail. On Windows `rename` refuses a target that exists, so remove the old file first there.

### What each field becomes

| Field | In the text |
|---|---|
| an integer, a float | a number. A NaN and the infinities are `"nan"`, `"inf"` and `"-inf"` |
| `bool` | `true` or `false` |
| `char`, `str` | a text |
| an enum | the name of the value. A number that no name has is written as a number, and the read refuses it |
| `[N]T`, `[]T` | an array. One with fewer than `N` elements leaves the rest of a `[N]T` at the default |
| a tuple | an array of its parts |
| a struct | an object by the names of its fields, without `$type` |
| `own *T` of a class, an `own` pointer to an interface | an object with `$type`, which the reader asks for |
| `own *T` of a struct | an object without `$type` |
| a class field | an object with `$type`, which a text may leave out |
| `?T`, `own ?*T` | `null` or the value |
| `?*T` without `own`, `?fn` | `null`, and `none` after a read |
| `List`, `Set` | an array |
| `Map` | an object for keys of `str`, and an array of `[key, value]` pairs otherwise |
| `Atomic`, `Locked` | the value inside. `write` holds the lock for it |
| a union of integers and floats | its bytes as a text in hex |
| the handle inside an `fs.File` or a `Sound` | `null`, and the empty handle after a read |

An object is written where it is owned. A pointer without `own` refers to an object that something else holds, and a text cannot say which. Such a field comes back as `none`.

### Where the texts live

A `str` or a slice of a field with `own` is memory of the object, and `delete` frees it. Every other text and slice of the new value stands in `texts`, the `mem.Arena`, and so do the keys of `scores` above. `texts` must live as long as the value.

### A text of another version

A text carries no version number. A class that has changed since reads an old text by these rules:

- A field that the text lacks keeps its default, or what the `construct` gave it. One that has neither fails the read.
- A member of the text that the class lacks is passed over.
- A class with a `construct` without parameters gets that call before the fields are set. An object that the `construct` put into an `own` field is deleted when the text names the field.

So a new field with a default, and a field that is gone, leave the old texts readable. A renamed field is one that is gone and one that is new.

`$type` holds the name of the class with its module. A class that you rename, or move to another module, no longer matches. The read then fails with "the text names no type that fits here". For a struct or a class field it says "the text names another type". Keep the old name for a class that stands in saved files.

### JSON of another program

A text that no Anti program wrote has no `$type`. The reader asks for it in the object at the top and for a class behind a pointer, and nowhere else. So describe such a text with structs in place of classes, and read a list at the top.

```anti
//! name: weather
import anti.collection.{List};
import anti.io;
import anti.json;
import anti.mem;

struct Place
{
	name: str = "",
	country: str = "",
}

struct Reading
{
	place: Place = Place { },
	degrees: f64 = 0.0,
	wind: ?int = none,
	tags: []str,
}

fn main() -> int
{
	let answer = r#"[
		{"place": {"name": "Delft", "country": "NL"}, "degrees": 11.5, "wind": 4, "tags": ["rain"]},
		{"id": 77, "place": {"name": "Oslo"}, "degrees": -3, "wind": null, "tags": []}
	]"#;
	let texts = mem.Arena { };
	let readings = json.read<List<Reading>>(answer, &texts) catch fatal;
	defer delete(readings);
	for r in readings {
		let wind = r.wind ?? 0;
		io.println(f"{r.place.name}: {r.degrees} degrees, wind {wind}, {r.tags.len} tags");
	}
	return 0;
}
```

```text output
Delft: 11.5 degrees, wind 4, 1 tags
Oslo: -3 degrees, wind 0, 0 tags
```

- The members may stand in any order, with white space and line ends between them.
- `id` has no field, so the reader passes over it. Name the fields you need and leave out the others.
- A member that is often absent or `null` is a `?T`.
- A field has the name of its member. For a member such as `max-speed`, which is no name in Anti, write [a form of its own](#a-form-of-its-own).

An answer that is one object at the top has no list to stand in. Give its type a form of its own, which needs no `$type`. Or put `[` before the text and `]` after it, and read a `List` with one element.

### A read that fails

A text from outside may be damaged or hostile. A read that fails gives a `json.ReadError`, deletes all it built and leaves only what it put into `texts`. The field `path` names the place, and the message holds the path and the reason.

```anti
//! name: checked
import anti.collection.{List};
import anti.io;
import anti.json;
import anti.mem;

class Item
{
	pub name: str,
	pub count: u8 = 1,
}

class Shop
{
	pub open: bool = false,
	pub own items: List<*Item>,
}

fn check(s: str)
{
	let texts = mem.Arena { };
	let shop = json.read<Shop>(s, &texts) catch e {
		if let failed = e as? *json.ReadError { io.print(f"[{failed.path}] "); }
		io.println(e.message);
		return;
	};
	defer delete(shop);
	io.println(f"{shop.items.len()} item, open {shop.open}");
}

fn main() -> int
{
	check(r#"{"$type": "checked.Shop", "city": "Delft", "items": [{"$type": "checked.Item", "name": "rope"}]}"#);
	check(r#"{"$type": "checked.Shop", "items": [{"$type": "checked.Item"}]}"#);
	check(r#"{"$type": "checked.Shop", "items": [{"$type": "checked.Item", "name": "rope", "count": 256}]}"#);
	check(r#"{"$type": "checked.Shop", "open": "yes"}"#);
	check(r#"{"$type": "checked.Shop", "items": ["#);
	return 0;
}
```

```text output
1 item, open false
[items[0].name] items[0].name: the text lacks it, and it has no default
[items[0].count] items[0].count: the number is out of range
[open] open: the text holds a value of another kind
[items[0]] items[0]: this is no JSON
```

The first text lacks `open` and has a `city` that no field takes, and both are fine. A read also fails for these:

- a member that a field takes, a key of a map or an element of a set that stands twice
- a number such as `1.5` or `1e2` for an integer
- anything but white space after the value
- more elements than an array holds, another number of parts than a tuple has, and more than 200 levels
- a name that no value of the enum has
- a `$type` that is missing where the reader asks for one, or that names no class that fits the place

`$type` may name a class that the program reads and no other, so a text cannot make an object the program did not expect.

`write` has no limit of 200 levels. The text of a chain of more objects than that is written and cannot be read. A NUL and a byte of a cut character in a `str` are written as the character U+FFFD, so the text stays valid.

### Types without a text

Some fields have no text. The checker refuses the call that reaches one, and names the field.

```anti refused
//! error: `Unit.game` is a `*Game` without `own`, write `?*Game` or implement `json.Custom`
import anti.io;
import anti.json;

class Game { pub score: int = 0, }

class Unit { pub game: *Game, }

fn save(u: *Unit)
{
	json.write(io.out(), u);
}
```

A `*Game` always holds an object, and the reader would have none to put there. A `?*Game` comes back as `none`.

```anti refused
//! error: `Level.enemies` is a `List<*Enemy>` without `own`, write `own` before it or implement `json.Custom`
import anti.collection.{List};
import anti.io;
import anti.json;

class Enemy { pub hp: int = 10, }

class Level { pub enemies: List<*Enemy>, }

fn save(l: *Level)
{
	json.write(io.out(), l);
}
```

The reader makes new objects, and nothing would delete them without `own`. For the same reason a list of pointers cannot stand at the top, since no field says `own` there. Put it into a class with an `own` field, or use a list of structs.

```anti refused
//! error: `Circle` has a `construct` with parameters, which the reader cannot call
import anti.json;
import anti.mem;

class Circle
{
	pub r: f64 = 1.0,

	fn construct(self, r: f64) { self.r = r; }
}

fn load(s: str, texts: *mem.Arena) -> *Circle may fail
{
	return try json.read<Circle>(s, texts);
}
```

These have no text either: a function that is no `?fn`, a `construct` that may fail, a `thread.Channel`, a `text.Builder`, a `mem.Arena`, a `Regex` and a `Match`. A union with anything but integers and floats in it has none, since its bytes do not say what they hold.

An `own` pointer to an `Object` is refused as well, since any class of the library may stand there. Name a base class of your program in its place.

A class below the type of a field may be the one that has no text. The pass over the whole program finds that one, and the build stops with a message that names both classes.

### How it works

The compiler writes a record for each type that `json.write` or `json.read` reaches, the shape. It holds the kind of the type, its size, its name and its fields with their names and offsets. A program that uses no JSON holds none.

```ir excerpt=level target=linux-x86_64 mode=release
type anti.rt.ShapeField = struct { name: ptr, name_length: i64, offset: i64, shape: ptr, flags: i64, number: i64 }
```

- A shape has 21 words, 168 bytes. Beside the above it names the functions that make and drop an object. A field has 6 words, 48 bytes, and names the shape of its type.
- The calls of `json.write` and `json.read` with a type `T` share one copy of the private `Place<T>` of `anti.json`, whose type argument leads to the shape of `T`.
- The pass over the whole program finds those copies. It writes the list of the types that a text may name: `T`, what its fields hold, and every class below one of them.

The writer walks the shape and the value together and hands the text to the sink. The reader makes the object with its defaults, runs its `construct`, and then goes through the members in the order of the text. It looks each name up among the fields and writes the value at the offset of the field. Some parts are read twice: the reader looks ahead for `$type`, measures a text before it copies it, and counts a slice before it makes room.

Where it lives: `src/std/anti/json.anti` holds the two functions, `Writer` and `Reader`. `src/rt/json_write.c` and `src/rt/json_read.c` are the walks. `src/antic/lower_shape.c` writes the shapes, `src/antic/whole_shapes.c` the list, and `src/antic/sema_json.c` refuses a type without a text.

### What it costs

| Cost | Count |
|---|---|
| A program without `anti.json` | nothing |
| Read-only bytes per type that JSON reaches | 168 for each struct, class and enum, 48 per field or value, and the names. A slice, a pointer, a `?T` and a plain type such as `int` take a record of 168 bytes too |
| Bytes per object | 0 |
| `json.write` | one walk of the value. No allocation but what the sink makes |
| `json.read` | one walk of the text, with a second look at each text, each slice and each `$type`, and a search of the names of the fields for each member |
| Heap allocations of `json.read` | one per object, per text and per slice. Without `own` that block is freed after the copy into the `mem.Arena`, which has blocks of its own. A `List`, a `Map` and a `Set` take their blocks and one for the element being read |
| Checks | those of `read` on the text, in dev and in release |

The other ways to keep a value:

- A struct of plain numbers written as its bytes costs one write and no parse. The file then holds the layout of the struct, so a changed struct cannot read it.
- A text of your own, a line per value, suits a file that a person edits. `text.split` and `text.parse_int` read it.
- JSON suits what must survive a change of the program, and what another program reads.

### Pitfalls

For a Java programmer:

- No annotation renames or leaves out a field. A type that needs that writes a form of its own, as the next section shows.
- Two pointers to one object do not come back as one. A field without `own` comes back as `none`, and an object has one owner.

For a C programmer:

- The `str` of a new value points into the `mem.Arena` of the read. One that ends first leaves the texts dangling.

For a C++ programmer:

- The private fields are read and written too, so an invariant that spans fields is not checked by the reader. `read_json` of the next section is the place to check one.

## A form of its own

### In short

Implement `json.Custom` when the fields are not what you want in the text. `write_json` writes the value, and `read_json` reads it back. Here a day becomes one text in place of an object with three numbers.

```anti
//! name: days
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

struct Day implements json.Custom
{
	year: int = 1970,
	month: int = 1,
	day: int = 1,

	pub fn write_json(self, w: *json.Writer)
	{
		let s = text.format(f"{self.year:04}-{self.month:02}-{self.day:02}");
		defer delete(s);
		w.text(s);
	}

	pub fn read_json(self, r: *json.Reader) may fail
	{
		let s = try r.text();
		let m = re"^(\d{4})-(\d\d)-(\d\d)\z".find(s) else { fail f"`{s}` is no day"; };
		self.year = try text.parse_int(m.group(1) ?? "");
		self.month = try text.parse_int(m.group(2) ?? "");
		self.day = try text.parse_int(m.group(3) ?? "");
		if self.month < 1 || self.month > 12 || self.day < 1 || self.day > 31 {
			fail f"`{s}` is no day";
		}
	}
}

struct Bill
{
	number: int = 0,
	sent: Day = Day { },
}

fn main() -> int
{
	let bill = Bill { number: 12, sent: Day { year: 2026, month: 12, day: 23 } };
	let saved = text.Builder { };
	json.write(&saved, &bill);
	io.println(saved.text());
	let texts = mem.Arena { };
	let back = json.read<Bill>(saved.text(), &texts) catch fatal;
	defer delete(back);
	io.println(f"bill {back.number} went out on day {back.sent.day}");

	let wrong = r#"{"$type": "days.Bill", "number": 13, "sent": "2026-99-99"}"#;
	let second = json.read<Bill>(wrong, &texts) catch e {
		io.println(e.message);
		if let cause = e.cause { io.println(cause.message); }
		return 0;
	};
	delete(second);
	return 0;
}
```

```text output
{"$type": "days.Bill", "number": 12, "sent": "2026-12-23"}
bill 12 went out on day 23
sent: `read_json` failed
`2026-99-99` is no day
```

`Bill` has no code for JSON. The writer finds the form of `Day` at the field `sent`.

`r#"..."#` is a text in which a quote needs no backslash. The read of `wrong` fails and leaves through the `catch`. A bill that loads would be `second`, and the program deletes it.

`read_json` runs on a `Day` that holds its defaults already. It takes exactly the one value that `write_json` wrote. A text of another form fails the whole read, and so does month 99. The `\z` of the pattern is the end of the text, where a `$` would take a newline as well. The message names the place, and the `cause` holds the reason that `read_json` gave.

The check does not know how long each month is, so it takes the 31st of February. A program that needs that looks the length up, as [the calendar of chapter 14]({{% relref "14-files-time-system#a-date-from-the-clock" %}}) does.

Use it for three things: a shorter text, the JSON of another program, and a check on what comes in. Leave it out in every other case, since the fields work by themselves.

Cost: one indirect call per value, and one call into the runtime for each part you write or read.

### What you know

Jackson takes a `JsonSerializer` and a `JsonDeserializer` for a class. The JSON libraries of C++ take a pair of free functions, such as `to_json` and `from_json`.

### The feature

A class or a struct that implements `json.Custom` gives its form with two functions. `write_json` writes one value into the `Writer`, and `read_json` takes exactly that value from the `Reader`.

```anti
//! name: custom
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

struct Colour implements json.Custom
{
	red: u8 = 0,
	green: u8 = 0,

	pub fn write_json(self, w: *json.Writer)
	{
		w.begin_array();
		w.natural(self.red as u64);
		w.natural(self.green as u64);
		w.end_array();
	}

	pub fn read_json(self, r: *json.Reader) may fail
	{
		try r.begin_array();
		for p in [&self.red, &self.green] {
			let more = try r.more();
			if !more { fail "a colour has two parts"; }
			let n = try r.natural();
			if n > 255 { fail "a part is at most 255"; }
			*p = n as u8;
		}
		let more = try r.more();
		if more { fail "a colour has two parts"; }
	}
}

class Pen { pub ink: Colour = Colour { }, }

fn main() -> int
{
	let pen = Pen { ink: Colour { red: 250, green: 128 } };
	let b = text.Builder { };
	json.write(&b, &pen);
	io.println(b.text());
	let texts = mem.Arena { };
	let back = json.read<Pen>(b.text(), &texts) catch fatal;
	defer delete(back);
	io.println(f"red {back.ink.red}, green {back.ink.green}");
	let bad = json.read<Pen>(r#"{"$type": "custom.Pen", "ink": [1, 300]}"#, &texts) catch e {
		io.println(e.message);
		if let cause = e.cause { io.println(cause.message); }
		return 0;
	};
	delete(bad);
	return 1;
}
```

```text output
{"$type": "custom.Pen", "ink": [250, 128]}
red 250, green 128
ink: `read_json` failed
a part is at most 255
```

| `Writer` | `Reader`, each `may fail` but `nothing` | For |
|---|---|---|
| `begin_object()`, `name(s)`, `end_object()` | `begin_object()`, `more()`, `name()` | an object. `more` says whether a member follows, and closes the object when none does |
| `begin_array()`, `end_array()` | `begin_array()`, `more()` | an array, whose elements `more` announces in the same way |
| `text(s)` | `text()` | a text |
| `whole(n)`, `natural(n)` | `whole()`, `natural()` | an `int`, and a `u64` |
| `real(x)`, `truth(b)` | `real()`, `truth()` | an `f64` and a `bool` |
| `nothing()` | `nothing()`, which says whether it stood there | `null` |
| | `skip()` | passes over one value |

The next form writes an object with one name of its own and passes over any member it does not know.

```anti
import anti.json;

struct Celsius implements json.Custom
{
	degrees: f64 = 0.0,

	pub fn write_json(self, w: *json.Writer)
	{
		w.begin_object();
		w.name("c");
		w.real(self.degrees);
		w.end_object();
	}

	pub fn read_json(self, r: *json.Reader) may fail
	{
		try r.begin_object();
		while true do {
			let another = try r.more();
			if !another { break; }
			let name = try r.name();
			if name == "c" {
				self.degrees = try r.real();
			} else {
				try r.skip();
			}
		}
	}
}
```

- A text that `Reader.text` and `Reader.name` give stands in the `mem.Arena` of the read. A field with `own` takes a copy, `text.copy(s)`.
- Every field of such a type has a default, or a `construct` without parameters sets it. `read_json` runs on an object that holds these values, and it may fail or leave a field alone.
- The form stands in the place of the object, without `$type`. The type may therefore be a field, an element or behind a pointer to itself. One that stands behind an interface, or behind a base without such a form, is refused. The text would not say which class it was.
- Behind a base that has the form, the class is lost. An `own ?*B` that holds a `D` below `B` is written in the form of `B` and comes back as a `B`.

```anti refused
//! error: `Circle.r` has no default, which `json.read` needs before `read_json` runs
import anti.json;
import anti.mem;

class Circle implements json.Custom
{
	r: f64,

	pub fn write_json(self, w: *json.Writer) { w.real(self.r); }

	pub fn read_json(self, r: *json.Reader) may fail { self.r = try r.real(); }
}

fn load(s: str, texts: *mem.Arena) -> *Circle may fail
{
	return try json.read<Circle>(s, texts);
}
```

`List`, `Map`, `Set`, `Atomic` and `Locked` have their forms by the same interface. A class that holds bytes by an `own ?*byte` and a count needs one too, since nothing ties the count to the pointer. An `own []byte` needs none.

### How it works

The shape of the type names the table of `json.Custom` of that type. The writer and the reader call the function in it where they would walk the fields. `Writer` and `Reader` are the state of the runtime, and each function of theirs is one call into it. `Writer` puts the commas and the quotes.

A `fail` of your own in `read_json` becomes the `cause` of the `json.ReadError`, which adds the place. A call of the `Reader` that fails puts its reason into the message itself, and there is no cause.

### What it costs

| Cost | Count |
|---|---|
| A value with a form of its own | one indirect call |
| Each function of `Writer` and `Reader` | one call into the runtime |
| Heap allocations | none for a number. A text takes one, freed after the copy into the `mem.Arena` |

### Pitfalls

For a Java programmer:

- `read_json` fills an object that exists. It makes none.

For a C programmer:

- `read_json` must take the whole value. An array or an object that it leaves half read fails the read.

For a C++ programmer:

- `write_json` cannot fail. A value that has no text is written as `null`, and `read_json` asks for it with `nothing()`.
