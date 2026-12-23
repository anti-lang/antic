# JSON

Choices made inside `anti.json`, by the rules `J-1` to `J-7` of
`docs/v2-spec.md`. `docs/v2-decisions.md` holds the provisional ones.

## The parts

- `src/antic/lower_shape.c` writes the shape of a type, one record of
  `struct anti_shape` in `src/rt/shape.h` for each kind of value it is built of.
- `src/antic/sema_json.c` refuses a type that `J-4` names, with the way to the field.
- `src/antic/whole_shapes.c` finds the types that the program reaches and writes
  `anti_rt_shapes`. It walks again with the shapes written, since a `construct` they
  name may read a further type, T1069 of `docs/audit/tests-findings.md`. It holds
  `J-4` for the classes below the type of a field.
- `src/rt/json_write.c` is the writer and `src/rt/json_read.c` the reader. Both work
  on `src/rt/json.c`, the scanner.
- `src/std/anti/json.anti` holds `write` and `read`, `Custom`, `Writer` and `Reader`.

## How a type reaches the runtime

A copy of the private class `Place<T>` stands behind each call. The record of its type
argument names the shape of `T`, so the two functions take no hidden parameter. Nothing
else refers to a shape. A program that never calls them drops every shape, the reader and
the writer, and the tests `json_unused_*` hold that.

`List`, `Map`, `Set`, `Atomic` and `Locked` implement `json.Custom` without `pub`. The two
functions then stand in no table that a program without JSON keeps. With `pub` a small
program with a `List` grew by 56 KB at `--lto none`.

## Where the texts of a read stand

- The bytes of an `own` `str` and of an `own` slice are memory of the object, one block
  each, and `delete` frees them.
- The bytes of any other `str` or slice stand in the `mem.Arena` of the read. So do the
  names and the texts that a `read_json` gets.
- `own` deletes the elements of a slice or a collection, by `M-8`, and nothing below
  them. An inner slice of an `own [][]str` is memory of its own, and its texts stand in
  the `mem.Arena`. `enum anti_own` of `src/rt/shape.h` holds the three cases for antic, the
  writer and the reader.
- A `read_json` that keeps a text in an `own` field copies it.

## What a text cannot do

- The depth is `ANTI_JSON_DEPTH`, 200 levels, and one more fails with a text of its own.
  The limit does not depend on the stack of the caller. The writer has none, since
  `json.write` has no way to fail, so a deeper value is written and not read.
- A `read_json` that leaves an object or an array open fails the read.
- A byte that is no text becomes U+FFFD. Two keys of a map that differ in such bytes
  alone become one, and the read fails for a key that stands twice.
- The reader takes memory for the elements of a slice as it counts them in the text. No
  number in a text names a size.
- An object is made with zero bytes, then its defaults, then its `construct`. A value is
  read into memory of its own and handed over when it is whole.
- An object that lacks a field without a default ran no `construct`, and it is dropped
  field by field, without its `destruct`.
- Every field of a type with `json.Custom` needs a default, since the reader cannot know
  which fields a `read_json` set. A `read_json` that leaves a field alone leaves its
  default there.
- A union holds integers and floats alone. Any other member could take bytes that no
  program gives it.
- A type of the library that keeps a count beside a bare pointer is refused, since a text
  could name any count.

## The tests under a sanitizer

An Anti program links the runtime of the archive, which carries no sanitizer. The program
`unit_json_read` compiles the reader into itself, so the presets `asan` and `ubsan` check
it. It reads every cut of its texts and every text with one byte changed.
