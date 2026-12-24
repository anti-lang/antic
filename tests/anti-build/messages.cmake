# The messages of `anti build` and of `anti run`, one case each.
# tests/runners/run_anti_messages.cmake states the form of a case.

set(manifest_package "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\n")

# The manifest.
anti_message(manifest_missing
    ARGS build
    ERR "anti: ./anti.toml: no manifest here, so there is no project. `anti new <name>` writes one")
anti_message(manifest_no_toml
    FILES anti.toml "[package\n"
    ARGS build
    ERR "anti: ./anti.toml is no TOML that anti reads")
# Q6 of "Answers of 2026-11-01": `program` of [package] names the
# program, and is refused where it is no file name on every target.
anti_message(manifest_program_blank
    FILES anti.toml "[package]\nprogram = \"my tree\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] program `my tree` is no file name on every target")
anti_message(manifest_program_path
    FILES anti.toml "[package]\nprogram = \"../tree\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] program `../tree` is no file name on every target")
# Q3 of "Answers of 2026-11-01": [package] is optional for a project
# that requires no packages, and one with dependencies needs it.
anti_message(manifest_dependencies_without_package
    FILES anti.toml "[dependencies]\n\"com.example.units\" = { path = \"../units\" }\n"
    ARGS build
    ERR "anti: ./anti.toml: [dependencies] needs a [package] with a `name`, the package that requires them")
# Q3 of "Answers of 2026-11-02": a published package needs its name, so
# a [package] that names publish without it is refused, although anti
# publish is not built.
anti_message(manifest_publish_without_name
    FILES anti.toml "[package]\npublish = \"ff\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a `name`, the package it publishes")
# Q3 of "Answers of 2026-11-06": publish in any form without name is
# refused, and a publish that is no string is refused with name as well.
anti_message(manifest_publish_empty_without_name
    FILES anti.toml "[package]\npublish = \"\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a `name`, the package it publishes")
anti_message(manifest_publish_array_without_name
    FILES anti.toml "[package]\npublish = [\"ff\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a `name`, the package it publishes")
anti_message(manifest_publish_table_without_name
    FILES anti.toml "[package]\npublish = { to = \"ff\" }\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a `name`, the package it publishes")
anti_message(manifest_publish_empty_array_without_name
    FILES anti.toml "[package]\npublish = []\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a `name`, the package it publishes")
anti_message(manifest_publish_header_without_name
    FILES anti.toml "[package.publish]\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a `name`, the package it publishes")
anti_message(manifest_publish_array
    FILES anti.toml "${manifest_package}publish = [\"ff\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a string, the publication target, as publish = \"ff\"")
anti_message(manifest_publish_table
    FILES anti.toml "${manifest_package}publish = { to = \"ff\" }\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a string, the publication target, as publish = \"ff\"")
anti_message(manifest_publish_number
    FILES anti.toml "${manifest_package}publish = 3\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] publish needs a string, the publication target, as publish = \"ff\"")
# H of "Answers of 2026-11-19" in docs/decisions.md: a value of the wrong
# shape is refused with one message that names the key and the shape, as
# publish is refused.
anti_message(manifest_targets_default_as_a_string
    FILES anti.toml "${manifest_package}\n[targets]\ndefault = \"macos-arm64\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [targets] default needs an array of strings")
anti_message(manifest_layout_src_as_an_array
    FILES anti.toml "${manifest_package}\n[layout]\nsrc = [\"src\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [layout] src needs a string")
anti_message(manifest_version_as_a_number
    FILES anti.toml "[package]\nname = \"com.example.app\"\nversion = 1\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] version needs a string")
anti_message(manifest_version
    FILES anti.toml "[package]\nname = \"com.example.app\"\nversion = \"1.x\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [package] version `1.x` is no version of one to three parts of digits, as `1.2.0`")
anti_message(dependency_no_table
    FILES anti.toml "${manifest_package}\n[dependencies]\nunits = \"1.2.0\"\n"
    ARGS build
    ERR "anti: ./anti.toml: the dependency units needs a table, as { version = \"1.0.0\" }")
anti_message(dependency_field
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", branch = \"main\" }\n"
    ARGS build
    ERR "anti: ./anti.toml: a dependency has no branch field")
anti_message(dependency_repository_and_path
    FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"https://example.com/repo\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\", path = \"../units\" }\n"
    ARGS build
    ERR "anti: ./anti.toml: the dependency com.example.units names a repository and a path")
anti_message(dependency_no_version
    FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"https://example.com/repo\"\n\n[dependencies]\n\"com.example.units\" = { repo = \"local\" }\n"
    ARGS build
    ERR "anti: ./anti.toml: the dependency com.example.units names no version")
anti_message(dependency_repository_unknown
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n"
    ARGS build
    ERR "anti: ./anti.toml: the dependency com.example.units names the repository local, which [repositories] does not")

# The table [c], the C code of the project [TOOL-17]. A manifest that is
# refused compiles nothing, so no case below names a compiler that stands.
anti_message(c_sources_without_a_compiler
    FILES anti.toml "${manifest_package}\n[c]\nsources = [\"c/blur.c\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the sources of [c] need a `compiler`, as compiler = \"clang\"")
anti_message(c_source_suffix
    FILES anti.toml "${manifest_package}\n[c]\ncompiler = \"cc\"\nsources = [\"c/blur.cpp\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the source `c/blur.cpp` of [c] does not end in `.c`")
anti_message(c_source_suffix_alone
    FILES anti.toml "${manifest_package}\n[c]\ncompiler = \"cc\"\nsources = [\"c/.c\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the source `c/.c` of [c] does not end in `.c`")
anti_message(c_source_twice
    FILES anti.toml "${manifest_package}\n[c]\ncompiler = \"cc\"\nsources = [\"c/blur.c\", \"c/blur.c\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [c] names the source `c/blur.c` twice")
anti_message(c_path_with_a_control_byte
    FILES anti.toml "${manifest_package}\n[c]\nobjects = [\"c/a\tb.o\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the path c/a\tb.o of [c] holds a control byte")
