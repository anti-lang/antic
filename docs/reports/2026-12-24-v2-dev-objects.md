# The batch with the dev objects, the settings of a pattern and the limits

This batch follows `2026-12-24-v2-order-parts.md`. An expert accepted each step
before its merge.

## What was built

- The build writes a dev object of each module of the standard library for all six
  targets, beside its library file. A package copies them. They take 4.7 MB, and
  about 0.6 MB when packed. `antic --dev` links those that a program needs, and an
  object on the command line wins. `anti build` still compiles the modules itself.
- A trap inside the library names its place under `antic --dev`, as
  `anti/collection.anti:266:23`.
- Where an object is missing and the link fails, one line says so, and the commands
  that make the objects follow it.
- antic and `regex.compile` refuse a pattern with `(*ANY)` or `(*ANYCRLF)`, and the
  message names what to match instead (T1601).
- A search with a lost `(*ACCEPT)` gives no match, where it ended the program before
  (T1670).
- antic refuses a generic whose copies double their argument, where it never ended
  before (T1650). The refusal takes little memory with many methods (T1652), and one
  mistake gives one message (T1653).
- A function with many locals and calls takes little memory: 1000 pairs of a holder and
  a reference to it take 11 MB, and 500 took 9.8 GB (T1651).
- A test with a window ends after 120 seconds.

## Open

- T1671 and T1672, both severe. PCRE2 gives a wrong match, with no error, for some
  patterns that hold `(*ACCEPT)` or `(*THEN)` and a lookaround. The guide advises
  against the two there.
- T921, T1101 and T1105, as before.
- Without a row yet: a mistake over an imported generic stands at `0:0`. `anti check`
  says nothing of a mistake in a `tests` block, and `anti test` does.

## The suites

They ran on eff09996f with nothing of this project beside them. `host` holds 7716
tests, `asan` and `ubsan` 7714 each. A limit of 600 seconds that this run set for each
test was too short. It stopped `package_pack` in `host`, which 12 other tests wait
for, and `guide_examples` in the other two. All of them passed with a longer limit.

## Question

Shall Anti refuse `(*ACCEPT)` and `(*THEN)` in every pattern? PCRE2 can name each verb
of a pattern exactly, so the same letters as plain text stay correct. A pattern that
uses the two rightly would be refused as well. Recommended: yes, since a wrong match
with no error is worse.
