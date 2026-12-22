# Iteration and the language hooks

The choices of the passes for the hooks `iter`, `next`, `index`, `set_index`
and `eq`, `lt` and `hash`. The rules are `C-20`, `S-17`, `S-19` and `S-20` of
`docs/v2-spec.md`.

## Checker

- `check_operator_item` of `sema_class.c` refuses a hook whose signature
  `sema_hook_well_formed` of `sema_operator.c` does not take, and gives the
  right one. The body of a struct and of a class is the one place of a hook. A
  hook of a struct takes `o: T` and that of a class `o: *T`.
- `sema_hook` finds a hook on a type or on the type a `*T` points to, a
  member of the type or of a base of a class.
- An iterator is a type with `operator fn next(self) -> ?T` or
  `-> ?*T`. A collection has `operator fn iter(self)`, which gives an
  iterator or a pointer to one.
- `sema_iterate` of `sema_expr.c` writes a `struct iteration` for a `for`: the
  hidden local `<iterator>`, the expression that gives the iterator, and the
  call `next()` on the local. The call goes through the method path, so an
  abstract `next` dispatches through the table.
- An iterator that stands in a place is walked there through its address, so
  the program reads it after the loop. Any other iterator is held by the
  hidden local.
- `for x in &e` walks an array or a slice alone and gives a `*T`. A
  collection has a function that gives pointers, as `refs` of a `List` does.
- `e[i]` becomes the call `e.index(i)` in place. `e[i] = v` becomes the
  statement `e.set_index(i, v);`.
- `for (k, v) in e` sets `pattern` on the loop. The checker declares the
  names from the parts of the tuple and gives the loop `element`, a symbol
  in no scope whose type is that of the whole element. In the form
  `for (k, v) in &e` that type is a pointer to the tuple, and each name is a
  pointer to its part.
- `e[x, y]` reaches the checker as an index node whose index is the tuple
  `(x, y)`, marked `several`. It becomes `e.index(x, y)`, and `e[x, y] = v`
  becomes `e.set_index(x, y, v);`.

## Lowering

- `lower_for_hooks` of `lower_stmt.c` binds the iterator once and calls `next`
  at the head of every turn. `gave_one` reads the flag of a `?T` or the word
  of a `?*T`, and the loop ends at `none`. `continue` goes to the next call.
- The value stands in one slot of the loop, and the names take it from there.
  A value owns nothing [M-1], so no exit of the loop tears anything down.

## Walking a collection

- The parser keeps the source of the walked expression in `over_text` of the
  `for`, which the refusal of a change to a copy and the trap name.
- `watch_changes` finds the first plain field of type `anti.lang.Watch` of
  the iterator. It builds four checked trees on the hidden local. One compares
  the counts, and three give the pointer, the length and the line of the last
  change. The fields are marked `promoted`, so the visibility of the
  program does not apply to them.
- `mark_walked` gives the element variable of `for x in e` `copy_of`, the
  source of the walked expression. `walked_copy` of `check_assign` follows a
  place through fields and array elements to such a variable and stops at a
  pointer or a slice.
- `walk_check` writes the comparison before `next` and a failure block of the
  kind `IR_FAIL_CHECK`, which reads the place of the change and calls
  `anti_rt_walk_changed`.
- The copies of a generic clone the step and the four trees, and the tree of a
  library file carries them.
