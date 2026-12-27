---
title: "Learn Anti"
description: "Learn to program in Anti by writing one program in nine steps. It starts with one line of output and ends as a tested program that saves its data."
summary: "A course of nine steps. You learn about values, loops, structs, lists, missing values, errors, classes, ownership, interfaces, JSON and tests. Each step has a program that you can run, an explanation, an exercise and the chapter to read next."
date: 2026-12-23T21:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 5
tags: [compilers, programming-languages]
keywords: [learn Anti, tutorial, first program, exercises, beginner]
---

In this chapter you learn Anti by writing programs around one example, a table with the scores of a game. The first program prints one line. After nine steps you know how to read scores, sort them, save them to a file and test your code.

You need some experience with another programming language. It helps if you know what a pointer is, because step 4 starts to use them. If you do not, each step explains what you need.

## How to work

First install Anti. [Chapter 1]({{% relref "01-getting-started" %}}) tells you how. Then make a project, which is a directory with the files of your program:

```sh
anti new com.example.scores
cd scores
anti run
```

The last command builds the program in the project and starts it.

The source code of the project is in the file `src/com/example/scores.anti`. In each step, replace everything in it with the program of the step. Then start the program with `anti run`. Type the programs yourself instead of copying them. You will make mistakes, and the compiler will report them. That is a fast way to get to know the compiler.

You can leave out the first line of each program, which starts with `//! name:`. It is a comment for the test that checks this page. The block below a program shows what the program prints.

Every step has the same parts. You see a program and its output, and then an explanation of what is new. After that comes something to try yourself. The step ends with the chapter that explains the subject in full. Read that chapter when you want to know more than the step tells you.

## Step 1. Values and functions

This program calculates a score in a function and prints the result.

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

- `import anti.io;` makes the functions for input and output available. After that you can call `io.println`.
- A program starts in the function `main`. It returns 0 to say that everything went well.
- In `fn bonus(points: int, level: int) -> int` you write the type of each parameter after its name. The type after `->` is the type of the value that the function returns.
- `let` declares a variable. You do not have to write its type, because the compiler can determine it from the value. `bonus` returns an `int`, so `points` is an `int`.
- `f"{name} has {points} points"` is a text with values filled in. The program replaces each part between `{` and `}` with its value.
- `io.println` prints a line. It only accepts a text. To print a number, write `io.println(f"{points}");`.

Try: give `bonus` a third parameter of the type `bool`. A `bool` is either `true` or `false`. When it is `true`, the function must return twice the result.

Read next: [Values]({{% relref "03-values" %}}) and [Functions]({{% relref "05-functions" %}}).

## Step 2. Decisions and loops

This program goes through four scores. It prints a line for each score, and then the total.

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

- You write no parentheses around the condition of an `if` or around the first line of a `for`. The braces are required, even if there is only one statement between them.
- `[150, 95, 90, 40]` is an array of four numbers. The size of an array is a part of its type, so an array cannot grow.
- `for i, p in points` runs the loop once for each element. `i` is the index of the element, and `p` is the element. The index starts at 0, so the program prints `i + 1`.
- `total += p` adds `p` to the variable `total`. You can change every variable that you declare with `let`. For a value that never changes you can use `const`, if the compiler can already calculate the value.

Try: print the average score. `total / 4` divides two `int` values, so the result is an `int` too, and the part after the decimal point is lost. To keep that part, write `total as f64 / 4.0`. An `f64` is a number with a decimal point. You must write `4.0` here, because the compiler does not accept `4` as an `f64`.

Then divide `total` by zero on purpose. The program stops with a message. Read the line that starts with `trap:`, because it contains the name of your file and the number of the line. You can ignore the lines below it for now.

Read next: [Flow]({{% relref "04-flow" %}}).

## Step 3. Your own types, and a list

A score now also has the name of the player. The program puts three scores in a list, sorts them and prints them with the highest score first.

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

