# com.example.interfaces

Interfaces and the types that implement them.

## Drawable

```anti
pub interface Drawable
```

What draws itself.

- `fn draw(self, x: int) -> int`
  Draw at `x`.
- `fn close(self) may fail`

## Mapper

```anti
pub interface Mapper<A, B>
```

What maps one value to another.

- `fn map(self, x: A) -> B`

## Label

```anti
pub struct Label implements Drawable
```

A label.

- `width: int`

- `pub fn draw(self, x: int) -> int`
- `pub fn close(self) may fail`

## Counter

```anti
pub class Counter implements Drawable, Mapper<int, str>
```

A counter.

- `pub fn draw(self, x: int) -> int`
- `pub fn close(self) may fail`
- `pub fn map(self, x: int) -> str`

