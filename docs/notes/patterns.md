# Patterns

Choices made for the pattern literal, `Regex` and `anti.regex` in each pass, for `R-1` to
`R-7` of `docs/v2-spec.md`.

- The lexer reads `re` from the table of string prefixes as `FORM_PATTERN` and writes
  `TOKEN_PATTERN` with the bytes between the quotes. The parser writes `EXPR_PATTERN`,
  whose `spelling` keeps the source text for the positions of the checker.
- `Regex` is a class and `Match` a struct of `anti.regex`, since a module that declares
  them links PCRE2 and `anti.lang` stands in every program. `R-3` makes both names of
  `anti.lang`. `imply_regex` of `src/antic/parser.c` therefore adds an import of
  `anti.regex` to a module that holds a pattern literal or writes one of the names without
  a declaration of its own. `needs_regex` looks in the holes of each format literal as well,
  whose tokens the lexer keeps in the token of the literal. The import has the alias
  `<regex>`, which no source can write, and `implied` of `struct import` marks it.
  `sema_regex_type` finds the two names where the module has none. `sema_module_item`,
  the search for a name of a module, asks it for `anti.lang`, so `lang.Regex`, an alias
  of the module and a listed name find the class.
- `Regex.literal` is `pub` in its library file, since each module with a literal calls it.
  `member_visible` of `src/antic/sema_call.c` refuses its name in a program.
- `src/rt/regex.c` compiles a pattern. antic compiles the file into its own program and
  calls it from `src/antic/pattern.c`, so the check and the program read a pattern with
  one set of options. `pattern_position` of `src/antic/sema_pattern.c` walks the source text
  of the literal to the byte PCRE2 names. `anti_rt_regex_refusal_into` writes the words of
  a refusal for the checker, for `BadPattern` and for the start of a program.
- `sema_check_pattern` gives a literal the type `*Regex` and names `Regex.literal`, a
  function of the library, as its symbol. Lowering keeps one mutable global of 8 bytes per
  distinct pattern of the module, named `pattern.<n>`, beside the literal global of its
  bytes. A literal loads that global. `lower_patterns_start` of
  `src/antic/lower_pattern.c` writes `patterns.start:written`, `IR_PATTERNS_START` of
  `src/antic/ir.h`, which calls `Regex.literal` with each text and stores the pointer.
- No call reaches `patterns.start:written`. `ir_is_patterns_start` therefore makes it a root of the
  removal of unused code in the optimizer and of the reach of the whole-program pass.
  `emit` writes one constructor entry for each such function it emits.
- The driver sets `regex` in its extras when a function of `anti.regex` stands in the
  program, and `native_inputs` adds `anti_rt_regex` and `pcre2-8` of `lib/<target>/`.
- A function has one signature, and `R-5` gives `group` a number or a name.
  `sema_group_call` checks the argument and renames the call to `group_named` for a `str`.
- `src/rt/patterns.c` holds the walk of `find_all`, which `find`, `split` and `replace` use,
  the groups found again and the templates. A `Match` holds the search that found it, so
  it is a value of fixed size. `replace` hands the runtime the sink, and the runtime
  writes through the table of its interface as `Format.write` does.
- `src/rt/regex.h` holds `struct anti_match` and `struct anti_matches`, the layouts of
  `Match` and `Matches`, and `unit_contract` compares both sides.
- A search that reaches a limit of PCRE2 ends as one without a match, in `search_failed`
  of `src/rt/patterns.c`. So does one in which PCRE2 finds a mistake of a valid pattern.
  That is a group that calls itself in place, or a `\K` that a call reaches in a
  lookaround. Memory that runs out stops the program.
- `pcre2_match` of 10.48 left a search with an error for an `(*ACCEPT)` in a called group,
  T1670. 10.50 mended that, its changes 67 and 70. In its source every way to
  `PCRE2_ERROR_INTERNAL` is one that it calls unreachable, and the code of a lost
  `(*ACCEPT)` turns into that error. Random runs of 178 million searches with verbs, calls and
  lookarounds gave neither, where 10.48 gave 5,482 in 4 million. `search_failed` therefore
  takes neither for no match any more.
- `pcre2_match` of 10.50 gives a wrong result without an error for some verbs. A positive
  lookaround that has finished stays on its frame chain and takes a later `(*ACCEPT)` or
  `(*THEN)` as its own, T1671 and T1672. A finished group with alternatives takes a
  `(*THEN)` too, when the verb stands before the end of the alternative in the text and runs
  after it, in the next round of a repeat or after a call. A finished call takes one that
  runs in a call of the same group. T1700 holds both. A `(*PRUNE)` is lost to a finished call
  as well, T1702, and so may be a `(*SKIP)` and a `(*COMMIT)`. The JIT of PCRE2 gave the right result for every form
  of T1671, T1672 and T1700 tried.
- `pattern_doubtful_verb` of `src/antic/pattern.c` finds such a pattern for the warning
  `pattern-verb`. It compiles the pattern again with `PCRE2_AUTO_CALLOUT`, and
  `pcre2_callout_enumerate` gives the place and the length of each item. A letter of quoted
  text is an item of length 1, so the length keeps it apart from a verb. The rule asks which
  items the pattern holds and not how they nest. A literal without the letters of a verb
  skips that compile, which takes two to three times as long as the first.
- With 10.50 an `(*ACCEPT)` is safe beside a call and beside a negative lookaround, so the
  warning names neither. A run of 547,000 random patterns with one, with calls and without a
  positive lookaround, gave the matches of the JIT. 10.48 gave 89 wrong ones in as many.
- `options_of` of `src/rt/regex.c` turns three speed-ups of PCRE2 off for the patterns in
  which they lose a match. Both compiles of the runtime use it, and the check of a literal
  calls the first. The second compile of `src/antic/pattern.c` searches nothing and needs no
  option.
