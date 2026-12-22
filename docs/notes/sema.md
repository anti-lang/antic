# Semantic analysis

Choices made in semantic analysis. They describe the inside of the compiler.
`docs/decisions.md` holds what a reader of the language or a user of the
tools can observe.

- The checker reports every error it finds. An expression that already failed gets `TYPE_ERROR`, which silences the checks above it.
- `anti.lang` is visible without an import, by `L-12`. `sema_module_find` looks a name up in the module first, then among the public names of `anti.lang`, so a declaration hides the name. The driver loads `anti.lang` last when no import reaches it. It cuts it out of the module again when the checker used no name of it, by `uses_lang` of the tree, so a program without such a name links as before.
- `anti.c` has no library file. An import of it declares the module symbol, and `types_find_c_name` gives the type of a name after it.
- Messages and typed dumps name the aliased types `int` and `byte`, so `u8` appears as `byte`.
- An operand type error points at the start of the binary expression. A constant cycle is reported at the reference that closes it.
- `cannot find module` names an import of a module that no library file of the build holds, and a qualified name whose first part is no imported module.
- `--dump-types` prints the tree with types at column 28. The test `dump_types_scale` pins the listing of `tests/dump/scale.anti`.
- A `concrete fn` is compared with an entry through the two function types the checker built, `self` left out, and through the `own` lists of the two symbols, which the library file carries for an imported class. The root's `serialize` gives its parameter the type `*Object`, because the root is built before any module and cannot name `anti.text`. A replacement of it must take a `*anti.text.Builder`, which the comparison recognises by the module and the name of the class.
- `types_body_table` in `src/antic/types.c` says which tables a `concrete fn` fills. The checker, lowering and the header read the tables through `types_primary_member`, `types_interface_member` and `types_holds_entry`, so the three agree. A use of a name on a value or a type goes through `reached_member`, which passes over the bodies qualified by an interface. The check that every abstract function is filled asks the same functions, so a body qualified by an interface no longer counts for the primary table or for another interface.
