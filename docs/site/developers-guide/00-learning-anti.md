---
title: "Learn Anti"
description: "Learn to program in Anti by building one program in nine steps, from a line of output to a tested program that saves its data."
summary: "One program in nine steps: values, flow, structs and lists, optional values, errors, classes and ownership, interfaces, JSON and tests. Each step has a program that runs, what is new in it, an exercise and the chapter to read next."
date: 2026-12-23T21:00:00+01:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 5
tags: [compilers, programming-languages]
keywords: [learn Anti, tutorial, first program, exercises, beginner]
---

You learn Anti here by building one program, a table of scores for a game. It starts as one line of output. After nine steps it reads scores, ranks them, saves them and has tests.

You need to have written programs in some language before. Knowledge of pointers helps from step 4 on, and each step explains what it uses.

## How to work

Install Anti as [chapter 1]({{% relref "01-getting-started" %}}) describes, and make a project.

```sh
anti new com.example.scores
cd scores
anti run
```

Put the program of each step in `src/com/example/scores.anti`, in place of what stands there, and start it with `anti run`. Type the programs in place of copying them. The mistakes you make on the way are the fastest way to know the compiler.

Leave out the line `//! name:` on top of a program. It is a comment for the test that checks this page. The block below a program shows what it prints.

Every step has the same parts: a program with its output, what is new, what to try, and the chapter with all the rules. Read that chapter when you want more than the step needs.

## Step 1. Values and functions

```anti
//! name: step1
import anti.io;

fn bonus(points: int, level: int) -> int
{
	return points + level * 10;
}

fn main() -> int
{
	let name = "ann";
	let points = bonus(120, 3);
	io.println(f"{name} has {points} points");
	return 0;
}
```

```text output
ann has 150 points
```

What is new:

- `main` is where a program starts. It returns 0 when all went well.
- A function names the type of each parameter, and `-> int` is the type of its result.
- `let` makes a variable. The compiler takes its type from the value, so `points` is an `int`.
- `f"..."` puts the value of each `{ }` into the text.
- `io.println` takes a text. To print a number, write `io.println(f"{points}");`.

Try: make `bonus` take a third parameter that doubles the result when it is `true`. A `bool` has the values `true` and `false`.

Read next: [Values]({{% relref "03-values" %}}) and [Functions]({{% relref "05-functions" %}}).

## Step 2. Decisions and loops

```anti
//! name: step2
import anti.io;

fn medal(place: int) -> str
{
	if place == 1 {
		return "gold";
	}
	if place <= 3 {
		return "on the podium";
	}
	return "well played";
}

fn main() -> int
{
	let points = [150, 95, 90, 40];
	let total = 0;
	for i, p in points {
		io.println(f"{i + 1}. {p} {medal(i + 1)}");
		total += p;
	}
	io.println(f"together {total}");
	return 0;
}
```

```text output
1. 150 gold
2. 95 on the podium
3. 90 on the podium
4. 40 well played
together 375
```

What is new:

- `if` and `for` take no parentheses, and the braces are always there.
- `[150, 95, 90, 40]` is an array of four numbers. Its size is part of its type.
- `for i, p in points` gives the index and the element. The index starts at 0.
- `total += p` changes a variable. A name that never changes can be a `const` when its value is known to the compiler.

Try: print the average. `total / 4` drops the fraction, as a division of two `int` does. For the fraction write `total as f64 / 4.0`. A whole number written for an `f64` needs its point.

Then divide `total` by zero on purpose. Read the line that starts with `trap:`, which names your file and the line. You do not need the numbers below it.

Read next: [Flow]({{% relref "04-flow" %}}).

## Step 3. Your own types, and a list

```anti
//! name: step3
import anti.collection.{List};
import anti.io;

struct Score
{
	name: str,
	points: int,
}

fn main() -> int
{
	let scores = List<Score> { };
	scores.push(Score { name: "ann", points: 120 });
	scores.push(Score { name: "bob", points: 150 });
	scores.push(Score { name: "cas", points: 95 });
	collection.sort_by(scores.items(), fn(a, b) { return a.points > b.points; });
	for s in scores {
		io.println(f"{s.name:<5}{s.points:>5}");
	}
	return 0;
}
```

