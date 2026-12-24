# The batch with the order of ends, the parts and the search

Three steps of 2026-12-24, on branch `v2`, each accepted by an expert.

## What was built

- T841. antic refuses a local that the `destruct` or the `defer` of an earlier
  one surely reads after the end. A `return` before the reset counts as well.
- T1580. The message for a call with a holder of a local says what to write. Each
  text was followed word for word, and the programs run without a finding under
  `--memory-checks`.
- T1105 and T1110. antic finds what each body surely stores of its arguments, in
  `src/antic/sema_facts.c`, and the library file carries it. A call is refused where
  that store surely outlives a local, also across modules.
- T1064. A long run of valid UTF-8 in a text with bad bytes is searched alone.
  `\d+` over 800,000 bytes takes 3.5 ms and took 4.5 s.
- T1600. A search after an empty match no longer loses matches before a bad byte.
- `sema_needs_teardown` visits a class once, with the same answers.

## The rule of the new checks

The experts rejected the check of the parts three times. Each time it refused a
correct program. The first two versions listed what takes a store back. The last one
lists what surely does not, and anything else keeps antic silent. So the open forms
are many, and chapter 11 of the guide names them.

## Open

- T1105, one form: the element that an iterator gives.
- T1601: PCRE2 reads outside a bad text with `(*ANY)` and `(*ANYCRLF)`. Eddie
  decided to refuse the two, and the step runs.
- T1101 and T921, as before.
- A walk stays slow for a pattern that starts with `.*` or `(?m)^`, or that holds
  `\A`, `\G`, `\z`, `\Z` or a `(*`.
- Without a row yet: antic never ends on `class G<T> { t: ?*G<(T, T)>, n: int, }`.
  It takes 9.8 GB for a function with 500 pairs of a holder and a reference to it.
  One random pattern with `(*ACCEPT)` ended a program with an internal error of
  PCRE2. The three are older than this batch.

## The suites

They ran on 62ffb353c. `host` passes 7668 tests. `asan` and `ubsan` run 7666 each,
and one test failed in each. `std_graphics_maximized` stood still under `asan`, since
macOS never told it that it was launched. `fuzz_smoke` ran out of time under `ubsan`,
beside builds of other work. Both pass alone. The tests with a window get a time limit in
the next batch.

## Questions

None is new. The dev objects in the package and the refusal of the two settings
were answered with "yes to both".