anti_message(c_flag_with_a_control_byte
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-DA\t-DB\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag -DA\t-DB of [c] holds a control byte")
anti_message(c_flag_of_a_file_of_flags
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-O2\", \"@flags.txt\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag @flags.txt of [c] names a file of flags, and anti would not see a change of it. Write its flags in `flags`")
# clang leaves a header of -isystem out of the dep file with the first four.
anti_message(c_flag_of_a_dep_file
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-O2\", \"-MMD\", \"-MP\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `-MMD` of [c] changes the dep file, which anti asks for itself. Leave it out")
anti_message(c_long_flag_of_a_dep_file
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"--write-user-dependencies\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `--write-user-dependencies` of [c] changes the dep file, which anti asks for itself. Leave it out")
anti_message(c_dep_flag_for_the_preprocessor
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-Wp,-DX,-MMD,x.d\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `-Wp,-DX,-MMD,x.d` of [c] changes the dep file, which anti asks for itself. Leave it out")
anti_message(c_dep_flag_after_xarch
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-Xarch_arm64\", \"-MMD\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `-MMD` of [c] changes the dep file, which anti asks for itself. Leave it out")
anti_message(c_dep_file_after_xclang
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-Xclang\", \"-dependency-file\", \"-Xclang\", \"x.d\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `-dependency-file` of [c] changes the dep file, which anti asks for itself. Leave it out")
# The word after `-Xlinker` is that of the linker, and the next is a flag.
anti_message(c_dep_flag_after_a_linker_word
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-Xlinker\", \"-Xlinker\", \"-MMD\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `-MMD` of [c] changes the dep file, which anti asks for itself. Leave it out")
# An option that takes `-Xlinker` as its value makes the next word a flag of
# the compiler, whatever stands between them.
anti_message(c_dep_flag_after_a_linker_word_as_a_value
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-I\", \"-Xlinker\", \"-MMD\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `-MMD` of [c] changes the dep file, which anti asks for itself. Leave it out")
anti_message(c_long_dep_flag_after_a_linker_word_as_a_value
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-I\", \"-Xlinker\", \"--write-dependencies\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: the flag `--write-dependencies` of [c] changes the dep file, which anti asks for itself. Leave it out")
anti_message(c_source_twice_in_two_spellings
    FILES anti.toml "${manifest_package}\n[c]\ncompiler = \"cc\"\nsources = [\"c/blur.c\", \"./c//./blur.c\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [c] names the source `./c//./blur.c` twice")
anti_message(c_sources_as_a_string
    FILES anti.toml "${manifest_package}\n[c]\nsources = \"c/blur.c\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [c] sources needs an array of strings")
anti_message(c_flags_with_a_number
    FILES anti.toml "${manifest_package}\n[c]\nflags = [\"-O2\", 3]\n"
    ARGS build
    ERR "anti: ./anti.toml: [c] flags needs an array of strings")
anti_message(c_compiler_of_a_target_as_an_array
    FILES anti.toml "${manifest_package}\n[c.linux-x86_64]\ncompiler = [\"cc\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [c.linux-x86_64] compiler needs a string")
anti_message(c_unknown_key
    FILES anti.toml "${manifest_package}\n[c]\nflag = [\"-O2\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [c] has no flag key")
anti_message(c_sources_of_a_target
    FILES anti.toml "${manifest_package}\n[c.linux-x86_64]\nsources = [\"c/blur.c\"]\n"
    ARGS build
    ERR "anti: ./anti.toml: [c.linux-x86_64] has no sources key")
anti_message(c_unknown_target
    FILES anti.toml "${manifest_package}\n[c.plan9-x86_64]\ncompiler = \"cc\"\n"
    ARGS build
    ERR "anti: ./anti.toml: [c.plan9-x86_64] names no target of Anti")

# The build of a project. The module of each is the smallest program.
set(app_source "src/com/example/app.anti")
set(app_text "//! The smallest program.\n\nfn main() -> int\n{\n\treturn 0;\n}\n")
set(library_text "//! The smallest library.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
set(tools --runtime "${RUNTIME}")

# Q6 of "Answers of 2026-11-01": a library project has no program, so
# `program` names nothing there.
anti_message(program_library
    FILES anti.toml "[package]\nprogram = \"tree\"\n"
          src/com/example/lib.anti "${library_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: [package] names the program `tree`, and the project holds no `main`")
anti_message(antic_version
    FILES anti.toml "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\nantic = \"99.0.0\"\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml asks for antic 99.0.0 and this one is ${VERSION}")
# A minimum version of antic that is no version satisfies nothing, as a
# version of an index does, so the build refuses it.
anti_message(antic_version_form
    FILES anti.toml "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\nantic = \"v0.3\"\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: [package] antic `v0.3` is no version of one to three parts of digits, as `${VERSION}`")
# The licence file the manifest names is read for the key of the cache of
# each module, options_key of build.c, before any module is compiled.
anti_message(license_text_missing
    FILES anti.toml "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\nlicense_text = \"LICENSE\"\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: cannot read ./LICENSE")
anti_message(runtime_unknown
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    ENV "XDG_DATA_HOME=${WORK}/data"
    ARGS build
    ERR "anti: the system does not say where the runtime archive is, so the build needs --runtime")
anti_message(no_module
    FILES anti.toml "${manifest_package}" src/notes.txt "No module.\n"
    ARGS build ${tools}
    ERR "anti: ./src holds no .anti file, so this project has no module")
anti_message(target_unknown
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    ARGS build --target plan9-x86_64 ${tools}
    ERR "anti: plan9-x86_64 is no target of Anti")
anti_message(targets_seven
    FILES anti.toml "${manifest_package}\n[targets]\ndefault = [\"macos-arm64\", \"macos-x86_64\", \"linux-arm64\", \"linux-x86_64\", \"windows-arm64\", \"windows-x86_64\", \"macos-arm64\"]\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: anti.toml: [targets] names more than the six targets of Anti")
anti_message(targets_unknown
    FILES anti.toml "${manifest_package}\n[targets]\ndefault = [\"plan9-x86_64\"]\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: anti.toml: [targets] names plan9-x86_64, which is no target of Anti")
# Only the end of the array ends a list of [targets]. T302 of
# docs/audit/tests-findings.md: array_of_key of manifest.c took an empty
# string or an inline table for the end of the list, so the build passed
# over it and every name after it.
anti_message(targets_empty_name
    FILES anti.toml "${manifest_package}\n[targets]\ndefault = [\"${HOST}\", \"\"]\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: anti.toml: [targets] names , which is no target of Anti")
anti_message(targets_all_inline_table
    FILES anti.toml "${manifest_package}\n[targets]\nall = [\"${HOST}\", { name = \"${HOST}\" }]\n"
          ${app_source} "${app_text}"
    ARGS build --target all ${tools}
    ERR "anti: anti.toml: [targets] names , which is no target of Anti")
anti_message(cpu_level
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    ARGS build --target linux-x86_64 --cpu v9 ${tools}
    ERR "anti: v9 is no processor level of linux-x86_64")
# [TOOL-4]: `anti run` takes the options of `anti build` that apply to the
# host. --release and the memory checks have the cases of
# run_anti_memory_default.cmake, --lto has anti_lto_dev, and
# run_offline_no_index below passes --offline.
anti_message(run_cpu_level
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    ARGS run --cpu v9 ${tools}
    ERR "anti: v9 is no processor level of ${HOST}")
# R158 of "Rules of 2026-10-13" in docs/decisions.md: --target all checks
# every target against the level before it builds any. The source does
# not compile, so a build of linux-x86_64 would add the message of antic.
anti_message(cpu_level_of_all_targets
    FILES anti.toml "${manifest_package}"
          ${app_source} "fn main() -> int\n{\n\treturn missing;\n}\n"
    ARGS build --target all --cpu v1 ${tools}
    ERR "anti: v1 is no processor level of linux-arm64")
# R156 of "Rules of 2026-10-13" in docs/decisions.md: the build names
# the path that is a file where its directory belongs, and exits with 1.
anti_message(dist_is_a_file
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
          dist "A file where the directory of the programs belongs.\n"
    ARGS build ${tools}
    ERR "anti: ./dist is a file where a directory belongs")
# A program with the name of a directory of the build linked there before
# T1426 of docs/audit/tests-findings.md, and its file stays.
foreach(directory lib obj)
    anti_message(${directory}_of_the_build_is_a_file
        FILES anti.toml "${manifest_package}"
              ${app_source} "import com.example.app.one;\n\nfn main() -> int\n{\n\treturn one.one();\n}\n"
              src/com/example/app/one.anti "//! One.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
              build/${HOST}/dev/${directory} "A program of an older anti.\n"
        ARGS build ${tools}
        ERR "anti: ./build/${HOST}/dev/${directory} is a file where a directory belongs" "anti: remove ./build and build again")
endforeach()
anti_message(program_is_a_directory
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
          dist/${HOST}/dev/app${EXE}/notes.txt "A directory where the program belongs.\n"
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/app${EXE}")
# R160 of "Rules of 2026-10-13" in docs/decisions.md: run of a library
# project refuses before it builds, and ends with 2. The build would
# write dist/.
anti_message(run_a_library STATUS 2
    FILES anti.toml "[package]\nname = \"com.example.one\"\nversion = \"0.1.0\"\n"
          src/com/example/one.anti "${library_text}"
          dist "A file where the build would make a directory.\n"
    ARGS run ${tools}
    ERR "anti: com.example.one is a library project, which has no `main` to run")
# `TOOL-4`: run builds for the host. A project whose default targets leave
# it out runs all the same, and the build writes nothing for them.
if(HOST STREQUAL "linux-x86_64")
    set(other_target "linux-arm64")
else()
    set(other_target "linux-x86_64")
endif()
anti_message(run_builds_for_the_host STATUS 0
    FILES anti.toml "${manifest_package}\n[targets]\ndefault = [\"${other_target}\"]\n"
          ${app_source} "//! A program that prints one line.\n\nimport anti.io;\n\nfn main() -> int\n{\n\tio.println(\"on the host\");\n\treturn 0;\n}\n"
          dist/${other_target} "A file where a build for that target would make a directory.\n"
    ARGS run ${tools}
    OUT "on the host")
# The dev build of run writes an object per module with -g, and the debug
# map of the program names each. A trace through two modules reads the
# line of each frame from the object of its own module.
set(where_text "//! Where a trace is taken.\n\nimport anti.lang;\n\n/// The trace of the caller.\npub fn taken() -> *lang.StackTrace\n{\n\treturn lang.StackTrace.capture();\n}\n")
set(two_modules_text "//! The lines of a trace through two modules.\n\nimport anti.io;\nimport anti.lang;\nimport com.example.where;\n\nfn main() -> int\n{\n\tlet t = where.taken();\n\tlet named = t.symbolize();\n\tio.eprintln(f\"{named[0].function} {named[0].line}\");\n\tio.eprintln(f\"{named[1].function} {named[1].line}\");\n\tdelete(t);\n\treturn 0;\n}\n")
anti_message(run_lines_of_a_trace_through_two_modules STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${two_modules_text}"
          src/com/example/where.anti "${where_text}"
    ARGS run ${tools}
    ERR "com.example.where.taken 8"
        "com.example.app.main 9")
# A package without a version builds, and the key of its cached objects
# names no version.
anti_message(run_without_a_version STATUS 0
    FILES anti.toml "[package]\nname = \"com.example.app\"\n"
          ${app_source} "//! A program of a package without a version.\n\nimport anti.io;\n\nfn main() -> int\n{\n\tio.println(\"no version\");\n\treturn 0;\n}\n"
    ARGS run ${tools}
    OUT "no version")
# R168 of "Rules of 2026-10-13" in docs/decisions.md: a library project
# without the module whose path is the name of the package builds, with a
# warning.
anti_message(library_without_its_root STATUS 0
    FILES anti.toml "${manifest_package}"
          src/com/example/one.anti "${library_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: warning: the library project com.example.app has no module com.example.app")
# R159 of "Rules of 2026-10-13" in docs/decisions.md: run builds a program
# for this machine, and refuses an option of build that makes none.
foreach(case "target|--target|linux-x86_64" "lib|--lib|static"
        "strip_docs|--strip-docs" "llvm_ar|--llvm-ar|llvm-ar")
    string(REPLACE "|" ";" parts "${case}")
    list(POP_FRONT parts name)
    list(GET parts 0 option)
    anti_message(run_${name} STATUS 2
        ARGS run ${parts}
        ERR "anti: run builds a program for this machine, so it takes no ${option}")
endforeach()
anti_message(path_cycle
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.one\" = { path = \"../one\" }\n"
          ${app_source} "${app_text}"
          ../one/anti.toml "[package]\nname = \"com.example.one\"\nversion = \"0.1.0\"\n\n[dependencies]\n\"com.example.app\" = { path = \"../project\" }\n"
          ../one/src/com/example/one.anti "${library_text}"
    ARGS build ${tools}
    ERR "anti: the path dependencies form a cycle: com.example.app -> com.example.one -> com.example.app")
# platform_absolute_path of src/antic/platform.c calls realpath on the path
# and then on its directory. When both fail for the root of the build,
# that project keeps the path it was given, and the cycle is found one
# project further down. When both fail for the dependency the cycle comes
# back to, the cycle is found all the same.
anti_message(fault_path_cycle_root_unresolved
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.one\" = { path = \"../one\" }\n"
          ${app_source} "${app_text}"
          ../one/anti.toml "[package]\nname = \"com.example.one\"\nversion = \"0.1.0\"\n\n[dependencies]\n\"com.example.app\" = { path = \"../project\" }\n"
          ../one/src/com/example/one.anti "${library_text}"
    FAULT stat:1:EACCES,stat:2:EACCES
    ARGS build ${tools}
    ERR "anti: the path dependencies form a cycle: com.example.one -> com.example.app -> com.example.one")
anti_message(fault_path_cycle_dependency_unresolved
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.one\" = { path = \"../one\" }\n"
          ${app_source} "${app_text}"
          ../one/anti.toml "[package]\nname = \"com.example.one\"\nversion = \"0.1.0\"\n\n[dependencies]\n\"com.example.app\" = { path = \"../project\" }\n"
          ../one/src/com/example/one.anti "${library_text}"
    FAULT stat:3:EACCES,stat:4:EACCES
    ARGS build ${tools}
    ERR "anti: the path dependencies form a cycle: com.example.app -> com.example.one -> com.example.app")
# R165 of "Rules of 2026-10-13" in docs/decisions.md: a cycle is refused at
# any depth. Nine projects stand in a chain below this one, and the last
# names the one before it, nine levels down.
function(write_chain)
    foreach(level RANGE 1 9)
        if(level EQUAL 9)
            set(next 8)
        else()
            math(EXPR next "${level} + 1")
        endif()
        file(WRITE "${PROJECT}/../p${level}/anti.toml"
             "[package]\nname = \"com.example.p${level}\"\nversion = \"0.1.0\"\n\n[dependencies]\n\"com.example.p${next}\" = { path = \"../p${next}\" }\n")
        file(WRITE "${PROJECT}/../p${level}/src/com/example/p${level}.anti"
             "${library_text}")
    endforeach()
endfunction()
anti_message(path_cycle_nine_deep
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.p1\" = { path = \"../p1\" }\n"
          ${app_source} "${app_text}"
    SETUP write_chain
    ARGS build ${tools}
    ERR "anti: the path dependencies form a cycle: com.example.p8 -> com.example.p9 -> com.example.p8")

# A chain of path projects without a cycle has no limit of depth, by the
# entry of R165 in docs/decisions.md, and the headers of the library files
# of a path dependency supply its dependencies, by "Dependencies" in
# docs/tooling.md. The program names one, which names the other. T169 of
# docs/audit/tests-findings.md.
function(write_two_projects)
    file(WRITE "${PROJECT}/../p1/anti.toml"
         "[package]\nname = \"com.example.p1\"\nversion = \"0.1.0\"\n\n[dependencies]\n\"com.example.p2\" = { path = \"../p2\" }\n")
    file(WRITE "${PROJECT}/../p1/src/com/example/p1.anti"
         "//! One.\n\nimport com.example.p2;\n\n/// One.\npub fn one() -> int\n{\n\treturn p2.two() - 1;\n}\n")
    file(WRITE "${PROJECT}/../p2/anti.toml"
         "[package]\nname = \"com.example.p2\"\nversion = \"0.1.0\"\n")
    file(WRITE "${PROJECT}/../p2/src/com/example/p2.anti"
         "//! Two.\n\n/// Two.\npub fn two() -> int\n{\n\treturn 2;\n}\n")
endfunction()
anti_message(path_chain_of_two_projects STATUS 0
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.p1\" = { path = \"../p1\" }\n"
          ${app_source} "//! The program.\n\nimport anti.io;\nimport com.example.p1;\n\nfn main() -> int\n{\n\tif p1.one() == 1 {\n\t\tio.println(\"one\");\n\t}\n\treturn 0;\n}\n"
    SETUP write_two_projects
    ARGS run ${tools}
    OUT "one")
# T179: the same chain, where the package at its end names no version.
function(write_two_projects_without_a_version)
    write_two_projects()
    file(WRITE "${PROJECT}/../p2/anti.toml"
         "[package]\nname = \"com.example.p2\"\n")
endfunction()
anti_message(path_chain_to_a_package_without_a_version STATUS 0
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.p1\" = { path = \"../p1\" }\n"
          ${app_source} "//! The program.\n\nimport anti.io;\nimport com.example.p1;\n\nfn main() -> int\n{\n\tif p1.one() == 1 {\n\t\tio.println(\"one\");\n\t}\n\treturn 0;\n}\n"
    SETUP write_two_projects_without_a_version
    ARGS run ${tools}
    OUT "one")

# The dependencies. The repository of a case is the directory WORK/repo,
# named by its file:// URL, and the cache of the user is WORK/cache.
file_url("${WORK}/repo" repo_url)
set(units_digest "5b0c2d1e7a94f3c6b8d0e1f2a3b4c5d6e7f8091a2b3c4d5e6f708192a3b4c5d6")
set(consumer_manifest "${manifest_package}\n[repositories]\nlocal = \"${repo_url}\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n")
set(units_index "../repo/com.example.units/index.toml")
set(index_head "name = \"com.example.units\"\nrevision = 1\n\n[[version]]\n")
# The index of a repository in the cache: index/<digest of the URL>/<name>.
string(SHA256 repo_digest "${repo_url}")
set(cached_index "${USER_CACHE}/index/${repo_digest}/com.example.units/index.toml")
set(units_module "{ path = \"com.example.units\", sha256 = \"${units_digest}\" }")
# What the resolver adds where the named repository gave no version.
set(no_version "anti: ${repo_url} has no version of com.example.units that satisfies every constraint on it")

anti_message(index_no_toml
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "name = \n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} is no index that anti reads"
        "${no_version}")
anti_message(index_version
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.x\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} names the version 1.x of com.example.units, which is no version"
        "${no_version}")
# A repository whose index of the package is empty holds no version of
# it.
function(write_empty_index)
    file(WRITE "${PROJECT}/${units_index}" "")
endfunction()
anti_message(index_empty
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
    SETUP write_empty_index
    ARGS build ${tools}
    ERR "${no_version}")
anti_message(index_no_module
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = []\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} names no module of com.example.units 1.2.0"
        "${no_version}")
anti_message(index_module_path
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [{ path = \"com/example\", sha256 = \"${units_digest}\" }]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} names the module com/example, which is no module path"
        "${no_version}")
anti_message(index_digest
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [{ path = \"com.example.units\", sha256 = \"5b0c\" }]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} names the digest 5b0c of com.example.units, which is no SHA-256 digest"
        "${no_version}")
anti_message(index_dependency_name
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\ndependencies = [{ name = \"com/example\", version = \"1.0.0\" }]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} names the dependency com/example, which is no package name"
        "${no_version}")
anti_message(index_dependency_constraint
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\ndependencies = [{ name = \"com.example.other\", version = \"1.0/x\" }]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} names the version 1.0/x of com.example.other, which is no constraint"
        "${no_version}")
# T300: an entry of the index that lacks a key the reader needs leaves an
# index that anti does not read, as one that is no TOML. The entry ended
# the list, and the reader took the entries before it alone.
anti_message(index_dependency_without_a_name
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\ndependencies = [{ version = \"1.0.0\" }]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} is no index that anti reads"
        "${no_version}")
anti_message(index_module_without_a_digest
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [{ path = \"com.example.units\" }]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} is no index that anti reads"
        "${no_version}")
anti_message(index_version_without_a_version
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}modules = [${units_module}]\n\n[[version]]\nversion = \"1.2.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} is no index that anti reads"
        "${no_version}")
# A `[[version]]` that holds no key, or empty arrays alone, is an entry of
# its own, which lacks its version as the entry above does. T308 of
# docs/audit/tests-findings.md: the reader of TOML gave the entry after it
# the same number.
anti_message(index_version_without_a_key
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}\n[[version]]\nversion = \"1.2.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} is no index that anti reads"
        "${no_version}")
anti_message(index_version_of_empty_arrays
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}modules = []\n\n[[version]]\nversion = \"1.2.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} is no index that anti reads"
        "${no_version}")
anti_message(index_older_alone
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.1.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "${no_version}")
# `file://localhost/tmp/repo` names the directory that `file:///tmp/repo`
# names. The index is read, and it holds an older version alone.
string(REPLACE "file://" "file://localhost" localhost_url "${repo_url}")
anti_message(repository_of_localhost
    FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"${localhost_url}\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n"
          ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.1.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${localhost_url} has no version of com.example.units that satisfies every constraint on it")
# `file:///C:/nowhere` names the path `C:/nowhere` of Windows, whose
# leading slash is no part of it. No repository stands there. On macOS
# and Linux it is a path of another system, which Q15 of "Answers of
# 2026-10-24" in docs/decisions.md refuses.
set(drive_lines "anti: file:///C:/nowhere has no version of com.example.units that satisfies every constraint on it")
if(NOT HOST MATCHES "^windows-")
    list(PREPEND drive_lines "anti: file:///C:/nowhere/com.example.units/index.toml: a file:// URL names C:/nowhere/com.example.units/index.toml, which is a path of another system")
endif()
anti_message(repository_of_a_drive_letter
    FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"file:///C:/nowhere\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR ${drive_lines})
anti_message(index_is_a_directory
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index}/notes.txt "A directory where the index belongs.\n"
    ARGS build ${tools}
    ERR "anti: ${repo_url}/com.example.units/index.toml: cannot read ${WORK}/repo/com.example.units/index.toml"
        "${no_version}")
anti_message(library_absent
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${repo_url}/com.example.units/1.2.0/com.example.units.antl: the repository holds no such file")
string(SHA256 changed_digest "A library file that changed after its index was written.\n")
anti_message(library_digest
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\n"
          ../repo/com.example.units/1.2.0/com.example.units.antl "A library file that changed after its index was written.\n"
    ARGS build ${tools}
    ERR "anti: com.example.units of com.example.units 1.2.0 has the digest ${changed_digest} and the index names ${units_digest}")
# `anti build` takes --offline, and `anti run` as well. [TOOL-3] [TOOL-4]
anti_message(run_offline_no_index
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
    ARGS run --offline ${tools}
    ERR "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
anti_message(offline_no_index
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
    ARGS build --offline ${tools}
    ERR "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")

# The dependency names no repository, so every one of the manifest is asked.
file_url("${WORK}/second" second_url)
set(asking_manifest "${manifest_package}\n[repositories]\nlocal = \"${repo_url}\"\nsecond = \"${second_url}\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\" }\n")
anti_message(repositories_none_holds
    FILES anti.toml "${asking_manifest}" ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: no repository of the manifest has a version of com.example.units that satisfies every constraint on it")
anti_message(repositories_both_hold
    FILES anti.toml "${asking_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\n"
          ../second/com.example.units/index.toml "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${repo_url} and ${second_url} both hold com.example.units, so the dependency names which one")
# An index that holds the package and no version that answers is an
# answer: that repository has no version of it.
anti_message(repositories_older_alone
    FILES anti.toml "${asking_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.1.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: no repository of the manifest has a version of com.example.units that satisfies every constraint on it")
# By Q5 of "Answers of 2026-10-24" the search then asks the next
# repository, which holds the version. Its library file is not there, and
# the message names the second repository.
anti_message(repositories_older_then_second
    FILES anti.toml "${asking_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.1.0\"\nmodules = [${units_module}]\n"
          ../second/com.example.units/index.toml "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\n"
    ARGS build ${tools}
    ERR "anti: ${second_url}/com.example.units/1.2.0/com.example.units.antl: the repository holds no such file")
anti_message(repositories_one_unread
    FILES anti.toml "${asking_manifest}" ${app_source} "${app_text}"
          ${units_index} "name = \n"
    ARGS build ${tools}
    ERR "anti: ${cached_index} is no index that anti reads"
        "anti: ${repo_url} gave no index of com.example.units that anti reads, so the build cannot tell which repository holds it")

# The URL of a repository.
foreach(case "http|http://example.com/repo|anti: http://example.com/repo/com.example.units/index.toml: http:// names a repository of 127.0.0.1 or localhost alone"
             "scheme|ftp://example.com/repo|anti: ftp://example.com/repo/com.example.units/index.toml: a repository URL is https:// or file://"
             "relative|file://repo|anti: file://repo/com.example.units/index.toml: a file:// URL names an absolute path")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 url)
    list(GET parts 2 line)
    anti_message(repository_url_${name}
        FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"${url}\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n"
              ${app_source} "${app_text}"
        ARGS build ${tools}
        ERR "${line}"
            "anti: ${url} has no version of com.example.units that satisfies every constraint on it")
endforeach()
# curl writes a line of its own before the two of anti, whose text is
# the one of its version, so the case holds a pattern. The dots of the two
# lines stand for themselves there.
set(refusing_url "http://127.0.0.1:1/repo")
set(refusing_lines
    "anti: ${refusing_url}/com.example.units/index.toml: curl fetched nothing"
    "anti: ${refusing_url} has no version of com.example.units that satisfies every constraint on it")
list(JOIN refusing_lines "\n" refusing_pattern)
string(REPLACE "." "\\." refusing_pattern "${refusing_pattern}")
anti_message(repository_refuses
    FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"${refusing_url}\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR_MATCH "curl: [^\n]*\n${refusing_pattern}\n")
# Fault injection: curl of the fetch does not start, through the variable
# ANTI_FAULT of src/rt/fault.h. The pipe of its output is the first
# program of the run and the start of curl the second.
foreach(case "pipe|run:1:EACCES|anti: pipe: Permission denied"
             "start|run:2:EACCES|anti: cannot run curl: Permission denied")
    string(REPLACE "|" ";" case "${case}")
    list(GET case 0 name)
    list(GET case 1 fault)
    list(GET case 2 line)
    anti_message(fault_fetch_curl_${name}
        FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"${refusing_url}\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n"
              ${app_source} "${app_text}"
        FAULT ${fault}
        ARGS build ${tools}
        ERR "${line}" ${refusing_lines})
endforeach()
anti_message(cache_unknown
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
    ENV --unset=HOME --unset=XDG_CACHE_HOME --unset=LOCALAPPDATA
    ARGS build ${tools}
    ERR "anti: the environment does not say where the cache of the user is"
        "${no_version}")
# The file of the digests of the archives of the runtime is a cache of the
# user, cache.c. A build whose environment names no cache, and one whose
# cache is a file, digest the archives again and build the program.
anti_message(digests_without_a_cache STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    ENV --unset=HOME --unset=XDG_CACHE_HOME --unset=LOCALAPPDATA
    ARGS build ${tools})
anti_message(digests_not_written STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
          cache "A file where the cache of the user belongs.\n"
    ENV "XDG_CACHE_HOME=${PROJECT}/cache" "LOCALAPPDATA=${PROJECT}/cache"
    ARGS build ${tools})
# A line of the file of another form is passed over: one too short, one
# without the space before the digest or after it, one whose digest is no
# hex, and a last line without its newline.
string(REPEAT "0" 64 zero_digest)
string(REPEAT "0" 63 short_digest)
function(write_digests_of_another_form)
    file(WRITE "${USER_CACHE}/archive-digests.txt"
         "short\n1 2 3 4x${zero_digest}${zero_digest}/one\n1 2 3 4 ${zero_digest}x/two\n1 2 3 4 ${short_digest}g /three\n1 2 3 4 ${zero_digest} /last")
endfunction()
anti_message(digests_of_another_form STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP write_digests_of_another_form
    ARGS build ${tools})
# Each line is read within its own bytes. T303 of
# docs/audit/tests-findings.md: known_read of cache.c read the numbers of
# an empty line, and of a line cut short after three of its numbers, from
# the line after it, and the build ended out of memory.
function(write_digests_with_an_empty_line)
    file(WRITE "${USER_CACHE}/archive-digests.txt"
         "\n1 2 3 4 ${zero_digest} /one\n")
endfunction()
anti_message(digests_with_an_empty_line STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP write_digests_with_an_empty_line
    ARGS build ${tools})
function(write_digests_with_a_line_cut_short)
    file(WRITE "${USER_CACHE}/archive-digests.txt"
         "1 2 3\n4 ${zero_digest} /one\n")
endfunction()
anti_message(digests_with_a_line_cut_short STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP write_digests_with_a_line_cut_short
    ARGS build ${tools})
# The file is written beside its place first, and a directory that stands
# there leaves the file of the digests as it was.
function(make_digests_temporary)
    file(MAKE_DIRECTORY "${USER_CACHE}/archive-digests.txt.new")
endfunction()
anti_message(digests_temporary_is_a_directory STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP make_digests_temporary
    ARGS build ${tools})
# A directory where the file of the digests belongs takes no file in its
# place, known_write of cache.c, and the build goes on without one.
function(make_digests_directory)
    file(MAKE_DIRECTORY "${USER_CACHE}/archive-digests.txt")
endfunction()
anti_message(digests_file_is_a_directory STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP make_digests_directory
    ARGS build ${tools})
# R164 of "Rules of 2026-10-13" in docs/decisions.md: the manifest reader
# refuses a dependency whose name is no package name, by a repository and
# by a path alike.
anti_message(dependency_name
    FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"${repo_url}\"\n\n[dependencies]\n\"com.example.Units\" = { version = \"1.2.0\", repo = \"local\" }\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: the dependency com.example.Units is no package name")
anti_message(dependency_name_of_a_path
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com/example/units\" = { path = \"../units\" }\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: the dependency com/example/units is no package name")

# A dependency by its path: a directory of library files, or a project.
set(units_manifest "[package]\nname = \"com.example.units\"\nversion = \"0.1.0\"\n")
anti_message(path_holds_no_library
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = \"../libraries\" }\n"
          ${app_source} "${app_text}"
          ../libraries/notes.txt "No library file.\n"
    ARGS build ${tools}
    ERR "anti: ./../libraries holds no library file of the package com.example.units")
# A path that starts at the root is taken as it stands.
anti_message(path_from_the_root_holds_no_library
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = \"${WORK}/libraries\" }\n"
          ${app_source} "${app_text}"
          ../libraries/notes.txt "No library file.\n"
    ARGS build ${tools}
    ERR "anti: ${WORK}/libraries holds no library file of the package com.example.units")
anti_message(path_holds_a_damaged_library
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = \"../libraries\" }\n"
          ${app_source} "${app_text}"
          ../libraries/com/example/units.antl "No library file.\n"
    ARGS build ${tools}
    ERR "anti: ./../libraries/com/example/units.antl: is not a library file")
anti_message(path_holds_another_version
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = \"../units\", version = \"2.0.0\" }\n"
          ${app_source} "${app_text}"
          ../units/anti.toml "${units_manifest}"
          ../units/src/com/example/units.anti "${library_text}"
    ARGS build ${tools}
    ERR "anti: ./../units/dist/${HOST}/dev holds com.example.units 0.1.0, which no constraint on the package takes")

# The manifest of a path dependency is read as the one of the project.
anti_message(path_manifest_no_toml
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = \"../units\" }\n"
          ${app_source} "${app_text}"
          ../units/anti.toml "[package\n"
          ../units/src/com/example/units.anti "${library_text}"
    ARGS build ${tools}
    ERR "anti: ./../units/anti.toml is no TOML that anti reads")
# A module that does not parse ends the build before any module compiles.
anti_message(source_does_not_parse
    FILES anti.toml "${manifest_package}"
          ${app_source} "fn main( -> int\n{\n\treturn 0;\n}\n"
    ARGS build ${tools}
    ERR "./src/com/example/app.anti:1:10: error: expected identifier")
# So does a module that does not lex, which the outline of the module
# reports before the parser runs.
anti_message(source_does_not_lex
    FILES anti.toml "${manifest_package}"
          ${app_source} "fn main() -> int\n{\n\treturn \"open;\n}\n"
    ARGS build ${tools}
    ERR "./src/com/example/app.anti:3:9: error: unterminated string literal")

# The name of a source is the last part of the path of its module.
anti_message(source_name_no_identifier
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
          src/com/example/bad-name.anti "${library_text}"
    ARGS build ${tools}
    ERR "anti: `bad-name` in ./src/com/example/bad-name.anti is not a lowercase identifier")
# Two modules of a project that import each other have no order, and
# the message names the cycle, by R125 of "Rules of 2026-10-13" in
# docs/decisions.md. [P-3]
anti_message(modules_import_each_other
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
          src/com/example/a.anti "//! The first.\n\nimport com.example.b;\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          src/com/example/b.anti "//! The second.\n\nimport com.example.a;\n\n/// Two.\npub fn two() -> int\n{\n\treturn 2;\n}\n"
    ARGS build ${tools}
    ERR "anti: the imports form a cycle: com.example.a -> com.example.b -> com.example.a")
# The cycle runs through a third module, which imports neither.
anti_message(modules_import_in_a_cycle_of_three
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
          src/com/example/a.anti "//! The first.\n\nimport com.example.c;\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          src/com/example/b.anti "//! The second.\n\nimport com.example.a;\n\n/// Two.\npub fn two() -> int\n{\n\treturn 2;\n}\n"
          src/com/example/c.anti "//! The third.\n\nimport com.example.b;\n\n/// Three.\npub fn three() -> int\n{\n\treturn 3;\n}\n"
    ARGS build ${tools}
    ERR "anti: the imports form a cycle: com.example.a -> com.example.c -> com.example.b -> com.example.a")

# [B-7]: a release build has no memory checks, whatever it builds and in
# whatever order the two options stand. The directory holds no project, so
# the command line alone is refused.
foreach(case "build|build;--release;--memory-checks"
        "build_option_first|build;--memory-checks;--release"
        "build_lib|build;--lib;static;--release;--memory-checks"
        "run|run;--release;--memory-checks"
        "license|license;--project;--release;--memory-checks")
    string(REPLACE "|" ";" case "${case}")
    list(POP_FRONT case name)
    anti_message(release_memory_checks_${name} STATUS 2
        ARGS ${case}
        ERR "anti: a release build has no memory checks")
endforeach()
# One of the two options takes back what the other asks for.
foreach(case "on_first|--memory-checks;--no-memory-checks"
        "off_first|--no-memory-checks;--memory-checks")
    string(REPLACE "|" ";" case "${case}")
    list(POP_FRONT case name)
    anti_message(run_memory_checks_${name} STATUS 2
        ARGS run ${case}
        ERR "anti: --memory-checks and --no-memory-checks exclude each other")
endforeach()

# `anti run` puts the standard error of the program through Anti's
# symbolizer, since the memory checks are on. A line that is no frame, a
# frame without its module in brackets and a frame of a module that is no
# file or no program come out as they went in. ASAN_OPTIONS of the caller
# stays before the option of the run. On a Mac alone: Windows keeps the symbolizer of
# AddressSanitizer, and the Linux VM skips the option under emulation.
if(CMAKE_HOST_APPLE)
    set(frame_lines "    #0 0x1 somewhere"
                    "    #1 0x2 (/no/such/module+0x10)"
                    "    #2 0x3 (/no/such/module:arm64+0x10)"
                    "    #3 0x4 (anti.toml+0x10)"
                    "    #4 0x5 (short)")
    set(frame_text "//! A program that writes lines of the form of a frame.\n\nimport anti.io;\n\nfn main() -> int\n{\n")
    foreach(line IN LISTS frame_lines)
        string(APPEND frame_text "\tio.eprintln(\"${line}\");\n")
    endforeach()
    string(APPEND frame_text "\treturn 0;\n}\n")
    anti_message(memory_checks_lines_that_are_no_frames STATUS 0
        FILES anti.toml "${manifest_package}" ${app_source} "${frame_text}"
        ENV ASAN_OPTIONS=detect_leaks=1
        ARGS run ${tools}
        ERR ${frame_lines})
    # A last line without a newline comes out as it went in, with no
    # newline added. The pattern holds the bytes, which ERR would end with
    # a newline.
    anti_message(memory_checks_last_line_without_a_newline STATUS 0
        FILES anti.toml "${manifest_package}"
              ${app_source} "//! A program whose last line has no newline.\n\nimport anti.io;\n\nfn main() -> int\n{\n\tio.eprint(\"no newline\");\n\treturn 0;\n}\n"
        ENV ASAN_OPTIONS=detect_leaks=1
        ARGS run ${tools}
        ERR_MATCH "no newline")
endif()

# The lock file. One that answers the manifest is read in place of the
# indexes.
set(lock_head "version = 1\n\n[[package]]\n")
set(lock_units "name = \"com.example.units\"\nversion = \"1.2.0\"\nrepo = \"${repo_url}\"\nmodules = [\n    ${units_module},\n]\n")
anti_message(lock_offline_no_library
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}${lock_units}"
    ARGS build --offline ${tools}
    ERR "anti: --offline and no cached com.example.units of com.example.units 1.2.0")
anti_message(lock_no_source
    FILES anti.toml "${asking_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.2.0\"\nmodules = [\n    ${units_module},\n]\n"
    ARGS build --offline ${tools}
    ERR "anti: the lock file names com.example.units of com.example.units with no repository and no path")
anti_message(lock_version
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.x\"\nrepo = \"${repo_url}\"\nmodules = [\n    ${units_module},\n]\n"
    ARGS build --offline ${tools}
    ERR "anti: ./anti.lock names 1.x, which is no version, so ./anti.lock is not read"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
anti_message(lock_module_path
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.2.0\"\nrepo = \"${repo_url}\"\nmodules = [\n    { path = \"com/example\", sha256 = \"${units_digest}\" },\n]\n"
    ARGS build --offline ${tools}
    ERR "anti: ./anti.lock names com/example, which is no module path, so ./anti.lock is not read"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
anti_message(lock_digest
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.2.0\"\nrepo = \"${repo_url}\"\nmodules = [\n    { path = \"com.example.units\", sha256 = \"5b0c\" },\n]\n"
    ARGS build --offline ${tools}
    ERR "anti: ./anti.lock names 5b0c, which is no SHA-256 digest, so ./anti.lock is not read"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
anti_message(lock_package_name
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.2.0\"\nrepo = \"${repo_url}\"\nmodules = [\n    ${units_module},\n]\n\n[[package]]\nname = \"Com/Example\"\nversion = \"1.0.0\"\nrepo = \"${repo_url}\"\nmodules = [\n]\n"
    ARGS build --offline ${tools}
    ERR "anti: ./anti.lock names Com/Example, which is no package name, so ./anti.lock is not read"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
anti_message(lock_needs_name
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}${lock_units}needs = [\"Com/Example\"]\n"
    ARGS build --offline ${tools}
    ERR "anti: ./anti.lock names Com/Example, which is no package name, so ./anti.lock is not read"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
# A lock file that answers the manifest takes the library file from the
# cache of the user, and the environment names none.
anti_message(lock_cache_unknown
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}${lock_units}"
    ENV --unset=HOME --unset=XDG_CACHE_HOME --unset=LOCALAPPDATA
    ARGS build ${tools}
    ERR "anti: the environment does not say where the cache of the user is")
anti_message(lock_repository_with_a_quote
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.2.0\"\nrepo = 'file:///re\"po'\nmodules = [\n    ${units_module},\n]\n"
    ARGS build --offline ${tools}
    ERR "anti: ./anti.lock names file:///re\"po, which is no repository URL, so ./anti.lock is not read"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
# R167 of "Rules of 2026-10-13" in docs/decisions.md: a lock file that no
# longer answers the manifest gets one line that says the build writes it
# again, and the resolver asks the repository.
set(lock_again "anti: ./anti.lock no longer answers the manifest, so the build writes it again")
anti_message(lock_of_another_version
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.1.0\"\nrepo = \"${repo_url}\"\nmodules = [\n    ${units_module},\n]\n"
    ARGS build --offline ${tools}
    ERR "${lock_again}"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
# A lock file that is no TOML is an error that names it.
anti_message(lock_that_is_no_toml
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "][\n"
    ARGS build --offline ${tools}
    ERR "anti: ./anti.lock is no TOML that anti reads")
anti_message(lock_of_another_repository
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          anti.lock "${lock_head}name = \"com.example.units\"\nversion = \"1.2.0\"\nrepo = \"file:///elsewhere\"\nmodules = [\n    ${units_module},\n]\n"
    ARGS build --offline ${tools}
    ERR "${lock_again}"
        "anti: --offline and no cached index of com.example.units from ${repo_url}"
        "${no_version}")
# R166 of "Rules of 2026-10-13" in docs/decisions.md: the manifest reader
# refuses a path dependency whose path holds a control byte, before
# anything builds. The project there would build.
string(ASCII 127 delete)
anti_message(path_with_a_control_byte
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = \"../un${delete}its\" }\n"
          ${app_source} "${app_text}"
          ../un${delete}its/anti.toml "${units_manifest}"
          ../un${delete}its/src/com/example/units.anti "${library_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: the path ../un${delete}its of the dependency com.example.units holds a control byte")
# A tab is a control byte as well, which the reader of TOML keeps in a
# string. The reader refuses the path before it looks for the directory.
anti_message(path_with_a_tab
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = \"../un\tits\" }\n"
          ${app_source} "${app_text}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: the path ../un\tits of the dependency com.example.units holds a control byte")
# A double quote stands in a path of POSIX, and the lock file refuses it.
# Windows takes no such name.
if(NOT CMAKE_HOST_WIN32)
    anti_message(lock_path_with_a_double_quote
        FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.units\" = { path = '../un\"its' }\n"
              ${app_source} "${app_text}"
              ../un\"its/anti.toml "${units_manifest}"
              ../un\"its/src/com/example/units.anti "${library_text}"
        ARGS build ${tools}
        ERR "anti: ./anti.lock cannot hold the path ../un\"its, which holds a double quote or a control byte")
endif()

# A dependency of a version of the index names its repository by a URL
# that names no repository.
anti_message(index_dependency_url
    FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
          ${units_index} "${index_head}version = \"1.2.0\"\nmodules = [${units_module}]\ndependencies = [{ name = \"com.example.other\", version = \"1.0.0\", repo = \"ftp://example.com/repo\" }]\n"
    ARGS build ${tools}
    ERR "anti: ftp://example.com/repo: a repository URL is https:// or file://"
        "${no_version}")
# The resolver. Each version of one package asks for the version of the
# other that asks for the other version of it, so no round ends the walk.
function(pair_index out package other first second)
    set(text "name = \"com.example.${package}\"\nrevision = 1\n")
    foreach(pair "1.0.0|${first}" "1.1.0|${second}")
        string(REPLACE "|" ";" pair "${pair}")
        list(GET pair 0 version)
        list(GET pair 1 needs)
        string(APPEND text "\n[[version]]\nversion = \"${version}\"\n"
               "modules = [{ path = \"com.example.${package}\", sha256 = \"${units_digest}\" }]\n"
               "dependencies = [{ name = \"com.example.${other}\", version = \"=${needs}\" }]\n")
    endforeach()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()
pair_index(first_index first second 1.1.0 1.0.0)
pair_index(second_index second first 1.0.0 1.1.0)
anti_message(versions_do_not_settle
    FILES anti.toml "${manifest_package}\n[repositories]\nlocal = \"${repo_url}\"\n\n[dependencies]\n\"com.example.first\" = { version = \"1.0.0\", repo = \"local\" }\n\"com.example.second\" = { version = \"1.0.0\", repo = \"local\" }\n"
          ${app_source} "${app_text}"
          ../repo/com.example.first/index.toml "${first_index}"
          ../repo/com.example.second/index.toml "${second_index}"
    ARGS build ${tools}
    ERR "anti: the dependencies of this project do not settle on one version each")

# The options of a build.
# The key of the program holds the digest of every archive of the
# runtime archive that the link may take, cache_runtime of cache.c, so a
# directory of the level that cannot be read stops the build there. The
# stand-in archive links every part of the real one, and the directory of
# the level is a file. A Windows host makes no symbolic link without the
# right to, so the case stands on the other hosts.
if(NOT CMAKE_HOST_WIN32)
    if(HOST MATCHES "arm64")
        set(unread_level armv8.0)
    else()
        set(unread_level v1)
    endif()
    set(level_stand_in "${WORK}/runtime")
    # Link each entry of the directory from below the real archive into
    # the stand-in, all but the one named skip.
    function(link_entries from skip)
        file(MAKE_DIRECTORY "${level_stand_in}/${from}")
        file(GLOB entries RELATIVE "${RUNTIME}/${from}" "${RUNTIME}/${from}/*")
        foreach(entry IN LISTS entries)
            if(NOT entry STREQUAL skip)
                file(CREATE_LINK "${RUNTIME}/${from}/${entry}"
                     "${level_stand_in}/${from}/${entry}" SYMBOLIC)
            endif()
        endforeach()
    endfunction()
    function(runtime_level_unread)
        link_entries("" lib)
        link_entries(lib "${HOST}")
        link_entries("lib/${HOST}" "${unread_level}")
        file(WRITE "${level_stand_in}/lib/${HOST}/${unread_level}" "")
    endfunction()
    anti_message(runtime_level_unread
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP runtime_level_unread
        ARGS build --cpu ${unread_level} --runtime "${level_stand_in}"
        ERR "anti: cannot read ${level_stand_in}/lib/${HOST}/${unread_level}")
    # The directory of the target that cannot be read stops the build
    # there as well, and so does the directory of the libraries of the
    # sysroot of the target, target_archives of cache.c.
    function(runtime_target_unread)
        link_entries("" lib)
        link_entries(lib "${HOST}")
        file(WRITE "${level_stand_in}/lib/${HOST}" "")
    endfunction()
    anti_message(runtime_target_unread
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP runtime_target_unread
        ARGS build --runtime "${level_stand_in}"
        ERR "anti: cannot read ${level_stand_in}/lib/${HOST}")
    function(runtime_sysroot_unread)
        link_entries("" sysroot)
        link_entries(sysroot "${HOST}")
        link_entries("sysroot/${HOST}" usr)
        link_entries("sysroot/${HOST}/usr" lib)
        file(WRITE "${level_stand_in}/sysroot/${HOST}/usr/lib" "")
    endfunction()
    anti_message(runtime_sysroot_unread
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP runtime_sysroot_unread
        ARGS build --runtime "${level_stand_in}"
        ERR "anti: cannot read ${level_stand_in}/sysroot/${HOST}/usr/lib")
    # An archive of the target that cannot be read stops the build, and
    # the file of the digests keeps the archives read before it alone,
    # known_write of cache.c.
    function(runtime_archive_unread)
        link_entries("" lib)
        link_entries(lib "${HOST}")
        link_entries("lib/${HOST}" "")
        file(WRITE "${level_stand_in}/lib/${HOST}/zz_unread.a" "")
        file(CHMOD "${level_stand_in}/lib/${HOST}/zz_unread.a"
             PERMISSIONS OWNER_WRITE)
    endfunction()
    anti_message(runtime_archive_unread
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP runtime_archive_unread
        ARGS build --runtime "${level_stand_in}"
        ERR "anti: cannot read ${level_stand_in}/lib/${HOST}/zz_unread.a")
    # An archive of the target that is no regular file is refused as one
    # that cannot be read: a FIFO, whose read would wait for a writer, and
    # a link to /dev/zero, whose read would give bytes without end,
    # platform_open_file of src/anti/platform.c. T465 of
    # docs/audit/tests-findings.md: archive_digest of cache.c hashed such
    # a file through fopen, and the build never ended. The cases stop anti
    # after 60 seconds.
    function(runtime_archive_fifo)
        link_entries("" lib)
        link_entries(lib "${HOST}")
        link_entries("lib/${HOST}" "")
        execute_process(COMMAND mkfifo
                                "${level_stand_in}/lib/${HOST}/zz_fifo.a"
                        RESULT_VARIABLE made)
        if(NOT made EQUAL 0)
            message(FATAL_ERROR "mkfifo gave ${made}")
        endif()
    endfunction()
    anti_message(runtime_archive_fifo
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP runtime_archive_fifo
        TIMEOUT 60
        ARGS build --runtime "${level_stand_in}"
        ERR "anti: cannot read ${level_stand_in}/lib/${HOST}/zz_fifo.a")
    function(runtime_archive_device)
        link_entries("" lib)
        link_entries(lib "${HOST}")
        link_entries("lib/${HOST}" "")
        file(CREATE_LINK /dev/zero "${level_stand_in}/lib/${HOST}/zz_zero.a"
             SYMBOLIC)
    endfunction()
    anti_message(runtime_archive_device
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP runtime_archive_device
        TIMEOUT 60
        ARGS build --runtime "${level_stand_in}"
        ERR "anti: cannot read ${level_stand_in}/lib/${HOST}/zz_zero.a")
endif()

# Fault injection: each case makes one call of the system fail in
# anti_faults, through the variable ANTI_FAULT of src/rt/fault.h. A count
# names the call among those of its kind in a dev build of the smallest
# program, or in the run that the case names.
set(dev_dir "./build/${HOST}/dev")
anti_message(fault_out_of_memory
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT alloc:18:ENOMEM
    STATUS 70
    ARGS build ${tools}
    ERR "anti: out of memory")
# Q3 of "Answers of 2026-11-09, third set": memory that runs out in the
# code of antic that anti runs names anti, in alloc.c. The fourth
# allocation is the first of the reader of TOML, which reads the manifest
# and names the bytes, and the tenth one of antic itself. The three after
# the fourth are the list of the keys, the first key and its value. The
# manifest of two units holds the names of the tables before the second
# header in a table of their own.
anti_message(fault_out_of_memory_in_the_manifest_reader
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT alloc:4:ENOMEM
    STATUS 70
    ARGS build ${tools}
    ERR "anti: out of memory for 88 bytes")
anti_message(fault_out_of_memory_for_the_keys_of_the_manifest
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT alloc:5:ENOMEM
    STATUS 70
    ARGS build ${tools}
    ERR "anti: out of memory for 640 bytes")
anti_message(fault_out_of_memory_for_a_key_of_the_manifest
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT alloc:6:ENOMEM
    STATUS 70
    ARGS build ${tools}
    ERR "anti: out of memory for 13 bytes")
anti_message(fault_out_of_memory_for_a_value_of_the_manifest
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT alloc:7:ENOMEM
    STATUS 70
    ARGS build ${tools}
    ERR "anti: out of memory for 16 bytes")
anti_message(fault_out_of_memory_for_the_tables_of_the_manifest
    FILES anti.toml "[[unit]]\na = 1\n[[unit]]\nb = 2\n"
    FAULT alloc:8:ENOMEM
    STATUS 70
    ARGS build ${tools}
    ERR "anti: out of memory for 2048 bytes")
anti_message(fault_out_of_memory_in_the_code_of_antic
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT alloc:10:ENOMEM
    STATUS 70
    ARGS build ${tools}
    ERR "anti: out of memory")
anti_message(fault_lock_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:4:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ./anti.lock")
anti_message(fault_source_directory_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:5:EACCES
    ARGS build ${tools}
    ERR "anti: cannot read ./src")
anti_message(fault_source_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:8:EACCES
    ARGS build ${tools}
    ERR "anti: cannot read ./${app_source}")
anti_message(fault_key_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:20:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ${dev_dir}/lib/com/example/app.antl.key")
# [TOOL-2] A source that changes between its compile and its key. The word RUN
# runs the command before the call. T1349 of docs/audit/tests-findings.md, and
# run_anti_input_changed.cmake takes every other moment.
anti_message(fault_source_changed
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    ENV "ANTI_FAULT_RUN=echo // >> ${app_source}"
    FAULT rename:2:RUN
    ARGS build ${tools}
    ERR "anti: `./${app_source}` changed while the build read it, build again")
# DESIGN: the link writes the objects of a dev build under the whole path of
# the project, and the build opens each directory of that path once when it
# removes them, after two calls of stat. So a case that fails a call after
# the link counts from the depth of the project, and holds in a checkout at
# any path.
file(REAL_PATH "${PROJECT}" project_path)
string(REGEX MATCHALL "/[^/]+" project_depth "${project_path}")
list(LENGTH project_depth project_depth)
math(EXPR open_first_links "47 + ${project_depth}")
math(EXPR open_program_key "54 + ${project_depth}")
math(EXPR open_copy "56 + ${project_depth}")
math(EXPR open_imports "59 + ${project_depth}")
math(EXPR open_sources "61 + ${project_depth}")
math(EXPR open_notice "63 + ${project_depth}")
math(EXPR open_license "66 + ${project_depth}")
math(EXPR stat_copy "49 + 2 * ${project_depth}")
# files_copy_program of files.c: the open of the copy, and the rename that
# puts it in place.
anti_message(fault_program_not_copied
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_copy}:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/app${EXE}")
anti_message(fault_program_not_replaced
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT rename:10:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/app${EXE}")
# The close of the copy, which flushes its last bytes, and the stat of the
# program whose permissions the copy takes, files_copy_program of files.c.
# The lock, which files_write of files.c writes, flushes its bytes at the
# second close of the run.
anti_message(fault_lock_not_closed
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT close:2:ENOSPC
    ARGS build ${tools}
    ERR "anti: cannot write ./anti.lock")
anti_message(fault_program_not_closed
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT close:36:ENOSPC
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/app${EXE}")
anti_message(fault_program_permissions_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT stat:${stat_copy}:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/app${EXE}")
anti_message(fault_sources_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_sources}:EACCES
    ARGS build ${tools}
    ERR "anti: cannot read ${RUNTIME}/licenses/sources.txt")
anti_message(fault_notice_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_notice}:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/NOTICE.txt")
# own_package of build.c reads the licence file again for the notice,
# after the module compiled with its digest.
anti_message(fault_license_text_unread_for_the_notice
    FILES anti.toml "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\nlicense_text = \"LICENSE\"\n"
          LICENSE "MIT\n" ${app_source} "${app_text}"
    FAULT open:${open_license}:EACCES
    ARGS build ${tools}
    ERR "anti: cannot read ./LICENSE")
anti_message(fault_build_directory_not_made
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT mkdir:2:EACCES
    ARGS build ${tools}
    ERR "anti: cannot make ${dev_dir}")
# T153: the directory of the library file of a module, unit_file of
# units.c, which build.c left without a message. The module that links
# has no object of its own, since antic compiles it from its source, so
# the directory of an object stands in the case after the next.
anti_message(fault_library_file_directory_not_made
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT mkdir:15:EACCES
    ARGS build ${tools}
    ERR "anti: cannot make ${dev_dir}/lib/com/example")
# T153: the directory of the object of a module that the program imports,
# module_object of build.c.
anti_message(fault_imported_object_directory_not_made
    FILES anti.toml "${manifest_package}"
          ${app_source} "//! The program.\n\nimport com.example.one;\n\nfn main() -> int\n{\n\treturn one.one() - 1;\n}\n"
          src/com/example/one.anti "${library_text}"
    FAULT mkdir:27:EACCES
    ARGS build ${tools}
    ERR "anti: cannot make ${dev_dir}/obj/com/example")
# T152: the library file of the module, which the link reads for its
# module, stops part of the way, driver_frameworks of driver_search.c.
anti_message(fault_library_read_partway
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT read:28:EACCES
    ARGS build ${tools}
    ERR "antic: cannot read ${dev_dir}/lib/com/example/app.antl")
# The release build writes the text of its one link, which takes -g, the
# twin of the program, the map of the sections and the symbols archive.
set(release_dir "./build/${HOST}/release")
# The directory of the process that the program is linked in, linked.c.
set(release_link "${release_dir}/app.PID.new")
anti_message(fault_map_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT write:7:ENOSPC
    ARGS build --release ${tools}
    ERR "anti: cannot write ${release_link}/app.map")
anti_message(fault_symbols_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT write:13:ENOSPC
    ARGS build --release ${tools}
    ERR "anti: cannot write ./dist/${HOST}/release/app-symbols.zip")
anti_message(fault_debug_text_not_created
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:35:EACCES
    ARGS build --release ${tools}
    ERR "antic: cannot create ${release_link}/app.ll")
# The link stays in the build directory as the twin of the program, which
# build_release of build.c copies before it strips the program.
anti_message(fault_debug_twin_not_copied
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT write:5:ENOSPC
    ARGS build --release ${tools}
    ERR "anti: cannot write ${release_link}/app.debug${EXE}")
# On macOS dsymutil gathers the debug information of the link, with its
# standard error on a pipe, and llvm-strip writes the program,
# driver_strip_debug of driver_link.c. The pipe is the third program of
# the run, dsymutil the fourth and llvm-strip the fifth. Between the two
# tools the build reads the link and the DWARF of the dSYM for its lines,
# the forty-sixth and the forty-seventh open, by check 2 of "Answers of
# 2026-11-08".
if(CMAKE_HOST_APPLE)
    anti_message(fault_dsymutil_no_pipe
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT run:3:EACCES
        ARGS build --release ${tools}
        ERR "anti: pipe: Permission denied"
            "antic: dsymutil failed")
    anti_message(fault_dsymutil_not_run
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT run:4:EACCES
        ARGS build --release ${tools}
        ERR "anti: cannot run ${RUNTIME}/bin/dsymutil: Permission denied"
            "antic: dsymutil failed")
    anti_message(fault_strip_not_run
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT run:5:EACCES
        ARGS build --release ${tools}
        ERR "anti: cannot run ${RUNTIME}/bin/llvm-strip: Permission denied"
            "antic: llvm-strip failed")
    anti_message(fault_link_unread_for_lines
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT open:46:EACCES
        ARGS build --release ${tools}
        ERR "antic: cannot open ${release_link}/app.debug")
    anti_message(fault_dsym_unread_for_lines
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT open:47:EACCES
        ARGS build --release ${tools}
        ERR "antic: cannot open ${release_link}/app.debug.dSYM/Contents/Resources/DWARF/app.debug")
endif()
# T212: dsymutil exits with 0 when it cannot open an object of the debug
# map, and the dSYM it writes then holds no line. A release build refuses
# both by "Answers of 2026-11-08". Each case runs a stand-in archive that
# links every part of the real one, with a dsymutil of its own.
if(CMAKE_HOST_APPLE)
    set(stand_in "${WORK}/runtime")
    string(REGEX REPLACE "^macos-" "" host_arch "${HOST}")
    function(stand_in_dsymutil script)
        file(MAKE_DIRECTORY "${stand_in}/bin")
        file(GLOB parts RELATIVE "${RUNTIME}" "${RUNTIME}/*")
        foreach(part IN LISTS parts)
            if(NOT part STREQUAL "bin")
                file(CREATE_LINK "${RUNTIME}/${part}" "${stand_in}/${part}"
                     SYMBOLIC)
            endif()
        endforeach()
        file(GLOB tools RELATIVE "${RUNTIME}/bin" "${RUNTIME}/bin/*")
        foreach(tool IN LISTS tools)
            if(NOT tool STREQUAL "dsymutil")
                file(CREATE_LINK "${RUNTIME}/bin/${tool}"
                     "${stand_in}/bin/${tool}" SYMBOLIC)
            endif()
        endforeach()
        file(WRITE "${stand_in}/bin/dsymutil" "#!/bin/sh\n${script}")
        file(CHMOD "${stand_in}/bin/dsymutil"
             PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
    endfunction()
    # The dsymutil of the archive, after the LTO object that the debug map
    # names is removed. Its first argument is the link.
    function(dsymutil_without_object)
        stand_in_dsymutil("rm -f \"$(dirname \"$1\")\"/*.lto/*.o\nexec \"${RUNTIME}/bin/dsymutil\" \"$@\"\n")
    endfunction()
    set(lto_object "${release_link}/app.lto/0.${host_arch}.lto.o")
    anti_message(dsymutil_object_not_opened
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP dsymutil_without_object
        ARGS build --release --runtime "${stand_in}"
        ERR "warning: (${host_arch}) ${lto_object} unable to open object file: No such file or directory"
            "warning: no debug symbols in executable (-arch ${host_arch})"
            "antic: dsymutil could not open ${lto_object}, an object of the debug map of ${release_link}/app")
    # A dsymutil that finds no object of the debug map and says nothing:
    # it runs without --oso-prepend-path, from the project, where the
    # relative path of the debug map names no file, and drops its
    # standard error. The link, -o and the dSYM are its first three
    # arguments.
    function(dsymutil_without_lines)
        stand_in_dsymutil("exec \"${RUNTIME}/bin/dsymutil\" \"$1\" -o \"$3\" 2>/dev/null\n")
    endfunction()
    anti_message(dsym_without_lines
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP dsymutil_without_lines
        ARGS build --release --runtime "${stand_in}"
        ERR "antic: dsymutil wrote no line table for the code of ${release_link}/app")
    # A dsymutil whose standard error holds lines of other kinds: a line
    # that is no warning, a warning without a path and one of another
    # reason, which ends without a line feed. The build passes, and the
    # lines go on as dsymutil wrote them, dsymutil_unopened of
    # driver_link.c.
    function(dsymutil_other_lines)
        stand_in_dsymutil("printf 'note: a line of another kind\\nwarning: (${host_arch})\\nwarning: (${host_arch}) a warning of another kind' >&2\nexec \"${RUNTIME}/bin/dsymutil\" \"$@\"\n")
    endfunction()
    anti_message(dsymutil_other_lines STATUS 0
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP dsymutil_other_lines
        ARGS build --release --runtime "${stand_in}"
        ERR_MATCH "note: a line of another kind\nwarning: \\(${host_arch}\\)\nwarning: \\(${host_arch}\\) a warning of another kind")
    # A dSYM whose link then lost what dsym_has_lines of driver_link.c
    # reads: its bytes, the symbol of the entry, or the debug map.
    function(dsymutil_then_empty_link)
        stand_in_dsymutil("\"${RUNTIME}/bin/dsymutil\" \"$@\" || exit 1\n: > \"$1\"\n")
    endfunction()
    function(dsymutil_then_strip_symbols)
        stand_in_dsymutil("\"${RUNTIME}/bin/dsymutil\" \"$@\" || exit 1\nexec \"${RUNTIME}/bin/llvm-strip\" --strip-all \"$1\"\n")
    endfunction()
    function(dsymutil_then_strip_debug_map)
        stand_in_dsymutil("\"${RUNTIME}/bin/dsymutil\" \"$@\" || exit 1\nexec \"${RUNTIME}/bin/llvm-strip\" -S \"$1\"\n")
    endfunction()
    foreach(lost empty_link strip_symbols strip_debug_map)
        anti_message(dsym_link_${lost}
            FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
            SETUP dsymutil_then_${lost}
            ARGS build --release --runtime "${stand_in}"
            ERR "antic: dsymutil wrote no line table for the code of ${release_link}/app")
    endforeach()
    # The debug map names its object from the build directory, which the
    # link makes absolute, link_facts of driver_link.c: the 23rd and the
    # 24th stat. The message names the root, by Q6 of
    # "Answers of 2026-11-11". Under --lto none it names the object of the
    # program, the 26th and the 27th.
    anti_message(fault_debug_map_root_not_found
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT stat:23:EACCES,stat:24:EACCES
        ARGS build --release ${tools}
        ERR "antic: cannot find the directory of ${release_link}")
    anti_message(fault_debug_map_object_not_found
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT stat:26:EACCES,stat:27:EACCES
        ARGS build --release --lto none ${tools}
        ERR "antic: cannot find the directory of ${release_link}/app.o")
endif()
# A library project copies each library file into dist/, build.c.
anti_message(fault_library_not_copied
    FILES anti.toml "[package]\nname = \"com.example\"\nversion = \"0.1.0\"\n"
          src/com/example.anti "${library_text}"
    FAULT open:20:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/com/example.antl")
# anti run without the memory checks starts the program it built as the
# third program of the run, and the third wait is the link before it. The
# option stands here because the subject is the start without a pipe, and
# fault_checked_run_not_started below holds the one of a run with the
# checks.
anti_message(fault_run_not_started
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT run:3:EACCES
    STATUS 255
    ARGS run --no-memory-checks ${tools}
    ERR "anti: cannot run ./dist/${HOST}/dev/app${EXE}: Permission denied")
anti_message(fault_run_not_waited
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT wait:4:EINVAL
    STATUS 255
    ARGS run --no-memory-checks ${tools}
    ERR "anti: waiting for ./dist/${HOST}/dev/app${EXE}: Invalid argument")
# The symbols archive of a release build reads the program for its build
# id, its twin with debug information for the map of its sections, and
# that twin and the map again for the archive, symmap.c and zip.c. On
# macOS the first reads are the 48th to the 50th open of the build, after the
# two of the check of the dSYM, which no other host makes. The map is written
# in the directory of the link. The key then takes the digest of every file of
# the link, and the walk of the dSYM and of the objects of the LTO opens 18
# files and directories more there. The archive reads the files at their places
# from the 99th open on.
set(dsym_opens 0)
set(stored_opens 0)
if(CMAKE_HOST_APPLE)
    set(dsym_opens 2)
    set(stored_opens 20)
endif()
math(EXPR open_id "46 + ${dsym_opens}")
math(EXPR open_twin "47 + ${dsym_opens}")
math(EXPR open_entry "79 + ${stored_opens}")
math(EXPR open_map "81 + ${stored_opens}")
anti_message(fault_program_unread_for_id
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_id}:EACCES
    ARGS build --release ${tools}
    ERR "anti: cannot read ${release_link}/app${EXE}")
anti_message(fault_debug_program_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_twin}:EACCES
    ARGS build --release ${tools}
    ERR "anti: cannot read ${release_link}/app.debug${EXE}")
anti_message(fault_archive_entry_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_entry}:EACCES
    ARGS build --release ${tools}
    ERR "anti: cannot read ${release_dir}/app.debug${EXE}")
anti_message(fault_archive_map_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_map}:EACCES
    ARGS build --release ${tools}
    ERR "anti: cannot read ${release_dir}/app.map")
# The map of a stripped Mach-O program takes the lines of its functions
# from the DWARF of the dSYM, macho_lines of symmap.c, and the archive
# carries that DWARF, by Q1 of "Answers of 2026-11-07, sixth set". T154:
# a file that cannot be read stops the build.
if(CMAKE_HOST_APPLE)
    set(dwarf "${release_link}/app.debug.dSYM/Contents/Resources/DWARF/app.debug")
    anti_message(fault_dsym_unread_for_map
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT open:50:EACCES
        ARGS build --release ${tools}
        ERR "anti: cannot read ${dwarf}")
    anti_message(fault_archive_dsym_unread
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT open:100:EACCES
        ARGS build --release ${tools}
        ERR "anti: cannot read ${release_dir}/app.debug.dSYM/Contents/Resources/DWARF/app.debug")
endif()
# anti run with the memory checks starts the program with its standard error
# on a pipe, which anti reads for the report of AddressSanitizer,
# platform_run_lines of the platform layer of antic. The pipe is the third
# program of the run and the start of the program the fourth.
if(CMAKE_HOST_APPLE)
    anti_message(fault_checked_run_no_pipe
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT run:3:EACCES
        STATUS 255
        ARGS run ${tools}
        ERR "anti: pipe: Permission denied")
    anti_message(fault_checked_run_not_started
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT run:4:EACCES
        STATUS 255
        ARGS run ${tools}
        ERR "anti: cannot run ./dist/${HOST}/dev/app${EXE}: Permission denied")
    anti_message(fault_checked_run_not_waited
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        FAULT wait:4:EINVAL
        STATUS 255
        ARGS run ${tools}
        ERR "anti: waiting for ./dist/${HOST}/dev/app${EXE}: Invalid argument")
endif()
# The fetch of a dependency from the repository of a file:// URL, fetch of
# repo.c. Each file is copied from the repository to a new file in the
# cache, read back and written to its place by files_replace of files.c.
# The index of the repository takes the opens 3 to 7 and the writes 1 and
# 2. The build then writes the stamp beside the index and reads the index,
# and the module takes the opens 11 to 15 and the writes 4 and 5. The module of the repository is no library file, so a fetch that
# succeeds ends at antic.
set(fetched_text "Not a library file.\n")
string(SHA256 fetched_digest "${fetched_text}")
set(fetched_index "${index_head}version = \"1.2.0\"\nmodules = [{ path = \"com.example.units\", sha256 = \"${fetched_digest}\" }]\n")
# A case of the fetch: its name, its fault and the lines of its standard
# error. The text of the program holds a `;`, which a list of the files
# would split.
function(fetch_message name fault)
    anti_message(${name}
        FILES anti.toml "${consumer_manifest}" ${app_source} "${app_text}"
              ../repo/com.example.units/1.2.0/com.example.units.antl
              "${fetched_text}"
              ${units_index} "${fetched_index}"
        FAULT ${fault}
        ARGS build ${tools}
        ERR ${ARGN})
endfunction()
set(fetched_module "${USER_CACHE}/pkg/com.example.units/1.2.0/com.example.units.antl")
fetch_message(fault_fetch_index_unread open:3:EACCES
    "anti: ${repo_url}/com.example.units/index.toml: cannot read ${WORK}/repo/com.example.units/index.toml"
    "${no_version}")
fetch_message(fault_fetch_cached_index_unread read:8:EIO
    "anti: cannot read ${cached_index}"
    "${no_version}")
fetch_message(fault_fetch_stamp_not_written open:10:EACCES
    "anti: cannot write ${cached_index}.checked"
    "antic: `${fetched_module}` is not a library file")
fetch_message(fault_fetch_module_unread open:12:EACCES
    "anti: ${repo_url}/com.example.units/1.2.0/com.example.units.antl: cannot read ${WORK}/repo/com.example.units/1.2.0/com.example.units.antl")
fetch_message(fault_fetch_module_digest_unread read:14:EIO
    "anti: cannot read ${fetched_module}")
# T156: a file of the cache that the system does not take. The copy
# into the cache names the file of the repository as unread. Every other
# failure names the file of the cache.
fetch_message(fault_fetch_index_copy_not_written write:1:ENOSPC
    "anti: cannot write ${cached_index}"
    "${no_version}")
fetch_message(fault_fetch_index_not_cached write:2:ENOSPC
    "anti: cannot write ${cached_index}"
    "${no_version}")
fetch_message(fault_fetch_module_not_cached write:5:ENOSPC
    "anti: cannot write ${fetched_module}")
fetch_message(fault_fetch_module_copy_unread read:12:EIO
    "anti: cannot read ${fetched_module}")
# T153: a directory of the cache that the system refuses, where
# files_make_dirs makes each directory of the path in turn, one call of
# mkdir for each `/` of it. The directory of the index comes first, then
# the one of the package, and the case refuses the last call of each.
set(index_directory "${USER_CACHE}/index/${repo_digest}/com.example.units")
set(package_directory "${USER_CACHE}/pkg/com.example.units/1.2.0")
string(REGEX MATCHALL "/" index_slashes "${index_directory}")
string(REGEX MATCHALL "/" package_slashes "${package_directory}")
list(LENGTH index_slashes index_mkdir)
list(LENGTH package_slashes package_mkdir)
math(EXPR package_mkdir "${index_mkdir} + ${package_mkdir}")
fetch_message(fault_fetch_index_directory_not_made mkdir:${index_mkdir}:EACCES
    "anti: cannot make ${index_directory}"
    "${no_version}")
fetch_message(fault_fetch_package_directory_not_made
    mkdir:${package_mkdir}:EACCES
    "anti: cannot make ${package_directory}")
# A dependency of a path, units/lib in the project, whose build writes its
# library file into its dist/ first, resolve_from_path of deps.c. The
# build of the program then reads it for the key of each object,
# imports_key of build.c, for the closure of the link, build_dev of
# build.c, and in the link itself, driver_frameworks of driver_search.c and
# libraries_interfaces of driver.c.
set(path_dependent "${manifest_package}\n[dependencies]\n\"com.example\" = { path = \"units/lib\" }\n")
set(path_program "//! A program of a dependency.\n\nimport com.example;\n\nfn main() -> int\n{\n\treturn example.one() - 1;\n}\n")
set(path_library "./units/lib/dist/${HOST}/dev/com/example.antl")
function(path_message name fault)
    anti_message(${name}
        FILES anti.toml "${path_dependent}" ${app_source} "${path_program}"
              units/lib/anti.toml "[package]\nname = \"com.example\"\nversion = \"0.1.0\"\n"
              units/lib/src/com/example.anti "${library_text}"
        FAULT ${fault}
        ARGS build ${tools}
        ERR ${ARGN})
endfunction()
path_message(fault_path_listing_unstated stat:20:EACCES
    "anti: cannot read ./units/lib/dist/${HOST}/dev/com")
path_message(fault_path_module_unread open:28:EACCES
    "anti: cannot read ${path_library}")
path_message(fault_path_module_digest_unread open:31:EACCES
    "anti: cannot read ${path_library}")
path_message(fault_path_key_unread open:50:EACCES
    "anti: cannot read ${path_library}")
path_message(fault_path_closure_unread open:60:EACCES
    "anti: cannot read ${path_library}")
path_message(fault_path_link_unopened open:62:EACCES
    "antic: cannot open ${path_library}")
path_message(fault_path_interface_unopened open:65:EACCES
    "antic: cannot open ${path_library}")
path_message(fault_path_interfaces_unopened open:66:EACCES
    "antic: cannot open ${path_library}")
# The library file of the program's own module, read for the closure of
# the link, driver_libraries of driver_search.c and build_dev of build.c.
anti_message(fault_closure_unopened
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:22:EACCES
    ARGS build ${tools}
    ERR "antic: cannot open ${dev_dir}/lib/com/example/app.antl")

# The paths of build.c that batch 3d of the third phase of coverage sorted.
# program_reuse of build.c makes the key of the program from the import
# closure of the module that links, its twenty-fifth open, and from the
# objects and the licence text of a program of two modules. The key and
# the facts of the link go beside the program, program_store.
anti_message(fault_imports_unread_for_the_program_key
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:25:EACCES
    ARGS build ${tools}
    ERR "antic: cannot open ${dev_dir}/lib/com/example/app.antl")
set(two_text "//! The program.\n\nimport com.example.one;\n\nfn main() -> int\n{\n\treturn one.one() - 1;\n}\n")
anti_message(fault_license_text_unread_for_the_program_key
    FILES anti.toml "${manifest_package}license_text = \"LICENSE\"\n"
          LICENSE "MIT\n" ${app_source} "${two_text}"
          src/com/example/one.anti "${library_text}"
    FAULT open:69:EACCES
    ARGS build ${tools}
    ERR "anti: cannot read ./LICENSE")
anti_message(fault_object_unread_for_the_link
    FILES anti.toml "${manifest_package}license_text = \"LICENSE\"\n"
          LICENSE "MIT\n" ${app_source} "${two_text}"
          src/com/example/one.anti "${library_text}"
    FAULT open:75:EACCES
    ARGS build ${tools}
    ERR "anti: cannot read ${dev_dir}/obj/com/example/one.o")
anti_message(fault_object_not_written
    FILES anti.toml "${manifest_package}license_text = \"LICENSE\"\n"
          LICENSE "MIT\n" ${app_source} "${two_text}"
          src/com/example/one.anti "${library_text}"
    FAULT open:65:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ${dev_dir}/obj/com/example/one.o")
anti_message(fault_object_key_not_written
    FILES anti.toml "${manifest_package}license_text = \"LICENSE\"\n"
          LICENSE "MIT\n" ${app_source} "${two_text}"
          src/com/example/one.anti "${library_text}"
    FAULT open:67:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ${dev_dir}/obj/com/example/one.o.key")
anti_message(fault_links_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_first_links}:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ${dev_dir}/app.PID.new/app.links")
anti_message(fault_program_key_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_program_key}:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ${dev_dir}/app.key")
# deliver_notice of build.c reads the import closure of the program.
anti_message(fault_imports_unread_for_the_notice
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_imports}:EACCES
    ARGS build ${tools}
    ERR "antic: cannot open ${dev_dir}/lib/com/example/app.antl")
# copy_into of build.c makes the directory of dist/ before the copy.
anti_message(fault_dist_directory_not_made
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT mkdir:34:EACCES
    ARGS build ${tools}
    ERR "anti: cannot write ./dist/${HOST}/dev/app${EXE}")
# An unnamed project takes the name of its directory, which a project
# whose path cannot be made absolute names as `.`, name_program of
# build.c: the eleventh and the twelfth stat.
anti_message(fault_project_directory_not_found
    FILES anti.toml "" ${app_source} "${app_text}"
    FAULT stat:11:EACCES,stat:12:EACCES
    ARGS build ${tools}
    ERR "anti: the project directory `.` is no file name on every target, and `program` of [package] names the program")
# A path dependency whose manifest names no package takes the name of
# its directory, as its path in the manifest writes it, `../one/`. When
# both calls of realpath fail for it in name_program, the fourteenth and
# the fifteenth stat, the name keeps that path and drops the `/` at its
# end, so the program is `one` as it is without the faults. A dependency
# that holds `main` is a program, and gives the build no library file.
anti_message(fault_path_dependency_named_with_a_slash
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.one\" = { path = \"../one/\" }\n"
          ${app_source} "${app_text}"
          ../one/anti.toml ""
          ../one/src/com/example/one.anti "${app_text}"
    FAULT stat:14:EACCES,stat:15:EACCES
    ARGS build ${tools}
    ERR "anti: ./../one//dist/${HOST}/dev holds no library file of the package com.example.one")
# The same reads and writes of a release build. On macOS the facts of the
# link are written after the two reads of the check of the dSYM.
anti_message(fault_release_imports_unread_for_the_program_key
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:24:EACCES
    ARGS build --release ${tools}
    ERR "antic: cannot open ${release_dir}/lib/com/example/app.antl")
math(EXPR open_links "52 + ${dsym_opens}")
anti_message(fault_release_links_not_written
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT open:${open_links}:EACCES
    ARGS build --release ${tools}
    ERR "anti: cannot write ${release_link}/app.links")
# A Windows release link writes the PDB beside the program, which the
# symbols archive takes, build_symbols of build.c: the 47th
# stat.
anti_message(fault_pdb_not_found
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    FAULT stat:47:EACCES
    ARGS build --release --target windows-x86_64 ${tools}
    ERR "anti: the link of ./build/windows-x86_64/release/app.exe wrote no ./build/windows-x86_64/release/app.pdb")
# A build after a build reuses what the cache holds, and compiles or
# links again what it cannot read. Each setup builds the project once,
# with the arguments of the case, and then takes a file of the cache
# away or damages it.
function(built_once)
    execute_process(COMMAND "${ANTI}" build ${ARGN} ${tools}
                    WORKING_DIRECTORY "${PROJECT}" RESULT_VARIABLE status
                    OUTPUT_QUIET ERROR_QUIET)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the first build gave ${status}")
    endif()
endfunction()
# The copy in dist/ is another program before the start, and again after the
# run copied it once more, copy_again of build.c. The word RUN writes the
# file before the call, which is the rename of the notice and then the open
# of the copy for the second comparison. T1427 of
# docs/audit/tests-findings.md.
function(built_without_dist)
    built_once()
    file(REMOVE_RECURSE "${PROJECT}/dist")
endfunction()
anti_message(fault_run_program_changed
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP built_without_dist
    ENV "ANTI_FAULT_RUN=echo other > dist/${HOST}/dev/app${EXE}"
    FAULT rename:2:RUN,open:36:RUN
    ARGS run --no-memory-checks ${tools}
    ERR "anti: `./dist/${HOST}/dev/app${EXE}` changed while the build read it, build again")
# library_readable of build.c: a library file of another format is no
# cache.
function(library_file_damaged)
    built_once()
    file(WRITE "${PROJECT}/${dev_dir}/lib/com/example/app.antl" "no library file\n")
endfunction()
anti_message(reuse_library_file_damaged STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP library_file_damaged
    ARGS build ${tools})
# links_read of build.c: the facts of the link beside the program.
function(links_removed)
    built_once()
    file(REMOVE "${PROJECT}/${dev_dir}/app.links")
endfunction()
anti_message(reuse_links_removed STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP links_removed
    ARGS build ${tools})
function(links_damaged)
    built_once()
    file(WRITE "${PROJECT}/${dev_dir}/app.links" "musl\n")
endfunction()
anti_message(reuse_links_damaged STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP links_damaged
    ARGS build ${tools})
# symbols_stand of build.c: a release program is reused with its twin,
# the map of its sections and, on macOS, the DWARF of its dSYM.
function(release_twin_removed)
    built_once(--release)
    file(REMOVE "${PROJECT}/${release_dir}/app.debug${EXE}")
endfunction()
anti_message(reuse_release_twin_removed STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP release_twin_removed
    ARGS build --release ${tools})
function(release_map_removed)
    built_once(--release)
    file(REMOVE "${PROJECT}/${release_dir}/app.map")
endfunction()
anti_message(reuse_release_map_removed STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP release_map_removed
    ARGS build --release ${tools})
if(CMAKE_HOST_APPLE)
    function(release_dwarf_removed)
        built_once(--release)
        file(REMOVE "${PROJECT}/${release_dir}/app.debug.dSYM/Contents/Resources/DWARF/app.debug")
    endfunction()
    anti_message(reuse_release_dwarf_removed STATUS 0
        FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
        SETUP release_dwarf_removed
        ARGS build --release ${tools})
endif()
# A release program of Linux has no dSYM, and the second build reuses it.
function(linux_release_built)
    built_once(--release --target linux-x86_64)
endfunction()
anti_message(reuse_release_without_a_dsym STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP linux_release_built
    ARGS build --release --target linux-x86_64 ${tools})
# A library project writes its library files into dist/, and the notice
# that `anti license --project` prints reads the record of the sources of
# the runtime archive.
anti_message(fault_library_directory_in_dist_not_made
    FILES anti.toml "${manifest_package}" ${app_source} "${library_text}"
    FAULT mkdir:20:EACCES
    ARGS build ${tools}
    ERR "anti: cannot make ./dist/${HOST}/dev/com/example"
        "anti: cannot write ./dist/${HOST}/dev/com/example/app.antl")
anti_message(fault_library_project_notice_sources_unread
    FILES anti.toml "${manifest_package}" ${app_source} "${library_text}"
    FAULT open:26:EACCES
    ARGS license --project ${tools}
    ERR "anti: cannot read ${RUNTIME}/licenses/sources.txt")
# A library for C: the compile of the library itself, and the copies of
# its header and of the library into dist/.
anti_message(lib_static_release_exports_nothing
    FILES anti.toml "${manifest_package}" ${app_source} "${library_text}"
    ARGS build --lib static --release ${tools}
    ERR "./${app_source}:1:1: error: the module exports nothing, and `--lib static` writes a library for C [nothing-exported]")
set(exporting_text "//! A library for C.\n\nimport anti.c;\n\nexport fn twice(x: c.int) -> c.int\n{\n\treturn x * 2;\n}\n")
anti_message(lib_static_release STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${exporting_text}"
    ANY_OUT
    ARGS build --lib static --release ${tools})
# The printed line names the library where the build leaves it, and not in
# the directory of the process that the link writes into. [P-11]
anti_message(lib_static_line_names_the_library STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${exporting_text}"
    ARGS build --lib static --target linux-x86_64 ${tools}
    OUT "cc main.c ./build/linux-x86_64/dev/libapp.a ${RUNTIME}/lib/linux-x86_64/v3/anti_rt_license_stub.o ${RUNTIME}/lib/linux-x86_64/v3/libanti_rt.a -lpthread -lm")
anti_message(lib_static_memory_checks STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${exporting_text}"
    ANY_OUT
    ARGS build --lib static --memory-checks ${tools})
anti_message(fault_shared_header_not_copied
    FILES anti.toml "${manifest_package}" ${app_source} "${library_text}"
    FAULT open:39:EACCES
    ARGS build --lib shared --target linux-x86_64 ${tools}
    ERR "anti: cannot write ./dist/linux-x86_64/dev/app.h")
anti_message(fault_shared_library_not_copied
    FILES anti.toml "${manifest_package}" ${app_source} "${library_text}"
    FAULT open:42:EACCES
    ARGS build --lib shared --target linux-x86_64 ${tools}
    ERR "anti: cannot write ./dist/linux-x86_64/dev/libapp.so")
# The targets of [targets] that --target all builds, and an antic of the
# manifest that this antic satisfies.
anti_message(targets_all_listed STATUS 0
    FILES anti.toml "${manifest_package}\n[targets]\nall = [\"${HOST}\"]\n" ${app_source} "${app_text}"
    ARGS build --target all ${tools})
anti_message(antic_version_satisfied STATUS 0
    FILES anti.toml "${manifest_package}antic = \"0.1.0\"\n" ${app_source} "${app_text}"
    ARGS build ${tools})
# module_library of build.c checks the library file that stands with the
# imports it names, which the check reads without a message, as test.c
# reads them. One that it cannot read compiles the module again, the
# ninth open of the second build. T240 of docs/audit/tests-findings.md.
anti_message(fault_reuse_imports_unread STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${app_text}"
    SETUP built_once
    FAULT open:9:EACCES
    ARGS build ${tools})
# [P-12]: a `link framework` line stands for macOS alone. The build of a
# program for another target leaves the line aside and links.
anti_message(link_framework_for_another_target STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "import com.example.cf;\n\nlink framework \"Cocoa\";\n\nfn main() -> int\n{\n\treturn cf.one();\n}\n"
          src/com/example/cf.anti "//! A library.\n\nlink framework \"CoreFoundation\";\n\npub fn one() -> int\n{\n\treturn 1;\n}\n"
    ARGS build --target linux-x86_64 ${tools})
# [B-3]: `anti build --release` and `anti run --release` hold no check, so
# the sum wraps and the program ends with 0.
set(overflow_text "fn main(args: []str) -> int\n{\n\tlet top: int = 9223372036854775806 + args.len;\n\tif top + 1 < top {\n\t\treturn 0;\n\t}\n\treturn 1;\n}\n")
anti_message(run_release_holds_no_check STATUS 0
    FILES anti.toml "${manifest_package}" ${app_source} "${overflow_text}"
    ARGS run --release ${tools})
# [B-1]: `anti run` is dev mode, so the same sum stops the program.
anti_message(run_stops_at_a_check STATUS 255
    FILES anti.toml "${manifest_package}" ${app_source} "${overflow_text}"
    ARGS run ${tools}
    ERR_MATCH "trap: overflow in \\+: left 9223372036854775807, right 1 at com/example/app\\.anti:4:5\nmodule 0 [^\n]*\n(module [^\n]*\n)*(0x[^\n]*\n)+anti: \\./dist/${HOST}/dev/app${EXE} ended by signal [0-9]+\n")

# The C code of a project [TOOL-17]. The compiler of a case that runs one is
# the pinned clang.
set(c_app "//! A program that calls its C code.\n\nimport anti.c;\n\nextern fn twice(n: c.int) -> c.int;\n\nfn main() -> int\n{\n\treturn twice(0) as int;\n}\n")
set(c_sources "sources = [\"c/twice.c\"]\n")
set(c_twice "int twice(int n);\nint twice(int n)\n{\n    return 2 * n;\n}\n")
set(c_clang "compiler = \"${CLANG_DIR}/bin/clang${EXE}\"\n")
anti_message(c_compiler_missing
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}compiler = \"no-such-compiler\"\n"
          ${app_source} "${c_app}" c/twice.c "${c_twice}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: `compiler` of [c] names `no-such-compiler`, which is no program that runs")
# A name with a separator is a path of the project, and PATH is not read.
anti_message(c_compiler_of_the_host_missing
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}${c_clang}\n[c.${HOST}]\ncompiler = \"tools/cc\"\n"
          ${app_source} "${c_app}" c/twice.c "${c_twice}"
          tools/cc.txt "No compiler.\n"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: `compiler` of [c.${HOST}] names `tools/cc`, which is no program that runs")
# What the compiler prints reaches the user as it is, and one line of anti
# names the file.
anti_message(c_compiler_fails
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}${c_clang}"
          ${app_source} "${c_app}" c/twice.c "#error \"no twice here\"\n"
    ARGS build ${tools}
    ERR_MATCH "c/twice\\.c:1:2: error: \"no twice here\"\n.*1 error generated\\.\nanti: the C compiler failed on c/twice\\.c\n")
anti_message(c_compiler_writes_no_object
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}${c_clang}flags = [\"-Qunused-arguments\", \"-fsyntax-only\"]\n"
          ${app_source} "${c_app}" c/twice.c "${c_twice}"
    ARGS build ${tools}
    ERR "anti: the C compiler ${CLANG_DIR}/bin/clang${EXE} ended well on c/twice.c and wrote no object")
# clang writes no dep file for a source of LLVM IR.
anti_message(c_compiler_writes_no_dep_file STATUS 0
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}${c_clang}flags = [\"-Qunused-arguments\", \"-w\", \"-x\", \"ir\"]\n"
          ${app_source} "${c_app}" c/twice.c "define i32 @twice(i32 %n) {\n  ret i32 0\n}\n"
    ARGS build ${tools}
    ERR "anti: c/twice.c is compiled at every build: the C compiler wrote no dep file that anti can read")
anti_message(c_dep_file_names_no_file STATUS 0
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}${c_clang}flags = [\"-Xclang\", \"-fdepfile-entry=ghost.h\"]\n"
          ${app_source} "${c_app}" c/twice.c "${c_twice}"
    ARGS build ${tools}
    ERR "anti: c/twice.c is compiled at every build: its dep file names `ghost.h`, which anti cannot read")
anti_message(c_source_missing
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}${c_clang}"
          ${app_source} "${c_app}"
    ARGS build ${tools}
    ERR "anti: cannot read c/twice.c")
anti_message(c_object_missing
    FILES anti.toml "${manifest_package}\n[c]\nobjects = [\"lib/twice.o\"]\n"
          ${app_source} "${c_app}"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: cannot read `lib/twice.o`, an object of [c]")
anti_message(c_thin_archive
    FILES anti.toml "${manifest_package}\n[c]\nobjects = [\"lib/twice.a\"]\n"
          ${app_source} "${c_app}" lib/twice.a "!<thin>\n"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: `lib/twice.a` of [c] is a thin archive, which holds no object itself. Make it without the `T` of ar")
# A build for another target takes nothing of the host. It is refused before
# anything is compiled: neither the module nor the C file would compile.
anti_message(c_target_without_a_compiler
    FILES anti.toml "${manifest_package}\n[c]\n${c_sources}${c_clang}"
          ${app_source} "fn main() -> int\n{\n\treturn missing;\n}\n"
          c/twice.c "#error \"compiled\"\n"
    ARGS build --target ${other_target} ${tools}
    ERR "anti: ./anti.toml: [c] has sources, so a build for ${other_target} needs a `compiler` in [c.${other_target}]")
anti_message(c_target_without_objects
    FILES anti.toml "${manifest_package}\n[c]\nobjects = [\"lib/twice.o\"]\n\n[c.${other_target}]\nflags = []\n"
          ${app_source} "fn main() -> int\n{\n\treturn missing;\n}\n"
    ARGS build --target ${other_target} ${tools}
    ERR "anti: ./anti.toml: the objects of [c] are those of the host, so a build for ${other_target} needs `objects` in [c.${other_target}]")
anti_message(c_dependency
    FILES anti.toml "${manifest_package}\n[dependencies]\n\"com.example.one\" = { path = \"../one\" }\n"
          ${app_source} "${app_text}"
          ../one/anti.toml "[package]\nname = \"com.example.one\"\nversion = \"0.1.0\"\n\n[c]\n${c_sources}${c_clang}"
          ../one/src/com/example/one.anti "${library_text}"
          ../one/c/twice.c "#error \"compiled\"\n"
    ARGS build ${tools}
    ERR "anti: ./../one/anti.toml: the dependency com.example.one has a [c] table, and anti builds the C code of the project alone")
anti_message(c_library_project
    FILES anti.toml "[package]\nname = \"com.example.one\"\nversion = \"0.1.0\"\n\n[c]\n${c_sources}${c_clang}"
          src/com/example/one.anti "${library_text}"
          c/twice.c "#error \"compiled\"\n"
    ARGS build ${tools}
    ERR "anti: ./anti.toml: the library project com.example.one has a [c] table, and a library file holds no C code. --lib static and --lib shared build a library for C with it")
