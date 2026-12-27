---
title: "Designing a program"
description: "How to get from a problem to types, functions and modules in Anti, with a reason for each choice."
summary: "How to turn a problem into types, functions, errors and modules, and how to improve a program that is badly divided."
date: 2026-12-26T12:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 270
tags: [compilers, programming-languages]
keywords: ["anti", "program design", "struct", "class", "enum", "interface", "modules", "tests"]
---

Chapters 3 to 19 describe the parts of the language one by one. When you write a program, you have to choose between those parts all the time. Should this be a struct or a class? Should the function fail or return `none`? Which file should it go in? This chapter answers such questions, in the order in which you meet them.

Most examples are about one small problem. A shop rents out bikes. It wants to know which bikes are free, who has the other bikes, and how much a customer has to pay.

| You want to | Section |
|---|---|
| turn a problem into types | [Start from the data](#start-from-the-data) |
| choose between a struct, a class, an enum, a tuple, an interface and a generic | [Choosing the kind of type](#choosing-the-kind-of-type) |
| get a compiler error for data that makes no sense | [Types that rule out mistakes](#types-that-rule-out-mistakes) |
| decide on the parameters and the result of a function | [Functions](#functions) |
| decide what happens when something goes wrong | [Errors as a part of the design](#errors-as-a-part-of-the-design) |
| divide a program into files | [Modules](#modules) |
| write code that you can test | [Keep calculations apart from input and output](#keep-calculations-apart-from-input-and-output) |
| know the usual names, comments and layout | [Style](#style) |
| see how a bad program becomes a better one | [A program improved in steps](#a-program-improved-in-steps) |
| check a design before you write the code | [Questions before you write](#questions-before-you-write) |

## Start from the data

Many people start with `main` and write what the program does first. It is better to start with the data. When you know what the data looks like, you also know which functions you need. Take a piece of paper and answer three questions about the problem:

1. What are the things in this problem?
2. What does the program have to know about each thing?
3. Which things belong to which other things?

### The bike shop on paper

In the bike shop, the things are the shop, a bike and a hire. A hire is the fact that a customer has rented a bike. The shop has bikes. A bike has a number, and it may be rented to somebody. A hire has a customer and the hour at which it started.

```text
Shop
 |
 +-- Bike 1
 +-- Bike 2 ---- Hire: ann, from 9
 +-- Bike 3
```

The lines in the drawing answer the third question. They show how you get from one thing to another. To answer "Which bikes are free?", you go from the shop to its bikes. To answer "Who has bike 2?", you go from a bike to its hire.

There is no line from a bike back to the shop, because no question needs it so far. Draw a line only if a question needs it. Each line becomes data in your program, and the program has to keep that data correct.

Now choose a word for each line. The word tells you the type of the field:

| Word | Meaning | Type of the field |
|---|---|---|
| owns | if the shop is destroyed, its bikes are destroyed too | `own bikes: List<*Bike>` |
| has, or has none | a bike has a hire, or it is free | `hire: ?Hire` (a struct), `own hire: ?*Hire` (a class) |
| knows | it refers to a thing that something else owns | `member: *Member`, or `member: int` for its number |

The bike shop needs the first two words. It would need the third word if customers could become members. Then each hire knows its member, and the shop owns its members in the same way as its bikes.

If a thing only knows another thing, it never deletes it. The owner of that other thing must exist longer than everything that refers to it. If you cannot be sure of that, store a number instead of a pointer. [Using a number instead of a pointer]({{% relref "28-patterns#using-a-number-instead-of-a-pointer" %}}) shows how.

### The same in types

Now you can write the types. Each thing in the drawing becomes a type, and each line becomes a field.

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

- `own bikes: List<*Bike>` means that the shop owns its bikes. At the end of `main`, the shop is destroyed and deletes each bike, so you write no `delete`. The rules of `own` are in [chapter 11]({{% relref "11-ownership#own-objects-that-belong-to-another-object" %}}).
- `hire: ?Hire` means that a bike has a hire or has none. The compiler does not let you read the customer before you have checked that there is a hire.
- `find` returns a pointer to a bike and not a copy. So `rent` changes the bike that is in the shop.
- The first call of `rent` succeeds. The second fails, because ann already has bike 2, and `main` prints the message. After that, two of the three bikes are free.

The field `customer: str` needs more explanation. A `str` contains only the address of the letters, which are stored somewhere else. The word `keep` tells the caller that the shop stores this address. In the example the text is a literal, and a literal exists for the whole run of the program. So the address stays valid.

A name that a user typed is different. Its memory is freed at some point, and then the address in the hire is wrong. So the hire needs its own copy of the name. A struct cannot own anything, so you have to change four things:

- Make `Hire` a class with a field `own customer: str`, and fill that field with `text.copy`. The member in [An index by name]({{% relref "28-patterns#an-index-by-name" %}}) does the same.
- Change the field of the bike to `own hire: ?*Hire`, because a `?T` cannot contain an object of a class.
- Make the hire in `rent` with `alloc`.
- When the bike comes back, write `delete(bike.hire); bike.hire = none;`.

In this example the functions came last, and all of them are short. This is the advantage of starting with the data. If one of your functions becomes long and difficult, look at your types first. Often a line is missing in the drawing, or there is one too many.

This chapter does not explain where these objects are stored in memory. You can read about that in [chapter 25]({{% relref "25-memory-model" %}}), and [chapter 26]({{% relref "26-choosing-memory" %}}) helps you choose.

## Choosing the kind of type

Anti has six ways to describe data, and "class" appears twice in this table. Read the table from the top and stop at the first line that describes your data.

| The thing | Use | Example |
|---|---|---|
| is one of a few names that you know now | an [`enum`]({{% relref "08-structs-enums#enums" %}}) | the size of a bike |
| is two or three values that one function passes to another | a [tuple]({{% relref "03-values#tuples" %}}) | the lowest and the highest price |
| owns something, or must be checked when it is made | a [`class`]({{% relref "09-classes" %}}) | an open file, a list |
| is a value: only its content matters, and nothing points to it | a `struct` | a date, an amount of money, the fact that ann has the bike since 9 |
| is one particular object that changes, and other objects point to it | a `class` | a bike, the shop |
| can be of any type that has certain functions | an [`interface`]({{% relref "09-classes#interfaces" %}}) | anything that has a price |
| needs the same code for every type | a [generic]({{% relref "10-generics" %}}) | a list of anything |

### Struct or class

To choose between a struct and a class, ask what a copy would mean. The assignment `let b = a;` copies a struct. If you copy a date, you have the same date twice, and that is fine.

If you could copy a bike, you would have two objects that are both bike 2. If you then changed one of them, the other would not change. That is wrong, because there is only one bike 2. So a date should be a struct, and a bike should be a class.

The compiler follows the same idea. You can always copy a struct, but it gives an error when you copy an object of a class:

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

There are three more reasons to choose a class:

- Only a class can have private fields. Every field of a struct can be read and changed by all code.
- Only a class can have `construct` and `destruct`. These are functions that run when an object is made and when it is destroyed.
- Only a class can have `own` fields. If a struct contains a pointer, nothing is deleted when the struct is gone.

If you need none of these, choose a struct. You can store structs directly in a list, compare them field by field and return them from a function. You cannot do that with an object of a class.

### Enum or interface

You can use both an enum and an interface when there are different kinds of something. The difference is how easy it is to add a new kind or a new function later.

The bike shop has three tariffs. A tariff is a rule for calculating the price. If you use an enum, all kinds are in one place. Each function that depends on the kind contains a `switch`:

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

If you use an interface, each kind is a class of its own. Each class can have its own fields:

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

The class `PriceList` has a list of tariffs, which can be of different classes. The function `lowest` calls `cents_for` on each of them and remembers the lowest price. For 2 hours the first tariff is cheaper. For 5 hours the second one is, because it never costs more than 1500.

One detail in `lowest` may look strange. `best` has the type `?int`, and yet the code contains the comparison `cents < best`. This is allowed because the right side of `||` only runs if `best` is not `none`. The compiler knows this, so there it treats `best` as a number.

This table compares the two ways:

| What you want to change or know | With the enum | With the interface |
|---|---|---|
| add a function that works on every kind | write one new function | write a new function in every class |
| add a new kind | add a case to every `switch`, and the compiler shows you where | write one new class, and change nothing else |
| give the kinds different data | difficult, see [below](#fields-that-depend-on-the-kind) | normal |
| memory | 4 bytes for the value | a block on the heap for each object, and a pointer of 16 bytes |

Start with an enum, because it is shorter and needs no heap memory. Change to an interface if the kinds have different data. Also use an interface if another module, which is not yours, adds kinds.

With an enum, the compiler helps you when you add a kind. A `switch` over an enum must handle every value or have an `else`. So leave out the `else` where you can. If you then add a kind, you get an error for each `switch` that you have to extend:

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

A tuple is like a struct whose fields have no names. You write its parts as `.0` and `.1`. A tuple is useful if a function returns two values and the caller uses them separately at once. An example is `let (low, high) = range(prices);`.

The disadvantage is that you lose the names. If you read `trip.1 - trip.0`, you cannot see what the two numbers are. So if you want to store a tuple or pass it on, write a struct instead. That takes four more lines and no extra memory.

### Generic or interface

With both a generic and an interface, one function can work on more than one type. The difference is when the type is known.

- With an interface, the type is known only while the program runs. So one list can contain objects of different types.
- With a generic, the type is known when the program is compiled. Each use of the generic has one type. No pointer is needed to reach the values.

So ask whether you need different types together in one place. A `List<*Tariff>` that contains hourly and capped tariffs needs the interface. A function that finds the largest of some values, for numbers now and for dates later, should be a generic.

Most programs use generics all the time, because `List` and `Map` are generics. But you rarely have to write one yourself. First write the function for one type. Make it generic when you need it for a second type and only the type would be different.

## Types that rule out mistakes

If you have to write the same check in ten places, you will forget it in the eleventh. It is better to choose your types so that wrong data cannot be written down at all. Then you do not need the check.

### An enum in place of a text or a number

As an example, take the size of a bike. If the size is a text, you can write `"large"`, `"Large"` or `"lrage"`. The compiler accepts all three, but a comparison with `"large"` fails for the last two. If the size is a number, nobody knows what 3 means. With `enum Size { Small, Medium, Large }`, a wrong name gives a compiler error:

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

A `bool` as an argument has the same problem as a number. If you read `open(path, true)`, you have to look up what `true` means. In `fs.open(path, fs.Mode.Write)` you see it at once. Use a `bool` if the name of the function or of the field already says what it means, such as `is_free` or `paid: bool`.

### An optional in place of a special value

Many programs use a special value when there is no result. For example, they use -1 for "not found" and an empty text for "no name". Every caller has to know this, and nothing warns you if you forget it. The program then calculates with the special value and goes wrong much later, at a place far from the mistake.

In Anti you can say in the type that a value may be missing. A `?int` is either a number or `none`. The compiler does not let you use it as a number until you have checked it:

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

You can check it with `if let`, `let ... else` or `??`. [Chapter 7]({{% relref "07-optionals" %}}) describes them all.

Do not make a field optional if its value is always there. A `Bike` has a number from the start, so write `number: int` without a default. If you then write a `Bike { }` without a number, the compiler gives an error. And nobody who reads the type has to wonder what a bike without a number is.

### Fields that depend on the kind

An enum value in Anti is only a name. It cannot contain data, as an enum in Rust or a sealed type in Java can. Suppose a customer pays in cash, by card or with a voucher. For a card you want to store the last four digits, and for a voucher you want to store a code. Where do you store them?

If there are only two or three kinds with little data, use one struct. Give it a field for the kind, and an optional field for each part that is not always there. Then write one function for each kind that makes the struct. The callers use these functions, so they do not have to fill in the fields themselves.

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

The functions `cash`, `card` and `voucher` have no parameter `self`. Such a function belongs to the type and not to one value. So you call it with the name of the type, as in `Payment.cash(500)`.

A wrong payment is now unlikely, but still possible. A struct has no private fields, so somebody can still write a cash payment with a code. If that must not happen, use an interface with one class for each kind. Do the same if the kinds have more than one or two fields of their own.

### A class that checks its own values

Some rules are about two fields together. For example, a period of hire must not end before it starts. If every function with a period as parameter has to check this, you will forget it in one of them.

So check it once, when the period is made. The function `construct` of a class runs when an object is made. `Period(9, 12)` calls it with 9 and 12. If a class has a `construct`, you can make an object only in this way. And because the fields are private, other modules cannot change them later.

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

The function `hours` needs no check, and neither does any other function that gets a `*Period`. If the period exists, `construct` has already checked it.

Another module cannot avoid this check. Here somebody tried it with a literal `Period { ... }` and with `period.end = 3`, and got these errors:

```text
./src/com/example/rental.anti:5:10: error: `Period` has a `construct`, write `Period(...)`
./src/com/example/rental.anti:6:2: error: `end` is private to `com.example.rental.period`
```

A private field is private to its module, and a module is one file. Other code in the same file can still change the field. So the check is only certain if the class is in a file of its own.

There is also a disadvantage. `Period` is now a class, so you pass it as `*Period` and cannot store it directly in a list. So do this only for a type that has such a rule. A `Hire` has no rule of this kind and stays a struct.

## Functions

### One job

A function should do one job. You can test this with its name: the name should say everything the function does. `parse_hire`, `cents_for` and `print_bill` are good examples. If you need the word "and" in the name, you have two functions. The same is true if you want to write a comment above each part of the function.

It is useful to separate functions that calculate something from functions that change something. `cents_for` calculates: it gets values, returns a value and changes nothing else. `print_bill` changes something outside the function, because it prints.

Functions that only calculate are the easiest to test. So try to put as much of your program as you can in such functions. The section [Keep calculations apart from input and output](#keep-calculations-apart-from-input-and-output) explains how.

### Choosing the parameters

Give a function only the data it needs. If it needs a price, its parameter should be an `int` and not the whole shop. Then you can call it without having a shop, and so can a test.

| The function | Type of the parameter |
|---|---|
| reads a number, a `bool`, an enum or a small struct | the value itself: `hours: int`, `hire: Hire` |
| reads a text | `str`. This is 16 bytes that refer to the letters, so no letters are copied |
| reads many elements | a slice such as `[]int`, which you can get from an array and from a `List` |
| changes a struct of the caller | a pointer: `hire: *Hire` |
| reads or changes an object of a class | a pointer: `bike: *Bike` |
| needs one function of an object, whatever the type of the object is | an interface: `tariff: *Tariff` |
| also works without the value | an optional, or a parameter with a default value |

Be careful with three or more parameters of the same type. If you swap two numbers in `move(4, 7, 2)`, neither the reader nor the compiler notices it. Anti has no named arguments. Instead, put the values in a struct. When you write the struct, you write the name of each field. [Chapter 28]({{% relref "28-patterns" %}}) shows this for functions with many options.

### When to write keep

When you pass a pointer or a text to a function, the function normally uses it only during the call. After the call it no longer has the pointer. Most parameters are like this, and you do not have to mark them.

Some functions store the pointer to use it later. `PriceList.add` in the example above does that. Then the object must continue to exist after the call, and the caller has to know this. The word `keep` in front of the parameter says it. If your function stores a parameter that is not marked, the compiler gives an error:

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

Think about your design when you get this error. Should `add` really store the object? If so, write `keep`. From then on the compiler gives an error if a caller passes the address of a local variable. If `add` should not store it, you have found a mistake in your code. The rules are in [chapter 11]({{% relref "11-ownership#passing-pointers-to-a-function" %}}).

`keep` says that the function stores the pointer. It does not say who deletes the object. `PriceList` deletes its tariffs, because its field is marked with `own`. Another class could store the pointer without ever deleting the object. The caller cannot see this difference in the declaration. So write it in the doc comment, which is the comment with `///` above the function. The example has this one: "Take over `tariff`, which must come from `alloc`."

### Choosing the result

| The result | What you return |
|---|---|
| is always there | the value: `-> int` |
| can be missing, and that is normal | an optional: `find(number) -> ?*Bike` |
| can be impossible to make, and the caller needs to know why | `-> Hire may fail` |
| is a new object of a class | `-> *Shop`, made with `alloc`. The caller deletes it |
| is a new text | `-> str`, made with `text.format`. The caller deletes it |
| is two values that are only used together right after the call | a tuple |

It can be difficult to choose between the second and the third line. Ask yourself what the caller would print. Suppose there is no bike with number 9. The caller already knows which number it asked for, so `none` tells it enough. But if the third field of line 12 is not a number, the caller needs a text that says so. Then use `may fail`.

If a function returns a pointer, the declaration does not say who has to delete the object. The bike that `find` returns still belongs to the shop. But if a function makes a new object with `alloc`, the caller must delete it. Both have the type `*Bike`.

So say in the doc comment which one it is. It also helps to start the name of a function that makes something new with `make_`, `load_` or `copy_`.

### Reading a signature

The signature of a function is the line with its name, its parameters and its result. If you follow the advice above, this line tells the caller almost everything:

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

- `parse_hire` reads a text. The parameter has no `keep`, so the function does not store the text for later. It can fail, and then it gives a reason.
- `cents_for` gets values and returns a value. It has a copy of the hire, so it cannot change the hire of the caller.
- `take_back` gets a pointer, because it changes the bike. The result `?Hire` shows that there may be no hire, and that this is normal.

The doc comments add only what the types cannot say. The first one says that the customer is a view of the line, so the line must exist as long as the hire. The last one says what `none` means.

## Errors as a part of the design

### An error or a bug

People use the word "error" for two different things. You have to handle them in opposite ways, so you need to know which of the two you have. In this chapter, an error is something that can go wrong in a correct program. A bug is a mistake in the program itself.

| | An error | A bug |
|---|---|---|
| Example | the file is missing, or the user typed `x` instead of a number | a function was called with a negative length |
| Who caused it | nobody, or the user | the programmer |
| Does it happen in a finished program | yes | it should not |
| What you write | `fail` | `assert` |
| Who handles it | the caller, while the program runs | you, by changing the source |

With `fail`, the caller can decide what to do. With `assert`, a dev build stops at once and shows the line. So you find the bug close to its cause.

A release build contains no asserts. So never use `assert` for something that a user can cause. The check would be missing in the program that you give to the user.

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

`parse_hours` checks the text of the user. This happens once, at the place where the text comes into the program. After that, a negative number can only be a bug, so `cents_for` uses an `assert` for it.

`parse_hours` also checks that the number is not too large. Without `MOST_HOURS`, the last number of the example would cause an overflow in `cents_for`, because the result of the multiplication does not fit in an `int`. A dev build would stop there, and a release build would continue with a wrong price. So check both a lowest and a highest value for every number that comes from outside.

### Where to handle and where to pass on

Handle an error in the function that can do something about it. In all other functions, pass it on. There are four things a function can do about an error:

- use another value, such as the default settings when there is no settings file
- skip this part and continue, such as one bad line in a long file
- try again, such as with a file that another program is using
- tell the user, which is the job of `main` or of the loop that reads the commands

Most functions in the middle of a program can do none of these. They pass the error on with `try`. Such a function can add information to the message. For example, the function that reads a number does not know the number of the line, but the function that called it does.

```text
parse_int      "the text is not an integer"
   |
parse_hire     "`x` is not an hour"
   |
load_hires     "hires.txt, line 3: `x` is not an hour"
   |
main           prints it and ends with the status 1
```

Each function adds one fact, and only the last one prints the message. If a function prints the error and also passes it on, the user sees it twice. It is worse if a function prints the error and then continues as if nothing happened. Then its caller does not know that something went wrong.

[Chapter 6]({{% relref "06-errors#handling-an-error-with-try-and-catch" %}}) describes all forms of `try` and `catch`.

### Helpful error messages

The person who reads an error message wants to solve the problem and continue. So a good message has up to three parts: where the problem is, what the program found there, and what would be correct.

| Instead of | Write |
|---|---|
| `invalid input` | `hires.txt, line 3: x is not an hour, write a number from 0 to 24` |
| `error 2` | `hires.txt: No such file or directory` |
| `parse_hire failed` | something the user can see, without the name of a function |

Print the message to the standard error with `io.eprintln`, and end the program with a status that is not 0. The status is the number that `main` returns to the system, and 0 means that everything went well. A script that runs your program can then see that it failed. The message also does not get mixed with the results of the program.

## Modules

### One file, one subject

A module is one file. Other modules do not need to know how the code in it works. For example, one module knows how to read a line, another how to calculate a price, and a third how to store the bikes. A program of a hundred lines can be in one file. Split it when you notice one of these signs:

- You keep scrolling between two parts that never call each other.
- A class has private fields, but other code in the same file changes them.
- You want to test one part separately, but the file has only one `tests` block.

Split a program by subject and not by the kind of code. Suppose you make the files `types.anti`, `functions.anti` and `constants.anti`. Then almost every change is a change in all three files. It is better to have a file `prices.anti` with the types, the constants and the functions for prices.

### What to make public with pub

Everything in a module is private until you write `pub` in front of it. So start without any `pub`, and add it when another module needs the name. You can change something private without looking at the rest of the program. When you change something that is `pub`, you may have to change every module that uses it.

The same is true for fields. Every module can change a `pub` field. If others only need to read a value, keep the field private and write a function that returns it.

### Which way the imports go

Two modules cannot import each other. A longer circle, such as three modules that import each other in turn, is not allowed either. The build then stops with an error that names the modules:

```text
anti: the imports form a cycle: com.example.rental.hires -> com.example.rental.shop -> com.example.rental.hires
```

This rule also helps you, because it forces you to put your modules in an order. Think of them as layers. Each module imports only modules from the layers below it:

| Layer | Module | What it contains |
|---|---|---|
| top | `rental.anti` | `main`: the arguments, the printing, the exit status |
| | `hires.anti` | the code that reads and writes the file with hires |
| | `shop.anti` | `Shop` and `Bike`: who has which bike |
| bottom | `prices.anti` | the tariffs, which are only calculations with numbers |

The module in the bottom layer does not depend on the rest of the program. It will probably change the least, and you can use it in another program too.

Sometimes two modules do seem to need each other. There are three solutions:

- Move the part that both need to a third module in a lower layer.
- If the two modules are about the same subject, put them in one file.
- If the lower module only needs to call a function of the upper one, let it declare an interface. The upper module then implements that interface. [Chapter 28]({{% relref "28-patterns" %}}) does this for listeners, which are objects that want to know when something changes.

### A layout for a project

This is how the files of a larger project can be arranged. `anti new com.example.rental` creates the first two files, and you add the others.

```text
rental/
    anti.toml
    src/com/example/rental.anti          main
    src/com/example/rental/shop.anti     import com.example.rental.shop;
    src/com/example/rental/hires.anti    import com.example.rental.hires;
    src/com/example/rental/prices.anti   import com.example.rental.prices;
```

The path of a file determines the name of its module. The tests of a module are at the end of the same file, so you do not need a separate directory for tests. [Chapter 18]({{% relref "18-the-tool" %}}) describes the project file and the commands. In [chapter 29]({{% relref "29-a-whole-program" %}}) you build a project like this one from the first line.

## Keep calculations apart from input and output

Four things make a function difficult to test: input, output, the clock and random numbers. With some of them the function gives a different result in each run. With others the result goes to a place where a test cannot read it.

### Before

The function `warn_when_late` prints a warning if a bike is out for too long. It works, but you cannot test it.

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

Suppose you want to know whether a bike is late after exactly eight hours. A test would have to wait eight hours, or change the clock of the computer. Then it would have to read what is on the screen.

### After

To solve this, remove the clock and the printing from the function. The time becomes a parameter, and the answer becomes the result. What is left is only the calculation.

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

The tests now call the function with any time they want. They show that a bike is not late after eight hours, and that it is one hour late after nine. If somebody changes this by accident, a test fails.

The caller reads the clock with `let late = hours_late(from, time.wall());` and then prints the result. That line is so short that you do not need a test for it.

### The same for the other three

You can do the same for input, output and random numbers:

- Input: give the function a parameter of type `str` or a slice, and let `main` read the file. In a test you can then write the input as a literal. Chapter 29 does this.
- Output: return a value, as in the example above. For a long text, use a parameter `*text.Builder`, which is a text that grows. The program prints the text at the end, and a test compares it. If you want to write to the screen or to a file piece by piece, use a parameter `*lang.Sink`, as in [chapter 14]({{% relref "14-files-time-system" %}}).
- Random numbers: use a parameter `*random.Random`. The caller chooses the seed, which is the number that the random numbers are calculated from. The same seed always gives the same numbers, so a test knows what to expect.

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

The function `pick` prints nothing and does not read the clock. It writes only to the text it was given, which is `first` or `second` here. The program calls `pick` twice with the same seed, 7, so both texts are equal. In the same way, a test can compare the text with the text it expects.

## Style

If all code is written in the same style, it is easier to read for other people. It is also easier for you when you read it again after a year.

### Layout

Run `anti fmt`. It puts the tabs, the braces and the line breaks in the standard form, so you do not have to think about them. `anti check` tells you whether a file has that form.

### Names

Write types `LikeThis`. Write functions, variables and fields `like_this`, and constants `LIKE_THIS`. The compiler does not check this, but the library and this manual follow it.

- For a function that does something, use a verb: `add`, `print_bill`. For a function that returns a value, you can use the name of the value: `free_count`, `hours_late`.
- For a function or variable of type `bool`, use a name that is true or false: `is_free`, `has_hire`, `paid`.
- For a number, put the unit in the name if the type does not show it: `cents`, `from_hour`, `timeout_ms`.
- Use a longer name if it is used far from the place where it is declared. `i` is fine in a loop of three lines, but not as the name of a field.

### Constants

If a reader would ask "why 8?", give the number a name. The name answers the question, and you can change the number in one place. `0`, `1` and `len / 2` need no name.

### Comments

Write a doc comment, which starts with `///`, for everything that others use. Say what it returns, when it fails, and who deletes the result.

Inside a function, explain why the code does something. The code already shows what it does. So `// the shop closes at 18, so the last hour is not charged` helps the reader, and `// add one to count` does not. If you need a comment to explain an unclear name, choose a better name instead.

## A program improved in steps

In this section you see a program that more or less works, and how to improve it in five steps. Many programs look like this one, because they started with ten lines and then grew.

A library asks for money when people bring back books and films too late. Each line of the input contains the name of the member, what they borrowed, and how many days it is late.

### The first version

This is the input. In the program it is one literal, with `\n` for the end of each line:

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

The program runs, but its output contains three mistakes, and nobody was told about them:

- `cas 5.0` should be `5.00`.
- `dan` borrowed a `flim`, which is a typing mistake. The program treats everything that is not a book as a film, so dan has to pay.
- `eve` pays nothing, because the program uses 0 days when it cannot read `x`.

These mistakes are hard to find because of the way the program is written. One function reads the lines, calculates the fines, adds them up and prints them. You cannot try any of these parts separately.

### Step 1: Give the values names

The numbers 20, 50 and 500 and the texts `"book"` and `"film"` are rules of the library. In the first program they are hidden in the middle of a loop. Give them names, and put the calculation in a function of its own.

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

The enum prevents the mistake with `dan`. With a text, one `else` was enough to treat everything else as a film. The enum has no value for `flim`. So you need a function that turns a text into an `Item`, and in that function you have to decide what happens with an unknown text.

### Step 2: Add a type for a line, and errors

In the first program, `p[0]`, `p[1]` and `p[2]` are the three parts of a line. Together they describe one thing, but that thing has no name. Call it a `Loan`. Reading a loan can go wrong in three ways, so the function is marked with `may fail`.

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

The first program turned `x` into 0 days and told nobody. The new function does not guess. If a line is wrong, it fails with a message, and its caller decides what to do.

In this program, a member should not have to pay because somebody at the library made a typing mistake. So the program will report the bad line, skip it and continue.

### Step 3: Choose the right collection and return a result

The first program has two lists, `names` and `sums`. The name at one place belongs to the sum at the same place. This goes wrong if you ever change one list and forget the other. And to find a name, the program has to search through the whole list. A `Map` from a member to a sum solves both problems.

You can now also split the loop into two parts. `add_up` calculates: it puts the sums in the map and the messages about bad lines in a text. `main` prints both. This is the whole program after this step:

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

The output is now correct. The two bad lines are reported, and `cas` has `5.00`.

The example prints everything to the standard output, so that you can see it here. A real program should print the messages about bad lines to the standard error with `io.eprint`. It should also end with status 1 if `skipped` is not 0.

The parameter `data` is marked with `keep`, because the keys of the map are views of that text. So the caller knows that `data` must exist as long as `sums`.

The program is now more than twice as long as the first one. But the longest function has 19 lines and no longer 39, and you can read each function without the others. You write more lines, and in return each part is easier to understand and to test.

### Step 4: Add tests

A test can now check the rule about 500 cents with one call. It can also check every kind of bad line. You do not have to change the program for that, which shows that it was split in the right places.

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

The function `refuses` is not a test, so it is outside the `tests` block, which can only contain tests. It returns `true` if `parse_loan` fails, and an `assert` can check that.

The call of `refuses` is on a line of its own, before the `assert`. The reason is that a release build removes every `assert`, together with any call inside it. If a test calls a function that should not fail, use `catch fatal`: `let loan = parse_loan("ann;book;4") catch fatal;`.

Writing tests also makes you think of new questions. What should happen with `ann;book;-3`? At the moment `parse_loan` accepts it, and the fine becomes -60 cents. A huge count of days is also a problem, because the result of the multiplication by 50 does not fit in an `int`.

You can solve both with one check for a lowest and a highest number. First decide what the library wants. Then write the test, run it and see it fail. After that, add the check.

### Step 5: Split it into files

A program of this size can stay in one file. But suppose it also has to send letters. Then you can split it by subject:

- `loans.anti` contains `Item`, `Loan` and the functions that read a line.
- `fines.anti` contains the amounts, and it imports `loans.anti`.
- The main module contains `add_up` and the printing, and it imports both.

No module imports a module above it, so there is no circle. The functions are already separate, so you only have to move them and write `pub` in a few places.

You can use these five steps in the same order for your own programs. First give names to the numbers. Then make types for the things. Report errors instead of guessing. Choose the right collection for the data. Finally write the tests and split the program into files.

## Questions before you write

Take ten minutes to answer these questions before you write a program. It can save you an afternoon.

1. What are the things, and who owns each of them?
2. Which things change while other things point to them? Make those classes. Make the rest structs and enums.
3. Which data would make no sense, and which type can prevent it?
4. Which functions only calculate something? Can a test call each of them with values that you write in the test?
5. What can a user do wrong, and what does the program say then?
6. Which file could another program use too? That file should not import anything from the rest of your program.

[Chapter 28]({{% relref "28-patterns" %}}) continues with solutions for problems that you will meet in many programs.
