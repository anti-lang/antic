# Own parameters and the lent result

The choices of the passes for "Ownership at a call" of
`docs/anti-language-additions.md`, and for the `lent` result of an
iterator. The entries under "Generics and collections" in
`docs/decisions.md` hold the decisions.

## Types

- `lent *T` is a `TYPE_POINTER` with `lent` set, interned beside `*T` and
  `?*T`. It is the result of `operator fn value` alone, and a part of a
  tuple of that result, `(K, lent *V)`, which marks the element in place of
  an iterator. `types_lent` and `types_unlent` give one form from the other,
  and the type printer writes `lent *T`. The mark stays until step B4 and the
  library build `iter`, `next` and `refs()`, by rows 64 and 66 of
  `docs/v2-feature-ledger.md`.
- `sema_require` takes a lent pointer and a tuple that holds one as their
  plain forms, so every place past the loop sees a plain pointer. The
  variable of `for x in &e` and the names of `for (k, v) in &m` take the
  plain form as well.

## Parser

- `lent` is a contextual word before the type of a result, `-> lent *T`,
  and before an element of a tuple type, `(K, lent *V)`. The checker refuses
  either outside the result of `operator fn value`. Followed by `,` or `)`
  in a type list it is a type name, and it is a name everywhere else.

## Checker

- `unify` takes the plain form of a lent pointer, so a type argument is never
  lent.
- `sema_note_move` of `sema_value.c` reads the `own` list of the function. The error a handler binds
  moves as before. Any other local or parameter moves through
  `sema_move_local`. It refuses the move of a local that a closure captured or
  that a `defer` names, and a move inside a closure. It marks the
  name with `moves` and the symbol with `moved`, which lowering reads. No check
  refuses a name of a moved symbol.
- `moves_own_param` makes `=` and `let` from an `own` parameter a move when
  its value owns memory or its type holds a type parameter. A copy of a
  generic reads those marks from its generic and is never checked again.
- `sema_declare` records the loops around every symbol, `sema_capture` marks
  a captured one, and a name in a `defer` marks every local, not the error of
  a handler alone.

## Lowering

- `lower_move_argument` copies a moved value that needs a teardown into an
  entry slot, clears the local's tables and passes the slot. A value without
  a teardown passes as it is.
- `lower_clear_moved` clears the tables of an `own` parameter after `=` or
  `let` copied it.
- `lower_push_own_action` registers the teardown of an `own` parameter at
  the start of its function. `destroy_local` tears a moved symbol and an
  `own` parameter down only when the table is not zero, the path an
  assignment takes over an unfilled place.

## Library file

- The byte after the element of a pointer type holds `?` in bit 0 and `lent`
  in bit 1. The tree of a generic carries `lent` on a part of a tuple type,
  and the moves, the loops, the captures and `own` of a symbol. A slice type
  holds no byte after its element. `ANTL_VERSION` of `src/antic/antl.h` gives
  the version of today.