- A `struct` groups values that belong together. A `Score` has a `name` and `points`. You make one with `Score { name: "ann", points: 120 }`.
- `List<Score>` is a list of scores. Unlike an array, it grows when you add an element with `push`. At the end of the block in which you declare the list, its memory is freed. You do not have to do anything for that.
- `collection.sort_by` sorts the scores. You tell it the order with `fn(a, b) { ... }`, which is a function without a name. `sort_by` calls it with two scores, and it returns `true` if the first one must come first.
- `import anti.collection.{List};` imports the type `List`. After that you can also use the functions of the module, such as `collection.sort_by`.
- `scores.items()` returns the elements of the list as a slice. A slice refers to a row of values in memory, and `sort_by` needs one. You also need it for a loop with an index: `for i, s in scores.items()`.
- `{s.name:<5}` prints the name at the left of a column of five characters. `{s.points:>5}` prints the number at the right of such a column.

To get the number of elements in a list, call `scores.len()`. For an array you write `points.len`, without parentheses.

Try: add a field `level` to `Score`. Sort by level first, and by points when two levels are equal.

Read next: [Structs and enums]({{% relref "08-structs-enums" %}}) and [Collections]({{% relref "16-collections" %}}).

## Step 4. A value that can be missing

When you search for a player by name, there may be no player with that name. This program shows how a function returns "nothing found", and how the caller handles it.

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

- `?int` is the type of a value that is either an `int` or `none`. The function `find` returns `none` if the name is not in the list.
- `*List<Score>` is the type of a pointer to a list. A pointer is the address of something in memory. `&scores` makes a pointer to the list `scores`. The function then reads the list of the caller, and nothing is copied. A list can never be copied, so a function always receives a pointer to it.
- `if let points = find(&scores, "ann")` runs its block only if there is a value. Inside the block the value is called `points`.
- `find(&scores, "dee") ?? 0` uses the value of `find` if there is one. If `find` returns `none`, the result is 0.

Try: add 1 to the result of `find` without checking it first. The compiler gives an error that tells you what is wrong.

Read next: [Optionals]({{% relref "07-optionals" %}}).

## Step 5. Handling errors

This program reads scores from lines of text. Two of the three lines contain a mistake. The program reports them and continues with the next line.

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

- `-> Score may fail` means that `parse` returns either a `Score` or an error.
- `fail` stops the function and returns an error with a message to the caller.
- `let space = text.find(line, " ") else { ... };` looks for the first space in the line. If there is one, `space` is its position. If there is none, the block after `else` runs. The program cannot continue with the next line then, because `space` has no value. For that reason the block must end with a statement that jumps away, such as `return` or `continue`. Here it is `fail`.
- `line[0..space]` is the part of the text before the space. `line[space + 1..line.len]` is the part after it. The new text refers to the same bytes in memory, so nothing is copied.
- `try text.parse_int(...)` converts text to a number. If the text is not a number, `parse_int` returns an error. In that case `try` stops `parse` and passes the error on to the caller of `parse`.
- `parse(line) catch e { ... }` handles the error in `main`. Inside the block the error is called `e`. The block prints its message, and `continue` goes to the next line.

A `catch` block can also provide a value to use instead of the result. You do this with `yield`, for example `yield Score { name: "?", points: 0 };`. The program then continues after the `catch`.

You now know two ways to tell the caller that there is no result. Use `none` if it is normal that there is no value, as in step 4. Use `fail` if the caller must know what went wrong.

Try: make `parse` fail with your own message when the number of points is negative.

Read next: [Errors]({{% relref "06-errors" %}}).

## Step 6. Objects and who owns them

In this step you make objects yourself, and you learn when they are destroyed. The program has a board with two players. Each player prints a line when it is destroyed.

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

What is new in the classes:

- A `class` describes objects. An object has fields, and functions that work with these fields. Inside such a function, `self` is the object for which it was called.
- `pub` makes a function or a field available to other files. Without `pub`, only the file that declares it can use it.
- `Board { }` makes a board. You do not have to give a value for `players`, because a list starts empty. A field of the type `str` does need a value, unless the class declares a default for it. Step 8 has an example of such a default.

What is new about memory:

