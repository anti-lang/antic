# Optional values

The choices of the passes for `?T` of any type but a class. "Optional values" in
`docs/anti-language-additions.md` holds the rules, and the entries under
"Generics and collections" in `docs/decisions.md` hold the decisions.

## Types

- `TYPE_OPTIONAL` is the kind of a `?T` of a value. Its `element` is the T,
  and its two fields `value` and `has` are the struct C lays out, so the
  passes after the checker see a struct. `types_has_fields` holds for it.
- `types_with_none` gives the `?*T` of a `*T`, the `?fn(...)` of a function
  type and the `?T` of anything else, a type that may be `none` among them.
  `types_without_none` gives the T back.
- The parser reads `?` before any type as `TYPEX_OPTIONAL`, apart from `?*`,
  which is one token, and `?fn`. `??T` is two of them.

## Checker

- `sema_require` records `to_optional` on an expression of type T that
  stands where a `?T` is expected. The type of the expression stays T. A
  `?T` where a T is expected is the error of a value that may be `none`.
- A literal where a `?T` is expected is checked against T, which
  `value_expected` of `sema_expr.c` decides.
- Narrowing needs nothing new, since `types_is_nullable` holds for a `?T`. A
  narrowed name has type T. A comparison with `none` and a test read the whole
  variable, which `sema_whole_optional` puts back.
- `whole_operands` of `sema_operator.c` gives the `T` beside a `?T` in a `==`
  or `!=` the same `to_optional`, so lowering compares two values of the
  `?T`. The type of the operand stays T, and `lower_equals` and the reader of
  a library file take `to_optional` where it is there.
- The reader of a library file refuses an expression with a `to_optional` of
  a `?T`, but for the places that walk it with the role `AS_GIVEN` of
  `src/antic/antl_verify.c`. These are an argument for a parameter, a
  `return`, a `yield`, the value of a `let` without `else`, of a `const` and
  of a plain `=`, the field of a struct literal, an element of an array or a
  tuple, the default `==` and the right side of a `??`.
- The constant of a `?T` is the constant of its T or `CONST_NULL`. `holders` of
  a `CONST_NULL` counts the optionals around the `none` that hold a value, from
  outside. `sema_eval_const` adds to it where an expression carries
  `to_optional`, the library file holds it, and `const_tree` of
  `lower_place.c` sets one flag for each.
- `if let` on any type that may be `none` is the rewrite that `if let` on a
  match had, now `sema_if_let_none`.
- A copy of a generic transforms `to_optional` with the other types. Where a
  pointer takes the place of T, it is a `?*U`, and lowering writes nothing.

## Lowering

- The value of a `?T` lies at offset 0, so the address of a `?T` is the
  address of its value. A narrowed name reads its value there, and
  `lower_place` keys the storage of a name on its declared type.
- `lower_expr` and `lower_build_into` write the value and set the flag of an
  expression with `to_optional`. `lower_address` never does, since it gives
  the address of the value of the expression's own type.
- `lower_optional_flag` reads the flag and `lower_set_optional` writes it,
  into each `?T` nested at offset 0 when the value is written there.
- A failing call writes its result straight into the place of a `let` or an
  `=`, and so does an `alloc T(args)` in a `let`. `flag_in_place` of
  `lower_stmt.c` then sets the flag where the place is a `?T` of the result.
- `let v = o else { }` builds `o` in a slot of its own, tests the flag and
  copies the value into `v` on the path where it is there.
- A local, a field or an assigned place of a `?T` of a class value that needs
  the teardown tests the flag before the teardown. `lower_clear_tables`
  clears the flag of an out place of that type.
