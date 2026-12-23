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

You need to have written programs in some language before. Knowledge of pointers helps from step 6 on, and the step explains what it uses.

## How to work

Install Anti as [chapter 1]({{% relref "01-getting-started" %}}) describes, and make a project.

```sh
anti new com.example.scores
cd scores
anti run
```

Put the program of each step in `src/com/example/scores.anti`, in place of what stands there, and start it with `anti run`. Type the programs in place of copying them. The mistakes you make on the way are the fastest way to know the compiler.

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

Try: print the average. Then divide by zero on purpose and read what `anti run` says.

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
- `List<Score>` grows as you push. It frees its memory at the end of the block that declares it.
- `fn(a, b) { ... }` is a function without a name. `sort_by` asks it which of two scores comes first.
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
- `*List<Score>` is a pointer to the list. `&scores` makes one, so the function reads the list of the caller and copies nothing.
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
- `catch e { }` handles the error. Here it prints the message and goes on with the next line.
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
- `alloc` makes an object on the heap and gives a pointer to it. It lives until something deletes it.
- `own` says who that is. A `Board` owns its players, and a `Player` owns its name.
- `destruct` runs when an object ends. `board` ends with `main`, and its players end with it, the last one first.
- `text.copy` gives the player a text of its own. The text of the caller may end earlier than the player.

This step holds the one idea that is new to a reader who comes from a language with a garbage collector. Ask of each object: who ends it? The answer is a block, an `own` field or a `delete` that you write.

Try: remove the word `own` before `players` and start the program with `anti run`. The report names the memory that nobody ended.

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

- `json.write` writes an object with everything it owns. The class needs no code for it.
- `json.read<Board>` builds a new board from the text. A text that is damaged gives an error, and `catch fatal` ends the program with it.
- `texts` holds the texts of the new board. They end together, when `texts` ends.
- `defer delete(back);` deletes the board at the end of the block, whichever way the block ends.

Try: write the text to a file with `anti.fs` and read it back at the next start.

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

- `pub` lets other modules use the function. The program reaches it with `import com.example.medals;` as `medals.medal(1)`.
- `anti test` runs every function of every `tests` block.
- `assert` fails the test when its condition is false, and the report names the line.
- No other build holds a byte of the block.

Try: write the test for third place before you look at the code. Then change `<= 3` to `< 3` and see it fail.

Read next: [Tests]({{% relref "19-tests" %}}).

## Where to go from here

You now know enough to write programs. These three make good next ones, in order of size.

| Program | You practise | Chapters |
|---|---|---|
| Count the words of a file, the most frequent first | `Map`, text, files | [Collections]({{% relref "16-collections" %}}), [Files]({{% relref "14-files-time-system" %}}) |
| A list of tasks that keeps its data between runs | arguments, errors, JSON | [Errors]({{% relref "06-errors" %}}), [JSON]({{% relref "24-json" %}}) |
| A ball that bounces in a window | a loop of frames, input | [Graphics]({{% relref "22-graphics" %}}) |

Then read the chapters you skipped. [Memory]({{% relref "12-memory" %}}) and [Performance]({{% relref "21-performance" %}}) show what your programs cost, and [How antic works]({{% relref "02-how-antic-works" %}}) shows what the compiler makes of them.