```text output
bob    150
ann    120
cas     95
```

What is new:

- A `struct` groups values under one name. `Score { name: "ann", points: 120 }` makes one.
- `List<Score>` grows as you push. It frees its memory at the end of the block that declares it. `scores.len()` counts its elements. An array has `points.len`, without the brackets.
- `fn(a, b) { ... }` is a function without a name. `sort_by` asks it which of two scores comes first. The import of `List` also makes its module reachable, as `collection`.
- `items()` gives the elements of the list as a slice, a row of values that a function can sort. A loop with an index needs it too: `for i, s in scores.items()`.
- `{s.points:>5}` writes the number to the right of five places.

Try: add a field `level` and sort by level first, then by points.

Read next: [Structs and enums]({{% relref "08-structs-enums" %}}) and [Collections]({{% relref "16-collections" %}}).

## Step 4. A value that may be absent

```anti
//! name: step4
import anti.collection.{List};
import anti.io;

struct Score
{
	name: str,
	points: int,
}

fn find(scores: *List<Score>, name: str) -> ?int
{
	for s in scores {
		if s.name == name {
			return s.points;
		}
	}
	return none;
}

fn main() -> int
{
	let scores = List<Score> { };
	scores.push(Score { name: "ann", points: 120 });
	if let points = find(&scores, "ann") {
		io.println(f"ann has {points}");
	}
	let absent = find(&scores, "dee") ?? 0;
	io.println(f"dee has {absent}");
	return 0;
}
```

```text output
ann has 120
dee has 0
```

What is new:

- `?int` is an `int` or `none`. `find` gives `none` for a name that is not in the list.
- `*List<Score>` is a pointer to the list. `&scores` makes one, so the function reads the list of the caller and copies nothing. A list is never copied, so a function always takes a pointer to one.
- `if let` runs its block when there is a value, and names it.
- `??` gives the value on its right when there is none.

Try: use the result of `find` in a sum without testing it. The compiler refuses the program and says why.

Read next: [Optionals]({{% relref "07-optionals" %}}).

## Step 5. Things that go wrong

```anti
//! name: step5
import anti.io;
import anti.text;

struct Score
{
	name: str,
	points: int,
}

fn parse(line: str) -> Score may fail
{
	let space = text.find(line, " ") else { fail f"no points in `{line}`"; };
	let points = try text.parse_int(line[space + 1..line.len]);
	return Score { name: line[0..space], points: points };
}

fn main() -> int
{
	for line in ["ann 120", "bob", "cas 9x"] {
		let score = parse(line) catch e {
			io.println(f"skipped: {e.message}");
			continue;
		};
		io.println(f"{score.name}: {score.points}");
	}
	return 0;
}
```

```text output
ann: 120
skipped: no points in `bob`
skipped: the text is not an integer
```

What is new:

- `may fail` says that a function gives a result or an error. `fail` ends it with an error.
- `try` hands an error of `parse_int` on to the caller of `parse`.
- `catch e { }` handles the error. Here it prints the message, and `continue` goes on with the next line. A block that does not leave gives a value in place of the result, as `yield Score { name: "?", points: 0 };`.
- `let space = ... else { }` names the value, or runs the block when there is none. The block must leave, and `fail` does.
- `line[0..space]` is a part of a text. It is a view of the same bytes, so nothing is copied.

Use `none` when the absence of a value is normal, as in step 4. Use `fail` when the caller must know what went wrong.

Try: refuse a negative number of points with a message of your own.

Read next: [Errors]({{% relref "06-errors" %}}).

## Step 6. Objects and who owns them

```anti
//! name: step6
import anti.collection.{List};
import anti.io;
import anti.text;

class Player
{
	pub own name: str,
	pub points: int = 0,

	fn destruct(self) { io.println(f"{self.name} leaves"); }
}

class Board
{
	own players: List<*Player>,

	pub fn add(self, name: str, points: int)
	{
		self.players.push(alloc Player { name: text.copy(name), points: points });
	}

	pub fn total(self) -> int
	{
		let sum = 0;
		for p in self.players {
			sum += p.points;
		}
		return sum;
	}
}

fn main() -> int
{
	let board = Board { };
	board.add("ann", 120);
	board.add("bob", 150);
	io.println(f"together {board.total()}");
	return 0;
}
```