- `alloc Player { ... }` makes a player in a part of memory that is called the heap. The result is a pointer to the player. An object on the heap is not destroyed when the function ends. It exists until something destroys it.
- `own` says who does that. The field `own players` means that the board owns its players. When the board is destroyed, its players are destroyed too. In the same way, a player owns its `name`.
- `destruct` is a function that runs when an object is destroyed. The variable `board` is destroyed at the end of `main`, and then its players are destroyed, starting with the last one. This is why the output shows `bob leaves` before `ann leaves`.
- `text.copy(name)` makes a copy of the name for the player. The player needs its own copy, because the original text may be freed while the player still exists.

If you leave out `text.copy` and write `name: name`, the compiler gives an error. The message mentions the word `keep`. With that word you promise that a text exists long enough. Do not add it here. Copy the text instead.

The compiler also does not accept `Player { name: "zed" }`. A text that is written in the source code is part of the program, so it cannot be freed. An `own` field needs a text on the heap, such as the ones that `text.copy` and `text.format` return. [Chapter 11]({{% relref "11-ownership#own-objects-that-belong-to-another-object" %}}) lists what you can put in each kind of `own` field.

If you know a language with a garbage collector, such as Java or Python, this is the one idea that is new to you. For each object, ask yourself: who destroys it? There are three possible answers. It is destroyed at the end of a block, together with the object that has it in an `own` field, or by a `delete` that you write.

Try: remove the word `own` before `players` and start the program with `anti run`. Now nothing destroys the players. `anti run` finds this and prints a report about the memory that was never freed. The report is long. These lines are near the start, shown here without the paths of the files:

```text
Direct leak of 32 byte(s) in 1 object(s) allocated from:
    #0 0x0001009dd58c in wrap_malloc
    #1 0x0001005089c4 in com.example.scores.Board.add scores.anti:19
```

Each line that starts with `#` is a function call. Look for the first line with the name of your file. Here it says `scores.anti:19`. Line 19 is the line in `add` with `alloc`, so the memory of a player was never freed.

Read next: [Classes]({{% relref "09-classes" %}}) and [Ownership]({{% relref "11-ownership" %}}).

## Step 7. One function for many types

A game can count points in different ways. This program has two rules for counting, and one function `play` that works with both.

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

- An `interface` is a list of functions without a body. `Rule` says that every rule must have a function `points`.
- `class Plain implements Rule` says that `Plain` has all functions of `Rule`. The class then contains the code of these functions.
- The parameter `rule: *Rule` of `play` accepts a pointer to an object of any class that implements `Rule`. The code of `play` does not depend on the class. In the output you see that `play` returns 12 with the rule `Plain` and 37 with the rule `Streak`.
- `pub bonus: int = 50` gives the field `bonus` a default value. `Streak { }` would use 50. `Streak { bonus: 25 }` uses 25 instead.

Try: add a third rule that doubles the points. You do not need to change `play`.

Read next: [Interfaces and dispatch]({{% relref "09-classes#interfaces" %}}). [Generics]({{% relref "10-generics" %}}) explains the other way to write code that works with many types.

## Step 8. Saving and loading

To keep the scores after the program stops, you must turn the board into text, and the text into a board again. This program does both. The text has the format JSON, which many other programs can read as well.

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

In your project, the names after `$type` start with `com.example.scores` instead of `step8`, because that is the path of your module.

What is new:

- `text.Builder { }` makes an empty text to which you can add more text. `saved.text()` returns the text so far.
- `json.write(&saved, &board)` adds the board to `saved` as JSON. It also writes every object that the board owns, so the player is included. You do not have to write any code for this in your classes.
- `json.read<Board>(...)` makes a new board from the text. It returns an error if the text is damaged. `catch fatal` stops the program with a message when that happens.
- `mem.Arena { }` makes an object that can store many texts and frees them all at the same moment. Here it is called `texts`. `json.read` stores the names of the new players in it.
- `defer delete(back);` destroys the new board at the end of the block. A statement after `defer` always runs when the block ends, even if it ends early with a `return`.

In step 6, the field `name` was marked with `own`. Here it is not, because a player does not have to free its name. The name `"ann"` is part of the program and is never freed. The names that `json.read` made are freed together with `texts`, at the end of `main`.

Try: save the board to a file. These lines use functions of the modules `anti.fs` and `anti.text`, so add `import anti.fs;` at the top.

