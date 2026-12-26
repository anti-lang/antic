# The batch with the check of `keep`, the memory checks and the coding chapters

This batch follows `2026-12-25-v2-messages-patterns.md`. An expert accepted each step
before its merge.

## What was built

- A call that surely stores a lent parameter out of a struct is refused, with the text
  that asks for `keep` (T1101). A write to a number, as `room.count += 1;`, does not
  silence the check, by Eddie's answer of 2026-12-26.
- The memory checks see the reads that copy an aggregate for a call or a `return`
  (T1720), and a parameter that points to two places (T1721). They skip the values that a
  function owns. The builder test takes 1.61 s with them. It took 2.54 s before the batch.
- An enum in the text of a `List`, a `Map` or a `Set` prints its name. An enum over an
  unsigned integer prints right for the largest values (T1750).
- `K-4`, `K-5`, `K-7`, `K-8` and `K-9` state what a thread sees of the writes of another.
- The guide has five new chapters. 25 and 26 explain the memory model and which form of
  memory to take. 27 to 29 explain how to design a program, how to return a problem and
  how a program grows. The test `anti_build_guide_program` builds chapter 29 from its page.

## Open

- The check of `keep` stays silent where another statement may take the store back. Such
  statements are a loop, a `delete`, a call into another module and a write through a
  pointer to a number. The guide lists them in chapter 11.
- One kind of correct program is refused. A library leaves the address of a struct that
  lies in a union, and a write to an `int` field of it takes the store back. The entry on
  `M-14` in `docs/v2-decisions.md` holds it.
- In a release build an enum whose number lies outside the declared ones may print a
  wrong text. Chapter 8 says so.
- T921, T1105 and the faults of PCRE2, T1671, T1672, T1700, T1701 and T1702, as before.

## The suites

They ran on bd8414a68 by the new rule of "Answers of 2026-12-26, second set". `host` ran
7831 tests in 388 s. `ubsan` ran 2010 tests of the changed areas in 351 s, and all of them
passed. In `host` one test failed, `dump_llvm_arith_macos-arm64`. Its expected text lacked
the names of an enum. The commit f007e013d changes that text alone, and the 501 tests of
the area `emit` pass on it. The full suite was not run again.