```text output
together 270
bob leaves
ann leaves
```

What is new:

- A `class` is an object with functions that work on it. `self` is the object of the call.
- `pub` lets other files use a function or a field. Without it only the file that declares them can.
- `Board { }` needs no value for `players`, since a list starts empty. A `str` field must be given, unless its class writes a default as step 8 does.
- `alloc` makes an object on the heap and gives a pointer to it. It lives until something deletes it.
- `own` says who that is. A `Board` owns its players, and a `Player` owns its name.
- `destruct` runs when an object ends. `board` ends with `main`, and its players end with it, the last one first.
- `text.copy` gives the player a text of its own. The text of the caller may end earlier than the player. Without the copy the compiler refuses the line and speaks of `keep`, a promise that the text lives long enough. Copy the text in place of adding that word.
- An `own` text must come from the heap, as `text.copy` and `text.format` give it. The compiler refuses `Player { name: "zed" }`, since nobody can free a literal. [Chapter 11]({{% relref "11-ownership#own" %}}) lists what each `own` field takes.

This step holds the one idea that is new to a reader who comes from a language with a garbage collector. Ask of each object: who ends it? The answer is a block, an `own` field or a `delete` that you write.

Try: remove the word `own` before `players` and start the program with `anti run`. The report names the memory that nobody ended. It is long, and these lines stand near its start, with the paths left out.

```text
Direct leak of 32 byte(s) in 1 object(s) allocated from:
    #0 0x0001009dd58c in wrap_malloc
    #1 0x0001005089c4 in com.example.scores.Board.add scores.anti:19
```

Look for the first line that names your file. Line 19 is the `alloc` in `add`.

Read next: [Classes]({{% relref "09-classes" %}}) and [Ownership]({{% relref "11-ownership" %}}).

## Step 7. One function for many types

```anti
//! name: step7
import anti.io;

interface Rule
{
	fn points(self, hits: int) -> int;
}

class Plain implements Rule
{
	pub fn points(self, hits: int) -> int { return hits; }
}

class Streak implements Rule
{
	pub bonus: int = 50,

	pub fn points(self, hits: int) -> int
	{
		if hits >= 10 {
			return hits + self.bonus;
		}
		return hits;
	}
}

fn play(rule: *Rule, hits: int) -> int
{
	return rule.points(hits);
}

fn main() -> int
{
	let plain = Plain { };
	let streak = Streak { bonus: 25 };
	io.println(f"{play(&plain, 12)} {play(&streak, 12)}");
	return 0;
}
```

```text output
12 37
```

What is new:

- An `interface` lists functions without a body. A class that has them says `implements`.
- `play` takes any object with the functions of `Rule`. It does not know which class it gets.
- A field may have a default, as `bonus` has. `Streak { bonus: 25 }` gives another value.

Try: add a rule that gives double points, without a change to `play`.

Read next: [Interfaces and dispatch]({{% relref "09-classes#interfaces-and-dispatch" %}}), and [Generics]({{% relref "10-generics" %}}) for the other way to write code for many types.

## Step 8. Saving and loading

```anti
//! name: step8
import anti.collection.{List};
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

class Player
{
	pub name: str = "",
	pub points: int = 0,
}

class Board
{
	pub own players: List<*Player>,
}

fn main() -> int
{
	let board = Board { };
	board.players.push(alloc Player { name: "ann", points: 120 });
	let saved = text.Builder { };
	json.write(&saved, &board);
	io.println(saved.text());

	let texts = mem.Arena { };
	let back = json.read<Board>(saved.text(), &texts) catch fatal;
	defer delete(back);
	for p in back.players {
		io.println(f"{p.name} came back with {p.points}");
	}
	return 0;
}
```

```text output
{"$type": "step8.Board", "players": [{"$type": "step8.Player", "name": "ann", "points": 120}]}
ann came back with 120
```

In your project the names in the text start with `com.example.scores`, the path of the module.

What is new:

