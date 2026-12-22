# Handover

This repository is the Anti language. It holds `antic`, the `anti` tool, the
runtime, the standard library, the runtime archive with its native libraries,
and everything served from anti-lang.com. The book lives in
`FoundingFuture/book-writing-a-compiler` and is not a concern here.

## Branch v2

This branch builds Anti v2.0. `main` holds v1 and stays as it is. Since
2026-12-01 v2 is built from a small core. The feature review and the
inventory of incomplete features of that day in `docs/reports/` say why, and
`docs/reports/2026-12-02-v2-sprint-1.md` reports how the core was defined.

- Build what `docs/v2-spec.md` states and nothing beyond it. A rule id names
  each rule, and a test names the rules it checks.
- The tree is cut down in place. Each step deletes or changes one feature of
  the order of work in `docs/reports/2026-12-02-v2-reuse-compiler.md` and
  `docs/reports/2026-12-02-v2-reuse-rest.md`. It takes the code, the tests,
  the notes and its lines of `CLAUDE.md` with it, and ends with a green suite.
- Code that v2.0 does not need is deleted, never kept unbuilt. Git history
  keeps it.
- A step that removes a feature removes its examples from
  `docs/anti-syntax-overview.md`, the guide and the notes, so the tests that
  compile them stay green. The manuals are rewritten for v2 in the last step.
- Coders work in worktrees that the coordinating session creates, merges into
  `v2` and removes, two at a time. A coder works in its worktree alone,
  commits to its branch and never pushes. It configures its tree once with
  `cmake --preset host -DANTI_DEPS_DIR=<main checkout>/build/deps`, so it
  reads the pinned downloads of the main checkout.

## Order of authority

1. `docs/v2-decisions.md`, Eddie's decisions for v2.
2. `docs/v2-spec.md`, the specification of v2.0, with
   `docs/v2-feature-ledger.md`, which says for every v1 feature whether it is
   core, library, later or dropped.
3. The documents of v1: `docs/decisions.md`, `docs/anti-object-model.md`,
   `docs/anti-language-additions.md`, `docs/tooling.md`,
   `docs/tooling-addendum.md`, `docs/distribution.md` and
   `docs/libraries-for-c.md`. They hold the detail of what v2 keeps from v1
   unchanged. Where one disagrees with the first two, the first two win.

The choices inside a compiler pass are in `docs/notes/`.
`docs/notes/value-rules.md` holds the pinned outputs a change rewrites, the
leak-check pattern and the traps of the value rules. The design pages of the
runtime archive, the build tool and the standard library are in `docs/site/`.
The test machines are in `docs/vm-setup.md`, and the traps of the hosts, the
sanitizers, Windows and CMake scripts in `docs/notes/hosts-and-harness.md`. Do
not re-open a settled decision without asking Eddie.

## Rules

- No AI attribution anywhere: no Co-Authored-By lines, no session links, no
  "generated with" notes in commits, files or pull requests.
- Commit messages: a short subject line, a body that states what changed and
  why. No emoji, no trailers.
- Every tool a build runs comes from the pinned release of
  `anti-lang/llvm-tools` under `build/deps/`, on every host: the Mac,
  anti-linux and anti-windows alike. clang compiles, lld links, llvm-ar
  archives, and the tests assemble with llvm-mc. Never a compiler,
  linker, assembler or archiver of the host: no system gcc or clang, no
  Apple ld, no GNU ld, no MSVC. Each target's runtime is the cross build against its pinned
  sysroot, musl for Linux, the host's own target included. The configure
  step refuses a tree that would run a tool of the host, and the test
  `pinned_tools` checks it. See "Scope and toolchain" in
  `docs/decisions.md`.
- Warnings are errors in all of our own code. That is the compiler, the
  tools, the runtime and the native glue code. It is also the tests and
  anything the packer or the release script builds. A part of our code built without them is a gap to
  close. The set stands in `tools/warnings.cmake` alone, and the test
  `warning_set` refuses a flag spelled anywhere else.
- A warning is fixed by changing the code so it is correct. No pragma, no
  `-Wno-` flag, no cast or `(void)` whose only purpose is to hide it. A
  warning that is genuinely wrong is silenced at that one line, with a
  comment giving the reason.
- Third-party sources in `src/native/` build with the warning flags of their
  own projects, from `src/native/warnings.cmake`, and are never patched to
  silence a warning. Our glue code around them stays under our flags. See
  "Warnings" in `docs/c-guidelines.md`.
- A commit that changes only files under `docs/`, or `CLAUDE.md`, `README.md`
  or `CHANGELOG.md`, runs the docs-style checker over its `.md` files and
  nothing else. That covers reports and notes. Prose is prose wherever it
  sits. A push made only of such commits needs no suite.
- A commit that changes anything else runs a fast set on the host first, by
  answer 1 of "Answers of 2026-11-25": the C unit tests, the tests it adds
  or changes and the tests of the areas it touches, which `./c test
  changed` selects. A change of `src/antic/`, `src/rt/` or `src/std/`
  touches no area, by answer 1 of "Answers of 2026-11-28", so its fast set
  is the unit tests, the guards and the tests it adds or changes. A test of
  `packaging` runs only for a path that selects `packaging`, by answer 2.
  On `v2`, since 2026-12-22, a step runs `./c test changed v2` once, when it
  is finished. Before each commit it runs by name the tests it adds or
  changes, the unit tests of the files it touches and the guards it can
  break, and the same after a review fix or a rebase. The full suites run
  once for a batch of merged steps, before their push.
  A push that includes such a commit runs the full host
  suite, in its three parts, and both sanitizer suites first, once per push
  and not once per commit. `cmake --preset asan` and `cmake --preset
  ubsan`, each with the full suite. Build and test the asan tree with
  `cmake --build --preset asan` and `ctest --preset asan`, whose presets set
  `ASAN_OPTIONS=detect_leaks=1`. The presets of `ubsan` set the same and
  compile with `-g`, by Q8 of "Answers of 2026-10-24". UndefinedBehaviorSanitizer found a real
  defect on its first run here, a `bool` field read as 64 that the ordinary
  build passed over.
