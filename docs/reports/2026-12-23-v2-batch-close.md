# The batch that ends sprint 2

## What stands

Every step of `docs/reports/2026-12-02-v2-sprint-2-plan.md` is built and
merged into `v2`, with the manuals. `tests/spec-rules-open.txt`,
`tests/spec-examples-open.txt` and `tests/done-open.txt` hold no line.

## The suites

They ran once for the batch, on 145dca965. `docs/notes/suite-times.md` has the
times. Seventeen tests failed on `host`, for four reasons, and none of them
was a defect of antic or anti.

- Eight cases of `anti build` counted the calls after a link. The link writes
  its objects under the whole path of the project, so the count grows with the
  depth of the checkout. The cases now count from that depth.
- `std_graphics_stale` and `std_audio_stale` expected a message without the
  name of the test, which every check names since the traps took one form.
- `program_optional_values_macos-x86_64` named `Match`, which stands in
  `anti.regex` since step L5. The native library of that module is built for
  the default level alone, so `--cpu v1` refuses it. The program takes a `str`.
- Six `trap_abstract_call` tests met programs of September in the build trees,
  under the names of their directories. The programs were moved out.

Under ASan the same seventeen failed, and
`matrix_classes_generic_static_call_copy_past_the_count_limit_refused` ran
past its limit. Under UBSan eleven failed, all of the first three reasons. The
fixes touch tests and documents alone. Every test that failed passes on the
fixed tree in all three builds, which ran them by name.

## Open

- The known failures: T841, T921, T1064, T1101, T1105, T1106, T1110, T1113,
  T1400 and T1426. `docs/audit/tests-findings.md` describes each.
- `types_tuple` and `copy_named` of antic search a list from its start. The
  test `classes_generic_static_call_copy_past_the_count_limit` makes 16384
  copies, takes 10 s of processor time on `host`, and passed its limit of 60 s
  under ASan beside other work.
- The speed of `tests/bench/builder` and `tests/bench/map_work` for chapter 21
  is not measured yet, and neither is the coverage.
- The release: the version, the date and who gets it are Eddie's to decide.