| Code | What it does |
|---|---|
| `fs.write_file("scores.json", text.to_bytes(saved.text())) catch fatal;` | writes the text to a file |
| `let data = fs.read_file("scores.json") catch fatal;` | reads the bytes of the file. You must free them with `defer delete(data);` |
| `let again = text.from_bytes(data) catch fatal;` | lets you use the bytes as a text, so that you can pass them to `json.read` |

Then load the board when the program starts. Write a function `load(texts: *mem.Arena) -> *Board may fail` that reads the file. Inside `load`, use `try` instead of `catch fatal`, so that the caller can handle the error. The last line of `load` is `return try json.read<Board>(again, texts);`. There is no `&` before `texts`, because in `load` it is already a pointer.

The first time you start the program, the file does not exist, so `load` fails. Put this code at the start of `main`, after the line that makes `texts`:

```text
let board = load(&texts) catch e {
	io.println(e.message);
	yield alloc Board { };
};
defer delete(board);
```

If `load` fails, this code prints the message and continues with an empty board. `board` is now a pointer, so you write `json.write(&saved, board)` without the `&` before `board`.

Two things may surprise you. If the file is damaged, you also get a message and an empty board. The next time the program saves, it replaces the damaged file. And each time you start the program, it adds `ann` again, so the second time you see her twice.

Read next: [JSON]({{% relref "24-json" %}}) and [Files]({{% relref "14-files-time-system" %}}).

## Step 9. Tests

A test is a function that checks whether your code does what you expect. In Anti you write the tests in a `tests` block, in the same file as the code that they check. Put the code below in a new file, `src/com/example/medals.anti`, and run `anti test`. The block below the code shows what `anti test` prints: one line for each test, and then a total.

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

In your project, the names start with `com.example.medals`.

What is new:

- Every file is a module. The new file is the module `com.example.medals`. To use it in your program, write `import com.example.medals;` and call `medals.medal(1)`. This works because `medal` is marked with `pub`.
- `tests { ... }` contains the tests. `anti test` runs every function of every `tests` block in your project.
- `assert(got == "gold")` checks a condition. If the condition is false, the test fails, and the report shows the number of the line.
- In each test, first call the function and store the result, and then check the result with `assert`. The compiler gives a warning if you call a function inside the `assert`.

Other commands, such as `anti run` and `anti build`, leave out the `tests` block. Your tests do not make the program larger.

Try: write a test for third place and check that it passes. Then change `<= 3` to `< 3` in the function `medal`. Now only this new test fails.

Read next: [Tests]({{% relref "19-tests" %}}).

## Where to go from here

You now know enough to write your own programs. Here are three ideas, from small to large.

| Program | What you practise | Chapters |
|---|---|---|
| Count the words in a file and print the most frequent word first | `Map`, text, files | [Collections]({{% relref "16-collections" %}}), [Files]({{% relref "14-files-time-system" %}}) |
| Keep a list of tasks that is still there the next time you start the program | arguments, errors, JSON | [Errors]({{% relref "06-errors" %}}), [JSON]({{% relref "24-json" %}}) |
| Show a ball that bounces in a window | a loop that draws one image after another, input | [Graphics]({{% relref "22-graphics" %}}) |

To learn the rest of the language, read the chapters in the order below. Most sections start with a part called "In short". The first time, you only need to read those parts.

1. [Getting started]({{% relref "01-getting-started" %}}). Read what you have not yet seen about building and running programs.
2. Chapters [3]({{% relref "03-values" %}}) to [9]({{% relref "09-classes" %}}), from values to classes.
3. [Ownership]({{% relref "11-ownership" %}}). Read it before you write objects that point to each other. Then read [Generics]({{% relref "10-generics" %}}) and [Memory]({{% relref "12-memory" %}}).
4. Chapters 25 to 29, from [The memory model]({{% relref "25-memory-model" %}}) to [A program from start to end]({{% relref "29-a-whole-program" %}}). They explain how to design and write a whole program with everything you know by then.
5. The chapters that your program needs, for example about files, threads, C or graphics. If your program is slow, read [Performance]({{% relref "21-performance" %}}).
6. [How antic works]({{% relref "02-how-antic-works" %}}), if you want to know what the compiler does with your code.
