# Handover

This repository is the Anti language. It holds `antic`, the `anti` tool, the
runtime, the standard library, the runtime archive with its native libraries,
and everything served from anti-lang.com. It implements every rule in
`docs/anti-object-model.md`, `docs/anti-language-additions.md` and
`docs/decisions.md`. The book lives in `FoundingFuture/book-writing-a-compiler`
and is not a concern here.

## Order of authority

1. `docs/decisions.md`. One entry per settled decision, and the open items at
   the end.
2. `docs/anti-object-model.md` and `docs/anti-language-additions.md`. The two
   specifications. Every rule in them is decided. A rule that is not implemented
   is work, not a question.
3. `docs/tooling.md`, `docs/tooling-addendum.md`, `docs/distribution.md` and
   `docs/libraries-for-c.md`. They agree with `docs/decisions.md`, and a change
   goes into both.

`docs/anti-syntax-overview.md` summarises the two specifications and adds
nothing. A change to either specification changes it in the same commit. Its
"Built" and "Not built yet" lines are the status page of the implementation,
and a commit that builds a feature changes them. A decision that changes the
language goes into the specifications and the overview in the same commit as
its entry in `docs/decisions.md`.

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
  A push that includes such a commit runs the full host
  suite, in its three parts, and both sanitizer suites first, once per push
  and not once per commit. `cmake --preset asan` and `cmake --preset
  ubsan`, each with the full suite. Build and test the asan tree with
  `cmake --build --preset asan` and `ctest --preset asan`, whose presets set
  `ASAN_OPTIONS=detect_leaks=1`. The presets of `ubsan` set the same and
  compile with `-g`, by Q8 of "Answers of 2026-10-24". UndefinedBehaviorSanitizer found a real
  defect on its first run here, a `bool` field read as 64 that the ordinary
  build passed over.
- Each of the three suites finishes in under 9 minutes with `ctest -j14`,
  the number of cores of the development Mac. Measured on 2026-10-12 in the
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
  A suite past 9 minutes gets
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
- One commit per logical change. Push to `origin/main` directly, no pull
  requests, after every completed step.
- The feature freeze of 2026-10-14, Eddie's decision, holds until Eddie
  lifts it. antic, anti, the runtime and the standard library get no new
  language feature and no new module or public item of the library. They
  get no new option and no new command either. A fix may add one only
  when the defect it fixes cannot be fixed without it. The commit and the
  report then name the defect and say why. On 2026-10-18 Eddie answered
  the ten cases of "Rules of 2026-10-13" that waited for him: R009, R017,
  R037, R051, R054, R066, R074, R083, R100 and R134. He answered the
  question of R081 as well. "Answers of 2026-10-18" in `docs/decisions.md`
  holds the answers, the code builds them, and T127 is closed as no
  defect. On 2026-10-24 Eddie answered the twenty questions of
  `docs/reports/2026-10-22-solid-summary.md`, under "Answers of
  2026-10-24" in `docs/decisions.md`. Q17, `take(x.f)`, is the one new
  form the freeze lets in by name, and Q4 lets in the setters of
  `anti.log.Logger`. `take` and the setters are built. On 2026-10-28
  Eddie lifted the freeze for `anti.raylib`, and for `anti.graphics`
  after a design he approves, both on all six targets. On 2026-11-01 he
  answered the five questions of that step, under "Answers of
  2026-11-01", and each answer lets its change in. See "Feature freeze
  of 2026-10-14" in `docs/decisions.md`.
- The gap procedure. Where a specification is silent, take the smallest option
  that keeps every struct C layout and the IR free of sizes. Record one
  `[provisional]` line in `docs/decisions.md` with its reason, and continue.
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
- `tests/trace/`, `tests/conf/`, `tests/inject/` and `tests/plugin/`: stack
  traces, the runtime configuration, injection and plugins. Their output
  holds addresses or paths, so pattern files hold it.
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
  `<host>.faults` of `tests/plugin/` does the same for a host and its
  library, as `plugin_<host>_fault_<case>`.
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
- No build of the matrix keeps a `tests` or a `fixtures` block, and none
  reads a library file. `anti_test_flow` runs a module of
  `tests/anti-test/` through `tests/runners/run_anti_test_module.cmake` for the
  first, and `modules_flow` holds a library of `tests/modules/` for the
  second.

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
- `docs/notes/test-matrix.md` holds the constructs, the contexts, the kinds
  of value and the matrix, with each cell open or held by a source.

## First sessions, in order

1. Done. The LLVM tools are built for every host in `anti-lang/llvm-tools`,
   and antic downloads the archive of its host. `docs/decisions.md` carries it
   under "Scope and toolchain", and `docs/reports/2026-09-21-llvm-tools.md` of
   that repository reports the first release.
2. Done. The whole-program pass over the IR of every module, with release-mode
   devirtualisation, the class registry, the singleton check and the used-slot
   bitmaps. `docs/reports/2026-09-19-whole-program.md` reports it, and
   `docs/notes/whole-program.md` holds its choices.
3. Done. One descriptor and one set of tables per class in dev and release.
4. Done. `inherits` accepts a qualified `module.Class`.
5. Done. Both VMs ran the suite, `emit_identity` included.
6. Done. `anti.reflect`'s `call` and `Value`, and the bitmap rule.
   `docs/reports/2026-09-19-first-sessions-3-to-6.md` reports 3 to 6.
7. Done. The field record carries a type id. `get` and `set` take and return
   `Value`, and `serialize` and `deserialize` cover every field kind.
8. Done. Tests of `reflect.call` through an interface pointer and of
   `self.super.construct(x)` on a base from another module, in both modes.
9. Done. `reflect.call` follows the error convention, and the decisions hold
   Eddie's answers. `docs/reports/2026-09-19-first-sessions-7-to-9.md`
   reports 7 to 9.
10. Done. `delete(p)` runs `destruct` on `p`, then on every object it owns,
    recursively, then frees the memory of each.
11. Done. One descriptor per struct per program, written by the module that
    declares it, as for classes.
12. Done. The entry on the `str` that `Object.deserialize` reads names the
    form with an `Allocator` that replaces it. The tag stays.
13. Done. Both VMs ran the suite at `03d1064`.
    `docs/reports/2026-09-19-first-sessions-10-to-13.md` reports 10 to 13.
14. The `[module]` thresholds of `anti.log`. They stay. Every log call passes
    its own module path as a compile-time constant. The check is then one
    comparison against a table read at the first line the program
    writes, by Q3 of "Answers of 2026-10-24". The thresholds are not
    built yet. `log.named("http")` may exist beside them for a logger
    per subsystem, not instead of them.
15. Done. `f"..."` and `rf"..."` with their format specifications, as
    calls of `anti.text.Builder`. `docs/reports/2026-09-21-interpolation.md`
    reports it, and `docs/notes/interpolation.md` holds its choices.