- The `host` suite finishes in under 20 minutes and each sanitizer suite in
  under 30 minutes with `ctest -j14`, the number of cores of the development
  Mac, by answer 1 of "Answers of 2026-12-03" in `docs/v2-decisions.md`.
  Until then the limit was 9 minutes for each. Measured on 2026-10-12 in the
  step `values` of the test run: `host` 409 s, `asan` 535 s and `ubsan` 479 s.
  `package_keys` alone takes 408 s on the host, 499 s under ASan and 479 s
  under UBSan, and `guide_examples` 517 s under ASan. They set the time of
  all three. macOS checks every new executable in turn, about 0.3 s each,
  and the two tests wait in that queue, so a step that adds programs adds
  to both. The step `types` measured `host` 414 s, `asan` 569 s and `ubsan`
  472 s on the same day, while other programs of the Mac ran. Under ASan
  the times of all tests add up to 14 times the time of the suite, so
  every second of a test costs the suite a fourteenth. The 135 tests of
  `types` take 100 to 144 s there, 7 to 10 s of the suite. The ASan suite
  stands above its 9 minutes until tests get faster.
  `docs/reports/2026-10-12-tests-types.md` names where. The step
  `ownership` measured `host` 417 s. It ran each sanitizer suite in two
  parts, `ctest -I 1,1300` and `ctest -I 1301,2697`: `asan` 501 s and
  152 s, `ubsan` 448 s and 121 s. Both stand above 9 minutes as one run.
  The step `errors` measured `host` 418 s, and the same two parts up to
  test 2865: `asan` 526 s and 181 s, `ubsan` 462 s and 146 s.
  The step `threads` measured `host` 413 s, and the two parts up to test
  3028: `asan` 523 s and 201 s, `ubsan` 463 s and 125 s.
  The step `classes` measured `host` 425 s. It ran each sanitizer suite as
  `ctest -I 1,1000` and `ctest -I 1001,3234`: `asan` 474 s and 376 s,
  `ubsan` 437 s and 237 s.
  The step `modules` measured `host` 451 s, and the same two parts up to
  test 3507: `asan` 532 s and 396 s, `ubsan` 477 s and 266 s.
  The step of the checker's messages measured `host` 439 s, and the same
  two parts up to test 3533: `asan` 463 s and 397 s, `ubsan` 429 s and
  254 s.
  The step of the other messages measured `host` 435 s. It ran each
  sanitizer suite as `ctest -I 1,1000`, `ctest -I 1001,2000` and
  `ctest -I 2001,3654`: `asan` 251 s, 367 s and 215 s, `ubsan` 213 s,
  347 s and 172 s.
  The step of the options measured `host` 437 s. It ran each sanitizer
  suite as `ctest -I 1,1100`, `ctest -I 1101,2100` and
  `ctest -I 2101,3793`: `asan` 250 s, 361 s and 221 s, `ubsan` 241 s,
  346 s and 172 s.
  The step of the coverage of the front end measured `host` 441 s. It ran
  each sanitizer suite as `ctest -I 1,1100`, `ctest -I 1101,2100` and
  `ctest -I 2101,4126`: `asan` 273 s, 406 s and 243 s, `ubsan` 253 s,
  394 s and 196 s.
  The second session of that step measured `host` 438 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2200` and
  `ctest -I 2201,4382`: `asan` 267 s, 359 s and 265 s, `ubsan` 236 s,
  344 s and 201 s.
  The third session of that step measured `host` 451 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2200` and
  `ctest -I 2201,4455`: `asan` 276 s, 360 s and 283 s, `ubsan` 248 s,
  345 s and 209 s.
  The first session of the step of the coverage of the rest of antic
  measured `host` 482 s. It ran each sanitizer suite as `ctest -I 1,1150`,
  `ctest -I 1151,2200` and `ctest -I 2201,4514`: `asan` 271 s, 358 s and
  296 s, `ubsan` 249 s, 344 s and 222 s.
  The second session of that step measured `host` 517 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4555`: `asan` 259 s, 364 s and 291 s, `ubsan` 329 s,
  379 s and 233 s.
  The third session of that step measured `host` 496 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4573`: `asan` 263 s, 376 s and 292 s, `ubsan` 248 s,
  352 s and 229 s.
  The fourth session of that step measured `host` 528 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4594`: `asan` 314 s, 410 s and 293 s, `ubsan` 259 s,
  390 s and 232 s.
  The fifth session of that step measured `host` 502 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4624`: `asan` 267 s, 377 s and 302 s, `ubsan` 254 s,
  377 s and 232 s.
  The sixth session of that step measured `host` 525 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4648`: `asan` 275 s, 369 s and 316 s, `ubsan` 257 s,
  357 s and 242 s.
  The step of the summary measured `host` in two parts, `ctest -I 1,2000`
  and `ctest -I 2001,4650`: 396 s and 216 s. It ran each sanitizer suite
  in the three parts of the session before: `asan` 288 s, 406 s and
  313 s, `ubsan` 245 s, 364 s and 237 s.
  The step `record` of the rules of 2026-10-13 measured `host` as
  `ctest -I 1,2000` and `ctest -I 2001,4671`: 384 s and 228 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4669`: `asan` 301 s, 388 s and 318 s, `ubsan` 245 s,
  349 s and 236 s.
  The step of the rules of flow and of errors measured `host` as
  `ctest -I 1,2000` and `ctest -I 2001,4708`: 377 s and 228 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4706`: `asan` 266 s, 371 s and 321 s, `ubsan` 248 s,
  355 s and 243 s.
  The first session of the step of the rules of values and of constants
  measured `host` as `ctest -I 1,2000` and `ctest -I 2001,4758`: 378 s and
  233 s. It ran each sanitizer suite as `ctest -I 1,1150`,
  `ctest -I 1151,2250` and `ctest -I 2251,4756`: `asan` 266 s, 368 s and
  322 s, `ubsan` 246 s, 347 s and 240 s.
  The second session of that step measured `host` as `ctest -I 1,2000`
  and `ctest -I 2001,4774`: 377 s and 234 s. It ran each sanitizer suite
  as `ctest -I 1,1150`, `ctest -I 1151,2250` and `ctest -I 2251,4772`:
  `asan` 260 s, 371 s and 324 s, `ubsan` 245 s, 347 s and 247 s.
  The step of the rules of types and of generics measured `host` as
  `ctest -I 1,2000` and `ctest -I 2001,4825`: 374 s and 239 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4823`: `asan` 266 s, 365 s and 339 s, `ubsan` 242 s,
  346 s and 257 s.
  The step of the rules of ownership measured `host` as `ctest -I 1,2000`
  and `ctest -I 2001,4838`: 373 s and 239 s. It ran each sanitizer suite
  as `ctest -I 1,1150`, `ctest -I 1151,2250` and `ctest -I 2251,4836`:
  `asan` 266 s, 365 s and 340 s, `ubsan` 244 s, 346 s and 256 s.
  The step of the rules of threads measured `host` as `ctest -I 1,2000`
  and `ctest -I 2001,4862`: 437 s and 374 s. It ran each sanitizer suite
  as `ctest -I 1,1150`, `ctest -I 1151,2250` and `ctest -I 2251,4860`:
  `asan` 361 s, 399 s and 458 s, `ubsan` 336 s, 358 s and 369 s.
  The step of the rules of classes measured `host` as `ctest -I 1,2000`
  and `ctest -I 2001,4878`: 389 s and 246 s. It ran each sanitizer suite
  as `ctest -I 1,1150`, `ctest -I 1151,2250` and `ctest -I 2251,4876`:
  `asan` 285 s, 381 s and 338 s, `ubsan` 255 s, 367 s and 271 s.
  The step of the rules of modules and of C measured `host` as
  `ctest -I 1,2000` and `ctest -I 2001,4910`: 395 s and 246 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4908`: `asan` 281 s, 382 s and 352 s, `ubsan` 253 s,
  376 s and 278 s.
  The step of the messages and the options of antic measured `host` as
  `ctest -I 1,2000` and `ctest -I 2001,4924`: 380 s and 137 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4922`: `asan` 275 s, 381 s and 349 s, `ubsan` 256 s,
  360 s and 271 s.
  The step of the rules of the commands of anti measured `host` as
  `ctest -I 1,2000` and `ctest -I 2001,4947`: 379 s and 250 s. It ran each
  sanitizer suite as `ctest -I 1,1150`, `ctest -I 1151,2250` and
  `ctest -I 2251,4945`: `asan` 266 s, 369 s and 351 s, `ubsan` 241 s,
  352 s and 269 s.
  The step of the open findings of 2026-10-23 measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6400`:
  406 s, 269 s and 305 s. It ran `asan` as `ctest -I 1,1150`,
  `ctest -I 1151,2250`, `ctest -I 2251,4000` and `ctest -I 4001,6400`:
  255 s, 201 s, 249 s and 563 s. It ran `ubsan` in the same parts, with
  the last split at 5200: 250 s, 183 s, 208 s, 169 s and 343 s.
  The step of the checks in their contexts measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6647`:
  377 s, 266 s and 314 s. It ran each sanitizer suite as
  `ctest -I 1,1150`, `ctest -I 1151,2250`, `ctest -I 2251,4000`,
  `ctest -I 4001,5200` and `ctest -I 5201,7000`: `asan` 250 s, 187 s,
  246 s, 180 s and 536 s, `ubsan` 244 s, 169 s, 208 s, 163 s and 413 s.
  The review of the checks measured `host` as `ctest -I 1,2100`,
  `ctest -I 2101,4300` and `ctest -I 4301,6700`: 385 s, 269 s and 327 s.
  It ran `asan` as `ctest -I 1,1150`, `ctest -I 1151,2250`,
  `ctest -I 2251,4000`, `ctest -I 4001,5200`, `ctest -I 5201,6000` and
  `ctest -I 6001,7000`: 249 s, 190 s, 244 s, 178 s, 445 s and 375 s. It
  ran `ubsan` as the first four parts and `ctest -I 5201,7000`: 245 s,
  169 s, 201 s, 160 s and 389 s.
  The step `checks-fix` of the answers of 2026-10-24 measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6700`:
  350 s, 250 s and 266 s. It ran `asan` in the six parts of the review
  of the checks: 238 s, 187 s, 170 s, 131 s, 438 s and 307 s. It ran
  `ubsan` in its five parts: 236 s, 161 s, 189 s, 154 s and 327 s.
  The step `take` of the same answers measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6712`:
  339 s, 175 s and 266 s. It ran `asan` in the same six parts, the last
  up to test 6710: 238 s, 187 s, 247 s, 184 s, 443 s and 315 s. It ran
  `ubsan` in its five parts: 237 s, 160 s, 191 s, 157 s and 326 s.
  The step `language` of the same answers measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6732`:
  312 s, 247 s and 268 s. It ran `asan` in the same six parts, the last
  up to test 6730: 239 s, 186 s, 247 s, 184 s, 435 s and 325 s. It ran
  `ubsan` in its five parts: 238 s, 161 s, 192 s, 158 s and 322 s.
  The step `points` of the same answers measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6744`:
  379 s, 265 s and 284 s. It ran each sanitizer suite in the six parts
  of `asan`, the last up to test 6742, since `ubsan` now detects leaks
  and compiles with `-g`: `asan` 247 s, 191 s, 252 s, 190 s, 447 s and
  360 s, `ubsan` 257 s, 191 s, 251 s, 197 s, 456 s and 354 s.
  The step `review` of the same answers measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6800`:
  370 s, 259 s and 258 s. It ran each sanitizer suite in the six parts
  of `asan`, the last up to test 7000: `asan` 241 s, 189 s, 250 s,
  185 s, 440 s and 352 s, `ubsan` 249 s, 190 s, 248 s, 194 s, 459 s and
  355 s.
  The step of the defects T203 to T206 measured `host` as
  `ctest -I 1,2100`, `ctest -I 2101,4300` and `ctest -I 4301,6800`:
  432 s, 258 s and 269 s. It ran each sanitizer suite in the six parts
  of `asan`: `asan` 243 s, 187 s, 250 s, 186 s, 436 s and 341 s, `ubsan`
  247 s, 189 s, 246 s, 200 s, 458 s and 358 s.
  The step of the defects T201 and T202 measured `host` in the same
  three parts: 370 s, 260 s and 268 s. It ran each sanitizer suite in
  the six parts of `asan`: `asan` 242 s, 187 s, 246 s, 183 s, 447 s and
  353 s, `ubsan` 248 s, 187 s, 246 s, 200 s, 460 s and 346 s.
  The step of the defect T207 measured `host` in the same three parts:
  372 s, 260 s and 285 s. It ran each sanitizer suite in the six parts
  of `asan`: `asan` 241 s, 188 s, 252 s, 187 s, 446 s and 440 s, `ubsan`
  250 s, 191 s, 249 s, 203 s, 463 s and 438 s.
  The step of `anti.raylib` measured `host` as `ctest -I 1,2100`,
  `ctest -I 2101,4300` and `ctest -I 4301,6900`: 378 s, 261 s and 276 s.
  It ran each sanitizer suite in the six parts of `asan`: `asan` 243 s,
  189 s, 256 s, 188 s, 443 s and 418 s, `ubsan` 249 s, 191 s, 252 s,
  205 s, 456 s and 427 s.
  The step of the answers of 2026-11-01 ran the whole `host` suite once
  per commit, as `ctest -j14`: 925 s, 935 s, 930 s, 911 s and 872 s. It
  ran each sanitizer suite in the six parts of `asan`: `asan` 248 s,
  194 s, 251 s, 187 s, 451 s and 419 s, `ubsan` 276 s, 213 s, 260 s,
  218 s, 494 s and 486 s.
  The step of the program name and the native flags of the same answers
  measured `host` in the three parts of the step of `anti.raylib`:
  381 s, 269 s and 255 s. It ran each sanitizer suite in the six parts
  of `asan`: `asan` 249 s, 194 s, 261 s, 196 s, 438 s and 409 s, `ubsan`
  252 s, 222 s, 259 s, 205 s, 458 s and 424 s.
  The step of the answers of 2026-11-02 measured `host` in the same
  three parts: 452 s, 278 s and 328 s before the commit of the runtime
  flag, 484 s, 333 s and 328 s before the commit of `publish`. It ran
  each sanitizer suite in the six parts of `asan`: `asan` 317 s, 242 s,
  251 s, 200 s, 445 s and 443 s, `ubsan` 253 s, 192 s, 247 s, 201 s,
  463 s and 455 s.
  The step of `anti.math` and of the answers of 2026-11-06 measured
  `host` in the same three parts: 373 s, 261 s and 263 s before the
  commit of `publish`, 373 s, 261 s and 275 s before the commit of
  `anti.math`. It ran each sanitizer suite in the six parts of `asan`:
  `asan` 243 s, 188 s, 254 s, 185 s, 436 s and 424 s, `ubsan` 249 s,
  192 s, 255 s, 203 s, 464 s and 448 s.
  The step of `anti.graphics` measured `host` in the same three parts:
  386 s, 270 s and 299 s before the commit of the module, 389 s, 276 s
  and 342 s before the commit of T209 and T210. It ran each sanitizer
  suite in the six parts of `asan`: `asan` 255 s, 196 s, 262 s, 195 s,
  462 s and 491 s, `ubsan` 265 s, 197 s, 260 s, 205 s, 474 s and 509 s.
  The step of the result of the thunk measured `host` in the same three
  parts: 399 s, 277 s and 327 s, while an LLVM build of another session
  may have run beside it, so these are not comparable. It ran each
  sanitizer suite in the six parts of `asan`, with no such build: `asan`
  251 s, 191 s, 258 s, 194 s, 451 s and 456 s, `ubsan` 259 s, 189 s,
  258 s, 208 s, 469 s and 481 s.
  The step of the answers to `anti.graphics` measured `host` in the same
  three parts: 375 s, 268 s and 277 s before the commit of T210, 376 s,
  267 s and 278 s before the commit of `anti test`. It ran each sanitizer
  suite in the six parts of `asan`: `asan` 245 s, 189 s, 259 s, 193 s,
  442 s and 433 s, `ubsan` 250 s, 187 s, 258 s, 201 s, 458 s and 452 s.
  The step of the third set of answers of 2026-11-06 measured `host` in
  the same three parts: 385 s, 271 s and 292 s before the commit of the
  `f64` constants, 380 s, 287 s and 275 s before the commit of `anti test
  --release`, 353 s, 273 s and 281 s before the commit of the design of
  one NaN. It ran each sanitizer suite in the six parts of `asan`: `asan`
  250 s, 188 s, 273 s, 193 s, 433 s and 447 s, `ubsan` 255 s, 193 s,
  258 s, 199 s, 453 s and 467 s.
  The step of the fourth set of answers of 2026-11-06 measured `host` in
  the parts `ctest -I 1,2100`, `-I 2101,4300` and `-I 4301,7000`: 387 s,
  277 s and 316 s before the commit of the reuse, 391 s, 285 s and 333 s
  before the commit of one NaN. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 7000: `asan` 252 s, 189 s, 259 s,
  196 s, 428 s and 442 s, `ubsan` 256 s, 191 s, 261 s, 209 s, 472 s and
  454 s.
  The step of the answers of 2026-11-07 measured `host` in the parts
  `ctest -I 1,2100`, `-I 2101,4300` and `-I 4301,6942`: 376 s, 270 s and
  313 s before the commit of the key. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 6940: `asan` 249 s, 188 s,
  257 s, 194 s, 445 s and 456 s, `ubsan` 257 s, 189 s, 259 s, 201 s,
  471 s and 509 s.
  The step of the second set of answers of 2026-11-07 measured `host` in
  the parts `ctest -I 1,2100`, `-I 2101,4300` and `-I 4301,<last>`:
  377 s, 269 s and 319 s before the commit of T211, 378 s, 297 s and
  316 s before the commit of the context word, 374 s, 266 s and 334 s
  before the commit of the digests. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 6950: `asan` 245 s, 187 s,
  256 s, 193 s, 441 s and 443 s, `ubsan` 252 s, 186 s, 256 s, 206 s,
  460 s and 468 s.
  The step of the third set of answers of 2026-11-07 measured `host` in
  the same three parts, up to test 6953: 395 s, 266 s and 326 s before
  the commit of the thunk. It ran each sanitizer suite in the six parts
  of `asan`, the last up to test 6951: `asan` 250 s, 190 s, 261 s,
  194 s, 447 s and 448 s, `ubsan` 252 s, 187 s, 260 s, 211 s, 465 s and
  468 s.
  The step of the answers of 2026-11-08 measured `host` in the same three
  parts: 378 s, 265 s and 305 s before the commit of T213, 378 s, 273 s
  and 337 s before the commit of T212. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 7000: `asan` 257 s, 188 s,
  258 s, 196 s, 436 s and 476 s, `ubsan` 261 s, 192 s, 256 s, 209 s,
  457 s and 510 s.
  The step of the pin of anti.9 and of T211 measured `host` in the same
  three parts: 394 s, 274 s and 338 s before the commit of the pin, up
  to test 6962, and 389 s, 273 s and 338 s before the commit of the
  dSYM, up to test 6966. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 7000: `asan` 289 s, 229 s, 262 s, 194 s,
  446 s and 447 s, `ubsan` 272 s, 196 s, 261 s, 206 s, 468 s and 465 s.
  The step of T209 and of T214 measured `host` in the same three parts:
  391 s, 274 s and 331 s before the commit of T214, up to test 6977, and
  389 s, 273 s and 337 s before the commit of T209, up to test 6998. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7000: `asan` 255 s, 192 s, 260 s, 195 s, 451 s and 490 s, `ubsan`
  257 s, 190 s, 259 s, 214 s, 452 s and 493 s.
  The step of T216 and of T215 measured `host` in the same three parts,
  up to test 6998: 370 s, 263 s and 320 s before the commit of T216, and
  381 s, 267 s and 327 s before the commit of T215. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 7000: `asan`
  247 s, 187 s, 262 s, 195 s, 429 s and 442 s, `ubsan` 254 s, 187 s,
  261 s, 206 s, 447 s and 467 s.
  The step of the window of `anti.graphics` measured `host` in the same
  three parts: 382 s, 270 s and 337 s before the commit of T217, up to
  test 6999, and 402 s, 275 s and 324 s before the commit of the size of
  the window, up to test 7003. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 7003: `asan` 254 s, 189 s, 265 s,
  196 s, 441 s and 456 s, `ubsan` 260 s, 189 s, 261 s, 206 s, 464 s and
  476 s.
  The step of the second answers of 2026-11-09 and the first phase of
  coverage measured `host` in the same three parts, up to test 7006:
  384 s, 271 s and 325 s before the commit of the flags of a window,
  385 s, 269 s and 320 s before the commit of `libm_symbols`, and 384 s,
  276 s and 334 s before the commit of the two unit tests. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 7004:
  `asan` 252 s, 188 s, 262 s, 197 s, 453 s and 469 s, `ubsan` 256 s,
  188 s, 261 s, 208 s, 472 s and 499 s.
  The step of the third answers of 2026-11-09 and of the first batch of
  coverage measured `host` in the parts `ctest -I 1,2100`, `-I 2101,4300`
  and `-I 4301,<last>`: 383 s, 267 s and 317 s before the commit of the
  removal, up to test 7006, 392 s, 273 s and 345 s before the commit of
  the stub, 397 s, 276 s and 346 s before the commit of the name of the
  tool, 382 s, 272 s and 303 s before the commit of the emitter, 380 s,
  270 s and 302 s before the commit of the check of an index and 385 s,
  269 s and 315 s before the commit of the trace, up to test 7019. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7017: `asan` 250 s, 187 s, 260 s, 185 s, 435 s and 456 s, `ubsan`
  254 s, 184 s, 259 s, 200 s, 467 s and 465 s.
  The second batch of coverage measured `host` in the same three parts:
  376 s, 261 s and 296 s before the commit of `object.c`, up to test
  7029, 380 s, 266 s and 297 s before the fix of T218, 375 s, 264 s and
  295 s before the commit of `plugin.c`, up to test 7031, 370 s, 264 s
  and 297 s before the fix of T220, 381 s, 260 s and 298 s before the
  commit of `sema_stmt.c`, up to test 7100, 378 s, 262 s and 298 s
  before the commit of `driver.c`, up to test 7113, and 376 s, 262 s and
  299 s before the last commit, up to test 7114. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 7112: `asan`
  247 s, 185 s, 265 s, 186 s, 448 s and 439 s, `ubsan` 249 s, 187 s,
  264 s, 199 s, 469 s and 468 s.
  The third batch of coverage measured `host` in the same three parts:
  373 s, 260 s and 302 s before the commit of `test.c`, up to test 7135,
  380 s, 266 s and 312 s before the commit of `driver_link.c`, up to test
  7155, 382 s, 262 s and 303 s before the commit of T222, up to test
  7156, 380 s, 265 s and 310 s before the fix of T222, and 380 s, 265 s
  and 300 s before the last commit, up to test 7157. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 7155:
  `asan` 247 s, 187 s, 259 s, 188 s, 457 s and 449 s, `ubsan` 251 s,
  189 s, 261 s, 197 s, 479 s and 472 s.
  The step of the answers of 2026-11-10 measured `host` in the same
  three parts: 377 s, 262 s and 299 s before the commit of T219, up to
  test 7157, 379 s, 265 s and 323 s before the commit of T221, 386 s,
  267 s and 342 s before the commit of the tests of T223 and T224, up to
  test 7163, 384 s, 264 s and 304 s before their fix, 414 s, 264 s and
  310 s before the commit of the tests of T225 to T227, up to test 7171,
  396 s, 268 s and 308 s before the fix of T225, 389 s, 265 s and 312 s
  before the fix of T226, 378 s, 261 s and 299 s before the fix of T227,
  and 391 s, 265 s and 303 s before the last commit, up to test 7172. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7170: `asan` 243 s, 183 s, 260 s, 182 s, 437 s and 442 s, `ubsan`
  261 s, 186 s, 257 s, 215 s, 474 s and 499 s.
  The step of the second answers of 2026-11-10 measured `host` in the
  same three parts, up to test 7174: 388 s, 270 s and 337 s before the
  commit of the file of expected output, and 390 s, 267 s and 326 s
  before the commit of `rt_deserialize_tests`. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 7172: `asan`
  252 s, 192 s, 283 s, 197 s, 480 s and 482 s, `ubsan` 255 s, 188 s,
  264 s, 195 s, 469 s and 474 s.
  The step of the answers of 2026-11-11 measured `host` in the same three
  parts: 381 s, 265 s and 305 s before the commit of T228, up to test
  7174, 381 s, 267 s and 303 s before its fix, 429 s, 266 s and 310 s
  before the commit of the cache of `anti test`, up to test 7176, 416 s,
  266 s and 305 s before the commit of the root of the debug map, 376 s,
  264 s and 304 s before the commit of T229, up to test 7177, and 371 s,
  263 s and 302 s before its fix. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 7175: `asan` 245 s, 186 s, 262 s,
  185 s, 445 s and 431 s, `ubsan` 249 s, 187 s, 258 s, 195 s, 472 s and
  463 s.
  The step of the answer to batch 6 of the same day measured `host` in
  the same three parts, up to test 7178: 376 s, 263 s and 298 s before
  the commit of T230, and 373 s, 264 s and 297 s before its fix. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7176: `asan` 247 s, 186 s, 263 s, 185 s, 445 s and 428 s, `ubsan`
  251 s, 187 s, 263 s, 197 s, 468 s and 454 s.
  The step of the text of the macOS SDK measured `host` in the same
  three parts, up to test 7178: 378 s, 263 s and 302 s before its
  commit. It ran each sanitizer suite in the six parts of `asan`, the
  last up to test 7176: `asan` 247 s, 191 s, 261 s, 187 s, 452 s and
  453 s, `ubsan` 254 s, 191 s, 262 s, 204 s, 470 s and 469 s.
  Batch 3a of the third phase of coverage measured `host` in the same
  three parts: 373 s, 262 s and 296 s before the commit of
  `sema_const.c`, up to test 7187, 377 s, 262 s and 297 s before the
  commit of T231, up to test 7190, 375 s, 260 s and 302 s before its fix,
  376 s, 261 s and 302 s before the commit of `sema_expr.c`, up to test
  7192, 380 s, 262 s and 301 s before the commit of T232 and T233, up to
  test 7195, 372 s, 263 s and 302 s before the fix of T232, 369 s, 261 s
  and 301 s before the fix of T233, 376 s, 264 s and 302 s before the
  commit of `sema_generic.c`, up to test 7199, 381 s, 267 s and 305 s
  before the commit of T234 and T235, up to test 7205, 381 s, 270 s and
  311 s before the fix of T234, 355 s, 269 s and 300 s before the fix of
  T235, and 377 s, 266 s and 300 s before the last commit. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 7203:
  `asan` 248 s, 187 s, 265 s, 187 s, 448 s and 435 s, `ubsan` 251 s,
  189 s, 262 s, 199 s, 474 s and 457 s.
  Batch 3b of the third phase of coverage measured `host` in the same
  three parts, up to test 7205: 375 s, 261 s and 296 s before the commit
  of `antl_read.c`, 378 s, 263 s and 296 s before the commit of
  `antl_read_ir.c`, 372 s, 264 s and 296 s before the commit of T236,
  378 s, 262 s and 295 s before its fix, and 379 s, 260 s and 297 s
  before the commit of `antl_tree.c`. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 7203: `asan` 247 s, 186 s,
  265 s, 188 s, 456 s and 432 s, `ubsan` 251 s, 188 s, 266 s, 197 s,
  475 s and 459 s.
  Batch 3c of the third phase of coverage measured `host` in the same
  three parts: 376 s, 261 s and 298 s before the commit of T237, up to
  test 7206, 379 s, 260 s and 295 s before its fix, 377 s, 260 s and
  296 s before the commit of `sema_escape.c`, up to test 7207, 380 s,
  263 s and 296 s before the commit of `whole.c`, and 378 s, 260 s and
  302 s before the commit of `whole_tables.c`. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 7205: `asan`
  247 s, 187 s, 266 s, 189 s, 451 s and 442 s, `ubsan` 251 s, 186 s,
  258 s, 196 s, 472 s and 470 s.
  Batch 3d of the third phase of coverage measured `host` in the same
  three parts: 391 s, 270 s and 339 s before the commit of T238, up to
  test 7210, 416 s, 265 s and 356 s before its fix, 385 s, 269 s and
  340 s before the commit of T239, up to test 7212, 363 s, 299 s and
  316 s before its fix, 375 s, 261 s and 311 s before the commit of
  `lower_place.c`, 381 s, 262 s and 296 s before the commit of `coff.c`,
  373 s, 259 s and 300 s before the commit of `llvm_emit_call.c`, 371 s,
  261 s and 306 s before the commit of `build.c`, up to test 7240,
  373 s, 260 s and 305 s before the commit of T240, up to test 7241, and
  372 s, 262 s and 307 s before its fix. It ran each sanitizer suite in
  the six parts of `asan`, the last up to test 7239: `asan` 248 s,
  185 s, 260 s, 180 s, 448 s and 447 s, `ubsan` 255 s, 190 s, 266 s,
  201 s, 473 s and 465 s.
  The step of the answer of 2026-11-12 measured `host` in the same three
  parts: 368 s, 256 s and 306 s before the commit of T241 to T243, up to
  test 7251, 370 s, 255 s and 304 s before the fix of T241, and 371 s,
  245 s and 309 s before the fix of T242. It ran each sanitizer suite in
  the six parts of `asan`, the last up to test 7249: `asan` 241 s,
  184 s, 261 s, 185 s, 454 s and 436 s, `ubsan` 248 s, 185 s, 260 s,
  194 s, 465 s and 470 s.
  The step of the second answer of 2026-11-12 measured `host` in the
  same three parts, up to test 7259: 396 s, 275 s and 364 s before the
  fix of T243. It ran each sanitizer suite in the six parts of `asan`,
  the last up to test 7257: `asan` 248 s, 186 s, 266 s, 189 s, 457 s
  and 435 s, `ubsan` 254 s, 189 s, 263 s, 199 s, 475 s and 471 s.
  The step of the tables of bases and the copies of generics measured
  `host` in the same three parts: 377 s, 264 s and 313 s before the
  commit of T244, up to test 7267, 354 s, 252 s and 304 s before its
  fix, 379 s, 265 s and 306 s before the commit of T245 and T246, up to
  test 7276, 360 s, 232 s and 308 s before the fix of T245, and 376 s,
  264 s and 305 s before the fix of T246. It ran each sanitizer suite in
  the six parts of `asan`, the last up to test 7274: `asan` 250 s,
  188 s, 266 s, 188 s, 455 s and 443 s, `ubsan` 253 s, 190 s, 267 s,
  200 s, 478 s and 463 s.
  The step of the digests of generics and the signatures of functions
  measured `host` in the same three parts, up to test 7288: 382 s, 266 s
  and 317 s before the commit of T247 to T251, and 386 s, 265 s and
  313 s before their fix. It ran each sanitizer suite in the six parts
  of `asan`, the last up to test 7286: `asan` 246 s, 187 s, 266 s,
  187 s, 457 s and 454 s, `ubsan` 256 s, 189 s, 264 s, 201 s, 469 s and
  511 s.
  Batch 3e of the third phase of coverage measured `host` in the same
  three parts: 390 s, 266 s and 357 s before the commit of
  `sema_index.c`, up to test 7289, 386 s, 268 s and 343 s before the
  commit of `sema_lock.c`, up to test 7295, and 386 s, 268 s and 355 s
  before the commit of `build.c`, up to test 7298. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 7296: `asan`
  270 s, 184 s, 267 s, 185 s, 454 s and 462 s, `ubsan` 297 s, 187 s,
  263 s, 197 s, 463 s and 482 s.
  Batch 3f of the third phase of coverage measured `host` in the same
  three parts: 381 s, 266 s and 306 s before the commit of T252, up to
  test 7301, 377 s, 265 s and 303 s before its fix, 377 s, 262 s and
  303 s before the commit of `lower_stmt.c`, 253 s, 176 s and 306 s
  before the commit of `lower_expr.c`, 374 s, 258 s and 306 s before the
  commit of T253 and T254, up to test 7307, 372 s, 258 s and 303 s
  before the commit of `platform.c`, and 308 s, 246 s and 300 s before
  the commit of the nested type. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 7305: `asan` 231 s, 119 s,
  241 s, 173 s, 461 s and 437 s, `ubsan` 288 s, 186 s, 259 s, 181 s,
  482 s and 467 s.
  The step of own parameters through function values measured `host` in
  the same three parts: 390 s, 267 s and 341 s before the commit of the
  refusal, up to test 7322, 392 s, 272 s and 346 s before the fix of
  T253, up to test 7325, and 403 s, 269 s and 337 s before the commit of
  T255, up to test 7328. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 7326: `asan` 270 s, 190 s, 269 s, 178 s,
  262 s and 516 s, `ubsan` 306 s, 190 s, 264 s, 186 s, 266 s and 527 s.
  The step of T255 and T256 measured `host` in the same three parts:
  388 s, 269 s and 314 s before the commit of T256, up to test 7331,
  387 s, 264 s and 315 s before the fix of T255, up to test 7335, and
  383 s, 265 s and 310 s before the fix of T256, up to test 7338. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7336: `asan` 267 s, 187 s, 264 s, 175 s, 256 s and 476 s, `ubsan`
  294 s, 188 s, 264 s, 185 s, 267 s and 510 s.
  Batch 3g of the third phase of coverage measured `host` in the same
  three parts: 386 s, 269 s and 312 s before the commit of
  `parser_stmt.c`, up to test 7355, 386 s, 266 s and 340 s before the
  commit of `types.c`, 384 s, 267 s and 354 s before the commit of
  `patterns.c`, and 396 s, 265 s and 315 s before the commit of
  `repo.c`, up to test 7361. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 7359: `asan` 273 s, 186 s,
  262 s, 173 s, 244 s and 524 s, `ubsan` 297 s, 190 s, 262 s, 178 s,
  261 s and 550 s.
  Batch 3h of the third phase of coverage measured `host` in the same
  three parts: 385 s, 264 s and 350 s before the commit of
  `sema_call.c`, up to test 7373, 384 s, 263 s and 342 s before the
  commit of T257, up to test 7376, 383 s, 262 s and 349 s before its
  fix, 382 s, 263 s and 341 s before the commit of `sema_uninit.c`, up
  to test 7380, 384 s, 263 s and 352 s before the commit of
  `parser_decl.c`, up to test 7393, 383 s, 265 s and 349 s before the
  commit of `lexer.c`, up to test 7403, and 383 s, 264 s and 346 s
  before the commit of `header.c`. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 7401: `asan` 276 s, 189 s,
  262 s, 172 s, 249 s and 518 s, `ubsan` 299 s, 187 s, 261 s, 178 s,
  257 s and 561 s. It then measured `host` in the same three parts:
  382 s, 265 s and 349 s before the commit of T258, up to test 7404,
  and 381 s, 264 s and 348 s before its fix. It ran each sanitizer
  suite in the six parts of `asan` again, the last up to test 7402:
  `asan` 273 s, 187 s, 262 s, 172 s, 251 s and 472 s, `ubsan` 289 s,
  187 s, 265 s, 181 s, 273 s and 516 s.
  Batch 3i of the third phase of coverage measured `host` in the same
  three parts: 385 s, 267 s and 335 s before the commit of `sema_free.c`
  and `sema_hash.c`, up to test 7411, 390 s, 273 s and 335 s before the
  commit of T259, up to test 7413, 391 s, 273 s and 346 s before its
  fix, 390 s, 273 s and 333 s before the commit of `atomic.c` and
  `llvm_emit.c`, and 391 s, 272 s and 334 s before the commit of
  `pattern.c`, `bindwrite.c` and `sema_safety.c`, up to test 7422. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7420: `asan` 272 s, 190 s, 264 s, 178 s, 262 s and 509 s, `ubsan`
  299 s, 192 s, 267 s, 180 s, 268 s and 543 s.
  Batch 3j of the third phase of coverage measured `host` in the same
  three parts: 387 s, 271 s and 332 s before the commit of `layout.c`,
  up to test 7431, 388 s, 275 s and 326 s before the commit of `check.c`
  and `cache.c`, up to test 7438, 384 s, 272 s and 310 s before the
  commit of `fault.c` and `platform_posix.c`, up to test 7442, and 395 s,
  272 s and 309 s before the commit of `sema_thread.c` and `lower_simd.c`,
  up to test 7453. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 7451: `asan` 266 s, 186 s, 266 s, 176 s,
  261 s and 484 s, `ubsan` 290 s, 187 s, 264 s, 181 s, 270 s and 532 s.
  Batch 3k of the third phase of coverage measured `host` in the same
  three parts: 374 s, 264 s and 312 s before the commit of T260, up to
  test 7462, 379 s, 262 s and 311 s before its fix, 378 s, 264 s and
  308 s before the commit of T261 and T262, up to test 7470, 378 s,
  264 s and 309 s before the fix of T262, 379 s, 263 s and 309 s before
  the fix of T261, 383 s, 265 s and 308 s before the commit of `sema.c`,
  `ast_dump.c` and `toml.c`, up to test 7475, and 381 s, 266 s and
  312 s before the commit of `lower_owning.c`, up to test 7478. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7476: `asan` 267 s, 187 s, 265 s, 178 s, 104 s and 575 s, `ubsan`
  289 s, 187 s, 263 s, 181 s, 104 s and 596 s.
  Batch 3l of the third phase of coverage measured `host` in the same
  three parts, up to test 7478: 391 s, 269 s and 345 s before the commit
  of T263, 380 s, 266 s and 318 s before its fix, 378 s, 267 s and
  308 s before the commit of T264, 379 s, 266 s and 311 s before its
  fix, and 382 s, 266 s and 347 s before the commit of the tests of
  four files. It ran each sanitizer suite in the six parts of `asan`,
  the last up to test 7476: `asan` 271 s, 187 s, 263 s, 174 s, 98 s and
  610 s, `ubsan` 299 s, 187 s, 261 s, 186 s, 101 s and 633 s.
  Batch 3m of the third phase of coverage measured `host` in the same
  three parts: 376 s, 266 s and 309 s before the commit of T265, up to
  test 7481, where `fmt_canonical` failed on the new program, and 373 s,
  264 s and 309 s once it stood in its canonical form, 374 s, 263 s and
  309 s before the commit of T266, up to test 7482, 375 s, 265 s and
  309 s before its fix, 372 s, 264 s and 309 s before the commit of the
  tests of four files, up to test 7493, and 372 s, 267 s and 310 s
  before the commit of the tests of three files, up to test 7499. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7497: `asan` 262 s, 184 s, 261 s, 176 s, 104 s and 579 s, `ubsan`
  281 s, 184 s, 264 s, 181 s, 107 s and 594 s.
  Batch 3n of the third phase of coverage measured `host` in the same
  three parts: 367 s, 263 s and 315 s before the commit of the tests of
  three files of the checker, up to test 7505, 375 s, 265 s and 312 s
  before the commit of the tests of four other files, up to test 7507,
  where `host_names` failed on the new case of `own_tools`, and 374 s,
  265 s and 319 s once the case named its suffix as the runner does. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7505: `asan` 264 s, 186 s, 266 s, 177 s, 105 s and 581 s, `ubsan`
  281 s, 187 s, 263 s, 183 s, 106 s and 612 s.
  The step of the answers of 2026-11-17 measured `host` in the same three
  parts, up to test 7510: 371 s, 265 s and 311 s before the fix of T265,
  where `note_claims` failed on the record of the answers, which ran
  again alone once the record was right, 373 s, 266 s and 312 s before
  the commit of T267, 373 s, 268 s and 309 s before its fix, and 372 s,
  268 s and 312 s before the commit of the order of a page of `anti doc`.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7508: `asan` 264 s, 185 s, 264 s, 176 s, 104 s and 580 s, `ubsan`
  275 s, 186 s, 260 s, 182 s, 106 s and 596 s.
  Batch 3o of the third phase of coverage measured `host` in the same
  three parts: 368 s, 264 s and 314 s before the commit of T268 to T273
  and of the tests of `regex.c`, up to test 7521, 372 s, 265 s and 311 s
  before the commit of T274 and T275, up to test 7523, 372 s, 265 s and
  311 s before the fix of T268, 373 s, 266 s and 310 s before that of
  T269, 374 s, 268 s and 314 s before that of T270, 373 s, 268 s and
  308 s before that of T271, 371 s, 267 s and 309 s before that of T272,
  369 s, 264 s and 308 s before that of T273, 368 s, 260 s and 308 s
  before that of T274, 368 s, 261 s and 311 s before that of T275,
  366 s, 261 s and 309 s before the commits of the tests of three files,
  up to test 7531, and 361 s, 265 s and 310 s before the commit of the
  tests of the fixes, up to test 7535. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 7533: `asan` 261 s, 184 s,
  261 s, 175 s, 104 s and 580 s, `ubsan` 267 s, 184 s, 259 s, 179 s,
  103 s and 599 s.
  Batch 3p of the third phase of coverage measured `host` in the same
  three parts: 364 s, 262 s and 317 s before the commits of the tests of
  four files and of T276 to T284, up to test 7559, 370 s, 265 s and
  306 s before the fix of T276, 368 s, 265 s and 308 s before that of
  T277, 368 s, 264 s and 306 s before the commit of T285, up to test
  7562, 367 s, 265 s and 333 s before its fix, 372 s, 266 s and 312 s
  before that of T278, 370 s, 267 s and 315 s before that of T279,
  373 s, 266 s and 308 s before that of T280, 371 s, 268 s and 335 s
  before that of T281, 377 s, 273 s and 321 s before that of T282,
  372 s, 271 s and 319 s before that of T283, up to test 7564, and
  379 s, 270 s and 315 s before that of T284. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 7562: `asan`
  265 s, 188 s, 263 s, 170 s, 105 s and 577 s, `ubsan` 272 s, 186 s,
  261 s, 181 s, 107 s and 599 s.
  Batch 3q of the third phase of coverage measured `host` in the same
  three parts, up to test 7577: 366 s, 264 s and 310 s before the
  commits of the tests of three files and of T286 to T288, 374 s, 268 s
  and 305 s before the fix of T286, 366 s, 267 s and 332 s before that of
  T287, 376 s, 275 s and 331 s before that of T288, and 376 s, 271 s and
  313 s before the commit of the test of a `switch` on an integer. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7575: `asan` 264 s, 184 s, 262 s, 174 s, 107 s and 588 s, `ubsan`
  272 s, 188 s, 261 s, 183 s, 106 s and 605 s.
  Batch 3r of the third phase of coverage measured `host` in the same
  three parts, up to test 7597: 319 s, 269 s and 312 s before the
  commits of the tests of six files and of T289, and 374 s, 269 s and
  311 s before its fix. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 7595: `asan` 261 s, 186 s, 266 s, 175 s,
  109 s and 586 s, `ubsan` 247 s, 188 s, 264 s, 182 s, 112 s and 608 s.
  Batch 3s of the third phase of coverage measured `host` in the same
  three parts, up to test 7603: 368 s, 265 s and 313 s before the
  commits of the tests of the generics of library files, and 375 s,
  265 s and 315 s before the commit of the tests of damaged files. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7601: `asan` 261 s, 184 s, 264 s, 176 s, 109 s and 587 s, `ubsan`
  247 s, 189 s, 264 s, 183 s, 111 s and 621 s.
  Batch 3t of the third phase of coverage measured `host` in the same
  three parts: 369 s, 265 s and 310 s before the commits of the tests of
  `pattern.c` and `sema_operator.c` and of T290, up to test 7620, 371 s,
  265 s and 311 s before the fix of T290 and the commit of T291, up to
  test 7623, and 370 s, 268 s and 315 s before the fix of T291. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7621: `asan` 261 s, 190 s, 269 s, 174 s, 109 s and 583 s, `ubsan`
  244 s, 185 s, 265 s, 181 s, 110 s and 608 s.
  Batch 3u of the third phase of coverage measured `host` in the same
  three parts, up to test 7623: 365 s, 240 s and 305 s before the
  commits of the tests of `antl_verify.c` and `whole.c`, 258 s, 246 s and
  310 s before the commit of T292, and 335 s, 202 s and 308 s before its
  fix. It ran each sanitizer suite in the six parts of `asan`, the last
  up to test 7621: `asan` 265 s, 185 s, 266 s, 175 s, 109 s and 587 s,
  `ubsan` 247 s, 188 s, 264 s, 182 s, 112 s and 607 s.
  Batch 3v of the third phase of coverage measured `host` in the same
  three parts, up to test 7694: 368 s, 272 s and 315 s before the
  commits of the tests of three files and of T293, where the two new
  programs leaked their texts under `--memory-checks`, and 252 s, 252 s
  and 308 s once they freed them, 374 s, 273 s and 315 s before the fix
  of T293, and 358 s, 269 s and 309 s before the commit of its fixture.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7692: `asan` 263 s, 185 s, 264 s, 173 s, 110 s and 586 s, `ubsan`
  234 s, 189 s, 267 s, 181 s, 114 s and 610 s.
  Batch 3w of the third phase of coverage measured `host` in the same
  three parts: 375 s, 270 s and 322 s before the commit of T294, up to
  test 7704, 374 s, 273 s and 322 s before its fix, where
  `header_sections` refused a declaration under the section of another
  file, and 372 s, 271 s and 317 s once it stood under `parser.c`, 372 s,
  271 s and 322 s with a unit test of a cut class body, up to test 7802,
  which `header_sections` refused as well, 318 s, 261 s and 320 s before
  the commits of the tests of six files of the parser and of T295 and
  T296, up to test 7814, 376 s, 273 s and 306 s before the fix of T295,
  378 s, 269 s and 323 s before that of T296, 356 s, 270 s and 309 s
  before the commit of five refusals, up to test 7819, and 373 s, 269 s
  and 324 s before the commit of four more, up to test 7823. It ran each
  sanitizer suite in the six parts of `asan` twice, the last part up to
  test 7817 and then up to test 7821: `asan` 259 s, 160 s, 211 s, 133 s,
  88 s and 369 s, then 261 s, 160 s, 212 s, 128 s, 87 s and 372 s,
  `ubsan` 244 s, 159 s, 210 s, 138 s, 90 s and 397 s, then 230 s, 161 s,
  213 s, 135 s, 89 s and 400 s.
  Batch 3x of the third phase of coverage measured `host` in the same
  three parts: 378 s, 269 s and 339 s before the fix of T297, up to test
  7824, where `fmt_canonical` failed on the new refusal, and 373 s, 258 s
  and 308 s once it stood in its canonical form, and 290 s, 261 s and
  330 s before the commit of the tests of three files, up to test 7842.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7840: `asan` 268 s, 187 s, 267 s, 174 s, 121 s and 602 s, `ubsan`
  253 s, 187 s, 269 s, 178 s, 124 s and 619 s.
  Batch 3y of the third phase of coverage measured `host` in the same
  three parts: 377 s, 274 s and 332 s before the commit of the tests of
  four files, up to test 7845. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 7843: `asan` 278 s, 188 s, 271 s,
  178 s, 121 s and 598 s, `ubsan` 223 s, 189 s, 267 s, 178 s, 122 s and
  608 s.
  Batch 3z of the third phase of coverage measured `host` in the same
  three parts: 377 s, 269 s and 341 s before the commit of T298, up to
  test 7846, 385 s, 276 s and 333 s before the commits of the tests of
  two files and of T299 and T300, up to test 7865, 395 s, 278 s and
  338 s before the fix of T298, 384 s, 303 s and 348 s before that of
  T299, and 383 s, 273 s and 334 s before that of T300. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 7863:
  `asan` 270 s, 187 s, 267 s, 172 s, 118 s and 600 s, `ubsan` 252 s,
  188 s, 270 s, 179 s, 122 s and 618 s.
  Batch 3aa of the third phase of coverage measured `host` in the same
  three parts, up to test 7871: 381 s, 273 s and 330 s before the commit
  of T301 to T303, 380 s, 274 s and 332 s before the fix of T301, 380 s,
  275 s and 327 s before that of T302, 384 s, 278 s and 340 s before
  that of T303, and 388 s, 276 s and 337 s before the commit of the
  tests of the file names. It ran each sanitizer suite in the six parts
  of `asan`, the last up to test 7869: `asan` 273 s, 188 s, 267 s,
  172 s, 119 s and 602 s, `ubsan` 270 s, 200 s, 275 s, 186 s, 129 s and
  626 s.
  Batch 3ab of the third phase of coverage measured `host` in the same
  three parts: 404 s, 319 s and 346 s before the commit of T304 to T308,
  up to test 7878, 399 s, 288 s and 348 s before the fix of T304, where
  `link_identity_macos-arm64` failed on the new runtime, and 401 s, 289 s
  and 342 s once its digest stood written, 403 s, 291 s and 352 s before
  that of T305, 405 s, 292 s and 354 s before that of T306, 404 s, 299 s
  and 348 s before that of T307, 404 s, 292 s and 349 s before that of
  T308, where `anti_build_message_fault_out_of_memory_in_the_manifest_reader`
  failed on the larger document, and 402 s, 294 s and 348 s once it named
  88 bytes, and 402 s, 292 s and 339 s before the commit of the tests of
  the sides of the readers, up to test 7883. It ran each sanitizer suite
  in the six parts of `asan`, the last up to test 7881: `asan` 285 s,
  200 s, 282 s, 181 s, 127 s and 606 s, `ubsan` 266 s, 198 s, 284 s,
  186 s, 129 s and 624 s.
  Batch 3ac of the third phase of coverage measured `host` in the same
  three parts: 404 s, 306 s and 359 s before the commit of T309 to T314,
  up to test 7890, 410 s, 292 s and 357 s before the fix of T309, 428 s,
  309 s and 366 s before that of T310, 408 s, 288 s and 305 s before that
  of T311, 419 s, 307 s and 359 s before that of T312, 417 s, 301 s and
  349 s before that of T313, 422 s, 300 s and 366 s before that of T314,
  up to test 7891, 425 s, 308 s and 367 s before the commit of T315 and
  T316, up to test 7892, 372 s, 274 s and 309 s before the fix of T315,
  429 s, 308 s and 360 s before the commit of the tests of the sides,
  up to test 7897, and 418 s, 306 s and 353 s before the commit of the
  tabs. It ran each sanitizer suite in the six parts of `asan`, the last
  up to test 7895: `asan` 285 s, 204 s, 285 s, 184 s, 130 s and 600 s,
  `ubsan` 284 s, 211 s, 293 s, 191 s, 131 s and 629 s.
  Batch 3ad of the third phase of coverage measured `host` in the same
  three parts, up to test 7925: 387 s, 283 s and 338 s before the commit
  of T317 to T332, 396 s, 287 s and 348 s before the fix of T317, 401 s,
  294 s and 341 s before that of T318, 404 s, 292 s and 339 s before
  that of T319, 391 s, 284 s and 340 s before that of T320, 389 s, 288 s
  and 350 s before that of T321, 420 s, 297 s and 339 s before that of
  T322, 380 s, 272 s and 328 s before that of T323, 374 s, 275 s and
  339 s before that of T324, 386 s, 274 s and 324 s before that of T325,
  378 s, 276 s and 326 s before that of T326, 376 s, 275 s and 337 s
  before that of T327, 377 s, 273 s and 339 s before that of T328,
  375 s, 273 s and 330 s before that of T329, 377 s, 273 s and 325 s
  before that of T330, 369 s, 271 s and 333 s before that of T331, and
  372 s, 273 s and 328 s before that of T332. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 7923: `asan`
  252 s, 187 s, 266 s, 170 s, 123 s and 606 s, `ubsan` 256 s, 189 s,
  271 s, 176 s, 127 s and 627 s.
  Batch 3ae of the third phase of coverage measured `host` in the same
  three parts: 386 s, 276 s and 342 s before the commit of T333 and
  T334, up to test 7927, 381 s, 274 s and 326 s before the commit of
  T335 to T345, up to test 7937, 369 s, 275 s and 328 s before the fix of
  T334, 377 s, 284 s and 332 s before that of T333, 396 s, 278 s and
  513 s before that of T335, 624 s, 304 s and 334 s before that of T336,
  379 s, 276 s and 349 s before that of T337, 349 s, 201 s and 340 s
  before that of T339, 379 s, 276 s and 355 s before that of T340,
  379 s, 301 s and 351 s before the commit of the two refusals, up to
  test 7939, 376 s, 271 s and 326 s before the commit of the list of
  `fmt_canonical`, and 371 s, 270 s and 326 s before the commit of the
  test of an item, up to test 7940. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 7938: `asan` 249 s, 182 s,
  266 s, 168 s, 120 s and 593 s, `ubsan` 254 s, 189 s, 263 s, 176 s,
  122 s and 618 s.
  Batch 3af of the third phase of coverage measured `host` in the same
  three parts: 367 s, 253 s and 311 s before the commit of T346 to T348,
  up to test 7945, 371 s, 271 s and 338 s before the commit of T349, up
  to test 7946, 369 s, 271 s and 324 s before its fix, 367 s, 274 s and
  334 s before that of T346, where `emit_identity` failed on the new
  signatures, which ran again alone once the manifest stood written, and
  374 s, 277 s and 345 s once the structural hash kept its spelling,
  374 s, 301 s and 342 s before that of T347, where `guide_examples`
  failed on an excerpt of the developers' guide, which ran again alone
  once the excerpt named the new constant, 377 s, 278 s and 428 s before
  that of T348, and 365 s, 279 s and 421 s before the commit of the test
  of the widths, up to test 7947. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 7945: `asan` 251 s, 187 s, 266 s,
  169 s, 121 s and 632 s, `ubsan` 263 s, 187 s, 267 s, 176 s, 123 s and
  656 s.
  The step of the answers of 2026-11-19 measured `host` in the same
  three parts: 396 s, 282 s and 443 s before the fix of T351, up to test
  7972, 398 s, 282 s and 423 s before that of T352, 391 s, 282 s and
  447 s before that of T353 and T354, 392 s, 280 s and 429 s before that
  of T341, 394 s, 278 s and 425 s before that of T342, 383 s, 272 s and
  405 s before that of T355, where `emit_identity` failed on the texts of
  the patterns, which ran again alone once the manifest stood written,
  375 s, 273 s and 414 s before that of T356, 372 s, 273 s and 414 s
  before that of T350, 375 s, 268 s and 363 s before the commit of item
  14, 373 s, 267 s and 372 s before the fix of T358, 376 s, 267 s and
  361 s before that of T359 and T360, 370 s, 271 s and 369 s before that
  of T361, T362 and I, up to test 7973, 370 s, 268 s and 359 s before
  that of T316, 366 s, 267 s and 357 s before that of T343 to T345, up
  to test 7975, 351 s, 267 s and 356 s before that of T338, where
  `file_headers` failed on a declaration without its comment, and 357 s
  for the third part once it had one, 373 s, 269 s and 362 s before the
  commit of C, up to test 7978, 369 s, 270 s and 356 s before that of E,
  371 s, 268 s and 349 s before that of F and G, up to test 7980, and
  374 s, 269 s and 359 s before that of H and J, up to test 7984. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  7982: `asan` 246 s, 179 s, 261 s, 164 s, 120 s and 604 s, `ubsan`
  256 s, 182 s, 259 s, 171 s, 121 s and 627 s.
  Batch 3ag of the third phase of coverage measured `host` in the same
  three parts: 212 s, 143 s and 350 s before the commit of T363 to T366,
  up to test 7989, where `emit_identity` failed on the new program and
  its variant for macos-x86_64 failed for T366, which ran again alone
  once the manifest stood written and the variant stood in the list,
  370 s, 271 s and 356 s before the fix of T363, where `unit_lower` and
  `dump_llvm_arith_macos-arm64` failed on the descriptors of the enums,
  373 s, 271 s and 356 s once both named them, and 373 s, 271 s and
  350 s before that of T364, where `link_identity_macos-arm64` failed on
  the new runtime, which ran again alone once its digest stood written.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 7987: `asan` 248 s, 181 s, 261 s, 165 s, 121 s and 620 s, `ubsan`
  256 s, 180 s, 261 s, 169 s, 122 s and 638 s.
  The step of the answers of 2026-11-20 measured `host` in the same
  three parts: 376 s, 273 s and 353 s before the commit of 4, up to test
  7989, where `note_claims` read the note of a function that the next
  commit renames, which ran again alone without it, 370 s, 273 s and
  358 s before the commit of 7, 375 s, 275 s and 357 s before that of 3,
  up to test 7990, 376 s, 274 s and 351 s before the commit of T367, up
  to test 7992, 375 s, 276 s and 358 s before its fix, 375 s, 275 s and
  350 s before the commit of T368, up to test 7994, where `emit_identity`
  failed on the new program, which ran again alone once the manifest
  stood written, 374 s, 273 s and 329 s before its fix, where
  `guide_examples` failed on a slot the fix wrote for every `alloc`, and
  374 s, 274 s and 435 s once it wrote one for a `construct` that may
  fail alone, 374 s, 273 s and 425 s before the commit of D, up to test
  7996, 374 s, 272 s and 396 s before that of 5, where `emit_identity`,
  `link_identity_macos-arm64` and `guide_examples` failed on the outputs
  it moves, 379 s, 273 s and 364 s before that of 1, where the pinned
  outputs it moves failed, each of which ran again alone once it stood
  written, and 379 s, 276 s and 438 s before the commit of the DESIGN of
  the trampolines. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 7994: `asan` 252 s, 184 s, 261 s, 162 s,
  121 s and 594 s, `ubsan` 256 s, 186 s, 263 s, 171 s, 126 s and 631 s.
  Batch 3ah of the third phase of coverage measured `host` in the same
  three parts: 378 s, 275 s and 429 s before the commit of T369 to T372,
  up to test 8007, where `fmt_canonical` failed on the six new programs,
  which ran again alone once they stood in their canonical form, 381 s,
  275 s and 352 s before the fix of T372, where `guide_examples` failed
  on the excerpt of the check of `n as Mode`, and 380 s, 273 s and 425 s
  once the test of the sign stood for an enum with a value of the top
  bit alone, 345 s for the first part before the fix of T369, where
  `program_eq_hash_agree` failed on a refusal of every closure in a
  tuple, 381 s, 275 s and 435 s once it was narrowed, where
  `error_expression_conversions` failed on a snapshot in a tuple, and
  380 s, 274 s and 404 s once the refusal held what outlives a capture
  alone, up to test 8010, 377 s, 274 s and 433 s before the commit of
  the tests of the calls through a capture, up to test 8016, and 379 s,
  274 s and 431 s before the commit of the tests of two more sides. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8014: `asan` 248 s, 181 s, 263 s, 166 s, 122 s and 623 s, `ubsan`
  255 s, 183 s, 263 s, 173 s, 128 s and 635 s.
  Batch 3ai of the third phase of coverage measured `host` in the same
  three parts, while other programs of the Mac ran: 512 s, 417 s and
  585 s before the commit of T373 to T375, up to test 8022, where
  `fmt_canonical` failed on two new programs and `raw_output` on three C
  files without `binary_stdio.h`, which passed alone once they stood
  right, 600 s, 415 s and 571 s before the fix of T374, 597 s, 413 s and
  556 s before the fix of T373, and 591 s, 413 s and 561 s before the
  commit of the tests of `lower_sync.c`, up to test 8028. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 8026:
  `asan` 380 s, 272 s, 367 s, 230 s, 172 s and 631 s, `ubsan` 375 s,
  267 s, 364 s, 235 s, 171 s and 667 s.
  The step of the answers of 2026-11-21 measured `host` in the same
  three parts, while `fseventsd` of the Mac ran beside it: 598 s, 419 s
  and 557 s before the fix of T366, up to test 8028, 590 s, 410 s and
  560 s before the commit of T376, up to test 8031, 589 s, 411 s and
  558 s before its fix, 586 s, 411 s and 542 s before the fix of T375,
  585 s, 411 s and 529 s before the commit of item 5, up to test 8032,
  582 s, 409 s and 519 s before the fix of T370 and T371, up to test
  8037, 584 s, 410 s and 515 s before the commit of item 3, up to test
  8039, and 588 s, 417 s and 517 s before the commit of T377, up to test
  8042. It ran each sanitizer suite in the six parts of `asan`, the last
  up to test 8040: `asan` 366 s, 263 s, 364 s, 230 s, 174 s and 620 s,
  `ubsan` 374 s, 255 s, 327 s, 204 s, 154 s and 649 s.
  Batch 3aj of the third phase of coverage measured `host` in the same
  three parts, while `fseventsd` of the Mac ran beside it: 602 s, 411 s
  and 517 s before the commit of the tests of the sides, up to test 8044,
  606 s, 409 s and 515 s before the commit of T378 to T381, up to test
  8050, 600 s, 412 s and 529 s before the fix of T378, 609 s, 416 s and
  517 s before that of T379, 609 s, 416 s and 518 s before that of T380,
  and 609 s, 415 s and 524 s before that of T381. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 8048: `asan`
  377 s, 269 s, 369 s, 237 s, 179 s and 674 s, `ubsan` 378 s, 265 s,
  308 s, 173 s, 128 s and 687 s.
  The step of the second set of answers of 2026-11-21 measured `host` in
  the same three parts: 395 s, 272 s and 376 s before the fix of T365, up
  to test 8054, where `emit_identity` failed on the moved texts,
  `fmt_canonical` on a new program and `header_sections` on a declaration
  of the next fix, each of which passed alone once it stood right, 400 s,
  276 s and 382 s before the fix of T377, up to test 8063, where
  `error_expression_conversions` failed on a snapshot that a tuple now
  owns, and 397 s, 275 s and 372 s once its case took a closure by
  reference, up to test 8064. It ran each sanitizer suite in the six parts
  of `asan`, the last up to test 8062: `asan` 253 s, 184 s, 262 s, 167 s,
  128 s and 635 s, `ubsan` 258 s, 184 s, 261 s, 171 s, 128 s and 646 s.
  Batch 3ak of the third phase of coverage measured `host` in the same
  three parts: 392 s, 277 s and 374 s before the commit of the tests of
  the sides, up to test 8070, 397 s, 276 s and 363 s before the commit of
  T382 and T383, up to test 8074, 391 s, 274 s and 369 s before the fix of
  T383, and 403 s, 279 s and 362 s before the commit of the tests of its
  sides, up to test 8075. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 8073: `asan` 247 s, 181 s, 266 s, 169 s,
  129 s and 607 s, `ubsan` 249 s, 181 s, 263 s, 172 s, 128 s and 627 s.
  Batch 3al of the third phase of coverage measured `host` in the same
  three parts: 390 s, 275 s and 367 s before the commit of the tests of
  the sides, up to test 8083. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 8081: `asan` 246 s, 182 s, 263 s,
  167 s, 126 s and 610 s, `ubsan` 252 s, 184 s, 263 s, 176 s, 130 s and
  633 s.
  Batch 3am of the third phase of coverage measured `host` in the same
  three parts: 392 s, 276 s and 369 s before the commit of the tests of
  the sides, up to test 8086, 391 s, 273 s and 376 s before the commit of
  T384 to T386, up to test 8095, 388 s, 273 s and 373 s before the fix of
  T384, and 397 s, 276 s and 377 s before the fix of T386. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 8093:
  `asan` 253 s, 183 s, 261 s, 168 s, 127 s and 635 s, `ubsan` 265 s,
  184 s, 262 s, 174 s, 132 s and 677 s.
  The step of the third set of answers of 2026-11-21 measured `host` in
  the same three parts: 395 s, 277 s and 374 s before the fix of T382, up
  to test 8098, 391 s, 279 s and 370 s before the commit of the delimiter
  row, and 385 s, 278 s and 364 s before the commit of T387, up to test
  8101. It ran each sanitizer suite in the six parts of `asan`, the last
  up to test 8099: `asan` 250 s, 181 s, 262 s, 171 s, 127 s and 624 s,
  `ubsan` 254 s, 182 s, 262 s, 175 s, 132 s and 649 s.
  Batch 3an of the third phase of coverage measured `host` in the same
  three parts, up to test 8114: 401 s, 282 s and 393 s before the commits
  of the tests of the sides and of T388 and T389, 390 s, 275 s and 378 s
  before the fix of T388, and 392 s, 275 s and 379 s before that of T389.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8112: `asan` 248 s, 180 s, 263 s, 173 s, 129 s and 628 s, `ubsan`
  256 s, 183 s, 264 s, 175 s, 133 s and 649 s.
  Batch 3ao of the third phase of coverage measured `host` in the same
  three parts: 386 s, 276 s and 378 s before the commit of the tests of
  the sides, up to test 8134, 385 s, 276 s and 367 s before the commit of
  T390, up to test 8135, and 383 s, 273 s and 373 s before its fix. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8133: `asan` 246 s, 181 s, 264 s, 169 s, 132 s and 616 s, `ubsan`
  253 s, 184 s, 265 s, 119 s, 94 s and 631 s.
  Batch 3ap of the third phase of coverage measured `host` in the same
  three parts: 383 s, 274 s and 378 s before the commit of the tests of
  the sides, up to test 8165, 342 s, 216 s and 359 s before the commit of
  T391 and T392, up to test 8168, 379 s, 273 s and 374 s before the fix
  of T391, 374 s, 264 s and 370 s before that of T392, 381 s, 273 s and
  377 s before the commit of three more sides, up to test 8173, and
  378 s, 271 s and 377 s before the commit of the test of two lines, up
  to test 8174. It ran each sanitizer suite in the six parts of `asan`,
  the last up to test 8172: `asan` 244 s, 179 s, 262 s, 170 s, 119 s and
  601 s, `ubsan` 255 s, 184 s, 271 s, 175 s, 138 s and 643 s.
  Batch 3aq of the third phase of coverage measured `host` in the same
  three parts: 379 s, 275 s and 379 s before the commit of the tests of
  the sides, up to test 8198, 382 s, 279 s and 375 s before the commit of
  T393 and T394, up to test 8205, 380 s, 278 s and 378 s before the fix
  of T393, 378 s, 275 s and 343 s before a first fix of T394, where 45
  tests failed on the defaults of fields of function type, 380 s, 278 s
  and 380 s before the commit of T395, up to test 8206, 381 s, 278 s and
  378 s before the fix of T394, 311 s, 271 s and 375 s before that of
  T395, where `emit_identity` failed on the moved texts, which ran again
  alone once the manifest stood written, and 376 s, 276 s and 370 s
  before the commit of eight more sides, up to test 8214. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 8212:
  `asan` 249 s, 180 s, 265 s, 166 s, 131 s and 614 s, `ubsan` 254 s,
  181 s, 267 s, 166 s, 140 s and 640 s.
  Batch 3ar of the third phase of coverage measured `host` in the same
  three parts: 382 s, 281 s and 394 s before the commit of the tests of
  the sides, up to test 8233. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 8231: `asan` 246 s, 180 s, 266 s,
  168 s, 131 s and 614 s, `ubsan` 254 s, 181 s, 265 s, 168 s, 101 s and
  636 s.
  Batch 3as of the third phase of coverage measured `host` in the same
  three parts: 388 s, 281 s and 394 s before the commit of T396 to T401,
  up to test 8268, 346 s, 212 s and 367 s before the fix of T396, 388 s,
  287 s and 406 s before that of T397, up to test 8271, where
  `std_sync_map` and `std_concurrent_map` failed in both modes on a `??`
  that copied a local, and 384 s for the first part once they copied it
  with `dup`, 389 s, 284 s and 404 s before that of T399, 381 s, 284 s
  and 407 s before that of T398, 362 s, 285 s and 397 s before that of
  T400, 362 s, 301 s and 405 s before that of T401, and 386 s, 283 s and
  415 s before the commit of the tests of the sides, up to test 8297. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8295: `asan` 252 s, 181 s, 266 s, 165 s, 130 s and 691 s, `ubsan`
  264 s, 187 s, 269 s, 165 s, 144 s and 732 s.
  Batch 3at of the third phase of coverage measured `host` in the same
  three parts: 386 s, 284 s and 401 s before the commit of T402 to T407,
  up to test 8310, 384 s, 284 s and 394 s before the fix of T402, 371 s,
  281 s and 392 s before that of T403, 377 s, 282 s and 394 s before that
  of T405, 376 s, 285 s and 403 s before that of T406, 377 s, 280 s and
  393 s before the commit of the tests of five sides, up to test 8317,
  and 377 s, 281 s and 397 s before the commit of two more, up to test
  8319. It ran each sanitizer suite in the six parts of `asan`, the last
  up to test 8317: `asan` 251 s, 181 s, 271 s, 165 s, 114 s and 629 s,
  `ubsan` 253 s, 163 s, 169 s, 106 s, 85 s and 668 s.
  Batch 3au of the third phase of coverage measured `host` in the same
  three parts, up to test 8327: 386 s, 281 s and 393 s before the commit
  of T408 to T412, 280 s, 272 s and 401 s before the fix of T408, where
  `emit_identity` failed on the moved chains, which ran again alone once
  the manifest stood written, 377 s, 280 s and 379 s before that of
  T409, 312 s, 250 s and 423 s before that of T410, and 377 s, 279 s and
  471 s before that of T411 and the commit of the tests of the sides. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8325: `asan` 249 s, 182 s, 267 s, 163 s, 114 s and 635 s, `ubsan`
  249 s, 182 s, 261 s, 106 s, 85 s and 660 s.
  Batch 3av of the third phase of coverage measured `host` in the same
  three parts: 381 s, 278 s and 473 s before the commit of T413 to T418,
  up to test 8345, 342 s, 235 s and 459 s before the fix of T413, 373 s,
  278 s and 475 s before that of T414, 299 s, 272 s and 425 s before that
  of T415, 375 s, 280 s and 478 s before that of T416, 376 s, 280 s and
  476 s before that of T417, 372 s, 280 s and 481 s before that of T418,
  377 s, 281 s and 456 s before the commit of the tests of the sides, up
  to test 8369, and 371 s, 282 s and 472 s before the commit of three more
  sides, up to test 8372. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 8370: `asan` 251 s, 180 s, 270 s, 165 s,
  113 s and 641 s, `ubsan` 258 s, 183 s, 268 s, 165 s, 126 s and 676 s.
  The step of the answers of 2026-11-23 measured `host` in the same three
  parts: 380 s, 284 s and 481 s before the fix of T412, up to test 8373,
  where `unit_modules` failed on the bytes of a library file it writes by
  hand, which passed alone once they named version 100, 390 s, 282 s and
  484 s before the commit of the marks of a field, up to test 8374,
  392 s, 285 s and 505 s before the fix of T385, up to test 8379, 393 s,
  286 s and 502 s before that of T387, up to test 8382, 364 s, 282 s and
  478 s before the commit of the lines of a table, up to test 8383,
  390 s, 283 s and 440 s before the commit of the Mutex, up to test 8387,
  393 s, 287 s and 451 s before the fix of T404, up to test 8389, and
  399 s, 295 s and 469 s before the close of T407, up to test 8395. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8393: `asan` 262 s, 184 s, 277 s, 177 s, 111 s and 743 s, `ubsan`
  270 s, 187 s, 274 s, 169 s, 119 s and 740 s.
  Batch 3aw of the third phase of coverage measured `host` in the same
  three parts: 418 s, 304 s and 467 s before the commit of T419 and
  T420, up to test 8401, where `fmt_canonical` failed on the four new
  programs, which passed alone once they stood in their canonical form,
  414 s, 298 s and 453 s before the fix of T419, 417 s, 302 s and 449 s
  before that of T420, 417 s, 308 s and 446 s before the commit of the
  tests of the sides, up to test 8404, and 416 s, 304 s and 460 s once
  it held two more, up to test 8407. It ran each sanitizer suite in the
  six parts of `asan`, the last up to test 8405: `asan` 269 s, 191 s,
  283 s, 173 s, 112 s and 711 s, `ubsan` 269 s, 192 s, 284 s, 175 s,
  123 s and 764 s, where `matrix_values_text_literals_dev` reached its
  limit of 60 s while `fseventsd` of the Mac ran beside it, and 754 s
  once the sixth part ran again.
  Batch 3ax of the third phase of coverage measured `host` in the same
  three parts: 453 s, 331 s and 598 s before the commit of T421 to T426,
  up to test 8426, 475 s, 297 s and 455 s before the fix of T421, 414 s,
  288 s and 409 s before that of T422, where `anti_bind_header` failed
  on the text of a `construct` that the fix left out, 387 s, 293 s and
  408 s once it kept it, 390 s, 285 s and 412 s before that of T423,
  387 s, 283 s and 408 s before a fix of T424, where `error_equality`
  failed on the refusal of `?[]int` that a provisional entry gives,
  387 s, 285 s and 406 s before the commit that closes T424, up to test
  8421, 323 s, 203 s and 336 s before the fix of T425, 388 s, 287 s and
  405 s before that of T426, 387 s, 286 s and 403 s before the commit of
  T427, up to test 8425, and 387 s, 295 s and 442 s before the commit of
  the tests of the sides, up to test 8436. It ran each sanitizer suite
  in the six parts of `asan`, the last up to test 8434: `asan` 258 s,
  186 s, 281 s, 171 s, 113 s and 707 s, `ubsan` 261 s, 182 s, 278 s,
  169 s, 121 s and 723 s.
  The step of the second set of answers of 2026-11-23 measured `host` in
  the same three parts, up to test 8436: 393 s, 293 s and 422 s before
  the commit of the base after `inherits`. It ran each sanitizer suite in
  the six parts of `asan`, the last up to test 8434: `asan` 261 s, 183 s,
  276 s, 171 s, 111 s and 715 s, `ubsan` 267 s, 186 s, 276 s, 167 s,
  117 s and 692 s.
  The step of the answers of 2026-11-24 measured `host` in the same three
  parts: 382 s, 288 s and 400 s before the fix of T427, up to test 8437,
  where `fmt_canonical` failed on the comment of a new refusal, which
  passed alone once it stood in its canonical form, 381 s, 283 s and
  401 s before the commit of T428, up to test 8440, 382 s, 286 s and
  409 s before its fix, 388 s, 284 s and 388 s before the commit of the
  abstract `construct`, up to test 8446, 240 s, 200 s and 369 s before
  a first build of the refused type argument, up to test 8450, where
  `error_sorted`, `error_handles` and `error_constraints` failed on a key
  without the generic, and 379 s, 284 s and 400 s once the key held it.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8448: `asan` 249 s, 180 s, 271 s, 168 s, 107 s and 642 s, `ubsan`
  249 s, 179 s, 271 s, 167 s, 116 s and 682 s.
  Batch 3ay of the third phase of coverage measured `host` in the same
  three parts: 382 s, 286 s and 394 s before the commit of T429, up to
  test 8456, 339 s, 213 s and 378 s before its fix, 378 s, 283 s and
  373 s before the commit of the tests of the sides, up to test 8472,
  and 380 s, 282 s and 412 s before the commit of the test of a match of
  a function, up to test 8475. It ran each sanitizer suite in the six
  parts of `asan`, the last up to test 8473: `asan` 243 s, 179 s, 272 s,
  168 s, 108 s and 640 s, `ubsan` 254 s, 181 s, 270 s, 169 s, 117 s and
  773 s.
  Batch 3az of the third phase of coverage measured `host` in the same
  three parts: 394 s, 295 s and 415 s before the commit of T430 to T432,
  up to test 8479, 376 s, 287 s and 409 s before the fix of T430, 375 s,
  285 s and 404 s before that of T431, and 380 s, 288 s and 404 s before
  the commit of the tests of the sides, up to test 8483. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 8481:
  `asan` 255 s, 191 s, 286 s, 170 s, 115 s and 647 s, `ubsan` 259 s,
  182 s, 275 s, 170 s, 116 s and 704 s.
  Batch 3ba of the third phase of coverage measured `host` in the same
  three parts: 381 s, 288 s and 418 s before the commit of T433, up to
  test 8487, where `fmt_canonical` failed on the comment of the new
  program, which passed alone once it stood in its canonical form, 380 s,
  286 s and 403 s before its fix, 385 s, 288 s and 442 s before the
  commit of the tests of the sides, up to test 8505, and 389 s, 289 s and
  434 s before the commit of the test of a pattern that names no copy, up
  to test 8506. It ran each sanitizer suite in the six parts of `asan`,
  the last up to test 8504: `asan` 258 s, 184 s, 272 s, 167 s, 107 s and
  725 s, `ubsan` 263 s, 187 s, 275 s, 168 s, 117 s and 710 s.
  Batch 3bb of the third phase of coverage measured `host` in the same
  three parts: 399 s, 295 s and 452 s before the commit of T434 to T438,
  up to test 8521, 387 s, 291 s and 452 s before the fix of T434, 383 s,
  291 s and 440 s before that of T435, 388 s, 292 s and 438 s before
  that of T436, 387 s, 292 s and 445 s before that of T437, 402 s, 296 s
  and 444 s before that of T438, 398 s, 294 s and 437 s before the
  commit of T439, up to test 8522, 396 s, 298 s and 454 s before its
  fix, 414 s, 295 s and 465 s before the commit of the tests of the
  sides, up to test 8542, and 375 s, 293 s and 462 s before the commit
  of the tests of more sides, up to test 8555. It ran each sanitizer
  suite in the six parts of `asan`, the last up to test 8553: `asan`
  261 s, 189 s, 282 s, 172 s, 112 s and 832 s, `ubsan` 266 s, 185 s,
  277 s, 167 s, 118 s and 732 s.
  Batch 3bc of the third phase of coverage measured `host` in the same
  three parts: 386 s, 287 s and 421 s before the commit of T440 and
  T441, up to test 8558, 383 s, 286 s and 423 s before the fix of T440,
  379 s, 288 s and 423 s before that of T441, 258 s, 204 s and 380 s
  before the commit of the tests of the sides, up to test 8574, 383 s,
  287 s and 423 s before the commit of the test of `alloc(T, n)`, up to
  test 8576, where `emit_identity` failed on the new program, which
  passed alone once the manifest stood written, and 388 s, 291 s and
  459 s before the commit of the test of a function without `self`. It
  ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8574: `asan` 260 s, 186 s, 293 s, 170 s, 112 s and 705 s, `ubsan`
  270 s, 188 s, 284 s, 174 s, 121 s and 767 s.
  Batch 3bd of the third phase of coverage measured `host` in the same
  three parts, up to test 8579: 406 s, 288 s and 450 s before the commit
  of T442 to T444, 398 s, 291 s and 454 s before the fix of T442, 407 s,
  292 s and 440 s before that of T443, 400 s, 290 s and 451 s before that
  of T444, and 398 s, 288 s and 466 s before the commit of the test of a
  relative source. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 8577: `asan` 254 s, 186 s, 280 s, 167 s,
  116 s and 790 s, `ubsan` 267 s, 187 s, 273 s, 164 s, 118 s and 737 s.
  The step of the selection of tests measured `host` in the same three
  parts: 391 s, 285 s and 434 s before the commit of the areas, up to test
  8581, and 390 s, 284 s and 433 s before the commit of the measured
  commit of coverage. It ran each sanitizer suite in the six parts of
  `asan`, the last up to test 8579: `asan` 250 s, 185 s, 275 s, 170 s,
  110 s and 684 s, `ubsan` 254 s, 182 s, 275 s, 167 s, 116 s and 726 s.
  The second step of the selection of tests measured `host` in the same
  three parts, up to test 8582: 406 s, 295 s and 423 s before the push. It
  ran each sanitizer suite in the six parts of `asan`, the last up to test
  8580: `asan` 256 s, 190 s, 277 s, 169 s, 112 s and 667 s, `ubsan` 255 s,
  185 s, 277 s, 168 s, 121 s and 706 s.
  `./c test changed` ran 128 tests in 37 s for a change of `src/antic/`
  alone, by answer 1 of "Answers of 2026-11-28", 603 in 58 s for the same
  with a new refusal of `tests/errors/` and its case, and 1138 tests in
  83 s for one of `src/anti/` alone. The removal of a line of
  `tests/known-failures.txt` selects 129 tests, and one of `docs/` alone
  no test in 0.1 s.
  Batch 3be of the third phase of coverage measured `host` in the same
  three parts, up to test 8596: 385 s, 283 s and 416 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8594: `asan` 247 s, 183 s, 278 s, 171 s, 111 s and 664 s, `ubsan`
  260 s, 186 s, 278 s, 171 s, 122 s and 731 s. `./c test changed` ran
  8585 tests in 1206 s for the commit of T445 to T447, whose change of
  `tests/runners/` selects every test, 295 in 48 s for the fix of T445,
  129 in 35 s for that of T446, 296 in 47 s for that of T447, 8593 in
  1074 s for the commit of the tests of the sides, again through
  `tests/runners/`, and 304 in 42 s for each of the two commits of the
  tests of the sides of the fixes.
  The third step of the selection of tests measured `host` in the same
  three parts, up to test 8596: 387 s, 285 s and 429 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8594: `asan` 251 s, 185 s, 274 s, 168 s, 112 s and 671 s, `ubsan`
  251 s, 183 s, 275 s, 168 s, 117 s and 694 s. `./c test changed` ran
  8596 tests in 1123 s for the commit of the selection, whose change of
  `tests/runners/` selects every test. It ran 129 tests in 52 s for a new
  `add_test` appended to `tests/CMakeLists.txt`, 129 in 52 s for a new
  call of `add_expect_test` appended likewise, and 8596 in 1127 s for one
  changed `add_test` line.
  Batch 3bf of the third phase of coverage measured `host` in the same
  three parts, up to test 8601: 374 s, 278 s and 408 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8599: `asan` 244 s, 182 s, 275 s, 168 s, 112 s and 670 s, `ubsan`
  250 s, 185 s, 274 s, 169 s, 118 s and 713 s. `./c test changed` ran
  650 tests in 60 s for the commit of the tests of `llvm_emit.c`, the
  loops of the cases it adds to among them, and 219 in 55 s for that of
  the tests of `ir.c`.
  Batch 3bg of the third phase of coverage measured `host` in the same
  three parts, up to test 8616: 375 s, 280 s and 406 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8614: `asan` 244 s, 182 s, 276 s, 168 s, 112 s and 667 s, `ubsan`
  250 s, 184 s, 275 s, 168 s, 118 s and 697 s. `./c test changed` ran
  2456 tests in 56 s for the commit of the tests of `parser_stmt.c`,
  whose new files of `tests/matrix/` select the loop of the matrix, 2459
  in 66 s for the commit of T448 to T450, 133 in 45 s for the fix of
  T448, 129 in 43 s for that of T449, 2460 in 52 s for that of T450 and
  2456 in 52 s for the commit of the test of a handler without its
  block.
  Batch 3bh of the third phase of coverage measured `host` in the same
  three parts, up to test 8633: 376 s, 280 s and 409 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8631: `asan` 246 s, 184 s, 276 s, 167 s, 113 s and 671 s, `ubsan`
  246 s, 184 s, 276 s, 167 s, 120 s and 691 s. `./c test changed` ran
  8631 tests in 1070 s for the commit of the tests of `cache.c`, whose
  change of `tests/runners/` selects every test, 2923 in 70 s for the
  commits of the tests of `parser.c` and of T451 and T452 together, 129
  in 42 s for the fix of T451, 129 in 37 s for that of T452, 2465 in
  51 s for the commit of the test of a `while` that took its `do`, 128
  in 42 s for that of an `import` on the line of a refused body and 459
  in 60 s for that of an archive that cannot be read.
  Batch 3bi of the third phase of coverage measured `host` in the same
  three parts, up to test 8652: 377 s, 283 s and 412 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8650: `asan` 245 s, 185 s, 276 s, 168 s, 113 s and 675 s, `ubsan`
  252 s, 186 s, 279 s, 167 s, 119 s and 706 s. `./c test changed` ran
  8642 tests in 1068 s for the commits of the tests of `parser_type.c`
  and `driver_search.c` together, whose change of `tests/runners/`
  selects every test, 8643 in 1060 s for that of a duplicate library
  file, whose new case it tied to no test, 8648 in 1079 s for the commit
  of T453 and T454, 8649 in 1076 s for the fix of T453 and 8649 in
  1074 s for that of T454, each through the skip list of
  `run_fmt_canonical.cmake`, 2472 in 53 s for the test of `??` in a type
  argument and 226 in 52 s for that of a framework two library files
  name.
  Batch 3bj of the third phase of coverage measured `host` in the same
  three parts, up to test 8655: 376 s, 280 s and 412 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8653: `asan` 246 s, 184 s, 276 s, 167 s, 113 s and 673 s, `ubsan`
  252 s, 185 s, 276 s, 166 s, 120 s and 699 s. `./c test changed` ran
  380 tests in 56 s for the commit of the tests of `jsontree.c`, 381 in
  52 s for that of T455 and 1163 in 67 s for its fix.
  Batch 3bk of the third phase of coverage measured `host` in the same
  three parts, up to test 8660: 391 s, 287 s and 440 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8658: `asan` 250 s, 186 s, 280 s, 164 s, 112 s and 681 s, `ubsan`
  260 s, 184 s, 279 s, 165 s, 117 s and 707 s. `./c test changed` ran
  214 tests in 54 s for the commit of the tests of `fs.c`, 2473 in 52 s
  for that of T456, whose new files of `tests/matrix/` select the loop of
  the matrix, and 132 in 45 s for its fix.
  Batch 3bl of the third phase of coverage measured `host` in the same
  three parts, up to test 8674: 378 s, 280 s and 422 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8672: `asan` 248 s, 185 s, 279 s, 168 s, 112 s and 675 s, `ubsan`
  257 s, 188 s, 278 s, 167 s, 120 s and 709 s. `./c test changed` ran
  705 tests in 76 s for the commit of the tests of the providers, once
  the manifest of `emit_identity` held the new program, 128 in 35 s for
  that of T457, 128 in 38 s for its fix, 8668 in 1114 s for the test of
  the names of enums, whose change of `tests/runners/` selects every
  test, 208 in 47 s for the commit of more sides, 206 in 43 s for that
  of T458, 207 in 41 s for its fix and 242 in 59 s for the commit of the
  second chain of providers.
  Batch 3bm of the third phase of coverage measured `host` in the same
  three parts, up to test 8675: 379 s, 280 s and 423 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8673: `asan` 245 s, 184 s, 280 s, 167 s, 112 s and 674 s, `ubsan`
  252 s, 188 s, 279 s, 166 s, 118 s and 701 s. `./c test changed` ran
  215 tests in 51 s for the commit of T459, the 128 of the areas and the
  87 that its new module of `tests/anti-test/` names, and 128 in 34 s for
  that of the names of an SDK.
  Batch 3bn of the third phase of coverage measured `host` in the same
  three parts, up to test 8678: 385 s, 284 s and 422 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8676: `asan` 253 s, 186 s, 279 s, 163 s, 113 s and 708 s, `ubsan`
  261 s, 186 s, 278 s, 162 s, 120 s and 745 s. `./c test changed` ran
  8676 tests in 1148 s for the commit of T460 and 8677 in 1114 s for that
  of the key under T460, whose change of `tests/runners/` selects every
  test, and 667 in 31 s for the test of a frame under `-g`, the 128 of
  the areas and the 539 of the loop of `tests/errors/`.
  The step of the answers of 2026-11-29 measured `host` in the same three
  parts, up to test 8696: 373 s, 278 s and 494 s before the push. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  8694: `asan` 245 s, 183 s, 280 s, 165 s, 111 s and 683 s, `ubsan`
  253 s, 185 s, 280 s, 165 s, 117 s and 702 s. `./c test changed` ran 206
  tests in 42 s for the commit of `text.slice`, 8679 in 1088 s for that
  of the lists of faults, whose `set_property` line selects every test,
  where `emit_identity` failed on the texts `text.slice` moved, which
  passed alone once the manifest stood written, 2480 in 58 s for that of
  item 1, 2480 in 53 s for that of T461, 133 in 45 s for its fix, 8688
  in 1080 s for the fix of T432, through a line of a loop of
  `foreach(name IN ITEMS)`, where `error_regex_damaged`, `guide_examples`
  and `emit_identity` failed on the new parameter and passed alone once
  the fixture, the excerpt and the manifest stood right, 8689 in 1175 s
  for item 5, whose case of a loop ties to no test, 243 in 66 s for item
  4, 2476 in 54 s for item 7, 242 in 59 s for item 8, 242 in 57 s for
  item 9, 2486 in 67 s for the outputs that items 7 and 9 moved, 8698 in
  1092 s for the list of the second test of T459, through
  `tests/runners/`, where 11 tests failed on those outputs, 216 in 61 s
  for the list of T462, 1166 in 72 s for its fix, 130 in 44 s for the
  fix of T459, 8693 in 1177 s for that of T460, through
  `tests/runners/`, where three tests failed on the new line and the new
  source and passed alone once they held both, and 8696 in 1176 s for
  item 12, whose change of `antic_library_files` selects every test.
  Batch 3bo of the third phase of coverage measured `host` in the same
  three parts, up to test 8702: 382 s, 282 s and 502 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8700: `asan` 247 s, 185 s, 278 s, 166 s, 111 s and 671 s, `ubsan`
  255 s, 185 s, 278 s, 165 s, 118 s and 743 s. `./c test changed` ran 327
  tests in 56 s for the commit of T463, 1169 in 74 s for its fix, 238 in
  48 s for the commit of T464, 1170 in 66 s for a first build of its fix,
  where the listed case failed, since it gave the source no root and
  passed once it took `-I src`, 1170 in 65 s for the fix, 255 in 53 s for
  the commit of the tests of the sides and 247 in 53 s for that of a
  second source that does not parse.
  Batch 3bp of the third phase of coverage measured `host` in the same
  three parts, up to test 8705: 385 s, 285 s and 535 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8703: `asan` 253 s, 188 s, 281 s, 163 s, 112 s and 738 s, `ubsan`
  265 s, 186 s, 280 s, 165 s, 118 s and 703 s. `./c test changed` ran
  8704 tests in 1219 s for the commit of T465, whose change of
  `tests/runners/` selects every test, 1174 in 73 s for its fix and 287
  in 54 s for the commit of the tests of the sides.
  Batch 3bq of the third phase of coverage measured `host` in the same
  three parts, up to test 8711: 383 s, 281 s and 503 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8709: `asan` 257 s, 186 s, 286 s, 167 s, 112 s and 676 s, `ubsan`
  257 s, 184 s, 282 s, 167 s, 120 s and 709 s. `./c test changed` ran 441
  tests in 58 s for the commit of T466 and T467, 1179 in 66 s for the fix
  of T466, 1179 in 55 s for that of T467 and 385 in 53 s for the commit
  of the tests of the sides.
  The step of the symbols of nested aggregates measured `host` in the
  same three parts, up to test 8719: 390 s, 282 s and 502 s before the
  push, where a first run failed `antl_scale` and `antl_generic` on the
  version byte of their listings, which passed once a commit wrote them.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8717: `asan` 251 s, 186 s, 282 s, 167 s, 112 s and 693 s, `ubsan`
  258 s, 188 s, 285 s, 114 s, 173 s and 757 s. `./c test changed` ran
  8719 tests in 1205 s for the commit of T468, whose change of a line of
  `antic_library_files` selects every test, 138 in 35 s for its fix, the
  128 of the areas and the 10 of the lines of T468, and 223 in 42 s for
  the commit of the listings.
  Batch 3br of the third phase of coverage measured `host` in the same
  three parts, up to test 8732: 395 s, 285 s and 520 s before the push,
  where `note_claims` failed on the note of the batch, written while the
  third part ran, which passed alone once the note stood right. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  8730: `asan` 254 s, 187 s, 286 s, 170 s, 116 s and 681 s, `ubsan`
  254 s, 186 s, 278 s, 165 s, 119 s and 708 s. `./c test changed` ran
  2576 tests in 69 s for the commit of the tests of the sides, the 128 of
  the areas and 2448 that its new files of `tests/matrix/`, its trap and
  its cases select.
  Batch 3bs of the third phase of coverage measured `host` in the same
  three parts, up to test 8734: 388 s, 286 s and 521 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8732: `asan` 250 s, 190 s, 398 s, 175 s, 129 s and 705 s, `ubsan`
  253 s, 191 s, 283 s, 168 s, 118 s and 714 s. `./c test changed` ran
  8733 tests in 1200 s for the commit of the test of `--trace` before the
  source and 8734 in 1184 s for that of T469, whose change of
  `tests/runners/` selects every test.
  Batch 3bt of the third phase of coverage measured `host` in the same
  three parts, up to test 8735: 387 s, 281 s and 498 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8733: `asan` 150 s, 119 s, 172 s, 110 s, 77 s and 678 s, `ubsan`
  255 s, 187 s, 282 s, 167 s, 119 s and 688 s. `./c test changed` ran
  464 tests in 49 s for the commit of the tests of the sides, the 128 of
  the areas and 336 that its unit test and its case name or register.
  Batch 3bu of the third phase of coverage measured `host` in the same
  three parts, up to test 8735: 387 s, 278 s and 498 s before the push.
  It ran each sanitizer suite in the six parts of `asan`, the last up to
  test 8733: `asan` 251 s, 169 s, 175 s, 109 s, 76 s and 681 s, `ubsan`
  226 s, 167 s, 246 s, 162 s, 117 s and 702 s. It changed no code and no
  test, so no commit ran `./c test changed`.
  The step of the answers of 2026-12-01 measured `host` in the same three
  parts, up to test 8738: 385 s, 286 s and 487 s before the push. It ran
  each sanitizer suite in the six parts of `asan`, the last up to test
  8736: `asan` 246 s, 185 s, 279 s, 165 s, 115 s and 693 s, `ubsan`
  263 s, 190 s, 283 s, 167 s, 118 s and 741 s. `./c test changed` ran
  8738 tests in 1165 s for the commit of the tests of T469, whose change
  of `tests/runners/` selects every test, and 132 in 45 s for its fix,
  the 128 of the areas and the four of the lines of T469.
  The steps M1 and M2 of sprint 2 of v2 measured `host` once for the pair,
  in the same three parts, up to test 8746: 385 s, 277 s and 533 s before
  the push. They ran each sanitizer suite in the six parts of `asan`, the
  last up to test 8744: `asan` 380 s, 238 s, 286 s, 164 s, 112 s and 689 s,
  `ubsan` 248 s, 184 s, 279 s, 164 s, 117 s and 713 s. `./c test changed`
  ran while the two coders worked side by side, and each change of
  `tests/runners/` selected every test. M1 ran 8740 tests in 1866 s, where
  `raw_output` failed on the new runner, 8740 in 1958 s once it compared
  files, and 8740 in 1890 s for the changes after the review. M2 ran 8742
  in 1929 s, where `source_tree` failed on a runner that was not staged and
  passed once it was, 8744 in 1906 s for the guard and 8744 in 1872 s for
  the changes after the review.
  The step D1 of sprint 2 of v2 measured `host` in the same three parts, up
  to test 8606: 384 s, 272 s and 427 s before the push. It ran each
  sanitizer suite in the six parts of `asan`, the last up to test 8604:
  `asan` 245 s, 175 s, 276 s, 169 s, 112 s and 667 s, `ubsan` 254 s, 176 s,
  272 s, 170 s, 116 s and 685 s. `./c test changed` ran beside another
  coder: 8637 tests in 1450 s for the deletion of plugins, where
  `anti_check` and `guide_examples` failed on a pinned count and on
  excerpts, which passed once they stood right, 8597 in 1109 s for that of
  injection, 229 in 33 s for the commit of T470, 132 in 30 s for its fix,
  8606 in 1221 s for the changes after the review and 8606 in 1463 s for the
  rule that removes a runtime archive.
  The steps M4, D3 and D2 of sprint 2 of v2 measured `host` once for the
  three, in the same three parts, up to test 8195: 353 s, 276 s and 364 s
  before the push. They ran each sanitizer suite in the six parts of `asan`,
  the last up to test 8193: `asan` 241 s, 172 s, 262 s, 172 s, 129 s and
  574 s, `ubsan` 246 s, 174 s, 261 s, 173 s, 132 s and 590 s. `./c test
  changed` ran beside another coder. M4 ran 8606 tests in 2168 s and 8606 in
  1702 s for the changes after the review. D3 ran 8468 in 1349 s for the
  deletion of simd, 8433 in 1503 s for that of `f16`, 8365 in 1350 s for that
  of the flags form, saturation, `mul_high` and `<<%`, 2385 in 55 s for the
  commit of T472, 131 in 86 s for its fix, 8370 in 1429 s for the changes
  after the review and 224 in 49 s for the float literal of the dump. D2 ran
  8523 in 2247 s for the deletion of hooks and tracing, 8484 in 1255 s for
  that of reflection, 8432 in 1641 s for the cut of the runtime configuration
  and 8195 in 1838 s for the changes after the review and the rebase.
  The steps D4 and D5 of sprint 2 of v2 measured `host` once for the pair,
  in the same three parts, up to test 7967: 354 s, 274 s and 346 s before
  the push. They ran each sanitizer suite in the six parts of `asan`, the
  last up to test 7965: `asan` 238 s, 175 s, 260 s, 167 s, 119 s and 561 s,
  `ubsan` 244 s, 175 s, 262 s, 169 s, 120 s and 575 s. `./c test changed`
  ran beside another coder. D4 ran 8290 tests in 1234 s for the deletion of
  `use-after-free`, 8196 in 1528 s for that of `uninitialized-read` and
  `index-out-of-range`, 8179 in 1483 s for that of `exponential-pattern`,
  8172 in 1867 s for that of `unchecked`, 8177 in 1780 s for the commit of
  T473 to T475, 129 in 41 s for the fix of T473, 129 in 32 s for that of
  T474, 8005 in 1349 s for the changes after the review and the rebase, 128
  in 33 s for the fix of T476, 129 in 30 s for that of T477, 127 in 35 s for
  the lazy repeat and 2270 in 54 s for the commit of T478. D5 ran 8159 in
  2012 s for the deletion of the doc warnings, 8155 in 1824 s for that of the
  developer notes, 8155 in 1794 s for that of `fixtures`, 8142 in 1465 s for
  that of `--probe` and `--header`, where a first run failed four
  `fault_json_*` cases on moved allocation counts, 8155 in 1834 s for the
  changes after the review and 7967 in 2077 s after the rebase.
  The steps D6 and D7 of sprint 2 of v2 measured `host` once for the pair,
  in the same three parts, up to test 7535: 352 s, 253 s and 310 s before
  the push. They ran each sanitizer suite in the six parts of `asan`, the
  last up to test 7533: `asan` 228 s, 173 s, 259 s, 164 s, 240 s and 405 s,
  `ubsan` 234 s, 173 s, 259 s, 169 s, 247 s and 430 s. `./c test changed`
  ran beside another coder. D6 ran 8175 tests in 1966 s for the deletion of
  `anti.log`, `anti.config` and `anti.toml`, where eight tests failed on
  pinned counts and texts, which passed once they stood right, 8108 in
  1419 s for that of the collection modules, 8098 in 1775 s for that of
  `HashMap`, `HashSet` and `BitSet` and 7873 in 1576 s after the review and
  the rebase. D7 ran 7964 in 2493 s for the deletion of the thread-safe
  collections, where two tests failed on a pinned count and a digest, 7883
  in 1433 s for that of the lock order, 7866 in 1398 s for that of the mark
  `concurrent`, 7726 in 1763 s for that of the thread-safe classes, 7667 in
  899 s for that of `Mutex` and `sync`, 2587 in 89 s for that of atomic
  locals, 2140 in 57 s for the commit of T500, 7665 in 1550 s for the tidying,
  7533 in 1385 s after the rebase and 7535 in 1228 s after the review.
  The steps D10 and D8 of sprint 2 of v2 measured `host` once for the pair,
  in the same three parts, up to test 7086: 358 s, 258 s and 328 s before
  the push. They ran each sanitizer suite in the six parts of `asan`, the
  last up to test 7084: `asan` 234 s, 178 s, 248 s, 172 s, 407 s and 368 s,
  `ubsan` 237 s, 179 s, 249 s, 182 s, 402 s and 371 s. `./c test changed`
  ran beside another coder. D10 ran 7858 tests in 1732 s for the deletion of
  `fallthrough`, 7672 in 1379 s for that of `do while`, 2338 in about 200 s
  for that of `x in lo..hi`, 3682 in 248 s for that of `?.`, 7790 in 908 s
  for that of `catch none`, where three tests failed on a leftover `in`,
  7397 in 1454 s for that of `try` blocks, where an example of the guide
  failed, 3695 in 530 s for that of `undo`, 7355 in 1590 s for that of the
  guards of `catch` on a pointer, where one test failed on a leftover
  `catch`, each of which passed once its commit held the fix, 2092 in 70 s
  for the commit of T520, 132 in 56 s for its fix, 7358 in 2126 s on the
  final code and 7358 in 1689 s after the review. D8 ran 7424 in 1285 s for
  the deletion of channels and `select`, where 24 tests failed on expected
  files and leftover channels, which passed once they stood right, 7257 in
  1422 s for that of `parallel`, `dispatch` and `join`, where 740 tests
  found no `cmake` while Homebrew replaced it and passed after, 7257 in
  1265 s on the final code, 7262 in 1261 s after the review, 7086 in 1180 s
  after the rebase on D10 and 129 in 50 s for the stray `break` of the
  rebase.
  The steps D9 and D11 of sprint 2 of v2 measured `host` once for the pair,
  in the same three parts, up to test 6716: 369 s, 255 s and 318 s before
  the push. They ran each sanitizer suite in the six parts of `asan`, the
  last up to test 6714: `asan` 236 s, 183 s, 247 s, 236 s, 293 s and 314 s,
  `ubsan` 233 s, 184 s, 244 s, 246 s, 314 s and 346 s. `./c test changed`
  ran beside another coder. D9 ran 7289 tests for the deletion of nested
  types, where 12 failed and passed once they stood right, 7019 in 986 s
  after the rebase, where `fmt_canonical` failed on two programs that
  passed once they stood in their canonical form, 6875 in 844 s for that of
  variants, 6877 in 1460 s after the review, where `spec_rules_named`
  failed until two rules left the open list, 128 in 36 s for that commit,
  6879 in 1358 s after the second review, where a refusal past the count
  limit of copies reached its 60 s and was dropped, and 6878 in 1578 s on
  the final code. D11 ran 7078 in 1576 s for the deletion of `Shared`, where
  `emit_identity` failed, 7077 in 968 s for that of `transient`, where three
  tests failed, each of which passed once it stood right, 6972 in 892 s and
  6972 in 1434 s for that of `snapshot fn`, `own fn` and `keep own`, 6921 in
  1588 s for that of `lent`, 6714 in 826 s after the rebase on D9, 128 and
  99 in 60 s and 1120 and 1678 in 150 s for the first changes after the
  review, 6716 in 1567 s for the next two, where `note_claims_runner`
  failed and passed once its list stood right, 128 in 38 s for the check
  of the place of a walk and 6716 in 840 s on the final code.
  The steps M3 and B2 of sprint 2 of v2 measured `host` once for the pair,
  in the same three parts, up to test 6764: 359 s, 250 s and 298 s before
  the push. They ran each sanitizer suite in the six parts of `asan`, the
  last up to test 6762: `asan` 234 s, 182 s, 255 s, 244 s, 308 s and 348 s,
  `ubsan` 240 s, 182 s, 262 s, 302 s, 362 s and 421 s, 1769 s in all, close
  to its limit of 30 minutes. `./c test changed` ran beside another coder.
  M3 ran 1188 tests in 72 s and 8774 in 1681 s for the memory checks in
  `anti run` and `anti test`, 1217 in 61 s and 8799 in 1562 s for the
  changes after the review, where two `flow_defer_that_never_returns_*`
  programs failed and passed once fixed, 8665 in 2053 s after a first
  rebase, where two `clib_bundle_*` tests failed and passed once fixed,
  8665 in 1614 s on that code and 6775 in 1320 s after the rebase on D11.
  B2 ran 6896 in 1029 s for module variables, 6858 in 1566 s for the
  deletion of singletons, where `file_headers` failed on a field without
  its comment and passed once it had one, and 6764 in 831 s after the
  review and the rebase on M3.
  The steps D12a and B4a of sprint 2 of v2 measured `host` once for the
  pair, in the same three parts, up to test 6714: 364 s, 253 s and 340 s
  before the push. They ran each sanitizer suite in the six parts of
  `asan`, the last up to test 6712: `asan` 249 s, 183 s, 249 s, 254 s,
  348 s and 382 s, `ubsan` 240 s, 180 s, 247 s, 254 s, 319 s and 432 s,
  1672 s in all. `./c test changed` ran beside another coder. D12a ran
  6663 tests in 952 s for the deletion of `take`, of the delete of `=` into
  an `own` field and of `dup` and `destroy` outside generic code, 6656 in
  897 s before the rebase on B2 and 6649 in 1834 s after it, where a copy
  case reached its 60 s beside other runs and passed alone in 4 s, 6658 in
  1299 s for the commits after the review, where `emit_identity` failed and
  passed once its manifest stood written, and 6660 in 1126 s on the final
  code. B4a ran 6780 in 1133 s for the bodies of structs and enums and the
  deletion of bound functions, 6679 in 1344 s after the rebase on D12a,
  6708 in 1095 s after the first review and 6712 in 1045 s on the final
  code.
  A suite past its limit gets
  faster tests, never fewer: see
  "Repository layout" in `docs/decisions.md`.
- Every comment and every `.md` file follows the docs-style rules of
  `tools/docs-style/rules.md`. The checker reads `.md` files alone. Run `python3 tools/docs-style/check_docs.py <files>`
  on the `.md` files before committing, read its exit status without a pipe,
  and fix every finding. The configure step installs `tools/hooks/pre-commit`,
  which runs the checker on the staged `.md` files and refuses a commit with a
  finding. Comments in source and CMake files follow the rules
  for comments without the checker. The tool output under `docs/audit/data/`
  stays as the tools wrote it. The copy under `tools/` is pinned on purpose, so
  the rules do not change when the skill it came from syncs.
- No CI. Anti runs no GitHub workflow, and the test `no_workflows` refuses
  any file under `.github/workflows/`. Every suite runs on the development
  Mac and on the two VMs of `docs/vm-setup.md`.
- One commit per logical change, and no pull requests. On this branch the
  coordinating session pushes to `origin/v2` after every merged step, and a
  coder never pushes.
- The feature freeze of v1 gives way to the specification on this branch.
  antic, anti, the runtime and the standard library get what
  `docs/v2-spec.md` states, and no feature, module, option or command beyond
  it.
- The gap procedure. Where `docs/v2-spec.md` is silent, take the smallest
  option that keeps every struct C layout and the IR free of sizes. Record
  one `[provisional]` line under "## Provisional" of `docs/v2-decisions.md`
  with its reason, and continue.
  Questions go in the report at the end of the session and nowhere else.
- A `[provisional]` entry is a decision made by a session that Eddie has not
  reviewed yet. It is binding until Eddie changes it. Nothing is ever removed,
  disabled or narrowed because it is provisional. Provisional entries are
  reviewed by Eddie in batches, and a review either removes the tag or changes
  the entry. No other action follows from the tag.
- Never two calls that emit code or have side effects in one argument list.
  Bind each to a local first. C leaves the order of the arguments unspecified.
  antic built by clang for Windows emitted another program when a call in
  lower.c passed two of them. The test `emit_identity` compares the output with
  the Mac's.
- Every session ends with a report in `docs/reports/<date>-<subject>.md`.

## Distribution

The target stands under "Binary distribution" in `docs/decisions.md`.

- Building Anti takes the pinned toolchain under `build/deps/`, clang included, on
  every host. Using Anti takes the pinned LLVM tools that travel inside every
  package. No C compiler ships, and no user needs one.
- Six packages, one per platform, each complete on its own. Each holds antic and
  anti with the pinned LLVM tools beside them in `bin/`, and the standard library.
  It also holds the runtime of
  all six targets with its bitcode of full LTO, and the native libraries and their
  headers. mimalloc, the C allocator of every program of musl, stands beside the
  runtime of each Linux level. The sysroots of every target, the licence texts and the record of their upstream sources complete it. Nothing is downloaded at install time or later. One package builds for all
  six targets with no network. Apple's frameworks are the one thing a package lacks.
- antic and anti use only what is in the package. The two exceptions are
  `antic --linker platform` and `anti bind --clang`, which a user asks for by name
  to work with the user's own C world. Building programs never needs either.
- The installers download the package, `SHA256SUMS` and `SHA256SUMS.sig`, check
  the signature and the digest, unpack, run `antic --version` and `anti --version`
  of the package and put the two on the path. They run no CMake and lay out no
  sysroot, and the package carries no script or pin for them.
- A change that makes a package depend on something outside it, or on a tool of the
  host, is refused like a warning.

## Context and budget

- Read what the task needs. Name sections, not documents: "Tables and dispatch" in
  docs/anti-object-model.md, not the whole file. Never reread a file already in the
  context.
- Do not narrate. No summaries of what you are about to do, no restating of the
  task, no lists of what you read. Say what changed and what failed, in one line
  each, and only when a step completes.
- Run `./c test changed` once per commit that needs it, not per edit. While working on
  one test, run that test alone. Run the full host suite and the sanitizer suites once
  per push that needs them.
- Do not print test output into the context. Redirect it to a file and grep for
  failures. Show me at most the failing lines.
- Do not show file contents you did not change. When you edit, show the diff, not
  the file.
- One task per session. When a task ends, write the report and stop. Do not start
  the next task in the same context.
- When context is compacted, first write the current state to
  docs/reports/<date>-state.md: steps done, step in progress, next command. Then
  continue from that file.
- Reports under two pages, as before. The state file under half a page.

## Building

```bash
./c            # Debug build in build/host
./c release    # Release build in build/release
./c test       # the Debug build, then its suite
./c coverage   # the coverage build, its suite and the coverage report
./c test changed  # the Debug build, then the tests the changes select
```

`./c test changed` reads the changes against `HEAD`, staged and not, and
the untracked files outside `build/`, and `./c test changed origin/main`
adds every commit since `origin/main`. It prints the areas of
`tests/test-areas.txt` it picked and the number of tests, then runs them.
A change of `tests/known-failures.txt` selects the tests of the lines it
adds or removes, and one of `tests/CMakeLists.txt` the tests of the loops
whose lists of cases it changes and the tests that the lines it adds
outside a list register, or every test for a line it cannot tie to a
test.
"Choosing the tests of a change" in `docs/notes/hosts-and-harness.md`
holds the rules, and the test `test_areas` refuses a test without an area.

`./c` is a link to `tools/compile.sh`. It configures a tree on its first
build and takes `asan`, `ubsan`, `coverage`, `test` and `fresh` as well. The long form is
`cmake --preset host && cmake --build build/host -j8 && ctest --test-dir
build/host -j8`.

`CMakePresets.json` carries five configurations, each in `build/<preset>`:
`host`, the Debug build, `release`, the sanitizer configurations `asan`
and `ubsan`, and `coverage`. The suite runs in every tree. The three builds
a step of a driver proves are `host`, `asan` and `ubsan`.

`./c coverage` measures what the suite reaches. The preset `coverage` is a
Debug build in which the pinned clang compiles antic, anti, the C unit
tests and the runtime with `-fprofile-instr-generate -fcoverage-mapping`.
The runtime is that of the targets of the host's system and the glue of
`anti.regex`, and its library carries the members of the profile runtime,
so every program of the suite writes its counts as well. So does the
runtime of the fault tests, and the seam of `src/rt/fault.h` has one shape
with and without `ANTI_FAULTS` there, so the counts of the fault tests
merge with the others. The archive of
every other tree stays as it is. Each compile names where its profile
goes, so the suite leaves raw profiles in `build/coverage/profiles/`.
llvm-profdata merges them, and llvm-cov writes `build/coverage/summary.txt`
and the annotated sources in `build/coverage/html/`. The summary holds one
row per file of `src/antic/`, `src/anti/` and `src/rt/`, with its lines,
functions, regions and branches. A program that ends through a trap
writes no profile, and one that the runtime aborts writes its counts
first. The tests that read the bytes of the runtime as a package ships
it are disabled in that tree alone.

- `./c coverage part 1/3` runs one part of the suite per call, for a
  session whose command ends after ten minutes. The first part removes the
  profiles of the run before, and the last writes the report from the
  profiles of every part.
- `./c coverage report` writes the report again from the profiles on disk.
- `./c coverage` writes `build/coverage/commit.txt` beside the summary: the
  commit it measured and `clean` or `modified`. A batch takes a clean run of
  the batch before as its "before" run, by answer 3 of "Answers of
  2026-11-25". "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
  holds the rule.
- The measurement is no gate. A step runs it when its task says so.
- `tools/coverage.cmake` holds the flags and the directory of the profiles,
  and `tools/coverage-report.cmake` writes the report.
- The measurement was built and run on the development Mac alone.
  `docs/reports/2026-10-12-tests-coverage-baseline.md` holds the first one.
- `docs/notes/unreached-guards.md` names the guards that no input reaches
  and that Eddie kept, with the reason for each.

`tools/fuzz/` holds the fuzzer, after Csmith, in CMake scripts.
`cmake -DFIRST=1 -DCOUNT=200 -P tools/fuzz/run.cmake` writes the program
of each seed, builds it in dev mode, in release mode and with
`--memory-checks`, and saves each find under `build/fuzz/finds/<seed>/`.
`cmake -DFIND=build/fuzz/finds/<seed> -P tools/fuzz/reduce.cmake` shrinks
one. The test `fuzz_smoke` runs the seeds 1 to 20. See `docs/notes/fuzz.md`.

The pinned downloads lie in `build/deps/`, one copy for all three trees. A
release adds the LLVM tools of the other five hosts in
`build/deps/llvm-tools/<host>` for the packer. The
pinned clang in `build/deps/clang` compiles everything, and the configure step
installs it and the pinned LLVM tools in `build/deps/llvm/bin` with
`tools/get-clang.cmake` and `tools/get-llvm.cmake`. It then installs the
sysroots in `build/deps/sysroot` with `tools/get-sysroot.cmake`, and the
pinned raylib source in `build/deps/raylib` with `antic_get_source` of
`src/native/get-source.cmake`, so `./c` builds a fresh checkout.
`tools/clang-pin`, `tools/llvm-pin`, `tools/sysroot-pins` and
`tools/raylib-pin` hold the versions and the digests. clang and the LLVM tools
come from the releases of `anti-lang/llvm-tools`, and openssl checks their
signature. Windows configures with `-G Ninja`. `-DANTIC_SYSTEM_COMPILER=ON` is
for a reader's build and never for a release.

## Layout

| Path | Contents |
|---|---|
| `src/antic/` | The compiler |
| `src/anti/` | The `anti` tool |
| `src/rt/` | anti_rt sources, starting with `src/rt/start.c`, 0BSD |
| `src/std/` | The standard library in Anti, 0BSD |
| `src/native/` | The recipes that build the third-party C libraries of the runtime archive |
| `tests/` | Test programs, expected outputs, the runner |
| `tests/matrix/` | The matrix of constructs and contexts, by decision 28 of "Decisions of 2026-10-11" |
| `tests/runners/` | The runners `run_*.cmake` of the tests, by decision 13 of "Decisions of 2026-10-11" |
| `tools/` | Helper scripts, the pins, the installers, the docs-style checker and the fuzzer |
| `tools/keys/` | `release.pem`, the public key that checks the LLVM tools, and the ignored `private/` |
| `docs/` | The specifications, the decisions and the reports |
| `LICENSES/` | Licence texts of bundled components |
| `build/` | Every build tree, the downloads in `deps/` and the driver state in `drive/`. Never committed |

`docs/notes/source-tree.md` gives the purpose of every file of the root,
`src/`, `tests/unit/`, `tools/` and `tests/runners/`, and of every script
and directory of `tests/`. A commit that adds, moves or removes such a file
changes its row, and the test `source_tree` refuses a file without one.

## Repository layout

- The top level holds exactly `build/`, `docs/`, `LICENSES/`, `src/`, `tests/`
  and `tools/`, plus the root files `CLAUDE.md`, `README.md`, `CHANGELOG.md`,
  `LICENSE`, `CMakeLists.txt`, `CMakePresets.json` and `.gitignore`.
- Files that tools require in the root, the release link `r` and the build
  link `c`: `.gitattributes`, `.editorconfig`, a tracked
  `.claude/settings.json` if there is one, `r` and `c`.
- `src/` holds exactly `antic/`, `anti/`, `rt/`, `std/` and `native/`.
- `docs/` holds exactly the directories `audit/`, `notes/`, `reports/` and
  `site/`. `docs/audit/` holds the reports of the code audit and their
  machine data.
- Every new file goes into the directory its kind already has: compiler code
  in `src/antic/`, tool code in `src/anti/`, runtime C in `src/rt/`, Anti
  library code in `src/std/`, native library recipes in `src/native/`, a test
  in the `tests/` subdirectory of its kind, a runner `run_*.cmake` in
  `tests/runners/`, a report in `docs/reports/`, a note in `docs/notes/`,
  an audit report or its data in `docs/audit/`.
- No new directory at the top level, or directly under `src/`, `tests/` or
  `docs/`, without Eddie's decision. A session that needs one stops and
  reports BLOCKED with the reason.
- Scratch work, temporary files and generated output go under `build/` only,
  never in the source tree. Nothing under `build/` is committed.

The test `repo_layout` reads `git ls-files` and holds these lists and the
directories of `tests/` and `docs/`. It refuses a file directly in `src/`
and the output of a tool anywhere. Adding to any list is Eddie's decision.

## Tests

A new construct, diagnostic or option comes with its test, in the commit that
builds it. A construct is tested in every context it can stand in. A
diagnostic is tested by a program that gets it, and an option by a run that
passes it.

Each test fails for one reason. A program prints what it checks, and a
refusal holds the one message it expects. A test that needs a long program
tests two things and becomes two tests.

A test names each rule it checks as `[<id>]`, by "The open lists of the v2
specification" in `docs/notes/hosts-and-harness.md`.

Where a test goes:

- `tests/matrix/`: a construct in a context, as a program or as a refusal.
  The next list holds its rules.
- `tests/programs/`: a program whose subject is one feature. Each runs in
  release mode as `program_<name>`, and a list of `tests/CMakeLists.txt`
  names the ones that run in another mode as well.
- `tests/std/`: a program whose subject is a module of the standard library,
  `std_<name>`.
- `tests/errors/`: a refusal that needs options of its own, `error_<name>`.
  Its case stands in the list of `tests/CMakeLists.txt`, and the test
  `errors_registered` refuses a program without one.
- `tests/traps/`: a check of dev mode or of `--memory-checks` that stops a
  program, `check_<name>`.
- `tests/dump/`: what antic prints for a stage, `dump_<stage>_<subject>`.
- `tests/asm/`: the code antic writes for a target and a level, read from
  its assembly or its object, as `atomics_<target>_<level>` and
  `unwind_<target>`. By Q9 of "Answers of 2026-10-24" each directory
  holds one kind of test, so the expected C headers stand in
  `tests/clib/headers/`.
- `tests/modules/`: a program of more than one module, in release mode and
  in dev mode. A refusal at the boundary of a module is a program
  `tests/errors/modules_<name>.anti`, whose case in `tests/CMakeLists.txt`
  names the tree of its library files.
- `tests/abi/` and `tests/clib/`: Anti against C, as the caller and as the
  library. `program_abi_ctypes` and `clib_ctypes` hold every C type.
- `tests/trace/` and `tests/conf/`: stack traces and the options of the
  runtime. The output of a trace holds addresses and paths, so pattern files
  hold it.
- `tests/anti-build/`, `tests/anti-test/`, `tests/anti-symbols/`,
  `tests/check/`, `tests/fmt/`, `tests/doc/` and `tests/bind/`: the commands
  of `anti`.
- `messages.cmake` in each of those seven directories: one case per message
  of the command, `anti_<command>_message_<case>`. A case writes its files,
  runs anti and holds the whole standard error. An output with empty
  lines stands in `<command>_message_<case>.out` beside its table, which
  the case names with `OUT_FILE`. `tests/anti_messages.cmake`
  holds the cases of `anti new`, `anti license` and `anti sdk`, which have
  no directory. `tests/antic_messages.cmake` holds the messages of the
  driver of antic that stand at no position of a source, as
  `antic_message_<case>`, through the same runner. The name of a case registers its test, and the header of
  `tests/runners/run_anti_messages.cmake` states the form.
- `tests/unit/`: the C unit tests, `unit_<file>` for `test_<file>.c`.
  `unit_<file>_messages` compares the standard error of a group with
  `tests/unit/<file>.err`, for `zip` and `syms`.
- `tests/opt/`, `tests/emit-identity/`, `tests/link-identity/`, `tests/raw/`
  and `tests/framework/`: the IR around the optimizer, the pinned bytes of
  the output, the raw-bytes rule and a framework of Apple.
- `tests/runners/run_antic_options.cmake` and `tests/runners/run_anti_options.cmake`: an
  option beside the run without it, `antic_option_<case>` and
  `anti_option_<case>`. A case runs the tool twice and names what differs,
  so it fails for an option the tool takes and ignores. The header of
  each runner lists its cases.
- `tests/runners/run_usage.cmake`: the usage, and a command line a tool refuses
  with it, `antic_usage_<case>` and `anti_usage_<case>`.
- `tests/bench/`: the benchmarks, outside the suite.
- Fault injection: a case of a table of messages with `FAULT
  <kind>:<n>:<error>` runs `antic_faults` or `anti_faults`, and
  `<name>.faults` beside a program of `tests/programs/` or `tests/std/`
  holds its cases against `runtime-faults/`, as `<kind>_<name>_fault_<case>`.
  `src/rt/fault.h` holds the seam and `tools/faults.cmake` the option
  `ANTIC_FAULTS`, on in the presets `host`, `asan`, `ubsan` and `coverage`.

The matrix, by decision 28 of "Decisions of 2026-10-11":

- `<name>.anti` with `<name>.expected` is a program. It runs as
  `matrix_<name>_dev`, `matrix_<name>_release` and
  `matrix_<name>_memory_checks`. Each compares the whole output with the one
  expected file, so a program whose output differs between the three fails.
- `<name>.anti` with `<name>.err` is a refusal, `matrix_<name>_refused`.
  antic runs the whole build in `tests/matrix/`, exits with 1 and prints the
  bytes of the `.err` file.
- The file name registers the tests, and no list of `tests/CMakeLists.txt`
  names a matrix file. A name holds small letters, digits and `_`.
- The expected file starts with the line `exit N`, as in `tests/programs/`,
  and `<name>.args` holds the arguments of a program.
- The dev build links the dev object of every module of the standard library
  that the program imports. The configure step reads them from the `import`
  lines at the start of a line.
- The runner stops antic and the program after 60 seconds each.
- The test `matrix_files` refuses a file that registers no test.
- A program may hold one construct in every context of its row, one
  function and one line of output per context. Every program is an
  executable the suite builds three times, and `flow_<construct>` of the
  area flow shows the form. A program may hold more than one construct
  as well, as `values_aggregates_arrays` does, where a line of output names its
  construct and its place. antic 0.2.0 takes 21 s for 150 such functions
  in one program, so a program stays below about 80. A cell that shows a
  defect gets a program of its own, so the list of the known failures
  names that cell alone.
- `<name>_lib.anti` beside the program `<name>.anti`, with no expected
  file of its own, is the library module `matrix.<name>_lib` that the
  program imports. Each of the three runs compiles it to its library file
  first, and the dev run to its dev object as well. `<name>_lib.h` beside
  it is its C header, and `matrix_<name>_header` writes the header with
  `--lib static`, compares it and compiles it as C. These two are the
  contexts "across a library file" and "C header" of the definition of
  done of `docs/v2-spec.md`. `harness_library_file` holds both.
- No build of the matrix keeps a `tests` block.
  `anti_test_flow` runs a module of `tests/anti-test/` through
  `tests/runners/run_anti_test_module.cmake` for it.

The known failures, by decision 30 of "Decisions of 2026-10-11":

- A test that shows a defect stays in the suite, written as the rule says
  the program must behave. No test is weakened to pass.
- The defect gets the next free id and one row in
  `docs/audit/tests-findings.md`, whose header describes the row.
- The test gets one line in `tests/known-failures.txt`: its name, the id and
  one sentence. A second test of the same defect names the same id.
- A defect that shows on some hosts alone ends its line with
  `host=linux`, `host=windows` or `host=macos,linux`. The suite of every
  other host expects the test to pass.
- `tests/CMakeLists.txt` sets `WILL_FAIL` on every listed test. A listed
  test that passes fails the suite, so a fix removes the line. It also
  writes `fixed` into the row.
- A listed test passes for any failure. Read its output before listing it,
  with `ctest --test-dir build/host -V -R '^<test>$'`. It must fail for the
  reason its finding names.
- ctest counts a test that its own time limit stops, or whose command
  crashes, as failed whatever the list says. A listed test therefore runs
  through a `cmake -P` runner, which reports both as an ordinary failure.
- The list takes effect when the tree is configured, which a build does
  after a change of it.
- The test `known_failures` compares the list with the table and with the
  tree. `tests/known_failures.cmake` reads the list for both.

The two guards and the lists of the matrix:

- `diagnostics_covered` reads every message of `src/antic/` and of
  `src/anti/` and fails for one that no expected output under `tests/`
  holds. `options_covered` reads the options of antic and the commands and
  options of anti and fails for one that no test passes.
- `tests/diagnostics-open.txt` and `tests/options-open.txt` list what had no
  test on 2026-10-12. A line leaves its list in the commit that adds the
  test. A new message or option comes with its test and never with a line.
  `tests/options-open.txt` holds no line since 2026-10-12.
- A message that stays in `tests/diagnostics-open.txt` for good has the
  lines `# Stays: ...` before it, which give the reason. One reason is
  that no program and no input a test can write reaches it. The other is
  that antic gives it as the second message of one mistake alone, and a
  finding holds that. Every line of the list has such a reason since
  2026-10-12.
