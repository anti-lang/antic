# The formatter

The choices inside `anti fmt`. The rules it applies are "Formatter rules" in
`docs/tooling-addendum.md`, and the decisions behind the ones a token stream
does not settle are under "The formatter" in `docs/decisions.md`.
`src/anti/fmt.c` holds the pass.

## The stream

The formatter lexes with the compiler's own lexer, so the canonical form cannot
disagree with the language. The lexer drops an ordinary comment and keeps a doc
comment as a token. The bytes between two tokens therefore hold whitespace and
ordinary comments and nothing else. A pass over those gaps makes one piece per
comment. The pieces and the tokens are then merged into one stream, in the order
of the bytes.

Every piece carries the line it starts on and the line it ends on. It carries as
well whether nothing but whitespace stands before it, and whether an empty line
does. A second pass pairs each `{` with its `}`. It marks the parentheses around
a whole condition, which the canonical form drops unless a struct literal stands
inside them.

## The line breaks

The breaks of the author stand. The emitter writes a break where the source has
one, and the rules move the breaks they name:

- The brace of an item body opens a line of its own, and so does a block with no
  statement before it.
- The brace of a statement block joins the line of its statement, so a break
  before it goes.
- `else` after `}` joins that line.
- A `;` outside brackets ends the line, unless an ordinary comment stands
  behind it. A comment keeps its position, so the line ends after it.
- A line comment ends its line, so the brace of a statement block after it
  opens the next line, at the indent of the statement.
- An ordinary comment behind the `{` of a body that spans lines stays on the
  line of the brace, which ends after it.
- A rule that reads the token before a piece reads it past an ordinary
  comment. One reads the `=` before the `fn` of an anonymous function, and
  one the `catch` before the brace of a handler.
- Every line ends with LF. The CR of a CRLF stays out of a comment and of a
  string literal, whose value the lexer reads with LF alone.

A line that carries an open statement takes one extra tab, which is the wrapped
continuation line of the rules. A line whose first `)` and `]` together close
the last open bracket stands at the level of its statement, as `]);` does under
a list. The level of a line is the number of open braces, counted at the piece
that opens it. A line that starts with `}` stands one level out.

## The braces

A brace is an item body, a statement block or a value. The statement it stands
in says which. A word that declares an item with a body makes it an item body,
and a word that governs a block makes it a block. A statement with no token at
all makes it a block of its own, and anything else builds a value. The words are
in the decisions. A statement ends at a `;` outside brackets and at a brace that
opens or closes. It ends as well at a `,` outside brackets, which closes a
field, an arm or a case. The word that governs stands over that comma, so the
second name of `for i, x in items` opens no statement of its own. A field of a
class body or a value of an enum without its `,` ends at a line that opens a
member, as antic reads it. A line that ends before a value, after the `:` or the
`=` of the field, goes on with it.

A brace whose `}` stands on the line of its `{` keeps to that line, with no
break inside it and no level of its own. That is the form
`concrete fn joined(self, o: *Object) { }` and `pub enum Mode: u8 { Read, Write }`
are written in, which the canonical form keeps.

## The spaces

A space stands between two tokens of a line unless a rule says otherwise. The
rules read the kinds of the two tokens: nothing follows `(`, `[`, `.`, `..`
and `::`, nothing stands before `,`, `;`, `)`, `]`, `:` and the same
joining operators, and nothing follows a prefix operator. A `(` or a `[` closes
up against the value before it, so `f(x)` and `a[i]` are calls and indexes while
`return (a + b)` and `: [8]int` keep their space.

Whether `+ - * &` is a prefix is read from the token before it. A value ends
with a name, a literal, a closing bracket or a type word, and a prefix follows
anything else. The token before it may end the line above, where the statement
goes on, so `+ b` under `let e = a` keeps its space. Three cases are read apart:

- A name behind a dot ends a value whatever the lexer calls the word, so
  `m.delete()` is a call and not the built-in `delete`.
- `in` and `by` read as keywords where they stand alone, so the step of
  `for i in 0..10 by -3` is minus three. Behind a dot or before a bracket they
  are names again, so `by[0..1]` indexes a slice.
- The `]` of a type closes up against what follows, so `[]*Object`, `[]?int` and `[][]i32`
  hold no space while `a[i] * 2` does.

The colon of a bitfield width keeps its space. It is the second colon of the
field outside brackets, which `layer: u32 : 4` shows.

## The doc comments

A doc token carries the text the lexer read, with the whitespace every line
shares removed. The formatter removes a ` * ` gutter from it when every line of
a block carries one. It then fills the text to 80 columns and writes it back at
the indent of the item. A tab counts four columns, which is what `anti html` and
`anti tex` of `docs/tooling-addendum.md` render it as. Neither command is
built.

The fill walks the lines of the text. A line whose text opens with three
backticks toggles a fence, and a line inside one is written as it stands. An
empty line is written as it stands and separates two paragraphs. Every other
line opens a unit. The unit runs on while the lines below it stand at the same
indent and open no item of their own. A `- ` item carries its continuation two
columns in, and a line of a deeper indent opens a unit of its own. A `-`, three
backticks, a word of `#` alone and a word of digits and `.` or `)` would open
markup at the start of a line. Such a word stays at the end of the line before
it, past the width. Inside a code span the spaces between two words stand as
written, and a run of more than one never breaks the line.

A comment inside a line stands after one space, but after `(`, which nothing
follows, as in `twice(/* the value */ 0)`.

Writing the text back at the indent of the item is what makes the pass stable. A
line form writes one space after the marker, so the lexer reads one common
column and removes it. A block form writes the tabs of the indent, which the
lexer removes the same way. The text a second run reads is therefore the text
the first one wrote.

## What is not read

A source the lexer refuses stays as it is. `anti fmt` names it and ends with a
non-zero status. The canonical form of such a source is unknown, and the
front-end class of `anti check` is what reports the error. Three fixtures of
`tests/errors/` hold a lexical error on purpose. The test `fmt_canonical` leaves
them out, with the fixtures whose layout is the point of the test.