16. Done. The native libraries in `src/native/`. PCRE2, SQLite, Mbed TLS,
    miniaudio and raylib build for all six targets, as "Libraries and runtime"
    in `docs/decisions.md` records, and their headers stand in
    `include/<library>/` of the runtime archive. The build of Mbed TLS carries
    no `lib/cacert.pem`. `anti.regex` binds PCRE2, `anti.raylib` binds
    raylib, and no module binds the other three. `docs/reports/2026-10-09-dist-headers.md` reports the headers.
17. Done. The LLVM text writes every atomic operation as an LLVM atomic
    instruction, and the runtime keeps its functions for C.
    `docs/reports/2026-10-07-inline-atomics.md` reports it.
18. Done. The one manifest of a release, and the installers that read its
    signature. `docs/reports/2026-09-20-one-manifest.md` reports both.
19. Done. Every Windows link passes `/DEBUG` with `/PDBALTPATH:%_PDB%`, the
    packer leaves the PDB of each Windows program in `build/dist/symbols/`,
    and step 4 puts it in the symbols archive beside the map of the sections.
    `tools/check-pdb.cmake` reads the CodeView record of an executable
    against the GUID of its PDB, in step 4 and in the test `pdb_guid`.
20. Done. The error a `catch e` binds is deleted on every exit of its
    handler, and `programs/catch_exits.anti` takes each exit under a leak
    check. `fail e` hands it on as `return e` does.
21. Done. `is_failing` keys on the `may fail` marking alone, and a
    function that returns `*Error` or `?*Error` without it is ordinary.
    `programs/error_values.anti` and `errors/failing.anti` check both
    sides, and `makes_error` is gone.
22. Done. `for i in 0..10 by -3` gives `9 6 3 0`, and lowering follows
    the rule already. `programs/by_reverse.anti` pins it with constant
    bounds and bounds read at run time.
23. Done. A `may fail` function that returns a tuple takes one out
    pointer. `ir_tuple_out` pins the signature in the IR, and
    `clib_tuples` pins it in the header and calls it from C.
24. Done. A field that `serialize` cannot write keeps its default, and a
    pointer, a function pointer or an empty `own` slice written as `null`
    comes back as that value. The entry under "Object model" says so, and
    `std/serialize_null.anti` takes every kind through both. A bitfield
    of a class body goes through its unit, which
    `programs/class_bitfields.anti` checks.
    `docs/reports/2026-09-22-first-sessions-20-to-24.md` reports 20 to 24.
26. Done. Plugins on Linux and Windows, and the Linux link mode against
    glibc. A module names a library of the glibc sysroot with
    `link linux "X11";`. A Linux program that reaches one, or that can
    load a plugin, links dynamically against glibc 2.35. A Windows host
    links with an import library its plugins resolve against.
    `docs/reports/2026-09-24-glibc-and-plugins.md` reports it.

The gap to "Binary distribution" in `docs/decisions.md`, one item per difference, in
the order they are best built. `docs/reports/2026-09-27-distribution-target.md` holds
the same list.

27. Done. The LLVM tools of the host travel in `bin/` of every package beside
    antic and anti, with `llvm-version`, and the installers download none.
    The packer takes the tools of another host from
    `build/deps/llvm-tools/<host>`, which `tools/get-llvm.cmake -DHOST=<host>`
    lays out and step 1 of `./r` fills.
    `docs/reports/2026-10-09-dist-tools.md` reports it.
28. Done. antic and anti take their tools, their libraries and their
    sysroots from the package alone. A tool that `bin/` of the archive
    lacks is refused by its path, a Windows link without its sysroot is
    refused, every lld-link runs with `/lldignoreenv` and the sysroot as
    its Visual Studio and Windows SDK, and no message names
    `tools/get-sysroot.cmake`. `own_tools` and `package_keys` check
    it. `docs/reports/2026-10-09-dist-own-tools.md` reports it.
29. Done. The two glibc sysroots, with their X11 and OpenGL packages and the glibc
    runtime of both Linux targets, travel in every package. A program of `link
    linux`, raylib or a plugin host then links for Linux from any host.
    `docs/reports/2026-10-09-dist-glibc.md` reports it.
30. Done. `licenses/sources.txt` of the runtime archive and of every package
    records the name, the version and the URL of the exact upstream source
    package of every pinned component, written by
    `tools/upstream-sources.cmake` from the pins, and `anti license --from`
    prints the line of a component after its text.
    `docs/reports/2026-10-09-dist-sources.md` reports it.
31. Done. The headers of the native libraries stand in `include/<library>/` of
    the runtime archive and of every package, and `anti bind --clang` of a
    package binds `include/raylib/raylib.h` as the tree binds the pinned
    source. `docs/reports/2026-10-09-dist-headers.md` reports it.
32. Done. The Windows sysroot of mingw-w64: the headers and the import
    libraries of both Windows targets, written from the `.def` files of the
    mingw-w64 project, travel in the runtime archive and in every package.
    A program links `ucrtbase.dll`, `ntdll.dll`, `kernel32.dll` and the
    builtins, and nothing of Microsoft. The runtime defines the static part
    of the C runtime, the entry point among it, and the C of every Windows
    target compiles for the gnu triple against the mingw-w64 headers.
    `docs/reports/2026-10-10-dist-mingw.md` reports it.
33. Done. The tool that fetched the CRT and SDK of Microsoft is gone. Its
    pins left `tools/sysroot-pins`, and `ANTI_MICROSOFT` left
    `tools/release.sh` and the tests of the installers. Step 10 of `./r`
    refuses an install that lacks the sysroot of a target. The test
    `no_sdk_fetcher` refuses the name of the tool outside
    `docs/decisions.md` and `docs/reports/`, so this item does not spell
    it, and neither does the path of its report: the report of 2026-10-10
    in `docs/reports/`, named after the step that follows `mingw`.
34. Done. The installers download the package alone and use `| bash`. Each
    checks the signature and the digest, unpacks, runs `antic --version` and
    `anti --version` of the package as the check of the install and puts the
    two on the path. Neither runs CMake, lays out a sysroot or reads a file
    of the package, which carries no `tools/`. The downloads page shows the
    manual install with the same checks as commands.
    `docs/reports/2026-10-10-dist-installers.md` reports it.
35. Done. `--bundle-runtime` on Mach-O writes an archive of the library
    object, the runtime members and a marker member, and Apple's `ld -r`
    left the code. Two bundled libraries in one program are the duplicate
    symbol `anti_rt_bundle`. `docs/reports/2026-10-10-dist-bundle-macho.md`
    reports it.
36. Done. Step 5 of `./r` installs the package on each VM from the staging
    area and turns the network of the VM off. `tools/check-offline.cmake`
    then builds and runs a raylib program and a plugin host for the target of
    the VM and links a hello program for each of the other five. The network
    comes back for the suite. `docs/vm-setup.md` holds the commands that turn
    the network of each VM off and on.
    `docs/reports/2026-10-10-dist-offline.md` reports it.
37. Done. The other four forms of `anti license` of `docs/distribution.md`:
    the plain form over `licenses/` of the package, `--project`, `--project
    --notice` and `--from-archive`. `anti build` writes `NOTICE.txt` from
    `anti.lock` and the imported bundled modules, as `--project --notice`
    writes it. `docs/reports/2026-10-10-dist-license-forms.md` reports it.
