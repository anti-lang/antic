# The parts every collection shares

Choices made for the parts every collection shares, from "Collections" of
round five, in each pass. They describe the inside of the compiler, the
runtime and `anti.collection`. `docs/decisions.md` holds what a reader of
the language or a user of the library can observe, under "Generics and
collections".

- `struct constraint_ref` of `ast.h` carries the type arguments of a generic
  interface. `constraint_list` of `parser_decl.c` reads them with
  `parser_type_args`, and `parser_type_params` counts its list among the open
  ones, so `>>` closes both. `add_constraint` of `sema_generic.c` makes the
  copy with `sema_copy_of`. `resolve_params` sets `signature` and `within` for
  it, so the arguments may name the parameters of the generic or of its class.
- `sema_iterate` of `sema_expr.c` takes a `*C` of a type parameter as it takes
  a `C`, and `walked_param` of `sema_copies.c` reads such a walk again in each
  copy.
- `direct_callee` of `sema_copies.c` redirects a callee `T.f` as it redirects
  a name. A static call on a copy of a generic class then calls the function
  of that copy.
- `lower_class_descriptor` of `lower_desc.c` writes the two items after
  `versions`, `RT_DESCRIPTOR_ITEM_COUNT` of `src/antic/rt_abi.h` in all.
  `class_type_args` writes one field record per parameter of a copy. The
  offset of a record is `size_of` the argument. The type id and the descriptor
  follow the rules of a field, and an array reaches the descriptor of its
  element. A constant argument has type id none.
- `src/rt/object.c` finds the record with `anti_rt_type_arg`. `show_value`
  collects the text of one element for `to_text`, which `anti_rt_element_text`
  hands to the sink. A class goes through the `to_text` entry of its own table.
- An enum has a descriptor of its own, which `enum_descriptor` of `lower_desc.c`
  writes in each module that needs it. It holds one record per name, whose offset
  is the value. An integer with a descriptor is an enum, and `show_value` then
  writes the name, or the number of a value without one.

## The module `anti.collection`

- `List<T>`, `Map<K, V>` and `Set<T>` inherit the private class `Collection`,
  which has no field and one abstract function, `drain`. `delete_all` takes a
  `*Collection`, so one function serves the three. The base `Collection<T>` of v1, `Indexed<T>`, `EntryTable<E>` and
  the interfaces of walking are gone, by `LIB-14` of `docs/v2-spec.md`.
- A collection copies a value in and out as bytes [M-1] and tears nothing
  down but its own room. A `List<*Node>` holds pointers, and the program
  deletes the objects before the list goes, by `delete_all` or by hand.
- `drain` serves `delete_all` and, through `delete_elements`, the teardown of
  an `own` field. It takes an element out before it deletes it. A `destruct`
  that reads, grows, shrinks or empties the collection therefore meets no
  element that is gone. The drain of a table keeps its position between two
  entries, and starts at the end again after a teardown that changed the table.
- `drain` ends when the collection is empty. A `destruct` that adds an element
  each time it runs never lets it end.
- `name_pointer_form` of `sema_generic.c` ends the refusal of `List<Enemy>`
  with `List<*Enemy>`. It does so for a generic type alone, and only where a
  pointer meets the constraints of the parameter.
- A sort whose `less` is no order ends, stays inside the slice and keeps every
  element. Its order then says nothing.
- `room_for` gives the memory of `n` elements and ends the program when there
  is none. `List.grow` doubles the room and carries the elements as bytes.
- `Table<E>` is the struct behind `Map` and `Set`, and the `DESIGN` comment
  above it holds its shape. `position` takes the test of a key as a closure,
  so one function serves the entry of a map and the element of a set.
- An iterator is a struct: `ListWalk<T>`, `ListRefs<T>`, `MapWalk<K, V>`,
  `MapKeys<K, V>`, `MapValues<K, V>` and `SetWalk<T>`. Its `next` gives a
  `?T`, and that of `refs` a `?*T`. Each holds a `lang.Watch` of the changes
  of its collection, as `docs/notes/iteration.md` describes.
- The functions that store into a collection mark the parameter `keep`, and
  `sema_escape.c` refuses a reference to a local there.
- `rebuild` takes the iterator of the old table before it changes a field. The
  iterator holds the old rows, and the check follows the fields of `self` no
  further than that.
- The tests: `std_collection_list`, `std_map` and `std_set` with their siblings
  of `tests/std/`, and `check_list_changed` with its siblings for the watch.
  `matrix_ownership_delete_all_*`, `matrix_ownership_teardown_that_changes_*`,
  `matrix_generics_sort_at_its_limits` and `memory_checks_shared_element` hold
  `delete_all` and the limits.
