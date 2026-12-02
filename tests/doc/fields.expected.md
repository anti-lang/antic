# com.example.fields

The marks of the fields of a class.

## Counted

```anti
pub concurrent class Counted
```

Hold a count.

- `atomic count: int`
  A count that more than one thread adds to.

## Settings

```anti
pub singleton class Settings
```

The one instance of the settings.

- `mutable level: int`
  A field that a function of the module may write.

- `pub fn get() -> *Settings`