38. Done. The release check of 0.2.0. The package of each host, packed
    from the tree, installed on its machine from the staging area, and
    the check of step 10 of `./r` run by hand with the network off on the
    Mac and both VMs. `tools/version` holds 0.2.0 and `CHANGELOG.md` its
    entry. `docs/reports/2026-10-10-dist-release-check.md` reports it.

Then `docs/anti-language-additions.md` in the order its "Timing" section gives:
nullable pointers, the dev-mode checks, the lines of `-g`, tests and fixtures
and the CPU levels are built. The variables of `-g` come before the first public
release. After it, the wrapping and saturating operators with `Flags`, then
sum types, then locking and channels, all three built. Then injection, hooks
and tracing, plugins and runtime configuration, which belong together. All
four are built. Then generics and closures. Closures are built, `snapshot fn`
included. Round five, generics and collections, stands in the same document.
Its first nine parts, the syntax of generics, the constraints, the
compiled copies, the generics of library files and of C, what can be
generic, the other features with generics, the optional values, ownership
at a call and lending, are built. So are the language part of walking a
collection, hashing and order, direct imports, the parts every collection
shares in `anti.collection`, `Shared<T>` of `anti.mem`, the collections of
`anti.collection`, the thread-safe collections and `--memory-checks`. See
`docs/notes/collections.md`.

`docs/work-order-completion.md` is the work order those items come from, with
its book steps removed. `docs/reports/2026-09-20-object-model-completion.md`
reports what it finished.

## State

- The compiler lexes, parses and type-checks Anti across modules. Its IR holds
  no sizes: the back end lays out types per target (`src/antic/layout.c`) and folds
  symbolic values. The back end translates the IR into LLVM IR text, and opt
  and llc of the pinned release write the object for all six targets. lld
  links every target against the sysroots of the runtime archive. A release
  build links the program and the runtime as bitcode through full LTO, and
  `--lto none` links objects. An atomic operation is an LLVM atomic
  instruction. Both work orders of LLVM are complete. See
  `docs/notes/llvm.md`.
- The object model is implemented: classes, interfaces as inline sub-objects
  with thunks, four visibility levels, `construct` and `destruct`, operators,
  singletons, the error forms and reflection over descriptors. A class names
  its base in its header, `class Circle inherits Shape { }`.
- `worker fn`, `parallel` and `dispatch` compile and run on all six targets.
- A pass over the whole program's IR runs after lowering. In dev mode it runs
  for the module that links. It holds release devirtualisation, the class
  registry, the singleton check and the used-slot bitmaps.
- `src/std/` holds `anti.lang`, `anti.io`, `anti.text`, `anti.license`,
  `anti.error`, `anti.time`, `anti.os`, `anti.fs`, `anti.reflect`,
  `anti.random`, `anti.collection`, `anti.toml`, `anti.config`, `anti.args`,
  `anti.json`, `anti.log`, `anti.debug`, `anti.mem`, `anti.runtime`,
  `anti.simd`, `anti.trace`, `anti.plugin`, `anti.regex`, `anti.math`
  and `anti.graphics`, and the collection modules under `anti.collection`.
  The build adds `anti.raylib` to `std/` of the runtime archive, and
  compiles `anti.graphics` after it.
  `anti.lang` is the root and imports nothing. It holds `Error`,
  `NoneDereference`, `SourceLocation` and `StackTrace`, and `anti.error`
  holds `SystemError`, `on_fatal` and `check`. The compiler declares
  `Object`, `Job`, `Flags` and `FieldDescriptor` in `anti.lang` itself, and
  the runtime defines the root's functions and descriptor as
  `anti_lang_Object_*`.
- Hooks and tracing are built. `anti.lang.Object` declares nine hooks with
  empty bodies, which take the nine table entries after its seven functions:
  `created`, `destroyed`, `copied`, `dispatched` and `joined` in every build,
  `enter`, `leave` and `failed` under tracing and `changed` under
  `--trace writes`. `anti.lang.TraceHandler` declares the same nine with the
  object after `self`, and `anti.lang.Trace.install(h)` stores one handler. A
  site calls the handler and then dispatches the object's own hook, reversed
  on `leave`. `trace` is a contextual word before `class` and before `fn` in a
  class body, `--trace` and `--no-trace` decide instead of the mode,
  `--trace <pattern>` reaches a class that did not ask, and `--no-hooks` drops
  every site and is refused for a plugin and a program that loads one.
  `anti.trace` ships `LeakTracker`, `Profiler`, `CallLogger`,
  `ErrorMonitor`, `ThreadMonitor`, `ChangeJournal` and `Composite`, and
  `trace.start` installs the one the runtime key `trace` names. See "Hooks
  and tracing" in `docs/decisions.md`, `docs/notes/hooks.md` and
  `docs/notes/trace-handlers.md`.
- 8738 ctest tests pass on the development Mac, and two of them, the
  `mimalloc_environment` tests, skip there, since they need a Linux host.
  `tests/known-failures.txt` holds the two lines of T136 and T138 alone,
  which carry `host=windows`.
  The ASan and the UBSan builds run 8736 each
  with the same skips, without
  the `no_paths` test, which needs a build that no sanitizer wrote paths
  into, and without `antic_message_license_text_with_a_nul_byte`, which
  shows a leak of antic under AddressSanitizer. `overview_examples` compiles every
  `anti` block of `docs/anti-syntax-overview.md` through the front end.
- The rules of flow and of errors of 2026-10-13 are built, R001 to R025 of
  "Rules of 2026-10-13" in `docs/decisions.md`, R009 and R017 as
  "Answers of 2026-10-18" gives them. A `switch` whose every arm and `else` end the path
  ends the path, and so does a `while true` without a `break` of its own.
  The handler of a `try` block takes `yield;`, and a `try` in the block
  forwards to it. An `undo` that cannot run is the warning
  `undo-never-runs` or refused. A `construct` that fails tears down what
  was built before it. `docs/reports/2026-10-13-rules-flow-errors.md`
  reports the step.
- The rules of values and of constants are built, R026 to R047, R037 as
  "Answers of 2026-10-18" gives it. A constant that leaves the range of its
  type is refused: a narrowing `as`, a conversion to `char`, `+`, `-`, `*`
  and unary `-`, a shift by a count below zero and an index below zero on
  a fixed array. A dev build stops the least value divided by -1, unary
  `-` of it and `<<%` by a count below zero. `.len` of a constant `str` is
  a constant, `operator fn eq` on a slice is refused, `=` copies no
  concurrent class, and no constant holds a Mutex. The default `[v; n]`
  of a field of a class takes a length from `size_of` or from a constant
  parameter of the class: the constant holds `v` once, and a loop writes
  the elements. A copy of a generic class takes a default that names a
  constant parameter with its argument in place. R034 keeps the operator
  on a union. `docs/reports/2026-10-14-rules-values.md` and
  `docs/reports/2026-10-14-rules-values-2.md` report the two sessions.
