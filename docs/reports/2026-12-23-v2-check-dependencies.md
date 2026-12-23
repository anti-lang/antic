# anti check and anti doc in a project with a path dependency

`anti check` and `anti doc` said "cannot find module" for every import of a path
dependency, while `anti build` and `anti test` of the same project worked. The two
commands passed no library file of the dependency graph to the front end. T1340.

## What changed

- `build_dependencies` of `src/anti/build.c` gives a command the dependency graph of the
  project, resolved by the same function as a build. A path dependency that is a project
  is built first, and `anti.lock` is written. A project without a dependency writes nothing.
- `deps_library_files` of `src/anti/deps.c` is the one function that names the library
  files of a graph. The build, `anti test` through the build, `anti check` and `anti doc`
  take them from it. It replaces two loops of `build.c`.
- `anti doc` of a library file leaves the file of the same module out of the graph.
- `anti doc` of one source file takes the module path below `src/`. It wrote the page of
  `labels` in place of `com.example.app.labels`. T1341.

By looking: `anti bind` writes text from C headers, `anti symbols` reads binaries and
archives, and `anti fmt` reads tokens. None of the three looks up a module.

- `anti check` and `anti doc` of one file find the modules of the project that it imports,
  directly or through another. Each gets its library file and no page, no formatting check
  and no place in the count. Its warnings stay warnings, as in a dev build. T1342.
- A run beside another reads whole files. `files_replace` and `files_copy_program` fill a
  file under the number of their process, rename it over the target and leave equal bytes
  alone. The library files, the keys, `anti.lock` and the facts of a link go through them.
  So do the file of digests and the cache of the repositories. T1343.
- The command line can name a source of a dependency. Its compile takes neither the library
  file of its own module from the graph nor one that imports it. T1344.
- The usage says that `check` and `doc` resolve, fetch and build the dependencies.

## Replaced files

Every file that anti writes itself is replaced as a whole, and the test `one_writer` refuses
another way. A link at its path becomes a plain file, since a project from outside may point
one at a file of the user. The new file is opened only when nothing stands under its name.
The next write of the same file removes what a stopped process left.

`anti fmt` keeps a link that the user names and writes the file behind it. A link that it
finds under `src/` becomes a plain file. The lexer takes `export PATH=/x` as well, so such
a link could turn the formatter on the start file of a shell.

The key of a library file holds the digest of the bytes its process wrote (T1345). Where
two builds at once leave an older file under a newer key, the next build writes it again.

antic itself writes in place, and so do the tools anti runs. Before each such run anti
removes the links that stand in `build/` at the paths of its output (T1346). With `-o` of
antic the path is the user's, and a link is followed.

## Open

antic writes objects and programs in `build/` in place. Two builds of one project at once,
with changed sources, may meet there. The cached objects are out of it since T1347, and
the program and the runner of a test are not. A check or a page writes none of them, unless
a path dependency holds `main`.

`check` and `doc` take no `--offline`, which `build` has.

## Tests

`tests/runners/run_anti_path_dependency.cmake` has 34 cases over the projects `app`,
`units` and `base`, each of which depends on the next. Eight of the first eleven failed
before the change. `fmt`, `test` and `no_dependency` passed before it and hold what
worked. `beside_build` runs a build and three checks at once for eight rounds.

Ten fault cases of `anti check` and `anti doc` count one open or two reads more, since the
commands read the manifest again. `anti_check` expected 16 modules of the library, which
has 18 since graphics and audio. It counts them now.

Two DESIGN comments, at the top of `check.c` and over `write_interfaces` of `doc.c`, say
in one sentence more what the resolution of the dependencies writes.