- A `text.Builder` is a text that grows as you add to it. Here `json.write` adds to it.
- `json.write` writes an object with everything it owns. The class needs no code for it.
- `json.read<Board>` builds a new board from the text. A text that is damaged gives an error, and `catch fatal` ends the program with it.
- A `mem.Arena` is a store of texts that all end together. `json.read` puts the names of the new board into `texts`.
- The `name` is not `own` here, as it was in step 6. A literal such as `"ann"` needs no end, and `texts` ends the names that were read.
- `defer delete(back);` deletes the board at the end of the block, whichever way the block ends.

Try: keep the board in a file. These functions of `anti.fs` and `anti.text` do it.

| Write | Does |
|---|---|
| `fs.write_file("scores.json", text.to_bytes(saved.text())) catch fatal;` | writes the text |
| `let data = fs.read_file("scores.json") catch fatal;` | reads the bytes, which you end with `defer delete(data);` |
| `let again = text.from_bytes(data) catch fatal;` | sees the bytes as a text for `json.read` |

Then load the board at the start of the program. Put the reading into a function `load(texts: *mem.Arena) -> *Board may fail`, with `try` in place of `catch fatal`. The first start finds no file, so call it like this:

```text
let board = load(&texts) catch e {
	io.println(e.message);
	yield alloc Board { };
};
defer delete(board);
```

`board` is a pointer now, so write `json.write(&saved, board)` without the `&`. A damaged file gives a message and an empty board too, and the next write replaces it. Each start adds `ann` once more, so the second one shows her twice.

Read next: [JSON]({{% relref "24-json" %}}) and [Files]({{% relref "14-files-time-system" %}}).

## Step 9. Tests

A `tests` block stands in the same file as the code it checks. Put the module below in `src/com/example/medals.anti`.

```anti tested
//! name: medals
pub fn medal(place: int) -> str
{
	if place == 1 {
		return "gold";
	}
	if place <= 3 {
		return "on the podium";
	}
	return "well played";
}

tests
{
	fn the_first_place_gets_gold()
	{
		let got = medal(1);
		assert(got == "gold");
	}

	fn the_fourth_place_gets_no_medal()
	{
		let got = medal(4);
		assert(got == "well played");
	}
}
```

```text output
ok medals.the_first_place_gets_gold
ok medals.the_fourth_place_gets_no_medal
anti test: 2 tests in 1 modules, 0 modules failed
```

In your project the names start with `com.example.medals`.

What is new:

- The file is a module of its own, and `pub` lets the program use the function. The program reaches it with `import com.example.medals;` as `medals.medal(1)`.
- `anti test` runs every function of every `tests` block.
- `assert` fails the test when its condition is false, and the report names the line. Call the function first and assert on the result, as here. The compiler warns about a call inside the `assert`.
- No other build holds a byte of the block.

Try: write a test for third place, and see it pass. Then change `<= 3` to `< 3`, and see that this test alone fails.

Read next: [Tests]({{% relref "19-tests" %}}).

## Where to go from here

You now know enough to write programs. These three make good next ones, in order of size.

| Program | You practise | Chapters |
|---|---|---|
| Count the words of a file, the most frequent first | `Map`, text, files | [Collections]({{% relref "16-collections" %}}), [Files]({{% relref "14-files-time-system" %}}) |
| A list of tasks that keeps its data between runs | arguments, errors, JSON | [Errors]({{% relref "06-errors" %}}), [JSON]({{% relref "24-json" %}}) |
| A ball that bounces in a window | a loop of frames, input | [Graphics]({{% relref "22-graphics" %}}) |

For the rest of the language read the chapters in this order. Take the part "In short" of each section the first time.

1. [Getting started]({{% relref "01-getting-started" %}}), for what you have not seen yet of building and running.
2. Chapters [3]({{% relref "03-values" %}}) to [9]({{% relref "09-classes" %}}), from values to classes.
3. [Ownership]({{% relref "11-ownership" %}}), before you write objects that point at each other. Then [Generics]({{% relref "10-generics" %}}) and [Memory]({{% relref "12-memory" %}}).
4. [The memory model]({{% relref "25-memory-model" %}}) to [A program from start to end]({{% relref "29-a-whole-program" %}}), chapters 25 to 29. They explain how to write programs with what you know by now.
5. What your program needs, such as files, threads, C or graphics. [Performance]({{% relref "21-performance" %}}) helps when a program is slow.
6. [How antic works]({{% relref "02-how-antic-works" %}}), when you want to know what the compiler makes of your code.