- The rules of types and of generics are built, R048 to R069, R051, R054
  and R066 as "Answers of 2026-10-18" gives them. A constant that does not fit
  the width of a bitfield is refused, a dev build stops any other value
  that does not fit, and `+|=` clamps at the width. `alloc(T, n)` of a
  type that `align(N)` raises above 16 takes aligned memory from
  `anti_rt_alloc_aligned`, on macOS and Linux. `as` to an enum takes an
  integer alone, `as` to the type of the value does nothing, and `as`
  with a `?` apart from it is refused. A `char` lane of a simd struct is
  refused. `--front-end` compiles the copies of the generics, an
  `operator fn` whose type parameter no operand names is refused, and a
  generic call names the parameter whose shape an argument misses.
  `docs/reports/2026-10-14-rules-types.md` reports the step.
- The rules of ownership are built, R070 to R085, R074, R081 and R083 as
  "Answers of 2026-10-18" gives them.
  `delete(c)` tears down every value the channel still holds, the oldest
  first, through `anti_rt_chan_held` of the runtime. An array literal
  moves an owning local, as a tuple literal does. A use after a move into
  a place without a name gives the line of the move. An `own` field of
  type `?fn(...)` takes `none`, as its default and with `=`, which frees
  the snapshot it held. `docs/reports/2026-10-14-rules-ownership.md`
  reports the step and asks about R081.
- The rules of threads are built, R086 to R099. A worker of another module
  stands after the arrow as `m.f`, a `dispatch` and a `parallel` fill in
  the defaults of the worker, and a count of chunks below zero is refused
  as a constant and stops a dev build. A snapshot names no atomic local. A
  pointer to a guarded field is used in the `sync` block that took it
  alone. A `sync` on a Mutex its thread holds is refused in an anonymous
  function inside the block too, and stops a dev build otherwise. A public
  function of a thread-safe class stores no pointer into its fields
  outside the object. `docs/reports/2026-10-14-rules-threads.md` reports
  the step.
- The rules of classes are built, R100 to R120, R100 as "Answers of
  2026-10-18" gives it.
  An `operator fn eq` gives a `bool` and takes no class
  with a Mutex by value. The `construct` of a singleton takes no
  parameters, no class inherits a singleton, `dup` and `*` of one are
  refused, and a singleton declares no `get`. A base of another module is
  torn down when a `construct` below it fails. A class that replaces
  `destroyed` has a teardown, so the hook runs at the end of every value.
  An abstract function takes `self`.
  `docs/reports/2026-10-14-rules-classes.md` reports the step.
- The rules of modules and of C are built, R121 to R135, R134 as
  "Answers of 2026-10-18" gives it. Two modules that import each other are refused with the cycle
  named. An `extern fn` takes C types alone, a function of the runtime
  apart, and one C function has one signature in a program. `c_long` and
  `c_ulong` are variadic arguments. `export` takes no `operator fn` and no
  name of the three C headers a header includes. `--lib static` of a
  module that exports nothing gives `nothing-exported`, and three options
  beside the wrong kind of library are refused. The load of a plugin that
  lacks a module names it.
  `docs/reports/2026-10-14-rules-modules.md` reports the step.
- The rules of the messages and the options of antic are built, R136 to
  R154 and R190 to R197. A message names `uint`, `i64`, `u8` and `f64`
  in a file that writes them. A call of an enum value, `destroy` of a
  value and a private function of a class of a library get messages of
  their own. A boundary or a lookahead after a repeat passes the check
  `exponential-pattern`. The usage lists every option, `--dev
  --no-asserts` drops the text of an assertion, and the module path comes
  from normalised paths. `--soname` beside `--lib static` is refused, a
  library of macOS has the install name `@rpath/<file name>`, and the link
  of a Windows library is reproducible.
  `docs/reports/2026-10-14-rules-messages.md` reports the step.
- The rules of the commands of anti are built, R155 to R189. `anti --help`
  with a second word prints the usage, and an option without its value
  gets one line. `anti run` takes the options of its usage alone and
  refuses a library project, and `--target all --cpu` checks every target
  first. The manifest refuses a dependency that is no package name and a
  path with a control byte, a cycle of path dependencies is refused at any
  depth, and a lock file that is no TOML is an error. `anti bind` gives one
  warning per type of a description and refuses a struct that lost a
  field. `anti doc` writes a type as its item spells it, which the library
  file carries, and warns of a fence that nothing closes. `anti symbols
  resolve` answers a frame through the map alone.
  `docs/reports/2026-10-14-rules-tools.md` reports the step.
- The wrapping operators `+% -% *% <<%`, the saturating operators `+| -| *|`,
  `mul_high` and the flags form `let (result, flags) = e;` are built, and so are
  the compound assignments `+%=` and `+|=` of each. A
  carry in, `a + b + f.carry`, is `adc` on x86_64 and `adcs` on ARM64, and
  the function computes the flags it reads alone. See "Wrapping and
  saturating operators and `Flags`" in `docs/decisions.md` and
  `docs/notes/flags.md`.
- Sum types are built. `variant Shape { Circle { r: f32 }, Empty }` is a
  struct of a tag and a union of its cases with C layout.
  `Shape.Circle { r: 2.0 }` and `Shape.Empty` are literals, and `switch`
  binds a copy of a case's fields with `Circle c =>` and covers every case
  without `else`.
  `if let`, `v is Shape.Circle` and `v.tag` read the tag, a variant crosses
  a module, and the header writes the enum of its tags. See "Sum types" in
  `docs/decisions.md` and `docs/notes/variants.md`.
- The default `==` is built. A struct, a class value, a tuple, a variant,
  a `?T` and an array compare part by part, a field by its kind, and agree
  with the default hash. `<` has no default, so `Ordered` needs `operator
  fn lt`. Module-level `operator fn` items share a name across the types
  of their first parameters, declared as `eq:Point`, and a bare call picks
  by its first argument. `union` names a function after `fn` and `.`. See
  "Generics and collections" in `docs/decisions.md` and `docs/notes/hashing.md`.
- Variants, `?T`, tuples and arrays of more than one level have runtime
  descriptors. `equals`, `hash`, `serialize`, `deserialize` and `reflect`
  handle a field of each, an array field serializes as nested JSON arrays,
  a channel and an `own fn` compare by identity and a Regex by its text.
  The handle of a compiled pattern is `struct anti_pattern` of
  `src/rt/regex.h`.
- Locking and channels are built. `Mutex.new()` makes an `anti.lang.Mutex`,
  `sync m { }` holds it for a block and unlocks it on every exit, and a
  nested `sync` on the same place in one function is refused. `chan int(16)`
  makes a channel, `send` and `recv` block, `recv` gives `?*T` or `none`
  once the channel is closed and empty, and `select` takes from whichever
  channel is ready. `src/rt/sync.c` holds the channels and `src/rt/lock.c`
  the Mutex. The warning on a field written inside `sync` and read outside it
  is not built. See "Locking and channels" in `docs/decisions.md` and
  `docs/notes/locking.md`.
