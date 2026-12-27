---
title: "JSON"
description: "How to save an object as JSON and load it again with anti.json, how each kind of field is written, and how to choose your own form for a type."
summary: "How to turn an object into JSON text and back with `anti.json`. You read how each kind of field is written, what happens when an old file meets a changed class, and which types cannot be saved. You also learn to choose the JSON form of a type yourself. Each part explains how it works and what it costs."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 240
tags: [compilers, programming-languages]
keywords: [JSON, anti.json, save, load, Custom, Writer, Reader]
---

The objects of a program are gone when the program ends. To keep them, a program writes them to a file as text, and makes new objects from that text later. JSON is a common format for such a text. It has objects in `{ }`, arrays in `[ ]`, texts, numbers, `true`, `false` and `null`. People can read it, and almost every programming language can too.

The module `anti.json` does this work for you. It writes a value, with everything that the value owns, as one line of JSON. It also builds a new value from such a line. You do not have to add anything to your class. In the JSON text, each field has the same name as in the class. If you want another form for a type, you can write two functions for it.

Each section opens with "In short", which tells what the feature is for, shows a small program and says what it costs. If you are learning the language, read those parts first. The parts after them contain every rule.

| You want to | Section |
|---|---|
| save an object and load it again | [Saving and loading](#saving-and-loading) |
| keep a saved game or a document in a file | [A saved game in a file](#a-saved-game-in-a-file) |
| know how a list, an enum or a pointer is written | [What each field becomes](#what-each-field-becomes) |
| read an old file after you changed a class | [Reading a text from an older version](#reading-a-text-from-an-older-version) |
| read JSON from another program or a web service | [JSON of another program](#json-of-another-program) |
| find out why a text does not load | [A read that fails](#a-read-that-fails) |
| write a value in another way, such as a date as one text | [Choosing the JSON form of a type](#choosing-the-json-form-of-a-type) |

Three rules apply in the whole chapter.

- An object is only written at the place where it is owned. A pointer that does not own its object is written as `null`.
- Writing JSON cannot fail, but reading can, because the text can be wrong.
- `json.read` returns a new object, and you have to delete it.

An object is owned by the variable or the field that contains it. A pointer owns its object if the field of the pointer is marked with `own`. The owner decides when the object is destroyed, as [chapter 11]({{% relref "11-ownership" %}}) explains. This chapter also uses a `mem.Arena`. That is a store for many small pieces of memory that are all freed at the same time. [Chapter 12]({{% relref "12-memory" %}}) describes it.

## Saving and loading

### In short

`json.write` writes an object as JSON, into a text or a file. `json.read<T>` makes a new object of the type `T` from such a text. Everything that the object owns is written and read with it. The next program saves a list of tasks and loads it again.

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

`json.write` puts the JSON into `saved`, which is a `text.Builder`. The first line of the output shows it. For each object, the member `$type` contains the name of the class, so that `json.read` knows which class to use.

`back` is a new object. `json.read` reserved memory for it, so the program deletes it at the end of `main` with `defer delete(back)`. The titles of the new tasks are stored in `texts`, which is a `mem.Arena`. So do not destroy `texts` as long as you use `back`.

Use JSON for data that you still want to read after you changed your program, or that another program reads. For a few settings that a person edits, lines such as `name = value` are easier. [Chapter 14]({{% relref "14-files-time-system#settings-of-a-user" %}}) shows how to do that.

Cost: `json.write` goes through the object once and reserves no memory itself. `json.read` reserves memory once for each object, each text and each slice. A slice is a `[]T`, which refers to a row of values elsewhere in memory. An object does not become larger because it can be written as JSON.

### Compared with Java, C and C++

In Java you use a library such as Jackson. It finds the fields with reflection, which means that a running program can look up the fields of a class. Annotations tell it the rest. C++ has no reflection. Its libraries ask you to write a function for each class, or to list the fields in a macro. In C you write the text and parse it yourself.

### All the rules

`json.write(out, value)` writes the value to which `value` points. The result is one line without a newline at the end. `out` is the place where the text goes: a `text.Builder`, `io.out()`, an open `fs.File` or any other `lang.Sink`. `lang.Sink` is the interface for everything that accepts bytes. `json.write` cannot fail.

`json.read<T>(s, texts)` reads the text `s`. It makes a new `T` on the heap and returns a pointer to it, a `*T`. Your program has to delete that object. The parameter `texts` is a `*mem.Arena`, in which the texts of the new object are stored. `json.read` can fail.

The next program uses more kinds of fields.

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

- The fields are written in the order in which you declared them. The fields of the base class come first. Private fields are written and read too, as `size` shows.
- `$type` contains the name of the class and its module. The list `enemies` contains pointers to `Enemy`, but the second object is written as a `level.Boss`. When it is read, it becomes a `Boss` again, and its `name` returns "boss".
- `json.read` requires a `$type` in two places. One is the object at the top of the text, whether it is a class or a struct. The other is every object of a class that is behind a pointer. If you write a text by hand, add it there: `{"$type": "level.Level", "title": "cave"}`. A type with [a form of its own](#choosing-the-json-form-of-a-type) does not need a `$type`.
- The value does not have to be a class. You can use every type that can be written as JSON. For example, `json.read<List<int>>("[4, 5]", &texts)` returns a list.

### A saved game in a file

An open file is also a `lang.Sink`, so `json.write` can write directly to a file. The function `load` in the next program reads the whole file and makes the game from it. Then it deletes the bytes of the file, because the new game does not use them.

```anti
//! name: savegame
import anti.collection.{List};
import anti.fs;
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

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
	fs.make_dir("savegame-dir") catch fatal;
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
	fs.make_dir("savegame-dir/game.json.new") catch fatal;
	save(PATH, &game) catch e {
		let kept = load(PATH, &texts) catch fatal;
		defer delete(kept);
		io.println(f"not saved, and level {kept.level} is still there");
	};
	fs.remove_dir("savegame-dir/game.json.new") catch fatal;

	let old = r#"{"$type": "savegame.Game", "level": 2, "players": [{"$type": "savegame.Player", "name": "bob"}]}"#;
	fs.write_file(PATH, text.to_bytes(old)) catch fatal;
	let older = load(PATH, &texts) catch fatal;
	defer delete(older);
	for p in older.players {
		io.println(f"level {older.level}: {p.name} has {p.gold} gold and {p.lives} lives");
	}
	fs.remove(PATH) catch fatal;
	fs.remove_dir("savegame-dir") catch fatal;
	return 0;
}
```

```text output
level 4: ann has 120 gold and 3 lives
not saved, and level 4 is still there
level 2: bob has 0 gold and 3 lives
```

The program first saves a game at level 4 and loads it again. That gives the first line of the output.

`save` does not write over the old file. `fs.Mode.Write` empties an existing file before the first byte is written. If the disk is full or the program crashes at that moment, the player loses the game. So `save` writes a second file with the ending `.new`. When that file is complete, `save` renames it to the name of the first file. If something goes wrong before that, the old game is still there. This does not protect you when the power fails.

The second part of the program shows this. It creates a directory with the name of the second file, so writing that file fails. The second line of the output says that level 4 is still there. A `save` that fails can leave the second file on the disk, and the next `save` writes over it. On Windows, `rename` fails if the target already exists, so there you have to remove the old file first.

The third part loads a text from before `Player` had the fields `gold` and `lives`. It still loads, and the two fields get their default values.

The program also uses `fs.make_dir` and `flush`. `fs.make_dir` makes the directory for the example, as [chapter 14]({{% relref "14-files-time-system#the-lines-of-a-file" %}}) describes. Writing to a file can fail at any byte, for example because the disk is full. `f.flush()` tells you whether that happened.

### What each field becomes

| Field | In the JSON text |
|---|---|
| an integer or a float | a number. NaN ("not a number") and the infinities are written as `"nan"`, `"inf"` and `"-inf"` |
| `bool` | `true` or `false` |
| `char`, `str` | a text |
| an enum | the name of the value. If the number has no name in the enum, the number is written, and reading it fails |
| `[N]T`, `[]T` | an array. If the text has fewer than `N` elements for a `[N]T`, the other elements keep their default |
| a tuple | an array of its parts |
| a struct | an object with the names of the fields, without `$type` |
| `own *T` of a class, an `own` pointer to an interface | an object with `$type`. `json.read` requires it |
| `own *T` of a struct | an object without `$type` |
| a field that contains an object of a class | an object with `$type`. A text may leave it out |
| `?T`, `own ?*T` | `null` or the value |
| `?*T` without `own`, `?fn` | `null`. When it is read, the field is `none` |
| `List`, `Set` | an array |
| `Map` | an object if the keys are of the type `str`. Otherwise an array of `[key, value]` pairs |
| `Atomic`, `Locked` | the value inside. `json.write` keeps a `Locked` locked while it writes the value |
| a union of integers and floats | its bytes, as a text of hexadecimal digits |
| the handle inside an `fs.File` or a `Sound`, a number that refers to something in the runtime | `null`. When it is read, the handle is empty |

A pointer without `own` refers to an object that has its owner somewhere else. The JSON text has no way to say which object that is. That is why such a field is written as `null` and is `none` after it is read.

### Where the texts are stored

If a field of the type `str` or a slice is marked with `own`, its memory belongs to the object. `delete` then frees it together with the object. All other texts and slices of the new value are stored in `texts`, the `mem.Arena`. This also applies to the keys of `scores` in the program `level`. Do not destroy `texts` as long as you use the value.

### Reading a text from an older version

You will change your classes, and old files will still exist. A JSON text contains no version number. Instead, `json.read` follows these rules when a text and a class do not match.

- If the text does not contain a field, the field keeps its default, or the value that `construct` gave it. `construct` is the function that prepares a new object. If it has neither, reading fails.
- If the text contains a member that the class does not have, it is skipped.
- If a class has a `construct` without parameters, `json.read` calls it before it sets the fields. Sometimes `construct` puts an object into an `own` field and the text also contains that field. Then the first object is deleted.

So old texts remain readable if you add a field with a default, or if you remove a field. Renaming a field is the same as removing one field and adding another, so its old value is lost.

`$type` contains the name of the class and its module. If you rename a class, or move it to another module, that name does not match any more. Reading then fails with "the text names no type that fits here". For a field that contains an object of a class, and for a struct at the top, the message is "the text names another type". For a field that contains a struct, `$type` is not checked. So keep the name of a class if it occurs in saved files.

### JSON of another program

If another program wrote the text, it contains no `$type`. `json.read` only requires `$type` for the object at the top and for an object of a class that is behind a pointer. Describe such a text with structs instead of classes, and read a list at the top. Then no `$type` is needed anywhere.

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

- The members can be in any order. There can be spaces and newlines between them.
- `Reading` has no field `id`, so that member is skipped. You only declare the fields that you need.
- If a member is often missing or `null`, use a `?T`, as for `wind`.
- A field must have the same name as the member. Some member names, such as `max-speed`, are not valid names in Anti. For those, write [a form of its own](#choosing-the-json-form-of-a-type).

Some services return a single object instead of a list. Then the object is at the top and would need a `$type`. You have two solutions. You can give its type a form of its own, because such a type needs no `$type`. Or you can put `[` before the text and `]` after it, and read a `List` with one element.

### A read that fails

A text from outside your program can be damaged, or somebody can have changed it to cause harm. When `json.read` fails, it returns an error of the type `json.ReadError`. It deletes all objects that it has made so far. Only the texts and slices that it already stored in the `mem.Arena` stay there.

The field `path` of the error says where in the text the problem is. The message contains the path and the reason.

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

The first text loads, although it does not contain `open` and contains a `city` for which there is no field. The other four fail.

1. The item has no `name`, and the field has no default.
2. `count` is a `u8`, and 256 is too large for it.
3. `open` is a `bool`, but the text contains `"yes"`.
4. The text ends in the middle of the list.

Reading also fails in these cases:

- The same member, the same key of a map or the same element of a set occurs twice. For a member, this only matters if the class has a field for it.
- An integer field gets a number such as `1.5` or `1e2`.
- There is something else than white space after the value.
- The text has more elements than an array can contain, or not exactly as many parts as a tuple has.
- The objects and arrays are nested more than 200 levels deep.
- An enum has no value with the given name.
- A `$type` is missing where it is required, or it names a class that does not fit there.

`$type` can only name a type that your program itself uses with JSON, and that type must fit the place. A text therefore cannot create an object of a class that you did not expect.

`json.write` does not have the limit of 200 levels. For example, a chain of more than 200 objects can be written, but the text cannot be read again. A `str` can contain a zero byte, or a byte that is only a part of a character. Both are written as the character U+FFFD, so that the text is always valid JSON.

### Types that cannot be written as JSON

Some fields cannot be written as JSON. If a value contains such a field, the compiler gives an error for the call of `json.write` or `json.read`. The message names the field.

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

A `*Game` must always point to an object. But a pointer without `own` is written as `null`, so when the text is read there is no object for it. With `?*Game` this is allowed, and the field is `none` after reading.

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

`json.read` makes new objects for the elements of the list. Without `own`, nothing would delete them. That is why the list needs `own`. For the same reason, the value at the top cannot be a list of pointers, because there is no field where you could write `own`. Put the list in a class with an `own` field, or use a list of structs.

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

`json.read` has to make the object before it can read the fields, and it does not know which values to pass to `construct`.

These cannot be written as JSON either:

- a function type that is not `?fn`
- a class whose `construct` can fail
- a `thread.Channel`, a `text.Builder`, a `mem.Arena`, a `Regex` and a `Match`
- a union that contains something else than integers and floats, because its bytes do not say which member was stored
- an `own` pointer to `Object`, because the object could be of any class in the library. Use a base class of your own program instead

Sometimes the type of a field can be written, but a class that extends it cannot. The compiler finds this when it looks at the whole program. The build then stops with a message that names both classes.

### How it works

For each type that you use with `json.write` or `json.read`, the compiler writes a description into the executable. This description is called a shape. It contains the kind of the type, its size and its name. It also contains the name and the offset of each field. The offset is the distance in bytes from the start of the object to the field. A program that does not use JSON contains no shapes.

The next excerpt comes from the IR of the program `level`. IR is the form of the program that the compiler works with internally. The line describes the data that is stored for one field.

```ir excerpt=level target=linux-x86_64 mode=release
type anti.rt.ShapeField = struct { name: ptr, name_length: i64, offset: i64, shape: ptr, flags: i64, number: i64 }
```

`name` and `name_length` are the name of the field. A `ptr` is an address, and an `i64` is an integer of 64 bits. `offset` is where the field is in the object, and `shape` points to the shape of the type of the field. `flags` and `number` contain further properties. For an enum, `number` is the number of the value.

- A shape consists of 21 words of 8 bytes, which is 168 bytes. It also refers to the functions that make an object of the type and destroy it. The data for a field is 6 words, or 48 bytes.
- `json.write` and `json.read` use a private class `Place<T>` in `anti.json`. All calls with the same type `T` share one copy of that class. `json.write` and `json.read` find the shape of `T` through that copy.
- When the compiler looks at the whole program, it finds these copies. From them it makes the list of types that a text may name in `$type`. The list contains `T`, the types of its fields, and every class that extends one of them.

`json.write` goes through the shape and the value at the same time, and passes the text to the sink.

`json.read` makes an object with its default values and calls its `construct`. Then it reads the members in the order of the text. It looks for a field with the name of the member, and writes the value at the offset of that field.

`json.read` reads some parts of the text twice. It looks ahead to find `$type`. It measures a text before it copies it. It also counts the elements of a slice before it reserves memory for them.

In the source of the compiler: `src/std/anti/json.anti` contains the two functions, `Writer` and `Reader`. `src/rt/json_write.c` and `src/rt/json_read.c` contain the code that goes through a value and through a text. `src/antic/lower_shape.c` writes the shapes, and `src/antic/whole_shapes.c` makes the list of types. `src/antic/sema_json.c` gives the error for a type that cannot be written as JSON.

### What it costs

| What | Cost |
|---|---|
| A program without `anti.json` | nothing |
| Read-only bytes in the executable for each type used with JSON | 168 bytes for each struct, class and enum, 48 bytes for each field or enum value, and the names. A slice, a pointer, a `?T` and a plain type such as `int` need 168 bytes too |
| Extra bytes in each object | 0 |
| `json.write` | goes through the value once. Only the sink may reserve memory |
| `json.read` | goes through the text once, and looks a second time at each text, each slice and each `$type`. For each member, it searches the names of the fields |
| Memory reserved on the heap by `json.read` | once per object, per text and per slice. Without `own`, the content is copied into the `mem.Arena` and this memory is freed again. The `mem.Arena` reserves its own blocks. A `List`, a `Map` and a `Set` reserve their own memory, and once more for the element that is being read |
| Checks | `json.read` checks the text in dev builds and in release builds |

There are other ways to save a value.

- You can write the bytes of a struct that only contains numbers. This is one write, and nothing has to be parsed. But the file then depends on the layout of the struct, which is the order and the size of its fields. If you change the struct, you cannot read the old file any more.
- You can design your own text format, with one line per value. This is good for a file that a person edits. You read it with `text.split` and `text.parse_int`.
- JSON is good for data that you still want to read after you changed the program, and for data that another program reads.

### What to watch out for

For a Java programmer:

- There are no annotations to rename a field or to leave one out. If you need that, write your own form for the type, as the next section shows.
- If two pointers refer to the same object, this is lost. An object has one owner, and it is written there. The field without `own` is `none` after reading.

For a C programmer:

- The `str` fields of a new value point into the `mem.Arena` that you passed to `json.read`. If you destroy the `mem.Arena` first, these texts refer to freed memory.

For a C++ programmer:

- Private fields are read and written too. `json.read` does not check rules that involve more than one field. If your class has such a rule, check it in `read_json`, which the next section describes.

## Choosing the JSON form of a type

### In short

Sometimes you do not want the JSON text to contain the fields as they are. You can then choose the form yourself. Your type implements the interface `json.Custom` with two functions: `write_json` writes the value and `read_json` reads it back. In the next program, a day is written as one text, and not as an object with three numbers.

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

`Bill` contains no code for JSON. When `json.write` comes to the field `sent`, it sees that `Day` has its own form and calls `write_json`.

`read_json` is called on a `Day` that already contains its default values. It must read exactly the one value that `write_json` wrote. Here it reads a text and compares it with a pattern. The `\z` in the pattern means the end of the text. A `$` would also accept a newline at the end.

The text in `wrong` contains month 99, so `read_json` fails, and with it the whole `json.read`. The third line of the output is the message, which names the place. The last line is the message of `cause`, which contains the reason that `read_json` gave. The program leaves `main` in the `catch` block. If the text had been right, `second` would be a new `Bill`, and the program would delete it. In `r#"..."#` you can write quotes without a backslash.

`read_json` does not know how long each month is, so it accepts the 31st of February. If that matters in your program, look up the length of the month, as [the calendar of chapter 14]({{% relref "14-files-time-system#a-date-from-the-clock" %}}) does.

There are three good reasons for a form of your own:

- You want a shorter text.
- You have to read the JSON of another program.
- You want to check the data that comes in.

In all other cases, leave it out, because the fields are written and read without it.

Cost: one indirect call per value, and one call into the runtime for each part that you write or read. In an indirect call, the program first looks up the address of the function.

### Compared with Java, C and C++

With Jackson you write a `JsonSerializer` and a `JsonDeserializer` for a class. The JSON libraries of C++ use a pair of free functions, such as `to_json` and `from_json`.

### All the rules

A class or a struct with its own form implements `json.Custom`. `write_json` writes one value with a `Writer`. `read_json` reads exactly that value from a `Reader`. The next program writes a colour as an array of two numbers.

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

`read_json` first calls `begin_array`. In the loop, `r.more()` tells whether another element follows, and `r.natural()` reads it. After the loop, `r.more()` must return `false`, because a colour has exactly two parts. The second text contains 300, so `read_json` fails with its own message.

These are the functions of the two classes. All functions of `Reader` can fail, except `nothing`.

| `Writer` | `Reader` | Used for |
|---|---|---|
| `begin_object()`, `name(s)`, `end_object()` | `begin_object()`, `more()`, `name()` | an object. `more` returns whether another member follows. If there is none, it also closes the object |
| `begin_array()`, `end_array()` | `begin_array()`, `more()` | an array. `more` works in the same way for the elements |
| `text(s)` | `text()` | a text |
| `whole(n)`, `natural(n)` | `whole()`, `natural()` | an `int`, and a `u64` |
| `real(x)`, `truth(b)` | `real()`, `truth()` | an `f64`, and a `bool` |
| `nothing()` | `nothing()`, which returns whether there was a `null` | `null` |
| | `skip()` | skips one value |

The next type is written as an object with one member, whose name is `c`. `read_json` skips every member that it does not know.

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

- `Reader.text` and `Reader.name` return a text that is stored in the `mem.Arena` of the read. If you want to store it in a field with `own`, make a copy with `text.copy(s)`.
- Every field of such a type must have a default, or a `construct` without parameters must set it. The object must have these values before `read_json` is called, because `read_json` can fail or can leave a field unchanged.
- The form replaces the whole object, and it contains no `$type`. You can use the type as a field, as an element, or behind a pointer to the type itself. The compiler gives an error if the pointer has the type of an interface, or of a base class without its own form. The text would then not say which class it was.
- If the base class has its own form, the class of the object is lost. Suppose the class `D` extends `B`, and `B` has its own form. If an `own ?*B` points to a `D`, it is written in the form of `B`. After reading, it is a `B`.

The next program gives an error, because the field `r` has no default.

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

`List`, `Map`, `Set`, `Atomic` and `Locked` use the same interface for their forms. A class that stores bytes with an `own ?*byte` and a count needs its own form too, because nothing tells the compiler that the count belongs to the pointer. An `own []byte` does not need one.

### How it works

If a type implements `json.Custom`, its shape refers to the two functions of that type. `json.write` and `json.read` then call these functions, and do not go through the fields. `Writer` and `Reader` contain the state of the runtime while it writes or reads. Each of their functions is one call into the runtime. `Writer` adds the commas and the quotes.

If your own `read_json` uses `fail`, that error becomes the `cause` of the `json.ReadError`, and the `json.ReadError` adds the place. If a function of the `Reader` fails, the reason is in the message itself, and there is no cause.

### What it costs

| What | Cost |
|---|---|
| A value with its own form | one indirect call |
| Each function of `Writer` and `Reader` | one call into the runtime |
| Memory reserved on the heap | none for a number. Once for a text. That memory is freed after the text was copied into the `mem.Arena` |

### What to watch out for

For a Java programmer:

- `read_json` fills an object that already exists. It does not make a new one.

For a C programmer:

- `read_json` must read the whole value. If it stops in the middle of an array or an object, the whole read fails.

For a C++ programmer:

- `write_json` cannot fail. If a value cannot be written, write `null`, and check for it in `read_json` with `nothing()`.
