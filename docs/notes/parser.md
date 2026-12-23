# The parser and the syntax tree

Choices made in the parser. They describe the inside of the compiler.
`docs/decisions.md` holds what a reader of the language or a user of the
tools can observe.

- `parser_expect_declared` reads the name of a declaration and refuses a type name of `anti.lang` there, by `L-12`. The table `type_names` of `src/antic/types.c` holds those names and the C types of `anti.c`.
- The parser is recursive descent with precedence climbing and panic-mode recovery. Inside a block it resynchronises after a semicolon, or at a closing brace or a statement keyword. At the end of the source it stays in its error, by R012 of "Rules of 2026-10-13": every block still open would report its missing `}` at that one position, so a source that ends inside a block gives `` expected `}` `` once. At the top level it resynchronises at an item keyword outside braces. A `fn` before a `(` in a refused signature is the type of a parameter or a result, and it passes that one. After an error in an import it skips the rest of the import's line up to and with its `;`. A keyword in the path then starts no item.
- `--dump-ast` names each node after its grammar rule. The test `dump_ast_scale` pins the tree of `tests/dump/scale.anti`.
- `parser_expect_function_name` reads the name after `fn` in a struct or class body, after the `::` of a qualified `concrete fn` and after `.`. It takes an identifier or `union`. `parser_expect_name` takes an identifier alone everywhere else. The token stays `TOKEN_UNION`, and the name keeps the text of the source, so the checker sees an ordinary name.
