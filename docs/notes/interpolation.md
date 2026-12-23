# Interpolation

Choices made for `f"..."` and `rf"..."` in each pass. They describe the
inside of the compiler. "Format values, Sink and Text" of `docs/v2-spec.md`
holds the rules, `W-1` to `W-8`.

- The lexer finds the quote that closes the literal first, then reads the content up to it. Each `{expr}` becomes a piece of three parts. The first is the decoded text before it, and the second the tokens of the expression up to a `TOKEN_EOF`. The third is the text after the colon as written. A second lexer over the same source, bounded by the closing quote, makes the tokens, so every token carries its position in the file. The literal is one `TOKEN_FORMAT` whose `value.format` holds the pieces.
- The parser reads the tokens of each piece with a parser of its own over them and reads the specification into `struct format_spec`. An unknown one is reported at the `{`, with the placeholder as written.
- The parser takes nothing after the literal. An argument list there is a call of the literal, which the checker refuses.
- `anti.lang.Format` is a struct of two words, a function and its context, with the layout of a closure pair. The checker turns a literal at a parameter of that type into an anonymous function that takes a sink and writes the parts. It captures the variables the parts read as every closure does, so a value is read when the literal is written.
- Inside the literal a name keeps the type that a test around the literal gave it, where a closure would take the declared type. The walk of `src/antic/sema_changes.c` reads the parts as well. A closure or an address in a part, or beside the literal, therefore keeps the name from being narrowed.
- The checker writes one call for each value: `whole`, `natural`, `real`, `truth`, `letter`, `field` or `name` of `Format`, and `text` for the bytes between. A program cannot call them, since they are private. The value is bound to `<value>` and checked once.
- A class, a struct that implements `Text` and a pointer to either become the call `<value>.to_text(<out>)`. The checker checks it as any method call, so a class goes through its table and a struct calls its function. `Text` is an ordinary interface, and the checker writes the built-in types itself.
- A value of a type parameter under `Text` gets its call in each copy, since the type argument decides which one. The tree of the generic holds the name `<out>` in its place. `sema_format_open` knows such a part, `sema_format_close` makes the call for the type of the copy, and `antl_verify.c` refuses the name anywhere else.
- `Object.to_text` takes a `*Sink`, two words. `sema_declare_root` runs after the items of the module are declared, since the interface is an item of `anti.lang`. The runtime reads the two words as `struct anti_sink` of `src/rt/object.h` and calls `write` through the table.
- A `str` at such a parameter becomes the function `Format.held` and the address of a copy of the `str` in the frame of the caller.
- The checker refuses a literal in every other place, by `W-1`. A program that keeps a text calls `text.format`, whose text it frees.
- `Format` writes an integer in Anti and a float through `anti_rt_float_text` of `src/rt/text.c`, which finds every digit of the exact value with integers and never asks the C library, so every target writes the same text. A tie rounds to the even digit. No function of `Format` allocates.
- `fail f"..."` calls the private `Error.of_format`, which writes the literal into a block that the error takes over, without a second copy.
- The test `program_format_strings` runs every form. `matrix_values_format_value` holds the uses of a parameter and that a print allocates nothing, `matrix_values_format_texts` what each type writes, and the `matrix_values_format_*_refused` tests the places a `Format` cannot stand.
