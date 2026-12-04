# com.example.foreign

A function whose parameter has a type of another module.

## note

```anti
pub fn note(to: *random.Random)
```

Write nothing to `to`.

## Held

```anti
pub struct Held
```

Hold an allocator, a list of generators and a failure.

- `from: ?*m.Allocator`
- `generators: ?*collection.List<*random.Random>`
- `failure: ?*SystemError`

## Keeper

```anti
pub class Keeper
```

Take a generator and give back its allocator.

- `n: int`

- `pub fn with(self, to: *random.Random, from: *m.Allocator) -> *m.Allocator`
  The allocator of `to`.

## Quiet

```anti
pub abstract class Quiet inherits random.Random
```

A generator of its own.

## Counting

```anti
pub abstract class Counting inherits m.Allocator
```

An allocator of its own.

## Still

```anti
pub abstract class Still inherits SystemError
```

A failure of its own.

