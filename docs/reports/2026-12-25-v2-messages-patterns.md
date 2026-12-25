# The batch with the messages and the faults of PCRE2

This batch follows `2026-12-24-v2-dev-objects.md`. An expert accepted each step
before its merge.

## What was built

- A refused copy of an imported generic has its message where the module asks for the
  copy, and no longer at `0:0` (T1680).
- A call that fails and does not fit its place gives one message (T1681). The clash of
  two libraries stands at an import (T1682).
- Every wrong type of a signature gets its message (T1683). An unknown module has one
  message in a file, and an unknown type has one in each declaration.
- `--dev` names the module of a library file whose IR is damaged (T1685).
- `anti fmt` keeps `+ b` at the start of a line (T1684). It puts `];` and `]);` at the
  level of their statement (T1686).
- The warning `pattern-verb` stands at an `(*ACCEPT)` or a `(*THEN)` where PCRE2 may give
  a wrong match, by Eddie's answer of 2026-12-25. A release build refuses it, and
  `allow(pattern-verb, "reason")` silences it.
- Some patterns lost matches by a speed-up of PCRE2, as `\d+(?:\.\d+)?+0` over `100`
  (T1703). The runtime now turns the speed-up off for a pattern with such a construct.
  Every other pattern keeps its speed.

`anti check` stays silent about a `tests` block, since `TOOL-5` says so. The searches
for tuples and copies stay linear. 4000 different types cost 0.07 s.

## Open

- T1671, T1672, T1700 and T1701, all severe. PCRE2 gives a wrong match for the two verbs, and
  antic warns there. Most of the warnings are needless, since antic does not follow how
  the groups nest.
- T1702, severe. PCRE2 loses a `(*PRUNE)` after a call of a group, without a warning.
- A literal of about 9,500 letters or more gets no warning. `regex.compile` gives none.
- The constructs of T1703 are those of PCRE2 10.48. A new release needs the random run
  again, and no test holds that.
- T921, T1101 and T1105, as before.

## The suites

They ran on b62091ed7 with nothing of this project beside them, and every test passed.
`host` ran 7759 tests in 389 s. `asan` ran 7757 in 1268 s and `ubsan` 7757 in 1305 s.

## Provisional

Four choices of this batch wait for a review in `docs/v2-decisions.md`: `P-2` on unknown
names, `P-11` on the clash of libraries, `E-5` on the one message, and `R-1` with `R-4`
on the patterns.
