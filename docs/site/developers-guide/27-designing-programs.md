---
title: "Designing a program"
description: "How to get from a problem to types, functions and modules in Anti, with a reason for each choice."
summary: "From a problem to types, functions, errors and modules, and how to improve a badly shaped program."
date: 2026-12-26T12:00:00+01:00
lastmod: 2026-12-26T12:00:00+01:00
draft: true
weight: 270
tags: [compilers, programming-languages]
keywords: ["anti", "program design", "struct", "class", "enum", "interface", "modules", "tests"]
---

Chapters 3 to 19 describe the parts of the language one by one. A program needs a choice between those parts at every step. Is this thing a struct or a class? Does the function fail or give `none`? Which file does it go in? This chapter answers such questions, in the order in which they come up.

Most of the examples come from one small problem. A shop rents out bikes. It wants to know which bikes are free, who has the others, and what a customer has to pay.

| You want to | Section |
|---|---|
| turn a problem into types | [Start from the data](#start-from-the-data) |
| choose between a struct, a class, an enum, a tuple, an interface and a generic | [Choosing the kind of type](#choosing-the-kind-of-type) |
| let the compiler refuse a state that makes no sense | [Making a wrong state impossible](#making-a-wrong-state-impossible) |
| decide what a function takes and gives back | [Functions](#functions) |
| decide what happens when something goes wrong | [Errors as a part of the design](#errors-as-a-part-of-the-design) |
| split a program over files | [Modules](#modules) |
| write logic that a test can reach | [Logic apart from the outside world](#logic-apart-from-the-outside-world) |
| agree on names, comments and layout | [Style](#style) |
| see a bad program become a better one | [A program improved in steps](#a-program-improved-in-steps) |
| check a design before you write it | [Questions before you write](#questions-before-you-write) |

## Start from the data

It is tempting to begin with `main` and write what happens first. The better start is the data, because the functions follow from it. Ask three questions about the problem, on paper:

1. What are the things?
2. What does each thing hold?
3. Which thing holds which other thing?

### The bike shop on paper

The things are the shop, a bike and a hire. The shop holds bikes. A bike has a number and may be out on a hire. A hire has a customer and the hour at which it started.

```text
Shop
 |
 +-- Bike 1
 +-- Bike 2 ---- Hire: ann, from 9
 +-- Bike 3
```

The lines of the drawing are the answer to the third question. A bike has no line to the shop, because no question so far needs one. "Which bikes are free?" goes from the shop to its bikes. "Who has bike 2?" goes from a bike to its hire. Draw a line only when a question walks along it. Each line is something the program has to keep right later.

Now give each line a word. The word picks the type of the field:

| Word | Meaning | Type of the field |
|---|---|---|
| owns | when the shop is gone, so are its bikes | `own bikes: List<*Bike>` |
| has, or has none | a bike has a hire, or it is free | `hire: ?Hire` (a struct), `own hire: ?*Hire` (a class) |
| knows | somebody else owns the thing | `member: *Member`, or `member: int` for its number |

The shop needs the first two. The third comes as soon as the shop has members: a hire then knows its member. The shop owns its members as it owns its bikes. Nobody deletes through "knows". The owner must live longer than whoever knows the thing. Where that is hard to promise, store the number, as in [A number in place of a pointer]({{% relref "28-patterns#a-number-in-place-of-a-pointer" %}}).

### The same in types

Each thing becomes a type, and each line becomes a field.

```anti
//! name: shop
import anti.collection.{List};
import anti.io;

/// Who has a bike, and since when.
struct Hire
{
	customer: str,
	from_hour: int,
}

/// One bike of the shop, free when it has no hire.
class Bike
{
	number: int,
	hire: ?Hire = none,
}

/// The shop, which owns its bikes.
class Shop
{
	own bikes: List<*Bike>,

	/// Add a free bike with this number.
	pub fn add(self, number: int)
	{
		self.bikes.push(alloc Bike { number: number });
	}

	/// The bike with this number, or `none`. It stays the shop's.
	pub fn find(self, number: int) -> ?*Bike
	{
		for bike in self.bikes {
			if bike.number == number {
				return bike;
			}
		}
		return none;
	}

	/// Hire the bike `number` out to `customer`, which may fail.
	pub fn rent(self, number: int, keep customer: str, hour: int) may fail
	{
		let bike = self.find(number) else { fail f"there is no bike {number}"; };
		if let hire = bike.hire {
			fail f"{hire.customer} has bike {number}";
		}
		bike.hire = Hire { customer: customer, from_hour: hour };
	}

	/// The number of bikes that nobody has.
	pub fn free_count(self) -> int
	{
		let count = 0;
		for bike in self.bikes {
			if bike.hire == none {
				count += 1;
			}
		}
		return count;
	}
}

fn main() -> int
{
	let shop = Shop { };
	shop.add(1);
	shop.add(2);
	shop.add(3);
	shop.rent(2, "ann", 9) catch e { io.println(e.message); };
	shop.rent(2, "bob", 10) catch e { io.println(e.message); };
	io.println(f"{shop.free_count()} bikes are free");
	return 0;
}
```

```text output
ann has bike 2
2 bikes are free
```

- `own bikes: List<*Bike>` says "holds, and ends them". At the end of `main` the shop deletes each bike, and no line of the program does so by hand. [Chapter 11]({{% relref "11-ownership#own" %}}) has the rules of `own`.
- `hire: ?Hire` says "has a hire or has none". There is no way to read the customer of a free bike by accident.
- `find` gives a pointer to a bike and not a copy. A hire written into a copy would leave the shop as it was.
- `customer: str` is a view of a text that lives elsewhere, and `keep` says that the shop stores it. Here the text is a literal, which is always there. A name that a user typed ends with the memory it was read into. Then something must own a copy, and a struct owns nothing. Then make the hire a class with `own customer: str`, and fill it with `text.copy`, as the member in [An index by name]({{% relref "28-patterns#an-index-by-name" %}}) does. A `?T` holds no object of a class, so the field of the bike becomes `own hire: ?*Hire`, and `rent` makes the hire with `alloc`. The bike comes back with `delete(bike.hire); bike.hire = none;`.

The functions came last, and each is short. That is the reward of starting from the data. When a function gets long and awkward, look at the types first. The cause is often a line that is missing from the drawing, or one too many.

Where each of these objects lives in memory is a question of its own. [Chapter 25]({{% relref "25-memory-model" %}}) explains it, and [chapter 26]({{% relref "26-choosing-memory" %}}) helps you choose.

## Choosing the kind of type

Six forms can hold or describe data. Read the table from the top and take the first line that fits.

| The thing | Form | Example |
|---|---|---|
| is one of a few names, known now | [`enum`]({{% relref "08-structs-enums#enums" %}}) | the size of a bike |
| is two or three values for a moment, between two functions | [tuple]({{% relref "03-values#tuples" %}}) | the lowest and the highest price |
| owns something, or must be checked when it is made | [`class`]({{% relref "09-classes" %}}) | an open file, a list |
| is a value: only its content counts, and nobody points to it | `struct` | a date, a sum of money, the record that ann has it since 9 |
| has an identity: it changes, and others point to it | `class` | a bike, the shop |
| is "anything that can do this" | [`interface`]({{% relref "09-classes#interfaces-and-dispatch" %}}) | anything with a price |
| is the same code for every type | [generic]({{% relref "10-generics" %}}) | a list of anything |

### Struct or class

Ask what a copy means. `let b = a;` copies a struct. Copy a date and you have the same date twice, which is fine. Copy a bike and you have two objects that both claim to be bike 2. A change of one does not reach the other. So a date is a struct, and a bike is a class.

The compiler takes the same view. It copies a struct freely, and it refuses a copy of a class object:

```anti refused
//! error: a class value cannot be copied, pass `&x`
class Bike
{
	number: int,
}

fn main() -> int
{
	let bike = Bike { number: 2 };
	let same = bike;
	return same.number;
}
```

Three more facts push towards a class:

- Only a class has private fields. Every field of a struct is open to all.
- Only a class has `construct` and `destruct`, functions that run at its start and at its end.
- Only a class has `own` fields. A struct that holds a pointer ends nothing.

Take the struct when none of them matters. It can stand in a list by value, be compared field by field and be returned from a function. A class object cannot.

### Enum or interface

Both answer "there are several kinds". The difference is who adds to them, and what.

The shop has three tariffs. With an enum, the kinds stand in one place, and each question about them is a `switch`:

```anti
//! name: tariff_enum
import anti.io;

enum Tariff { Hourly, Day, Member }

fn cents_for(tariff: Tariff, hours: int) -> int
{
	switch tariff {
		Tariff.Hourly => return hours * 400,
		Tariff.Day => return 1500,
		Tariff.Member => return hours * 250,
	}
}

fn main() -> int
{
	for tariff in [Tariff.Hourly, Tariff.Day, Tariff.Member] {
		io.println(f"{tariff}: {cents_for(tariff, 5)}");
	}
	return 0;
}
```

```text output
Hourly: 2000
Day: 1500
Member: 1250
```

With an interface, each kind is a class of its own that carries its own data:

```anti
//! name: tariff_interface
import anti.collection.{List};
import anti.io;

interface Tariff
{
	fn cents_for(self, hours: int) -> int;
}

class Hourly implements Tariff
{
	pub rate: int,

	pub fn cents_for(self, hours: int) -> int
	{
		return hours * self.rate;
	}
}

class Capped implements Tariff
{
	pub rate: int,
	pub most: int,

	pub fn cents_for(self, hours: int) -> int
	{
		let cents = hours * self.rate;
		if cents > self.most {
			return self.most;
		}
		return cents;
	}
}

class PriceList
{
	own tariffs: List<*Tariff>,

	/// Take over `tariff`, which must come from `alloc`.
	pub fn add(self, keep tariff: *Tariff)
	{
		self.tariffs.push(tariff);
	}

	/// The lowest price, or `none` for an empty list.
	pub fn lowest(self, hours: int) -> ?int
	{
		let best: ?int = none;
		for tariff in self.tariffs {
			let cents = tariff.cents_for(hours);
			if best == none || cents < best {
				best = cents;
			}
		}
		return best;
	}
}

fn main() -> int
{
	let prices = PriceList { };
	prices.add(alloc Hourly { rate: 400 });
	prices.add(alloc Capped { rate: 500, most: 1500 });
	for hours in [2, 5] {
		if let cents = prices.lowest(hours) {
			io.println(f"{hours} hours: {cents}");
		}
	}
	return 0;
}
```

```text output
2 hours: 800
5 hours: 1500
```

Right of the `||` in `lowest`, the compiler knows that `best` is not `none`. So `cents < best` compares two numbers.

Compare what each form makes short work of:

| Change | With the enum | With the interface |
|---|---|---|
| a new question about every kind | one new function | a new function in every class |
| a new kind | an arm in every `switch`, and the compiler lists them | one new class, no other line |
| kinds that hold different data | awkward, see [below](#fields-that-depend-on-the-kind) | natural |
| memory | 4 bytes for the value | a block on the heap per object, and a pointer of 16 bytes |

Start with the enum. It is shorter, and it needs no memory of its own. Move to the interface when the kinds carry different data, or when a module that you do not own adds kinds.

The compiler helps with the second row. A `switch` over an enum must name every value or have an `else`. Leave the `else` out where you can. The compiler then finds each `switch` that a new kind has to go into:

```anti refused
//! error: the `switch` misses `Tariff.Member`
enum Tariff { Hourly, Day, Member }

fn cents_for(tariff: Tariff, hours: int) -> int
{
	switch tariff {
		Tariff.Hourly => return hours * 400,
		Tariff.Day => return 1500,
	}
}
```

### Tuple or struct

A tuple is a struct without names. Its parts are `.0` and `.1`. It suits a function that gives back two values, which the caller takes apart at once: `let (low, high) = range(prices);`.

The names are what you lose. In `trip.1 - trip.0` nobody sees what is subtracted from what. As soon as a tuple is stored or passed on, write a struct. It costs four lines and no memory.

### Generic or interface

Both let one function work on more than one type. An interface decides while the program runs, so one list can hold objects of different types. A generic decides while the program is compiled. Each use has one type, the compiler knows it, and nothing is wrapped in a pointer.

So ask whether different types ever stand next to each other. A `List<*Tariff>` with hourly and capped tariffs needs the interface. "The largest of these values", for numbers today and dates tomorrow, is a generic.

Most programs use generics often, through `List` and `Map`, and write few of their own. Write the function for one type first. Make it generic when the second type arrives and the copy would differ in the type alone.

## Making a wrong state impossible

A check that you write in ten places will be missing in the eleventh. It is better when the wrong state has no spelling at all, so there is nothing to check.

### An enum in place of a text or a number

Take the size of a bike. As a text, `"large"`, `"Large"` and `"lrage"` are all valid programs, and two of them never match anything. As a number, nobody knows what 3 is. With `enum Size { Small, Medium, Large }` a wrong name does not compile:

```anti refused
//! error: `Size` has no value `Lrage`
enum Size { Small, Medium, Large }

fn wheel_of(size: Size) -> int
{
	if size == Size.Lrage {
		return 29;
	}
	return 26;
}
```

The same holds for a `bool` as an argument. A reader of `open(path, true)` has to look up what is true. `fs.open(path, fs.Mode.Write)` tells it on the spot. A `bool` is good where the name of the function or the field asks the question, as in `is_free` or `paid: bool`.

### An optional in place of a special value

Many programs use -1 for "not found" and an empty text for "no name". Each caller must know the convention, and forgetting it gives no message. The special value travels on, and something breaks far from the cause.

An optional writes "or nothing" into the type. A `?int` is a number or `none`, and the compiler does not let you use it as a number before you looked:

```anti refused
//! error: the value may be `none`, test it before reading it
fn hours_left(hour: int) -> ?int
{
	if hour > 18 {
		return none;
	}
	return 18 - hour;
}

fn main() -> int
{
	return hours_left(9) + 1;
}
```

`if let`, `let ... else` and `??` are the ways to look. [Chapter 7]({{% relref "07-optionals" %}}) has them all.

Do not make a field optional when it is always there. If a `Bike` has a number from its first moment, write `number: int` without a default. Then a literal that leaves it out is refused, and no reader wonders what a bike without a number is.

### Fields that depend on the kind

An enum of Anti is a bare name. It carries no data, unlike an enum of Rust or a sealed type of Java. Suppose a payment is in cash, by card with the last four digits, or by voucher with a code. What holds the digits and the code?

For two or three small kinds, use one struct: the kind, and an optional field for each part that is not always there. Then give the struct a maker per kind, so that no caller fills in the fields by hand.

```anti
//! name: payment
import anti.io;

enum PaidWith { Cash, Card, Voucher }

/// A payment. `digits` belongs to a card and `code` to a voucher.
struct Payment
{
	with: PaidWith,
	cents: int,
	digits: ?int = none,
	code: ?str = none,

	pub fn cash(cents: int) -> Payment
	{
		return Payment { with: PaidWith.Cash, cents: cents };
	}

	pub fn card(cents: int, digits: int) -> Payment
	{
		return Payment { with: PaidWith.Card, cents: cents, digits: digits };
	}

	pub fn voucher(cents: int, code: str) -> Payment
	{
		return Payment { with: PaidWith.Voucher, cents: cents, code: code };
	}
}

fn show(p: Payment)
{
	switch p.with {
		PaidWith.Cash => io.println(f"{p.cents} in cash"),
		PaidWith.Card => {
			let digits = p.digits ?? 0;
			io.println(f"{p.cents} with card {digits:04}");
		},
		PaidWith.Voucher => {
			let code = p.code ?? "without a code";
			io.println(f"{p.cents} with voucher {code}");
		},
	}
}

fn main() -> int
{
	show(Payment.cash(500));
	show(Payment.card(1500, 42));
	show(Payment.voucher(1000, "GIFT-7"));
	return 0;
}
```

```text output
500 in cash
1500 with card 0042
1000 with voucher GIFT-7
```

A function without `self` belongs to the type and not to one value, so it is called with the name of the type: `Payment.cash(500)`.

The makers make the wrong payment unlikely and not impossible. A struct has no private fields, so somebody can still write a cash payment with a code. When that matters, or when the kinds hold more than a field or two, use an interface with a class per kind.

### A class that checks its own values

Some rules concern two fields together. A period of hire must not end before it starts. If every function that takes a period has to check that, one will forget.

Put the check at the only door. `construct` runs when an object is made, so `Period(9, 12)` calls it with 9 and 12. A class that has one can be made in no other way, and its private fields have no other way to change.

```anti
//! name: period
import anti.io;

const LAST_HOUR: int = 24;

/// A part of one day, in whole hours. It never ends before it starts.
class Period
{
	first: int,
	end: int,

	/// The hours from `first` up to `end`, which may fail.
	pub fn construct(self, first: int, end: int) may fail
	{
		if first < 0 || end > LAST_HOUR {
			fail f"{first} to {end} is not within one day";
		}
		if end < first {
			fail f"a hire cannot end at {end} when it starts at {first}";
		}
		self.first = first;
		self.end = end;
	}

	/// The length, which is 0 or more.
	pub fn hours(self) -> int
	{
		return self.end - self.first;
	}
}

fn show(first: int, end: int) may fail
{
	let period = try Period(first, end);
	io.println(f"{period.hours()} hours");
}

fn main() -> int
{
	show(9, 12) catch e { io.println(e.message); };
	show(12, 9) catch e { io.println(e.message); };
	return 0;
}
```

```text output
3 hours
a hire cannot end at 9 when it starts at 12
```

`hours` needs no check, and neither does any function that takes a `*Period`. If there is a period, it is a good one.

The other doors are closed. These are the messages for a literal `Period { ... }` and for `period.end = 3`, both written in another module:

```text
./src/com/example/rental.anti:5:10: error: `Period` has a `construct`, write `Period(...)`
./src/com/example/rental.anti:6:2: error: `end` is private to `com.example.rental.period`
```

Private means private to the module, which is the file. So the promise holds only when the class stands in a file of its own. The code beside it in the same file can still write its fields. The price is that a `Period` is now a class, so it is passed as `*Period` and lies in no list by value. Do this for types with a rule. A `Hire` without one stays a struct.

## Functions

### One job

A function has one job when its name says all of it. `parse_hire`, `cents_for` and `print_bill` pass. A function that needs "and" in its name, or a comment line that starts each part, is two functions.

A useful split is between deciding and doing. `cents_for` decides: it takes values, gives a value and touches nothing else. `print_bill` does: it changes something outside. Functions that decide are the ones that tests reach without effort, so make them as large a share of the program as you can. [Logic apart from the outside world](#logic-apart-from-the-outside-world) comes back to this.

### What to take

Take the least that the job needs. A function that needs a price takes an `int` and not the whole shop. The caller then needs no shop to use it, and neither does a test.

| The function | Takes |
|---|---|
| reads a number, a `bool`, an enum or a small struct | the value: `hours: int`, `hire: Hire` |
| reads a text | `str`, which is 16 bytes that point to the letters, so no letters are copied |
| reads many elements | a slice, `[]int`, which an array and a `List` both give |
| changes a struct of the caller | a pointer: `hire: *Hire` |
| reads or changes a class object | a pointer: `bike: *Bike` |
| needs one ability of an object, whatever its type | an interface: `tariff: *Tariff` |
| can do without the value | an optional, or a parameter with a default |

Three or more parameters of the same type are a trap. In `move(4, 7, 2)` nothing tells the reader, or the compiler, that two were swapped. Anti has no named arguments. Put the values in a struct, whose literal names each one. [Chapter 28]({{% relref "28-patterns" %}}) shows this for functions with many options.

### When to write keep

A pointer or a text that a function takes is lent. The function uses it during the call, and afterwards it belongs to the caller as before. Most parameters are like that, and need no mark.

Some functions put the pointer away for later, such as `PriceList.add` above. The object must then outlive the call, and the caller has to know. The word `keep` tells it. When a function stores its parameter and says nothing, the compiler asks for the word:

```anti refused
//! error: `tariff` is not marked `keep`, so `push` cannot store it
import anti.collection.{List};

interface Tariff
{
	fn cents_for(self, hours: int) -> int;
}

class PriceList
{
	own tariffs: List<*Tariff>,

	pub fn add(self, tariff: *Tariff)
	{
		self.tariffs.push(tariff);
	}
}
```

Read that message as a question about the design: should `add` store the object? If so, add `keep`. The compiler then refuses each caller that passes the address of a local variable. If not, you have found a mistake. [Chapter 11]({{% relref "11-ownership#the-rules-at-a-call" %}}) has the rules.

`keep` says "stored" and does not say "deleted by me". `PriceList` deletes its tariffs, because its field is `own`. Another class may only point to them. The signature cannot tell the two apart, so a line of doc comment does: "Take over `tariff`, which must come from `alloc`."

### What to give back

| The result | Give back |
|---|---|
| is always there | the value: `-> int` |
| may be absent, and that is normal | an optional: `find(number) -> ?*Bike` |
| may be impossible, and the caller needs the reason | `-> Hire may fail` |
| is a new class object | `-> *Shop`, from `alloc`, which the caller deletes |
| is a new text | `-> str`, from `text.format`, which the caller deletes |
| is two values that belong to the call alone | a tuple |

The second and the third row are the hard choice. Ask what the caller would print. For "no bike has number 9" one word is enough, since the caller knows what it asked. That is `none`. For "the third field of line 12 is not a number" the caller needs a text. That is `may fail`.

A pointer in the result has the same gap as `keep`. `find` gives a bike that stays the shop's, and `alloc`-making functions give one that the caller must delete. Both are `*Bike` in the signature. Say it in the doc comment, and name the makers for what they do: `make_`, `load_`, `copy_`.

### Reading a signature

With these habits, one line tells the caller almost everything:

```anti
//! name: signatures
struct Hire { customer: str, from_hour: int }

class Bike { pub hire: ?Hire = none, }

/// The hire that `line` describes. Its customer is a view of `line`.
fn parse_hire(line: str) -> Hire may fail
{
	if line.len == 0 {
		fail "the line is empty";
	}
	return Hire { customer: line, from_hour: 9 };
}

/// What `hire` costs when the bike comes back at `hour`.
fn cents_for(hire: Hire, hour: int) -> int
{
	return (hour - hire.from_hour) * 400;
}

/// End the hire of `bike` and give it, or `none` for a free bike.
fn take_back(bike: *Bike) -> ?Hire
{
	let hire = bike.hire;
	bike.hire = none;
	return hire;
}
```

- `parse_hire` reads a text, stores nothing, and may refuse the text with a reason.
- `cents_for` takes values and gives a value. It cannot change the hire of the caller.
- `take_back` takes a pointer, so it changes the bike. It has a normal answer for a free one.

The doc comments add only what the types cannot say: that the customer is a view of the line, and what `none` stands for.

## Errors as a part of the design

### An error or a bug

Two different things are called an error in daily speech. Keep them apart, because they need opposite treatment.

| | An error | A bug |
|---|---|---|
| Example | the file is missing, the user typed `x` for a number | a function was called with a negative length |
| Whose fault | nobody's, or the user's | the programmer's |
| Will it happen in a finished program | yes | it should not |
| Write | `fail` | `assert` |
| Who deals with it | the caller, while the program runs | you, in the source |

`fail` gives the caller a choice. `assert` ends the program on the spot in a dev build, with the line, so you find the bug close to its cause. A release build has no asserts. So never use `assert` for something that a user can cause, because the check is gone in the program you ship.

```anti
//! name: error_or_bug
import anti.io;
import anti.text;

const CENTS_PER_HOUR: int = 400;
const MOST_HOURS: int = 1000;

/// The price of `hours`, which the caller has checked.
fn cents_for(hours: int) -> int
{
	assert(hours >= 0);
	return hours * CENTS_PER_HOUR;
}

/// The hours that a user typed, which may fail.
fn parse_hours(typed: str) -> int may fail
{
	let hours = text.parse_int(typed) catch e {
		fail f"`{typed}` is not a number of hours, type a number such as 3";
	};
	if hours < 0 || hours > MOST_HOURS {
		fail f"a hire cannot take {hours} hours";
	}
	return hours;
}

fn quote(typed: str) may fail
{
	let hours = try parse_hours(typed);
	io.println(f"{hours} hours cost {cents_for(hours)} cents");
}

fn main() -> int
{
	for typed in ["3", "three", "-2", "9223372036854775807"] {
		quote(typed) catch e { io.println(e.message); };
	}
	return 0;
}
```

```text output
3 hours cost 1200 cents
`three` is not a number of hours, type a number such as 3
a hire cannot take -2 hours
a hire cannot take 9223372036854775807 hours
```

The user's text is checked once, at the edge, by `parse_hours`. Behind that edge a negative number would be a bug, and `cents_for` asserts it.

The check has an upper end as well. Without `MOST_HOURS`, the last number would overflow in `cents_for`: the product does not fit into an `int`. A dev build stops there, and a release build goes on with a wrong price. So give each number that comes from outside a lowest and a highest value.

### Where to handle and where to pass on

Handle an error in the function that can do something about it. Pass it on everywhere else. "Do something" means one of four things:

- use another value, such as the default settings when there is no settings file
- skip this part and go on, such as one bad line in a long file
- try again, such as a file that another program holds
- tell the user, which is the work of `main` or of the loop that reads the commands

A function in the middle can do none of these. It writes `try` and has no more to say. It may add what it knows: the function that reads a number does not know the line, but its caller does.

```text
parse_int      "the text is not an integer"
   |
parse_hire     "`x` is not an hour"
   |
load_hires     "hires.txt, line 3: `x` is not an hour"
   |
main           prints it and ends with the status 1
```

Each level adds one fact, and one level prints. A function that prints the error and also passes it on makes the user read it twice. A function that prints it and goes on as if nothing happened is worse, because its caller cannot know.

[Chapter 6]({{% relref "06-errors#try-and-handlers" %}}) has the forms of `try` and `catch`.

### Texts that help

The reader of an error text is a user who wants to go on with their work. A good text has up to three parts: where it is, what is there, and what would be right.

| Instead of | Write |
|---|---|
| `invalid input` | `hires.txt, line 3: x is not an hour, write a number from 0 to 24` |
| `error 2` | `hires.txt: No such file or directory` |
| `parse_hire failed` | what the user can see, and no name of a function |

Print it to the standard error with `io.eprintln`, and end with a status other than 0. A script that runs your program then sees that it failed, and its output holds no error text among the results.

## Modules

### One file, one subject

A module is one file. Its job is to hide something: how lines are parsed, how prices are computed, how the list of bikes is kept. A program of a hundred lines is fine in one file. Split it when you notice one of these:

- you scroll between two parts that never call each other
- a class has private fields, and code in the same file writes them all the same
- you want to test one part, and the file has only one `tests` block

Split by subject and not by kind. A file `types.anti`, a file `functions.anti` and a file `constants.anti` hide nothing, and each change touches all three. A file `prices.anti` holds the types, the constants and the functions of prices.

### What is pub

Everything is private to its module until you write `pub`. So begin with no `pub` at all, and add the word when another module needs the name. What is private can change without a look at the rest of the program. What is `pub` is a promise.

Fields deserve the same care. A `pub` field can be written by everybody. For a value that others only read, keep the field private and add a function that gives it.

### Which way the imports go

Two modules cannot import each other, and neither can three in a ring. The build refuses it and names the ring:

```text
anti: the imports form a cycle: com.example.rental.hires -> com.example.rental.shop -> com.example.rental.hires
```

This is less of a limit than it seems, because it forces an order that helps. Put the modules in layers, and let each import only the layers below it:

| Layer | Module | Holds |
|---|---|---|
| top | `rental.anti` | `main`: the arguments, the printing, the exit status |
| | `hires.anti` | reads and writes the file of hires |
| | `shop.anti` | `Shop` and `Bike`: who has what |
| bottom | `prices.anti` | the tariffs, only numbers in and numbers out |

The bottom layer knows nothing of the program around it. It is the part that changes least, and the part that another program can use.

When two modules do want each other, one of three moves resolves it:

- What both need goes into a third module below them.
- The two are one subject, and belong in one file.
- The lower one needs only an ability. It declares an interface, and the upper one implements it. [Chapter 28]({{% relref "28-patterns" %}}) does this for listeners.

### A layout for a project

A project of some size looks like this. `anti new com.example.rental` writes the first two files, and you add the rest.

```text
rental/
    anti.toml
    src/com/example/rental.anti          main
    src/com/example/rental/shop.anti     import com.example.rental.shop;
    src/com/example/rental/hires.anti    import com.example.rental.hires;
    src/com/example/rental/prices.anti   import com.example.rental.prices;
```

The path of a file is the name of its module. The tests of a module stand at the end of its file, so there is no separate tree of tests. [Chapter 18]({{% relref "18-the-tool" %}}) describes the project file and the commands, and [chapter 29]({{% relref "29-a-whole-program" %}}) grows a project like this one from its first line.

## Logic apart from the outside world

Four things make a function hard to test: input, output, the clock and random numbers. They give another answer on each run, or they put the answer where a test cannot see it.

### Before

`warn_when_late` prints a warning for a bike that is out too long. It works, and yet nobody can test it.

```anti
//! name: late_before
import anti.io;
import anti.time;

const NANOSECONDS_PER_HOUR: int = 3_600_000_000_000;

fn warn_when_late(number: int, from: int)
{
	let hours = (time.wall() - from) / NANOSECONDS_PER_HOUR;
	if hours > 8 {
		io.println(f"bike {number} is {hours - 8} hours late");
	}
}

fn main() -> int
{
	warn_when_late(2, time.wall() - 10 * NANOSECONDS_PER_HOUR);
	return 0;
}
```

```text output
bike 2 is 2 hours late
```

Is a bike late after exactly eight hours? To find out, a test would have to wait, or change the clock of the computer, and then read the screen.

### After

Cut the function where the outside comes in and where it goes out. The time comes in as a parameter. The answer goes out as a result. What is left between them is the logic.

```anti tested
//! name: late_after

const NANOSECONDS_PER_HOUR: int = 3_600_000_000_000;
const HOURS_PER_HIRE: int = 8;

/// The whole hours that a hire is late at the time `now`, 0 when it is not.
pub fn hours_late(from: int, now: int) -> int
{
	let hours = (now - from) / NANOSECONDS_PER_HOUR;
	if hours <= HOURS_PER_HIRE {
		return 0;
	}
	return hours - HOURS_PER_HIRE;
}

fn after(hours: int) -> int
{
	return hours_late(0, hours * NANOSECONDS_PER_HOUR);
}

tests
{
	fn is_in_time_up_to_the_last_hour()
	{
		let late = after(8);
		assert(late == 0);
	}

	fn counts_the_hours_past_it()
	{
		let late = after(9);
		assert(late == 1);
		late = after(10);
		assert(late == 2);
	}
}
```

```text output
ok late_after.is_in_time_up_to_the_last_hour
ok late_after.counts_the_hours_past_it
anti test: 2 tests in 1 modules, 0 modules failed
```

The caller reads the clock and prints: `let late = hours_late(from, time.wall());`. That line is so short that it needs no test. The question about eight hours is answered in the tests, and stays answered.

### The same for the other three

- Input: let the logic take a `str` or a slice, and let `main` read the file. A test then writes its input as a literal. Chapter 29 does so.
- Output: give back a value, as above. For a long text, take a `*text.Builder`, a text that grows. The program prints it at the end, and a test compares it. To write to the screen or to a file piece by piece, take a `*lang.Sink`, as [chapter 14]({{% relref "14-files-time-system" %}}) does.
- Random numbers: take a `*random.Random`. The caller chooses the seed, the number that the row of random numbers grows from. The same seed gives the same row, so a test can count on it.

```anti
//! name: text_and_seed
import anti.io;
import anti.random;
import anti.text;

/// Write the numbers of `count` bikes to check today, from 1 to `bikes`.
fn pick(out: *text.Builder, dice: *random.Random, bikes: int, count: int)
{
	for i in 0..count {
		out.add(f"bike {dice.between(1, bikes)}\n");
	}
}

fn main() -> int
{
	let first = text.Builder { };
	let second = text.Builder { };
	let dice = random.Random(7);
	pick(&first, &dice, 20, 3);
	dice.reseed(7);
	pick(&second, &dice, 20, 3);
	io.println(f"the same bikes: {first.text() == second.text()}");
	return 0;
}
```

```text output
the same bikes: true
```

`pick` touches neither the screen nor the clock. All it does stands in `first`, where a test can compare it with the text it expects.

## Style

Style is what lets another reader, or you in a year, read the program without decoding it.

### Layout

Run `anti fmt`. It sets the tabs, the braces and the line breaks, so nobody discusses them. `anti check` tells whether a file is in form.

### Names

Types are written `LikeThis`, functions, variables and fields `like_this`, constants `LIKE_THIS`. The compiler does not check it, but the library and this guide keep to it.

- A function that does something is a verb: `add`, `print_bill`. One that gives a value may be the value: `free_count`, `hours_late`.
- A function or variable of type `bool` is a claim: `is_free`, `has_hire`, `paid`.
- A number has its unit in its name when the type does not say it: `cents`, `from_hour`, `timeout_ms`.
- The further a name is from its use, the longer it is. `i` is fine in a loop of three lines, and not as a field.

### Constants

Give a bare number a name when a reader would ask "why 8?". The name answers it, and a change happens in one place. `0`, `1` and `len / 2` need no name.

### Comments

Write a doc comment, `///`, on what others use: what it gives, when it fails, who deletes the result. Inside a function, write why and not what. `// the shop closes at 18, so the last hour is not charged` helps. `// add one to count` does not. A comment that explains a confusing name is a request for a better name.

## A program improved in steps

This section takes a program that works, more or less, and improves it. Its shape is common in a program that started as ten lines. A library charges for books and films that come back late. Each line of the input holds a member, what they borrowed and the number of days it is late.

### The first shape

The input is this text. In the program it stands as one literal, with `\n` for the end of each line:

```text
ann;book;12
bob;film;3
ann;film;20
cas;film;11
dan;flim;4
eve;book;x
```

```anti
//! name: fines_first
import anti.collection.{List};
import anti.io;
import anti.text;

fn main() -> int
{
	let data = "ann;book;12\nbob;film;3\nann;film;20\ncas;film;11\ndan;flim;4\neve;book;x\n";
	let l = text.split(data, "\n");
	defer delete(l);
	let names = List<str> { };
	let sums = List<int> { };
	for s in l {
		let p = text.split(s, ";");
		defer delete(p);
		if p.len == 3 {
			let d = text.parse_int(p[2]) catch e { yield 0; };
			let x = 0;
			if p[1] == "book" {
				x = d * 20;
			} else {
				x = d * 50;
			}
			if x > 500 {
				x = 500;
			}
			let found = false;
			for i in 0..names.len() {
				if names[i] == p[0] {
					sums[i] = sums[i] + x;
					found = true;
				}
			}
			if !found {
				names.push(p[0]);
				sums.push(x);
			}
		}
	}
	for i in 0..names.len() {
		io.println(f"{names[i]} {sums[i] / 100}.{sums[i] % 100}");
	}
	return 0;
}
```

```text output
ann 7.40
bob 1.50
cas 5.0
dan 2.0
eve 0.0
```

The program ran, so what is wrong? Three things are wrong in the output, and nobody was told:

- `cas 5.0` should be `5.00`.
- `dan` borrowed a `flim`. Whatever is not a book is charged as a film.
- `eve` pays nothing, because `x` counts as 0 days.

The shape is the reason they are hard to see. One function reads, decides, collects and prints. No piece of it can be tried alone.

### Step 1: names for the things

The numbers 20, 50 and 500 and the texts `"book"` and `"film"` are knowledge of the library, hidden in the middle of a loop. Give them names, and give the decision a function.

```anti
//! name: fines_names
enum Item { Book, Film }

const MOST_CENTS: int = 500;

/// The fine for a day that `item` is late.
fn cents_per_day(item: Item) -> int
{
	switch item {
		Item.Book => return 20,
		Item.Film => return 50,
	}
}

/// The fine for `item`, which is `days` late.
fn fine(item: Item, days: int) -> int
{
	let cents = days * cents_per_day(item);
	if cents > MOST_CENTS {
		return MOST_CENTS;
	}
	return cents;
}
```

The reason for the enum is `dan`. With a text, "everything else is a film" is one `else` away. With an enum there is no `flim`, so some function has to turn the text into an `Item`, and it has to decide what a bad text means. The mistake is now a question that the code must answer.

### Step 2: a type for a line, and errors

`p[0]`, `p[1]` and `p[2]` are the fields of a thing that has no name. Call it a `Loan`. Reading one can go wrong in three ways, so the function may fail.

<!-- examples: context, docs-style:ignore
```anti
import anti.text;
enum Item { Book, Film }
```
-->

```anti
//! name: fines_parse
struct Loan
{
	member: str,
	item: Item,
	days: int,
}

fn parse_item(name: str) -> Item may fail
{
	if name == "book" {
		return Item.Book;
	}
	if name == "film" {
		return Item.Film;
	}
	fail f"`{name}` is neither a book nor a film";
}

/// The loan that `line` describes. Its member is a view of `line`.
fn parse_loan(line: str) -> Loan may fail
{
	let parts = text.split(line, ";");
	defer delete(parts);
	if parts.len != 3 {
		fail f"expected `member;item;days`, found `{line}`";
	}
	let item = try parse_item(parts[1]);
	let days = text.parse_int(parts[2]) catch e {
		fail f"`{parts[2]}` is not a number of days";
	};
	return Loan { member: parts[0], item: item, days: days };
}
```

The old program answered `x` with 0, because 0 was at hand. The new function does not know what to do about a bad line, and it says so. Its caller decides. A member should not be charged for a typing mistake of a colleague. So the program will report the line, skip it and go on.

### Step 3: the right collection, and a result to give back

Two lists that belong together, `names` and `sums`, can get out of step. Looking a name up walks over all of them. Both are the work of a `Map` from a member to a sum.

The loop then splits in two. `add_up` collects, the sums in the map and the complaints about bad lines in a text. `main` prints both. This is the whole program after the step:

```anti
//! name: fines_last
import anti.collection.{Map};
import anti.io;
import anti.text;

enum Item { Book, Film }

const MOST_CENTS: int = 500;

struct Loan
{
	member: str,
	item: Item,
	days: int,
}

/// The fine for a day that `item` is late.
fn cents_per_day(item: Item) -> int
{
	switch item {
		Item.Book => return 20,
		Item.Film => return 50,
	}
}

/// The fine for `item`, which is `days` late.
fn fine(item: Item, days: int) -> int
{
	let cents = days * cents_per_day(item);
	if cents > MOST_CENTS {
		return MOST_CENTS;
	}
	return cents;
}

fn parse_item(name: str) -> Item may fail
{
	if name == "book" {
		return Item.Book;
	}
	if name == "film" {
		return Item.Film;
	}
	fail f"`{name}` is neither a book nor a film";
}

/// The loan that `line` describes. Its member is a view of `line`.
fn parse_loan(line: str) -> Loan may fail
{
	let parts = text.split(line, ";");
	defer delete(parts);
	if parts.len != 3 {
		fail f"expected `member;item;days`, found `{line}`";
	}
	let item = try parse_item(parts[1]);
	let days = text.parse_int(parts[2]) catch e {
		fail f"`{parts[2]}` is not a number of days";
	};
	return Loan { member: parts[0], item: item, days: days };
}

/// Add the fine of each line of `data` to `sums`, and give the number of lines
/// that were skipped. Each of those gets a line in `complaints`. The keys of
/// `sums` are views of `data`.
fn add_up(keep data: str, sums: *Map<str, int>, complaints: *text.Builder) -> int
{
	let skipped = 0;
	let lines = text.split(data, "\n");
	defer delete(lines);
	for i, line in lines {
		if line.len == 0 {
			continue;
		}
		let loan = parse_loan(line) catch e {
			complaints.add(f"line {i + 1}: {e.message}\n");
			skipped += 1;
			continue;
		};
		let so_far = sums.get(loan.member) ?? 0;
		sums.set(loan.member, so_far + fine(loan.item, loan.days));
	}
	return skipped;
}

fn main() -> int
{
	let data = "ann;book;12\nbob;film;3\nann;film;20\ncas;film;11\ndan;flim;4\neve;book;x\n";
	let sums = Map<str, int> { };
	let complaints = text.Builder { };
	let skipped = add_up(data, &sums, &complaints);
	io.print(complaints.text());
	for (member, cents) in sums {
		io.println(f"{member} {cents / 100}.{cents % 100:02}");
	}
	io.println(f"{skipped} lines skipped");
	return 0;
}
```

```text output
line 5: `flim` is neither a book nor a film
line 6: `x` is not a number of days
ann 7.40
bob 1.50
cas 5.00
2 lines skipped
```

The example prints everything to the standard output, so you can see it here. A real tool sends the complaints to the standard error with `io.eprint`, and gives 1 as its status when `skipped` is not 0.

`data` is marked `keep`, because the keys of the map are pieces of it. So the caller knows that `data` must stay as long as `sums`.

The program is more than twice as long as the first one. Count something else: the longest function has gone from 39 lines to 19, and each function can be read without the others. That is what you pay for and what you get.

### Step 4: tests

The rule about 500 cents is now one call away, and so is every bad line. Nothing has to be changed for the tests to reach them, which is the sign that the split was right.

<!-- examples: context, docs-style:ignore
```anti
import anti.text;
enum Item { Book, Film }
const MOST_CENTS: int = 500;
fn cents_per_day(item: Item) -> int
{
	switch item {
		Item.Book => return 20,
		Item.Film => return 50,
	}
}
fn fine(item: Item, days: int) -> int
{
	let cents = days * cents_per_day(item);
	if cents > MOST_CENTS {
		return MOST_CENTS;
	}
	return cents;
}
struct Loan
{
	member: str,
	item: Item,
	days: int,
}
fn parse_item(name: str) -> Item may fail
{
	if name == "book" {
		return Item.Book;
	}
	if name == "film" {
		return Item.Film;
	}
	fail f"`{name}` is neither a book nor a film";
}
fn parse_loan(line: str) -> Loan may fail
{
	let parts = text.split(line, ";");
	defer delete(parts);
	if parts.len != 3 {
		fail f"expected `member;item;days`, found `{line}`";
	}
	let item = try parse_item(parts[1]);
	let days = text.parse_int(parts[2]) catch e {
		fail f"`{parts[2]}` is not a number of days";
	};
	return Loan { member: parts[0], item: item, days: days };
}
```
-->

```anti tested
//! name: fines_tested

/// Whether `parse_loan` refuses `line`.
fn refuses(line: str) -> bool
{
	parse_loan(line) catch e { return true; };
	return false;
}

tests
{
	fn a_fine_stops_at_the_most()
	{
		let film = fine(Item.Film, 11);
		assert(film == 500);
		let book = fine(Item.Book, 24);
		assert(book == 480);
	}

	fn bad_lines_are_refused()
	{
		for line in ["dan;flim;4", "eve;book;x", "eve;book"] {
			let refused = refuses(line);
			assert(refused);
		}
		let refused = refuses("eve;book;4");
		assert(!refused);
	}
}
```

```text output
ok fines_tested.a_fine_stops_at_the_most
ok fines_tested.bad_lines_are_refused
anti test: 2 tests in 1 modules, 0 modules failed
```

`refuses` stands beside the tests, since the block holds tests alone. It turns "it failed" into a `bool` that an `assert` can check. The call itself goes before the `assert`, because a release build drops an `assert` with all that stands in it. A call in a test that should not fail takes `catch fatal`: `let loan = parse_loan("ann;book;4") catch fatal;`.

Writing them raises a question that the first program never asked: what about `ann;book;-3`? `parse_loan` takes it, and the fine becomes -60 cents. A huge number of days is no better, because the product with 50 no longer fits into an `int`. One check of both ends answers the two. Decide what the library wants, write the test for it, watch it fail, and then add the check.

### Step 5: files

At this size one file is fine. Suppose the program grows a command that sends letters. Then the subjects part: `loans.anti` with `Item`, `Loan` and the parsing, `fines.anti` with the amounts, and the main module with `add_up` and the printing. `fines.anti` imports `loans.anti`, the main module imports both, and nothing points back. Because the functions already are apart, the step is a move of text and a few times `pub`.

The order of the five steps is worth keeping for programs of your own. Name the numbers. Name the things. Let the errors speak. Give the data its right home. Then test, and split.

## Questions before you write

Ten minutes with these questions save an afternoon:

1. What are the things, and who owns each one?
2. Which of them change and are pointed to? Those are classes. The rest are structs and enums.
3. Which states make no sense, and which type rules them out?
4. Which functions only decide? Can each be called with values that a test writes down?
5. What can a user get wrong, and what does the program say then?
6. Which file would another program want to use? It imports nothing from the rest.

[Chapter 28]({{% relref "28-patterns" %}}) continues with ready answers to problems that come back in many programs.