- Concurrent classes are built. A Mutex is one word of the program's memory,
  a futex word, an `os_unfair_lock` or an `SRWLOCK`, and cannot be copied or
  assigned. `synchronized class` runs every function with `self` that is not
  private under a hidden lock that its thread takes again without waiting,
  and `sync obj { }` holds it. `concurrent class` has every field guarded by
  a Mutex, atomic or fixed, and the safety check `unguarded-field` refuses the
  rest unless `unchecked` covers it. A public function of either gives out no
  pointer into the fields, `let n: atomic int = 0;` is an atomic local, and a
  worker takes a pointer to a thread-safe object. A dev build reports two
  locks taken in opposite orders. `sync a, b { }` takes two hidden locks in
  the order of their addresses, and the default `==` and hash of a
  synchronized class run under them. A concurrent class has no default `==`
  or hash. `equals` of a class whose module gives it `operator fn eq` calls
  it, and an operator at module level reaches the private members of the
  classes of its module. See "Concurrent classes" in
  `docs/decisions.md` and `docs/notes/concurrent-classes.md`.
- `anti.mem.Allocator` is built, with `alloc(size, align)` and `free(p)`, the
  default `LibcAllocator` over `src/rt/mem.c` and `ArenaAllocator` over blocks of
  another allocator. `alloc` and `free` name a function of a class and follow
  `.`. See "`anti.mem`" in `docs/decisions.md`.
  `Object.deserialize(input, from)` takes the object, its strings and its
  owned objects from the `Allocator` `from`. `destroy(p, from)` and
  `delete(p, from)` run the destruct chain and give the owned memory back
  to `from`, and `delete` the object as well. `text.Builder.take_in(from)`
  gives a text in memory of one, and `f"..."` takes none. The runtime
  calls `alloc` and `free` as table entries 8 and 9.
- Simd structs are built. `simd struct Vec4 { x: f32, y: f32, z: f32, w: f32 }`
  declares a vector whose fields are its lanes. The element-wise operators,
  the masks of the comparisons, `simd.select`, `simd.any` and `simd.all` of
  `anti.simd` and the built-ins `splat`, `load`, `store`, `shuffle`, `sum`,
  `min`, `max` and `dot` compile to the instructions of the native width:
  an `f32x8` is one `vaddps` at x86-64-v3 and two adds everywhere else. A
  simd struct of 16 bytes is the vector type of C in the header and passes
  in a vector register, and one above the cap of 256 bytes is an array and a
  loop. See "Simd structs" in `docs/decisions.md` and `docs/notes/simd.md`.
- The runtime configuration is built. `--anti.conf=<path>`, `ANTI_CONF` and
  `rt.configure(path)` of `anti.runtime` name the TOML file, which holds
  `include`, `[runtime]` and `[injections]`. The includes run first and in
  order, so the including file wins per key. Every key of `[runtime]` is an
  option of the same name, `--anti.inspect` prints the effective value of
  each with the layer it came from, and `--anti.help` lists the options.
  Precedence per key is the command line, the file, the build. The pool
  reads `threads` and `anti.log` reads `logger`, so `ANTI_THREADS` and
  `ANTI_LOGGER` are gone, and `backtrace = true` turns the frames of an
  error on in a release build. `rt.get(key)` gives the effective value of a
  key. A line of `[injections]` that names no injectable interface of the
  program is a startup error, and a file of `rt.configure` that holds the
  table is refused, since injections are fixed at start. See "Runtime
  configuration" in `docs/decisions.md` and `docs/notes/runtime-conf.md`.
- Injection is built. `inject log: *Logger` and `inject final alloc: *Allocator`
  mark a field of a class that the provider of its interface fills before
  `construct` runs. `anti test` reads the `[inject]` and `[inject.test]` tables
  of `anti.toml` and passes each provider to antic as `--inject
  Interface=Provider`. One slot per interface holds the provider, and every
  site calls through it. The link refuses an interface with no provider, a
  provider that is no function of the program or is no such interface, and a
  cycle through the providers. `anti_rt_injectable` names the interfaces of a
  program, so `--anti.inject` reports what it may replace and refuses an
  `inject final` field. The run-time replacement waits for plugins. See
  "Injection" in `docs/decisions.md` and `docs/notes/injection.md`.
- Plugins are built. `provides Interface as Class;` at module level says
  what a library offers, and `antic --lib shared --no-runtime` writes one:
  the object of its own module alone, linked without the runtime and bound
  against the host that loads it. `plugin.load(path)` of `anti.plugin` gives
  a `Library`, `lib.instance(Interface)` builds the class it provides,
  `lib.supports(Interface, "f")` reads its functions, and `lib.unload()`
  refuses while an object of the library is alive. antic writes
  `anti-plugins.toml` beside a library, and `"plugin:path"` and `"discover"`
  of the manifest take a provider from one. `[injections]` and
  `--anti.inject` replace a provider at start, and `--closed` builds a
  program a plugin cannot bind against. A program loads a library on all
  three systems. On Linux a host links against glibc, and a Windows
  plugin links against the import library `<program>.lib` of its host.
  See "Plugins" in `docs/decisions.md` and `docs/notes/plugins.md`.
- Interface versioning is built. Every class descriptor carries the version
  of the package that declared the class, `--package-version` and `0.0.0`
  without one. An abstract class carries the chain of its structural hashes,
  one per prefix of its table, and the floor a `compatible 1.1;` line names.
  A plugin records the chain, the fields, the size and the version of each
  interface it was built against. The load compares the two chains at the
  length of the shorter, refuses a field added between the versions and
  refuses a slot the program's calls reach and the library lacks.
  `anti_rt_slots` keeps the slots of the calls and a flag for
  `reflect.call`, and a slot only reflection may reach is filled with a
  stub. See "Versions" in `docs/decisions.md` and `docs/notes/versions.md`.
- The six standard interfaces are built, each an abstract class with a
  default implementation and a default provider: `anti.log.Logger` with
  `SinkLogger`, `anti.time.Clock` with `SystemClock`, `anti.random.Source`
  with `SharedRandom`, `anti.fs.FileSystem` with `SystemFileSystem`,
  `anti.mem.Allocator` with `LibcAllocator` and `anti.config.Config` with
  `FileConfig`. The default provider is a static `default` of the interface,
  which the manifest overrides, so an `inject` field of one needs no entry.
  See "Standard interfaces" in `docs/decisions.md`.
- `antic -g` writes the line of every statement and an entry per function,
  and the link then keeps the debug sections. lldb and gdb stop by file and
  line and print a backtrace of Anti function names. A copy of a generic is
  `app.List<int>.push` there, although its symbol escapes the brackets. Variables are the next step. See `docs/notes/llvm.md`.
- Error origins and stack traces are built. The first `fail` of an error
  writes `at` and, when backtraces are on, `frames`. `e.text()` names the
  position, the causes and the trace. `StackTrace` has `capture`, `frames`,
  `text` and `symbolize`. Backtraces are on in dev mode, and
  `--anti.backtrace` turns them on in release. See `docs/notes/traces.md`.
  `here` and default parameter values are built.