- `possess_option` sets `PCRE2_NO_AUTO_POSSESS`, T1703, T1753 and T1754. The list of
  constructs comes from the source of PCRE2 that makes repeats possessive, with its table of
  pairs. 10.50 mended two of them. A repeat at the end of a pattern that calls itself is no
  longer possessive, so `(?R)` left the list. Two different `\P` are no longer apart, but
  `\P{L&}` and `\p{Xan}` still are, so `\P` stays.
- `line_option` sets `PCRE2_NO_DOTSTAR_ANCHOR`, T1701, T1755 and T1757. It asks what
  `is_anchored` and `is_startline` of `pcre2_compile.c` get wrong. A list of spellings missed
  `{0,0}` and `+\E+`, so the check now finds everything that may be one, and an error costs
  time. T1756 is a neighbour that no option turns off.
- `study_option` sets `PCRE2_NO_START_OPTIMIZE`, T1757 and T1759. `(*COMMIT)b` over `ab`
  gives `b` with the study and nothing without it. perl gives `b`, so the option stays off
  beside a `(*COMMIT)`.
- `study_option` misses one fault. `(?m).*a($|(.*(ac??1).{,2}|\1)){1,2}(?2)` over `aab`, a
  LF and `aa` finds nothing, where 4 to 6 is right. The `\1` stands in its own group without
  a repeat, and the call reaches it after the group took nothing. `PCRE2_NO_START_OPTIMIZE`
  mends it. The check does not look whether a reference stands in its own group.
- An ordinary pattern gets neither option, and `unit_regex` holds that for 17 of them. A
  blank, a comment or an `\E` behind a repeat may hide the `+` of a possessive one. A blank
  and a `#` do so with the flag `x` alone. A pattern with that flag and a `+` or a comment
  behind the blank of a repeat may so lose the speed-up needlessly. So does one
  with a possessive repeat beside a group that repeats, as `.*(\d+ )+\w++`. `.*\w++ \d` and
  `.*(\d{0,})z` keep it. That costs time with a `.*` at the start alone. A pattern with an
  `(*ACCEPT)`, a `{0}`, a lookaround as condition or a `\1?` loses the study as well.
- A new release of PCRE2 needs the random run of `options_of` again, against a compile with
  the three options always set. Its texts must mix scripts, since a script run loses its match
  in no other, and hold zero bytes and marks. Its patterns must spell counts, signs and back
  references in every way. For 10.50 three runs over 84 million patterns, one of
  them against the JIT, gave no lost and no wrong match. The runtime found a match in some
  patterns where the other compile met a group that calls itself in place. A `(*COMMIT)` was
  left out, for the reason above.
- `struct pattern` of `src/rt/patterns.c` holds the two compiled forms. The first search of a
  walk checks its text. Where it finds bad UTF-8, `lenient_of` compiles the second form with
  `PCRE2_MATCH_INVALID_UTF`, and one atomic exchange publishes it for every thread. The bit
  `LENIENT` in the options of the walk and of each match names the form for `group`. The
  comment of `struct pattern` holds what that form costs.
- `search_run` hands the first form one run of valid UTF-8 between two bad bytes, of 256
  bytes or more, and sets what PCRE2 sets for such a part of a text under
  `PCRE2_MATCH_INVALID_UTF`. The start of the run is that of the longest lookbehind.
  `searches_in_runs` looks at a pattern once and names those that keep the second form.
  `search_lenient` gives the rest of the text to the second form after a run without a match.
  A search over parts of a run with `PCRE2_PARTIAL_HARD` was tried. It turned the check for a
  required character off and made `(a+)+b` backtrack in each part.
- A pattern that PCRE2 tries at the start of a line alone, as `.*b`, goes through a bad text
  by `search_each_run`, T1758. The second form sees one run and the bad byte behind it. It
  gives an empty match behind that byte, which the walk drops. `.*total` over the log file
  with one bad byte took 995 ms before, since each search checked the text again, and takes 5.
- PCRE2 looks past a bad byte by itself, also in a search bound to one place. After an empty
  match `search_at_place` therefore hands it the text up to the next bad byte and that byte.
  The walk then steps on by one character and finds the empty match before the bad byte.
  `run_end` of the walk holds the place of the bad byte until the walk passes it.
- The compile refuses `\C`, whose match would cut a character.
- `refused_newline` of `src/rt/regex.c` refuses `(*ANY)` and `(*ANYCRLF)` for antic and for
  `compile`. It asks PCRE2 for the newline of the compiled pattern, so `[(*ANY)]` is text.
  With the two alone PCRE2 10.48 read a cut character at its full length, outside the text.
  A run of 10.50 under AddressSanitizer found no such read. In a text with bad UTF-8 it now
  looks at no byte before the start of a search, so a `(?m)^` there misses the line, issue
  1209 of PCRE2. The refusal stays.
- `compile` hands the runtime a record of the heap for the code and the offset. By `M-11`
  the result of a call that took the address of a local counts as a reference to it.
- `Regex.literal` marks its object as kept, and the runtime the pattern of PCRE2, so
  `--memory-checks` reports neither.
- `src/rt/patterns.c` is one of the files a program of `--memory-checks` links with the
  checks of AddressSanitizer. Its `reads` checks the text of a pattern, a searched text and
  a template before PCRE2 reads them, and is empty in every other build. The first search of
  a walk checks the whole text and a later one its two ends. The tests are
  `memory_checks_freed_*`.
- The tests are `matrix/values_regex_*`, `matrix/values_pattern_*`,
  `programs/pattern_literals` in both modes, `std/faults_regex`, `std/regex_*`,
  `errors/pattern_malformed`, `errors/pattern_level`, `unit_regex` and `unit_contract`.
