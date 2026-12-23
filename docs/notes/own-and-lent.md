# Fields that own, and class values

The choices of the passes for `own` and for the class value. The rules are
`M-1` to `M-9` of `docs/v2-spec.md`. The `own` parameter, the moves of a local
and the word `lent` of v1 are gone, and git history holds how they worked.

## Checker

- `own` is a contextual word before the type of a field of a class [M-8]. The
  parser takes the word before a parameter, a local and a field of a struct as
  well, and gives each the one refusal. `check_own_field` gives the same text
  for a field of any other type than a pointer, a slice, a `str` and the three
  collections, which `sema_is_collection` names.
- `sema_needs_teardown` of `sema_value.c` is true for a class value whose
  chain has a `destruct` or an `own` field. It is true for an array and an
  inline field that hold one, and for no other value.
- An `own` field takes a value as a `keep` parameter does [M-12, M-14].
  `refuse_kept` of `sema_escape.c` serves both, for `=` and for a literal. The
  collections mark what `push`, `insert`, `set` and `add` get `keep`, so an
  `own` collection takes nothing lent either.
- `sema_refuse_class_copy` refuses a class value that `=`, `let`, a literal or
  `return` would copy, and `sema_refuse_class_value` one that a parameter or a
  result would hold.
- `sema_refuse_class_part` refuses a class value as a field of a struct or a
  union, as a part of a tuple and as the T of a `?T`. A generic takes a
  class where its parameter is in place, by "Parameters in place" in
  `docs/notes/generics.md`.

## Lowering

- `=` into an `own` field stores the pointer and tears nothing down [M-9].
- `lower_class_teardown` of `lower_owning.c` writes the function that runs at
  `delete` and at the end of a block. Each class of the chain runs `destruct`,
  deletes its `own` fields and tears down its inline class fields, both last
  to first, and its base follows [M-7]. A `construct` that fails tears the
  fields of its own class down last to first, the `own` and the inline ones
  mixed [C-11].
- `level_tables` gives the object the tables of a base before the `destruct` of
  that base runs, so a call there reaches no function that reads a field that
  is gone. It writes nothing for a base without a `destruct`. An interface
  pointer made before the teardown keeps the table of the class below [C-15],
  so a call through it reads fields that are gone, T982. An
  abstract class with a `destruct` has tables for it. Their abstract entries
  hold a function that calls `anti_rt_abstract_called`, and in a dev build
  `anti_rt_abstract_check_failed`, which writes the frames.
- An `own` slice deletes each element that `delete` takes, last to first, and
  then its memory. The delete of an element is a plain one, so a slice of
  slices of pointers leaves the innermost objects.
- An `own` collection has the private function `delete_elements`, which the
  teardown calls before the teardown of the collection itself. It drains the
  collection as `delete_all` does, by `docs/notes/collections.md`. The drain calls
  `delete` on a value of a type parameter. The checker takes that in
  `anti.collection` alone, and lowering writes nothing for a type that `delete`
  does not take.
- `""` is the byte `anti_rt_empty` of the runtime in every module. `delete` of a
  `str` goes through `anti_rt_delete_text`, which passes over that address, so
  a field and an element of `alloc [n]str` may keep their default. `b""` and the
  bytes of `""` have that address too, so `delete` of a `[]byte` or a `*byte`
  takes the same call.
- `json.read` gives an `own` `str` field its text and an `own` slice each text
  in it. Every other text of a read stands in its `mem.Arena`, by
  `docs/notes/json.md`.
- A teardown of an `own` field passes over `none`. A program takes an object
  out of a field this way: it reads the field into a local and stores
  `none`.