- `may fail` and `fail` are built. A function declared `may fail` returns
  `?*Error` and writes its result through an out pointer. `fail` leaves on the
  error channel, with an error or with a text, `try` forwards inside another
  `may fail` function, and `undo` runs on the fail path. The header writes the
  ABI and the `.antl` records the flag. Every module of the standard library
  follows the form: `text.parse_int`, the three user directories of anti.os,
  every function of anti.fs, `toml.Document.read` and `open`,
  `config.read` and `FileConfig.read`, `log.FileSink.new`, `args.Parser.parse`,
  `reflect.set`, `reflect.call`, `json.unquote`, `plugin.load`,
  `Library.unload`, `regex.compile`, `regex.compile_bytes` and the searches
  of `anti.regex` may fail. The tests `std_may_fail_only` and `tests_may_fail_only` refuse a
  function of `src/std/` or `tests/` written by hand as `-> ?*Error`, apart
  from the tests of that form. A function fails by its `may fail`
  marking alone, and one that returns an error without it is ordinary.
  `fn(A) -> R may fail` is a type, and a call through it takes a handler.
  A `construct` that can fail is written
  `may fail`, a derived one calls `self.super.construct(args)` as its
  first statement, and C makes an object with `anti_<Class>_construct`.
- Anonymous functions, closures and `snapshot fn` are built.
  `fn(m) { }` takes its types from the parameter it is passed to, and a
  closure captures the locals it names by reference through a context in the
  frame. A parameter of function type is two words, the code and a context,
  unless it is `keep`, and a plain field, a global, a result and a plain
  `keep` parameter hold one C function pointer, so a closure never reaches
  them. `concurrent`
  marks a parameter that goes on to `parallel` or `dispatch`, and a closure
  there changes no captured variable whose type is not thread-safe. See
  "Anonymous functions and closures" in `docs/decisions.md` and
  `docs/notes/closures.md`. `snapshot fn` copies what it captures.
  At an `own` field or a `keep own` parameter its snapshot lives on the
  heap as `own fn`, two words that the owner frees and `dup` copies.
- Nested types are built. A class body declares a `struct`, an `enum` or a
  `class`, named as written in the class and as `PeopleList.Node` in the
  symbols, and `PeopleList_Node` in the C header. A public signature of the
  class that names one is refused. See "Nested types" in `docs/decisions.md`
  and `docs/notes/nested-types.md`.
- Tuples are built. `(int, str)` is an anonymous struct with C layout, `(a, b)`
  builds one, `t.0` reads an element, and `let (a, b) = e;` and
  `for i, x in items` are the two forms that take one apart. The header writes
  one struct per distinct tuple of an exported signature, and the `.antl`
  carries the elements.
- Every warning carries a stable name at the end of its message.
  `allow(name, "reason")` silences a warning and `unchecked(name, "reason")`
  overrules a safety check, before a statement, last in a header, after a
  field's type or at the top of the file. A clause that silences nothing is
  `unused-allow` or `unused-unchecked`. A release build refuses every
  warning, `--warnings-as-errors` gives a dev build the same, and `anti check`
  passes it. `catch none` counts a failure as `none`. See "Errors, warnings
  and checks" in `docs/decisions.md` and `docs/notes/warnings.md`.
- Pattern literals are built. `re"..."` is raw and has type `Regex`, a
  struct of `anti.lang` that the compiler declares. antic links PCRE2 and
  checks every literal: a malformed one is an error at the byte PCRE2
  names, and nested repeats over text that overlaps fail the safety check
  `exponential-pattern`. Each module compiles its literals once before
  `main`, in a constructor. `Regex.compile(text)` calls `compile` of
  `anti.regex`, which fails with `BadPattern`. A program that holds
  `anti.regex` links `anti_rt_regex` and `libpcre2-8.a` of `lib/<target>/`.
  `s.matches(r)`, `s.find_all(r)`, `s.replace(r, with)` and `s.split(r)` are
  calls of `anti.regex` with `limit` in both directions. A literal at the call
  cannot fail and stops at the match limit, and any other pattern may fail.
  `ByteRegex` and the same methods of `[]byte` are built, a literal takes its
  mode from where it stands, and a match of bytes is a `ByteMatch`. `patch`
  takes `into`, `at` and `limit` by position until named arguments are built,
  and `to_bytes` and `to_text` are calls of `anti.text`.
  `Match` is a struct of `anti.lang` and `?Match` its `?T`, a match stands
  as a condition, `if let` binds one, and the groups of a literal are fields. See
  "Regular expressions" in `docs/decisions.md` and `docs/notes/patterns.md`.
- `f"..."` and `rf"..."` are built. Each text and each `{expr}` is a call
  on an `anti.text.Builder`, the format specification after a colon gives
  the arguments of the call, and the text is memory of its own that the
  program frees with `free(s.ptr)`. See "Interpolation" in
  `docs/decisions.md`.
- `anti.math` is built, by Q1 and Q2 of "Answers of 2026-11-06". Each
  function of the C library and helper of raymath is one generic name over
  the constraint `Float` of `anti.lang`, which `f32` and `f64` meet, and
  `PI`, `TAU`, `E`, `DEG2RAD` and `RAD2DEG` are `f32`. The runtime carries
  the libm of musl at every level of every target, built by
  `src/native/libm.cmake` with `ANTIC_FP_OPTIONS` under the prefix
  `anti_rt_libm_`, so every target gives the same bits. The exact
  functions of `src/rt/libm.c` are one instruction where the level has it.
  A program of `anti.math` names musl in its notice on every target. See
  `docs/notes/math.md`.
- One NaN on every target is built, form B of Q1 of "Answers of
  2026-11-06, fourth set". `src/antic/llvm_emit_nan.c` writes the select of
  `0x7fc00000` or `0x7ff8000000000000` wherever a program sees the bits of
  a float: memory a view or C reaches, C arguments, results C reads, simd
  lanes and `as f16`. A slot no view reaches takes none. See "One NaN on
  every target" in `docs/notes/math.md`.
- `anti build` and `anti test` reuse what an earlier run of the mode
  compiled, by Q2 of the same answers, with the keys of `src/anti/cache.c`.
  A build links nothing when the key of its program holds, and a dev run of
  `anti test` links the objects of `anti build`. The key names the digest
  of every archive of the runtime archive the link may take, by Q2 of
  "Answers of 2026-11-07". See `docs/notes/build.md`.
- `anti.graphics` is built, as `docs/notes/graphics.md` designs it. A
  program draws with `import anti.graphics;` and no manifest entry, in
  units of the largest square that fits the window, and links raylib
  through `anti.raylib`. `graphics.open` opens the window, `for f in
  w.frames()` is the loop of raylib and `f.move`, `f.turn` and `f.scale`
  give a canvas over the matrix of rlgl. `Display` is the abstract class
  behind the window, `RaylibDisplay` its default provider, and `Recorder`
  records every call without a window, which `[inject.test]` selects with
  `anti.graphics.Recorder.shared`. No raylib type stands in a public
  signature, a frame allocates nothing, which
  `std_graphics_allocations_memory_checks` counts, and `open` fails on any
  thread but the main one, through `anti_rt_main_thread` of the runtime.
  The examples of the note link for all six targets.
  `Window { width, height }` gives the size of a window in screen points,
  and `w.monitor_width()`, `w.monitor_height()`, `w.screen_width()` and
  `w.screen_height()` give the sizes of the monitor and of the window in
  points, by "Answers of 2026-11-09". A flag field changed after a query
  of the monitor makes `w.start(title)` fail, by the second set of the
  same day.
