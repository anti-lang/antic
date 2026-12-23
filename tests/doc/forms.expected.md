# com.example.forms

The forms of an item that the page of `shapes` does not hold, one item each.

A paragraph with an & and a "quote" in it, and with an ` alone.
```anti
let x = 1;
```

- an item of a list
```anti
let y = 2;
```
- an item that goes on over a second line

Names: `com.example.forms`, `forms.Level`, `limits.Sized`, `stop()`,
`com.example.forms.Level`, `forms.none_such`, `other.Thing`, `.dot`, `9nine`
and `a-b`. A bracket [alone and a [bracket](without an end.
- a list that ends the text

## TOP

```anti
pub const TOP: u8 = 255
```

The largest byte.

## ON

```anti
pub const ON: bool = true
```

A flag.

## OFF

```anti
pub const OFF: bool = false
```

A flag that is down.

## HALF

```anti
pub const HALF: f64 = 0.5
```

A half.

## NOTHING

```anti
pub const NOTHING: ?*int = none
```

No pointer.

## NAME

```anti
pub const NAME: str
```

A text.

## Level

```anti
pub enum Level: c.int
```

A level.

- `Low = 0`
- `High = 1`

## Tight

```anti
pub packed struct Tight
```

A struct without padding.

- `a: u8`
- `b: u32`
- `low: u8 : 3`
  Three bits.

- `pub operator fn eq(self, b: Tight) -> bool`

## Wide

```anti
pub align(16) struct Wide
```

A struct on a boundary of sixteen bytes.

- `a: u8`

## Word

```anti
pub union Word
```

A word read two ways.

- `whole: u32`
- `real: f32`

## Named

```anti
pub interface Named
```

What a named thing gives.

- `fn name(self) -> str`
  The name.

## Part

```anti
pub class Part
```

A part another class holds.

- `n: int`
  A count.

## Base

```anti
pub class Base
```

A base.

- `n: int`
  A number.

- `pub fn get(self) -> int`
  The number.

## Leaf

```anti
pub class Leaf inherits Base implements Named
```

A class with every kind of field.

- `part: Part`
  A part the class holds inline.
- `own next: ?*Part`
  An owned pointer.

- `pub fn name(self) -> str`

## Locked

```anti
pub class Locked
```

Holds a number.

- `pub fn get(self) -> int`
  The number.

## printf

```anti
pub extern fn printf(format: ?*byte, ...) -> c.int
```

A function of C with any number of arguments.

## stop

```anti
pub fn stop() -> never
```

Ends the program.

## same

```anti
pub fn same<A: eq + limits.Sized, B>(a: A, b: B) -> bool
```

Whether a value of one type equals itself, beside one of another.

## hold

```anti
pub fn hold(f: fn(int) -> int, g: *fn(int) -> int)
```

Keeps the function that the second points at for a later call.

## remember

```anti
pub fn remember(keep p: *int, q: *int)
```

Stores the first pointer and reads the second.

## Link

```anti
pub class Link
```

Stores the object of a call.

- `up: ?*Link`

- `pub fn join(keep self, below: *Link)`
  Makes this link the one above `below`.