- Each guard fails for a line whose message or option a test covers, and for
  a line that names nothing of the sources.
- The diagnostics guard reads the functions its runner names. A new function
  that hands a format on to `diagnostics_add` goes into `TEXTS_ANTIC` of
  `tests/runners/run_diagnostics_covered.cmake`.
- `done_covered` reads the table "Definition of done" of
  `docs/v2-spec.md` and fails for a required cell that no test names with
  a line `// done: <rule id> <context>...` and `tests/done-open.txt` does
  not list. A line leaves the list in the commit that adds its test.
  "The contexts of the definition of done" in `docs/notes/test-matrix.md`
  gives the form.
- `docs/notes/test-matrix.md` holds the constructs, the contexts, the kinds
  of value and the matrix, with each cell open or held by a source.

## First sessions, in order

The work orders of v1 and what each session built stand in this section of
`CLAUDE.md` on `main`. v2 follows the order of work of the two reuse maps.


## State

- Branch `v2` starts at `9a576236` of `main`, which holds all of v1. The
  section "State" of `CLAUDE.md` on `main` describes that tree, and
  `git show main:CLAUDE.md` prints it. Each step of v2 changes the tree it
  describes, and `docs/v2-feature-ledger.md` says where each feature goes.
- Sprint 1 defined the core. Sprint 2 has built the steps M1, M2,
  M3, M4, D1 to D12a, B2 and B4a.
- 6714 ctest tests pass on the development Mac, and two of them, the
  `mimalloc_environment` tests, skip there, since they need a Linux host.
  `tests/known-failures.txt` holds the line of T138, which carries
  `host=windows`, and the lines of T475, T478, T491, T501 and T640.
  The ASan and the UBSan builds run 6712 each
  with the same skips, without
  the `no_paths` test, which needs a build that no sanitizer wrote paths
  into, and without `antic_message_license_text_with_a_nul_byte`, which
  shows a leak of antic under AddressSanitizer. `overview_examples` compiles every
  `anti` block of `docs/anti-syntax-overview.md` through the front end.