- `f16` is built: sixteen bits in a field, an array, a slice or a variable.
  A read gives an `f32`, a write takes `as f16`, and no operator takes one.
  ARM64 and x86-64-v3 convert in one instruction, and `v1` and `v2` call the
  runtime. See "`f16`" in `docs/decisions.md`.
- `-> never` is built. A call of such a function ends its path, the IR ends
  its block with `IR_UNREACHABLE`, and the LLVM text writes `noreturn cold`.
  `Error.fatal` is `final` and returns `never`. See "Facts that end a path"
  in `docs/work-order-llvm-optimization.md`.
- `*T` never holds `none` and `?*T` may, and a function value follows the same
  rule with `?fn(...)`. Narrowing is per block and follows `&&` and `||`.
  `let m = p else { }` and `p catch` bind the checked value, and every pointer
  of an `extern fn` is `?*T`. A failing function returns `?*Error`.
- `?T` of any type is built. A `?T` of a value is the value and one flag
  byte, a struct with C layout, and follows every rule of `?*T`: `none`,
  the test and the narrowing, `if let`, `let ... else`, `??`, `?.` and the
  guards of `catch`. `?*T` and `?fn(...)` stay one pointer, and a `?T` of a
  type parameter whose argument is a pointer is that pointer. The header
  writes `struct anti_opt_<T>` with `value` and `has`, and `?Match` is a
  `?T` of `Match`. See "Optional values" in `docs/decisions.md`.
- The language hooks are built. `operator fn` takes `iter`, `next`, `value`,
  `index` and `set_index` beside the operators, `for x in e` walks a
  collection and an iterator, `e[i]` and `e[i] = v` call `index` and
  `set_index`, and every iterator has `to_slice`. See "Language hooks and
  iteration" in `docs/decisions.md` and `docs/notes/iteration.md`.
  `for x in e` gives a copy and refuses a change that reaches the copy
  alone. `for x in &e` lends each element for one turn, over a slice, an
  array and an iterator whose `value` gives a `lent *T`. A dev build traps
  when a collection changed while a loop walks it, through
  `anti.lang.Changes` and `anti.lang.Watch`. See "Generics and
  collections" in `docs/decisions.md`.
- The syntax of generics is built. Type parameters in `<>` on functions,
  structs, classes, variants, interfaces and the functions of a class
  body, `N: int`, type arguments in every type, the rule of C# in an
  expression and `>>` closing two lists. `constraint` and `type` are
  items. The checker checks a body against its constraints and each use
  where it stands, and infers the type arguments of a call. Hooks,
  interfaces, `+`, named sets and `Number` of `anti.lang` are
  constraints, and a parameter without them is stored, copied, passed on
  and measured alone. Every use with concrete arguments compiles a copy of
  its own, `max<int>` and `List<int>.push`, a clone of the checked tree
  with the arguments in place. A dev build marks a copy link-once, and a
  release build merges copies whose code is identical. A library file
  carries the checked tree of every generic, and a module that uses one
  makes its copies from it under the path of the generic's module.
  `export type` writes a copy into the C header, and `anti doc` shows
  generics. A function of a class with type parameters of its own, a type
  nested in a generic class, generic synchronized and concurrent classes and
  generic workers compile for the module's own source, and a library file
  carries neither of the first two yet. See "Generics and collections" in
  `docs/decisions.md` and `docs/notes/generics.md`.
- Hashing and order are built. `operator fn hash(self) -> u64` is a hook,
  `x.hash()` gives a `u64` on every type, a struct, a tuple, a variant, a
  `?T`, an array and a slice take the default over their parts in order,
  and a class takes the `hash` of `Object` and replaces it with `concrete
  fn hash`. `lower_hash.c` writes the default, and `src/rt/hash.h` holds
  the constants antic and the runtime share. `anti.lang` ships
  `constraint Ordered = eq + lt;`, and the runtime chooses the seed of the
  hashing collections at start, `lang.hash_seed()` gives it and
  `--anti.hash_seed` fixes it. See "Generics and collections" in
  `docs/decisions.md` and `docs/notes/hashing.md`.
- Direct imports are built. `import anti.text.{Builder, equal};` makes the
  listed items of a module visible without its name, and the module stays
  reachable by its name. A listed name that clashes with a name of the file
  is refused, naming both, and `anti fmt` sorts the list. See "Generics and
  collections" in `docs/decisions.md` and `docs/notes/direct-imports.md`.
- The collections of round five are built, each module a file under
  `src/std/anti/collection/`: `List<T>`, `Deque<T>`, `Ring<T, N>` and
  `Grid<T>`, `Map<K, V>` and `HashMap<K, V>`, `Set<T>`, `HashSet<T>` and
  `BitSet`, `SortedMap<K, V>` and `SortedSet<T>`, `Pool<T>` with `Handle<T>`,
  `Tree<T>` and `PriorityQueue<T>`. The thread-safe ones are `SyncList<T>`,
  `SyncMap<K, V>`, `SyncSet<T>` and `SyncPool<T>` of
  `anti.collection.synchronized` and `ConcurrentMap<K, V>` and
  `SpscRing<T, N>` of `anti.collection.concurrent`. Each has the operations of
  its family and those of `Collection<T>`, and takes an optional allocator when
  it is made. `dup` copies every collection, and `=` between two collections is
  refused. `deserialize` of a collection is not built. See "Generics and
  collections" in `docs/decisions.md`.
- `--memory-checks` is built for antic, `anti build`, `anti run` and `anti
  test`. The back end calls the checks of AddressSanitizer at every load and
  store, the program links its runtime from the runtime archive, the runtime
  marks the blocks it keeps until exit, and `anti run` and `anti test` put the
  report through Anti's symbolizer. `memory_checks_list` finds a pointer into
  a `List` kept across a push that grows it. windows-arm64 refuses the option,
  and windows-x86_64 reports no leaks.
- Of the small things, `switch` on a `str` is built, a chain of calls of
  `anti.text.equal`, with `x in lo..hi`, `p ?? q`, `p?.x` and `p?.f(args)`.
  See "Small things" in `docs/decisions.md`.
