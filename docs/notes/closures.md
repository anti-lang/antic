# Anonymous functions and closures

The choices of the passes for "Anonymous functions and closures" of
`docs/anti-language-additions.md`. The decisions stand under "Anonymous
functions and closures" in `docs/decisions.md`.

## Types

- A function type carries one more flag. `context` marks the form of two
  words, the code and a context, which a parameter takes. `types_fn_form`
  gives the same signature in another form.
- `types_name` writes `extern ` before a plain function type inside the
  parameters of another, which is the C function pointer of an `extern fn`.
  The top level writes no mark.

## Parser

- `keep` is a contextual word before a parameter, in a parameter list and in
  the list of a function type. `parser_is_fn_mark` reads it before a name and
  a colon, before `fn` or `?fn`, and before `self`. It is a mark of the symbol
  and not of its type, and `sema_escape.c` checks it. In the list of a
  function type it is refused, by `M-15`, and on a parameter without a
  pointer by `M-13`.
- `fn` in the place of an expression is `EXPR_FN`, which holds an `ITEM_FN`
  of its own. A parameter may leave out its type.

## Checker

- `sema_param_form` gives a parameter its form: two words, or one C function
  pointer in the signature of an `extern fn` and an `export fn`. `plain_fns`
  of the checker is above zero while such a signature resolves.
- `sema_refuse_fn_param` holds `F-7`. A name of such a parameter is refused
  unless its parent marked the place with `sema_check_fn_place`, or it is
  called. `fn_place` of the checker names the one expression that stands there.
- `sema_check_anonymous` takes a literal in that place alone, by `F-6`, and with
  no expected type or a function type. No local, field or element ever holds a
  closure, so no check follows how long one lives.
- `check_side` of `sema_operator.c` hands the place on to both sides of a `??`.
  Where the right side has a context and the left has none, the left takes the
  form of two words, `to_context` of its expression.
- `refuse_fn_arg` of `sema_generic.c` holds `F-10` for a written type argument
  and for an inferred one.
- `sema_refuse_c_function` refuses an anonymous function and a function
  parameter at a C function pointer, by `F-11`. A named function passes, and
  so does the function value of a field, a local or a pointer.
- `sema_check_anonymous` builds the type from the written types and the
  target. It then checks the body as a function whose scope sits inside the
  scope where the expression stands. The checker's state of the body around
  it waits in a `struct body_state`.
- `sema_declare` records the frame, the function whose body declares a
  local, and the depth of its block. Naming a local of another frame calls
  `sema_capture`. It adds the variable to every anonymous function between
  the one that names it and its frame, and marks it address-taken.
- `require_fn_form` in `sema_require` marks a plain function `to_context` where
  the two words are expected. Nothing converts the other way.

## Lowering

- `lower_add_param` writes a parameter of two words as two IR parameters.
  `lower_function` joins them in a slot, so the body reads the pair as any
  aggregate. `lower_push_argument` splits a pair into two arguments at a call,
  and the thunks pass every IR parameter on as it came.
- `lower_closure` writes the record of the context into a slot of the entry
  block and the pair into another. `lower_anonymous_function` declares the IR
  function the first time and queues it. `lower_module` lowers the queue after
  each item, and a closure met in the body of another joins the queue.
- The entry of a closure loads the address of each captured variable from its
  context into the `ir` of the variable's symbol. Every read and write of the
  body then goes through that address as it does in the frame of the
  variable.
- A call through a pair loads the code as the target and passes the context
  last. `lower_context_signature` names the signature with the extra pointer.
- A variable of a `for` that a closure captures has a slot, and each pass
  stores its value there.

## Header and tools

- The header writes a parameter of function type as the C function pointer it
  is, by `F-11`. State goes through a parameter of its own.
- The call of a callback of C is an ordinary call through an address, which
  takes the canonical NaN of each float. It takes the result as the callback
  gave it, by Q2 of "Answers of 2026-11-07, fourth set".
- `anti fmt` keeps the brace of an anonymous function on the line of its
  signature. The frame of its body keeps the indent, the continuation and the
  open brackets of the line it interrupts.
- `anti doc` writes the `keep` of a parameter from the signature.
