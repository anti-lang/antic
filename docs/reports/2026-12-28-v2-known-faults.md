# The batch with the known faults

Eddie asked on 2026-12-28 to mend the known faults that the changelog of 0.3.0 names. This
batch follows `2026-12-28-v2-sprites-manual.md`. An expert accepted each step before its
merge.

## What was mended

- Each window has its own `highdpi` and `msaa` (T921). `src/rt/raylib_core.c` includes
  `rcore.c` as released and adds one function that takes flags away. A window no longer
  opens without the focus because the one before it had lost it (T1760). A flag that the
  program gave raylib stays after a refused window (T1761).
- antic refuses a call in a loop whose function surely stores a reference to a local, where
  the reference comes from the iterator (T1105). The format of library files is 177.
- PCRE2 is 10.50, with a dozen security fixes. It mends an `(*ACCEPT)` in a group that a
  lookaround calls.
- The runtime turns a speed-up of PCRE2 off for the patterns in which it loses a match
  (T1701, T1753 to T1755, T1757 and T1759). `.*b` finds its match behind a bad byte (T1758).
- The warning `pattern-verb` covers `(*PRUNE)`, `(*SKIP)` and `(*COMMIT)` beside a call of a
  group. It no longer stands at patterns that are right now.
- Three programs of chapter 22 became examples beside the Pythagoras tree. The walking
  figure has scenery that scrolls, and chapter 22 explains it.

## Open

- T1671 in part, T1672, T1700 and T1702. The interpreter of PCRE2 gives a wrong match for
  some verbs. Its JIT is right for all of them that were tried, and stays off by decision.
- T1756. A group with `{0}` whose alternative starts with `^`, `\A` or `\G` loses matches.
  Chapter 3 shows another way to write it.
- `docs/notes/patterns.md` names the rare patterns that are slower than they need to be.
- A program of `anti.graphics` cannot link a raylib archive of its own any more.
- Nobody has looked at a visible window that closes with the new code.

## The suites

They ran on 49d098c14. `host` ran 7918 tests in 562 s. Three failed, and 11 that need them
did not run. Two pinned library files held the version 176, and one note named a file that
the check could not find. After the mend of these texts alone the 14 tests pass. `ubsan` ran
1262 tests of the changed areas in 308 s, with the same two files as the only failures, and
they pass as well. The full suites were not run again.

## Question

The faults that stay lie in PCRE2. A report to its makers needs Eddie's word, since it is
public.