- Anti 0.2.0 installs with one command. The six packages, the six symbols archives and
  `SHA256SUMS` are assets of the GitHub release of the tag, which `tools/release-base`
  names. anti-lang.com serves text alone: the two installers, the two
  uninstallers, the downloads page, `SHA256SUMS.sig` of every version and the
  public key, which is the single trust anchor. `tools/site-base` names it. The two halves stand on two hosts on purpose, so
  a forged release needs both. See `docs/distribution.md`.
  An install follows the platform: `~/.local/bin` and `~/.local/share/anti`, or
  `%LOCALAPPDATA%\Programs\anti\bin` and `%LOCALAPPDATA%\anti`. Nothing outside
  the user's profile is written. The packer links macOS against the Apple SDK
  that `tools/macos-sdk-pin` names, never a bare `xcrun`.
- `./r` makes a release, in ten steps from a pushed `main` to the published
  download. The version stands in `tools/version` and its entry in
  `CHANGELOG.md`. `./r --dry-run` runs the first five steps and prints a plan
  for the rest, and on a version that is a tag already it warns where a real
  run refuses. See `docs/work-order-release-script.md`, and its decisions
  under "The release script" in `docs/decisions.md`.
- Anti uses no CI. The Mac runs macos-arm64 and macos-x86_64 under Rosetta,
  anti-linux runs linux-arm64 and linux-x86_64 under `qemu-x86_64`, and
  anti-windows runs windows-arm64 and windows-x86_64 under the x64 emulation
  of Windows. A test of `--memory-checks` for an x86_64 target skips under
  qemu and the emulation of Windows, and runs under Rosetta for every program
  that links at `v1`. The last run on real x86_64 hardware is
  that of 2026-10-08, in `docs/reports/2026-10-08-x86_64-hardware.md`. See
  "Scope and toolchain" in `docs/decisions.md`.
- The `anti` tool holds `new`, `build`, `run`, `sdk export`, `sdk import`,
  `test`, `check`, `fmt`, `doc`, `bind`, `symbols` and `license`, and
  nothing else of `docs/tooling.md`. `anti license` has its five forms, and
  `--project` builds the project to print its notice. `anti build` writes
  `NOTICE.txt` beside a program from `anti.lock` and the bundled modules the
  project imports, and the notice of a program of musl names musl and
  mimalloc. The notice names PCRE2, raylib and miniaudio where the program
  links them, by Q2 of "Answers of 2026-11-01".
- `anti symbols inventory`, `check` and `resolve` are built. They read the
  runtime configuration, find the program beside it and the libraries of
  `plugins` and `[injections]`, and match every binary to an archive by its
  build id. See "The symbols command" in `docs/decisions.md` and
  `docs/notes/symbols.md`.
- `anti.raylib` is built. The build runs `anti bind --clang` on `raylib.h`,
  `rlgl.h`, `raymath.h` and `rcamera.h` of the pinned raylib, one module
  by Q4 of "Answers of 2026-11-01", and compiles it into
  `std/anti/raylib.antl` of the runtime archive, so the tree holds no file
  of it. Every function resolves through the export of `libraylib.a`, and
  the binding needs no shim. A program whose
  import closure holds it links raylib, miniaudio and the system libraries
  of the binding's `link` lines with no option, in the glibc mode on Linux,
  and on Windows the import libraries of gdi32, user32, shell32 and winmm.
  It links for all six targets from the Mac and runs there.
- `anti bind` is built. `anti bind raylib_api.json` and `anti bind --clang
  <header>` write a binding module, a shim for the inline functions and, with
  `--probe`, the ABI probe in C and in Anti. `--clang` runs clang with
  `-Xclang -ast-dump=json` and reads the JSON with the scanner of
  `src/rt/json.c`. `anti bind --header <name>.antl` writes the header of `--lib`.
  `link framework "Name";` and `link linux "Name";` are built, and `anti`
  passes the names to antic. A Linux program that reaches a `link linux`
  line links dynamically against the glibc 2.35 sysroot
  `linux-<cpu>-glibc`, and every other one statically against musl.
  See "The bind command" in `docs/decisions.md` and `docs/notes/bind.md`.
  `anti fmt` writes the canonical form of the formatter rules, and `src/std/` and
  `tests/` stand in it.
- `anti build` is built. It reads `anti.toml`, which a project that
  requires no packages may leave empty, resolves the dependencies into
  `anti.lock`, fetches every library file from a `file://` or `https://`
  repository into the cache of the user and compiles the project. Dev mode
  writes one object per module, cached by the digest of its input, the compiler
  version, the target and the level, the options of the manifest and the
  digests of its imports, with `-g` on. `--release` compiles the
  whole program in one call and writes `<program>-symbols.zip` beside it.
  `--target`, `--cpu`, `--offline`, `--strip-docs`, `--lto` and
  `--lib static|shared` are built, and a project without `main` is a library project. `anti run`
  builds for the host and runs it, and `anti new` writes a starter project. See
  "The build command" in `docs/decisions.md` and `docs/notes/build.md`.
- `anti check` is built, with its four classes in the order of
  `docs/tooling-addendum.md`: the front end on every source, with
  `--targets all` once per target, the `anti` blocks of the doc comments in
  their two contexts, the doc warnings and the formatting, which compares
  each file with what `anti fmt` writes. The first
  failing class ends the run, and the doc-warning class reports and fails
  nothing. No class checks patterns, since the front end checks every
  pattern literal. `antic --front-end` runs the front end
  alone, `--warn-undocumented` reports a `pub` item without a `///`
  comment, and the checker warns where the name a `catch` binds shadows a
  variable. See "The check command" in `docs/decisions.md` and
  `docs/notes/check.md`.
- `anti doc` is built. It writes one page per module and an index of them,
  plain semantic HTML with eight class names and no styling, or Markdown with
  `--markdown`. User docs come from the public interface alone, so a library
  file is enough and the page built from one equals the page built from the
  source, which the test `anti_doc` checks. `--dev` and `--private` read the
  syntax tree for the private items and the `//#` notes and refuse a library
  file. The library file now carries the parameter names of a function of a
  class body and the `worker` mark, and its format version is 100. See "The doc
  command" in `docs/decisions.md` and `docs/notes/doc.md`.
- `tests { }` and `fixtures { }` compile under `antic --tests` alone, and
  `anti test` writes the runner, links it and runs it. Every other build drops
  both blocks after parsing. In a project without `-I`, `anti test` writes
  or reuses the library files of the modules of `src/` as a dev build does,
  and without a file it tests every module there that declares a test, by
  Q4 of "Answers of 2026-11-06, second set".
- The processor levels are built. `--cpu` takes `v1`, `v2` or `v3` on x86_64 and
  `armv8.0`, `armv8.2` or `armv8.5` on ARM64, and each target has a default:
  x86-64-v3 on both x86_64 targets, `armv8.5` on macos-arm64, `armv8.2` on
  windows-arm64 and `armv8.0` on linux-arm64. x86-64-v3 writes the VEX forms of
  the scalar float instructions. The runtime archive holds one anti_rt per
  target and level in `lib/<target>/<level>/`, so a program below the default
  links a runtime of its own level, and its atomics are one instruction at
  `armv8.2` and above. Every program checks the processor at start, against the
  level of the runtime it linked, and refuses a machine below it. `src/antic/cpu.c`
  holds the table, `tools/cpu-levels` holds it for the build and
  `cpu_levels_pin` compares the two.
