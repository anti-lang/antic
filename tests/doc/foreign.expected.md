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

Hold a builder, a list of generators and a failure.

- `from: ?*m.Builder`
- `generators: ?*collection.List<*random.Random>`
- `failure: ?*SystemError`

## Keeper

```anti
pub class Keeper
```

Take a generator and give back its builder.

- `n: int`

- `pub fn with(self, to: *random.Random, from: *m.Builder) -> *m.Builder`
  The builder of `to`.

## Quiet

```anti
pub class Quiet inherits random.Random
```

A generator of its own.

## Counting

```anti
pub abstract class Counting inherits m.Builder
```

A builder of its own.

- `pub abstract fn parts(self) -> int`
  The count of its parts.

## Still

```anti
pub class Still inherits SystemError
```

A failure of its own.

