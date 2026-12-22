# Interpolation

Choices made for `f"..."` and `rf"..."` in each pass. They describe the
inside of the compiler. "Format values, Sink and Text" of `docs/v2-spec.md`
holds the rules, `W-1` to `W-8`.

- The lexer finds the quote that closes the literal first, then reads the content up to it. Each `{expr}` becomes a piece of three parts. The first is the decoded text before it, and the second the tokens of the expression up to a `TOKEN_EOF`. The third is the text after the colon as written. A second lexer over the same source, bounded by the closing quote, makes the tokens, so every token carries its position in the file. The literal is one `TOKEN_FORMAT` whose `value.format` holds the pieces.
- The parser reads the tokens of each piece with a parser of its own over them and reads the specification into `struct format_spec`. An unknown one is reported at the `{`, with the placeholder as written.
- The parser takes nothing after the literal. An argument list there is a call of the literal, which the checker refuses.
- `anti.lang.Format` is a struct of two words, a function and its context, with the layout of a closure pair. The checker turns a literal at a parameter of that type into an anonymous function that takes a sink and writes the parts. It captures the variables the parts read as every closure does, so a value is read when the literal is written.
- Inside the literal a name keeps the type that a test around the literal gave it, where a closure would take the declared type. The function that takes the value may call a closure that assigns the name before it writes, as `show(f"{*p}", fn() { p = none; })` allows. That read crashes until the step FIX1, which narrows no name that a closure assigns.
- The checker writes one call for each value: `whole`, `natural`, `real`, `truth`, `letter`, `field` or `name` of `Format`, and `text` for the bytes between. A program cannot call them, since they are private. The value is bound to `<value>` and checked once.
- A `str` at such a parameter becomes the function `Format.held` and the address of a copy of the `str` in the frame of the caller.
- The checker refuses a literal in every other place, by `W-1`. A program that keeps a text calls `text.format`, whose text it frees.
- `Format` writes an integer in Anti and a float through `anti_rt_float_text` of `src/rt/text.c`, which finds every digit of the exact value with integers and never asks the C library, so every target writes the same text. A tie rounds to the even digit. No function of `Format` allocates.
- `fail f"..."` calls the private `Error.of_format`, which writes the literal into a block that the error owns.
- The test `program_format_strings` runs every form. `matrix_values_format_value` holds the uses of a parameter and that a print allocates nothing, `matrix_values_format_texts` what each type writes, and the `matrix_values_format_*_refused` tests the places a `Format` cannot stand.
