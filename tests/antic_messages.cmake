# The messages of the driver of antic that name a file, a tool or an option
# and stand at no position of a source. One case each.
# tests/runners/run_anti_messages.cmake states the form of a case. It runs the
# program that ANTI names, which is antic for this table, in the directory
# of the case.

set(program "fn main() -> int\n{\n\treturn 42;\n}\n")
set(library "//! A library.\n\npub fn twice(x: int) -> int\n{\n\treturn x * 2;\n}\n")
set(tools --runtime "${RUNTIME}")
# A library for C, which exports a function.
set(exporting "//! A library for C.\n\nimport anti.c;\n\nexport fn twice(x: c.int) -> c.int\n{\n\treturn x * 2;\n}\n")

# Run antic in the directory of the case, which must succeed.
function(antic_runs)
    execute_process(COMMAND "${ANTI}" ${tools} ${ARGN}
                    WORKING_DIRECTORY "${PROJECT}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out
                    ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        string(REPLACE ";" " " line "${ARGN}")
        message(FATAL_ERROR "antic ${line} ended with ${status}\n${out}${err}")
    endif()
endfunction()

# The package header of a library.
anti_message(dependency_form
    FILES main.anti "${program}"
    ARGS ${tools} --dependency nocommas main.anti
    ERR "antic: --dependency nocommas is not <name>,<constraint>,<url>")
anti_message(license_text_missing
    FILES com/example/lib.anti "${library}"
    ARGS ${tools} -c -I "${PROJECT}" --license-text none.txt
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot open none.txt")
# A program holds a NUL byte, and antic itself is the one this case has.
anti_message(license_text_with_a_nul_byte
    FILES com/example/lib.anti "${library}"
    ARGS ${tools} -c -I "${PROJECT}" --license-text "${ANTI}"
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: ${ANTI} contains a NUL byte")

# An output in a directory that is not there.
# R149 of "Rules of 2026-10-13": the message names the directory.
anti_message(output_program_no_directory
    FILES main.anti "${program}"
    ARGS ${tools} -o none/main main.anti
    ERR "antic: cannot create none/main.ll, the directory none does not exist")
anti_message(output_library_no_directory
    FILES com/example/lib.anti "${library}"
    ARGS ${tools} -c -I "${PROJECT}" -o none/lib.antl
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot create none/lib.antl, the directory none does not exist")

# A library file of the command line and of a search root.
anti_message(library_missing
    FILES main.anti "${program}"
    ARGS ${tools} main.anti none.antl
    ERR "antic: cannot open none.antl")
anti_message(library_no_library_file
    FILES main.anti "${program}"
          junk.antl "A text where the library file belongs.\n"
    ARGS ${tools} main.anti junk.antl
    ERR "antic: `junk.antl` is not a library file")
# Q8 of "Answers of 2026-11-10": a file whose name is its suffix alone has
# no name, wherever antic takes the kind of a file from its suffix.
anti_message(source_named_by_its_suffix STATUS 2
    FILES .anti "${program}"
    ARGS ${tools} -o main .anti
    ERR "antic: .anti: the file has no name, only its suffix")
anti_message(library_file_named_by_its_suffix STATUS 2
    FILES main.anti "${program}"
          .antl "A text where the library file belongs.\n"
    ARGS ${tools} main.anti .antl
    ERR "antic: .antl: the file has no name, only its suffix")
anti_message(dev_library_file_named_by_its_suffix STATUS 2
    FILES .antl "A text where the library file belongs.\n"
    ARGS ${tools} --dev .antl
    ERR "antic: .antl: the file has no name, only its suffix")
anti_message(object_named_by_its_suffix STATUS 2
    FILES main.anti "${program}"
          lib/.o "A text where the object belongs.\n"
    ARGS ${tools} main.anti lib/.o
    ERR "antic: lib/.o: the file has no name, only its suffix")
anti_message(library_of_a_root_no_library_file
    FILES main.anti "import com.example.bad;\n\n${program}"
          com/example/bad.antl "A text where the library file belongs.\n"
    ARGS ${tools} -I "${PROJECT}" main.anti
    ERR_MATCH "antic: `[^\n]*bad\\.antl` is not a library file\n")
# [P-6] A library file of another format version, which antic names before
# it reads on. The four letters after the magic stand for the version.
anti_message(library_of_another_version
    FILES main.anti "import app.util;\n\n${program}"
          lib/app/util.antl "ANTLnext and no byte that antic reads\n"
    ARGS ${tools} -I lib main.anti
    ERR "antic: `lib/app/util.antl` was written by another version of antic")
function(compile_the_library)
    antic_runs(-c -I "${PROJECT}" "${PROJECT}/com/example/lib.anti")
endfunction()
# The dev build of a library file lays out its constants for the target,
# and a size that is zero on Linux divides by zero there.
anti_message(dev_library_layout
    FILES com/example/lib.anti "//! A size that is zero on Linux.\n\nimport anti.c;\n\nconst K: int = 8 / (size_of(c.long) - 8);\n\n/// K.\npub fn k() -> int\n{\n\treturn K;\n}\n"
    SETUP compile_the_library
    ARGS ${tools} --dev --target linux-x86_64 com/example/lib.antl
    ERR "antic: a size expression divides by zero on linux-x86_64")
anti_message(library_of_the_module_compiled
    FILES com/example/lib.anti "${library}"
    SETUP compile_the_library
    ARGS ${tools} -c -I "${PROJECT}" "${PROJECT}/com/example/lib.anti"
         com/example/lib.antl
    ERR "antic: com/example/lib.antl holds module `com.example.lib`, which this command compiles")
# Q8 of "Answers of 2026-11-10": a library file holds no source, so -c,
# which compiles one, refuses it in dev mode as well.
anti_message(library_file_compiled_with_c STATUS 2
    FILES com/example/lib.anti "${library}"
    SETUP compile_the_library
    ARGS ${tools} --dev -c com/example/lib.antl
    ERR "antic: -c compiles a source, and com/example/lib.antl is a library file")
# R147 of "Rules of 2026-10-13": the module path is the path of the source
# under the search root once both are absolute and normalised, so a root
# and a source written in two forms agree. The library each setup writes
# and the command that compiles the module again both name the path.
function(compile_under_the_current_directory)
    antic_runs(-c -I . com/example/lib.anti)
endfunction()
anti_message(module_path_under_the_current_directory
    FILES com/example/lib.anti "${library}"
    SETUP compile_under_the_current_directory
    ARGS ${tools} -c -I . com/example/lib.anti com/example/lib.antl
    ERR "antic: com/example/lib.antl holds module `com.example.lib`, which this command compiles")
function(compile_under_a_root_named_twice)
    antic_runs(-c -I src ./src/com/example/lib.anti)
endfunction()
anti_message(module_path_under_a_root_named_twice
    FILES src/com/example/lib.anti "${library}"
    SETUP compile_under_a_root_named_twice
    ARGS ${tools} -c -I src/../src ./src/com/example/lib.anti
         src/com/example/lib.antl
    ERR "antic: src/com/example/lib.antl holds module `com.example.lib`, which this command compiles")
function(compile_under_an_absolute_root)
    antic_runs(-c -I "${PROJECT}" com/example/lib.anti)
endfunction()
anti_message(module_path_under_an_absolute_root
    FILES com/example/lib.anti "${library}"
    SETUP compile_under_an_absolute_root
    ARGS ${tools} -c -I . "${PROJECT}/com/example/lib.anti"
         com/example/lib.antl
    ERR "antic: com/example/lib.antl holds module `com.example.lib`, which this command compiles")
# A root in the top directory of the file system that does not exist holds
# no source, and the next root gives the module path.
anti_message(module_path_beside_a_root_that_does_not_exist
    FILES com/example/lib.anti "${library}"
    SETUP compile_under_the_current_directory
    ARGS ${tools} -c -I /no-such-root-of-anti -I . com/example/lib.anti
         com/example/lib.antl
    ERR "antic: com/example/lib.antl holds module `com.example.lib`, which this command compiles")
# [P-1]: a module path is looked up under the roots in the order of the
# `-I` options, and the standard library is the last root. The first root
# here holds a `geo.x` without the function that the second one has, and a
# root of the command holds an `anti.io` without `print`.
function(compile_under_two_roots)
    antic_runs(-c -I first first/geo/x.anti)
    antic_runs(-c -I second second/geo/x.anti)
endfunction()
anti_message(import_reads_the_first_root
    FILES first/geo/x.anti "//! The first.\n\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          second/geo/x.anti "//! The second.\n\npub fn two() -> int\n{\n\treturn 2;\n}\n"
          main.anti "import geo.x;\n\nfn main() -> int\n{\n\treturn x.two();\n}\n"
    SETUP compile_under_two_roots
    ARGS ${tools} --front-end -I first -I second main.anti
    ERR "main.anti:5:9: error: `x` has no public item `two`")
function(compile_an_anti_io)
    antic_runs(-c --anti-internal -I own own/anti/io.anti)
endfunction()
anti_message(standard_library_is_the_last_root
    FILES own/anti/io.anti "//! No `print`.\n\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          main.anti "import anti.io;\n\nfn main() -> int\n{\n\tio.print(\"x\");\n\treturn 0;\n}\n"
    SETUP compile_an_anti_io
    ARGS ${tools} --front-end -I own main.anti
    ERR "main.anti:5:2: error: `io` has no public item `print`")

# DESIGN: antic refuses the library file of the module it compiles, so no
# two builds in one tree write a cycle. Each of the two trees below holds
# one module that imports nothing and one that imports it, and `both`
# gets the importing library file of each.
function(compile_a_cycle)
    foreach(pair "first|a|b" "second|b|a")
        string(REPLACE "|" ";" pair "${pair}")
        list(GET pair 0 tree)
        list(GET pair 1 plain)
        list(GET pair 2 importing)
        antic_runs(-c -I "${PROJECT}/${tree}"
                   "${PROJECT}/${tree}/com/example/${plain}.anti")
        antic_runs(-c -I "${PROJECT}/${tree}"
                   -o "${PROJECT}/both/com/example/${importing}.antl"
                   "${PROJECT}/${tree}/com/example/${importing}.anti")
    endforeach()
endfunction()
anti_message(library_cycle
    FILES first/com/example/a.anti "//! a.\n\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          first/com/example/b.anti "//! b.\n\nimport com.example.a;\n\npub fn two() -> int\n{\n\treturn a.one() + 1;\n}\n"
          second/com/example/b.anti "//! b.\n\npub fn two() -> int\n{\n\treturn 2;\n}\n"
          second/com/example/a.anti "//! a.\n\nimport com.example.b;\n\npub fn one() -> int\n{\n\treturn b.two() - 1;\n}\n"
          main.anti "import com.example.a;\n\nfn main() -> int\n{\n\treturn a.one();\n}\n"
    DIRECTORIES both/com/example
    SETUP compile_a_cycle
    ARGS ${tools} -I both main.anti
    ERR "antic: the library files import each other in a cycle")

# The name of a source is the last segment of its module path.
anti_message(source_name_starts_with_a_digit
    FILES 1abc.anti "${program}"
    ARGS ${tools} -c 1abc.anti
    ERR "antic: `1abc` in 1abc.anti is not a lowercase identifier")

# R131 of "Rules of 2026-10-13": a clause of the whole file silences the
# warning `nothing-exported` of a library for C that exports nothing.
anti_message(library_exports_nothing_allowed STATUS 0 ANY_OUT
    FILES com/example/lib.anti "allow(nothing-exported, \"the library is linked for its module\");\n\n${library}"
    ARGS ${tools} --lib static -I "${PROJECT}" -o lib.a
         "${PROJECT}/com/example/lib.anti")

# R150 of "Rules of 2026-10-13": --dev does not stand beside a library.
anti_message(library_static_in_dev_mode STATUS 2
    FILES com/example/lib.anti "${exporting}"
    ARGS ${tools} --lib static --dev -I "${PROJECT}" -o lib.a
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: --lib static builds in release mode, without --dev")
# Q8 of "Answers of 2026-11-10": a library for C is a release build, and
# dev mode writes the object of one module, so --lib shared refuses --dev
# as --lib static does.
anti_message(library_shared_in_dev_mode STATUS 2
    FILES com/example/lib.anti "${exporting}"
    ARGS ${tools} --lib shared --dev -I "${PROJECT}" -o libone.so
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: --lib shared builds in release mode, without --dev")
# T447: the native libraries are built for the default level of the target
# alone, so a static library of anti.regex below it is refused, as a
# shared library and a program are, by "CPU levels" of
# docs/anti-language-additions.md.
include("${CMAKE_CURRENT_LIST_DIR}/../tools/cpu-levels.cmake")
antic_read_cpu_levels("${CMAKE_CURRENT_LIST_DIR}/../tools/cpu-levels")
set(pattern_library "//! A library for C.\n\nimport anti.c;\nimport anti.regex;\n\nexport fn has_b() -> c.int\n{\n\tif re\"b\".find(\"abc\") != none {\n\t\treturn 1;\n\t}\n\treturn 0;\n}\n")
anti_message(library_static_below_the_level_of_its_natives
    FILES exp.anti "${pattern_library}"
    ARGS ${tools} -I "${RUNTIME}/std" --target macos-arm64 --cpu armv8.0
         --lib static -o libexp.a exp.anti
    ERR "antic: anti.regex is built for ${ANTIC_CPU_LEVEL_macos-arm64}, this program targets armv8.0")
anti_message(library_shared_below_the_level_of_its_natives
    FILES exp.anti "${pattern_library}"
    ARGS ${tools} -I "${RUNTIME}/std" --target macos-arm64 --cpu armv8.0
         --lib shared -o libexp.dylib exp.anti
    ERR "antic: anti.regex is built for ${ANTIC_CPU_LEVEL_macos-arm64}, this program targets armv8.0")
# T446: the line of a static library for macOS names each framework once,
# in the order of the command line.
anti_message(library_static_frameworks_once STATUS 0
    FILES exp.anti "${exporting}"
    ARGS ${tools} --target macos-arm64 --framework IOKit --framework Cocoa
         --framework IOKit --lib static -o libexp.a exp.anti
    OUT "cc main.c libexp.a ${RUNTIME}/lib/macos-arm64/${ANTIC_CPU_LEVEL_macos-arm64}/anti_rt_license_stub.o ${RUNTIME}/lib/macos-arm64/${ANTIC_CPU_LEVEL_macos-arm64}/libanti_rt.a -framework IOKit -framework Cocoa")
# The files a library for C writes beside it, driver_build_c_library and
# write_exports of driver_library.c: the header, and on macOS the list of
# the exported names. A directory of the same name stands in the way.
anti_message(library_header_not_written
    FILES exp.anti "${exporting}"
    DIRECTORIES exp.h
    ARGS ${tools} --target macos-arm64 --lib static -o libexp.a exp.anti
    ERR "antic: cannot create exp.h")
anti_message(library_exports_not_written
    FILES exp.anti "${exporting}"
    DIRECTORIES exp.exported
    ARGS ${tools} --target macos-arm64 --lib shared -o libexp.dylib exp.anti
    ERR "antic: cannot create exp.exported")
# A shared library takes the inputs of a link as a program does, so an
# archive without the lld of the target refuses it by the path of the
# tool. The stand-in archive links every part of the real one but bin/,
# whose tools it links one by one without ld64.lld.
set(no_lld "${WORK}/no-lld")
function(stand_in_without_ld64)
    file(MAKE_DIRECTORY "${no_lld}/bin")
    file(GLOB parts RELATIVE "${RUNTIME}" "${RUNTIME}/*")
    foreach(part IN LISTS parts)
        if(NOT part STREQUAL "bin")
            file(CREATE_LINK "${RUNTIME}/${part}" "${no_lld}/${part}"
                 SYMBOLIC)
        endif()
    endforeach()
    file(GLOB tools RELATIVE "${RUNTIME}/bin" "${RUNTIME}/bin/*")
    foreach(tool IN LISTS tools)
        if(NOT tool MATCHES "^ld64\\.lld")
            file(CREATE_LINK "${RUNTIME}/bin/${tool}" "${no_lld}/bin/${tool}"
                 SYMBOLIC)
        endif()
    endforeach()
endfunction()
anti_message(library_shared_without_the_linker
    FILES exp.anti "${exporting}"
    SETUP stand_in_without_ld64
    ARGS --runtime "${no_lld}" --target macos-arm64 --lib shared
         -o libexp.dylib exp.anti
    ERR "antic: ${no_lld}/bin/ld64.lld is missing. The package holds it in bin/ beside antic.")
# The copy of the package header is compiled third, after opt and llc of
# the module, assemble_package of driver_library.c.
anti_message(fault_library_package_not_compiled
    FILES exp.anti "${exporting}"
    FAULT run:3:EACCES
    ARGS ${tools} --target macos-arm64 --lib static -o libexp.a exp.anti
    ERR "antic: cannot run ${RUNTIME}/bin/opt: Permission denied"
        "antic: opt failed")

# A build that links, without the runtime archive.
anti_message(lib_without_runtime
    STATUS 2
    FILES com/example/lib.anti "${library}"
    ARGS --lib static -I "${PROJECT}" "${PROJECT}/com/example/lib.anti"
    ERR "antic: --lib needs --runtime <dir>, the directory that holds lib/<target>/<level>/")
anti_message(dev_without_runtime
    FILES main.anti "${program}"
    ARGS --dev main.anti
    ERR "antic: linking needs --runtime <dir>, the directory that holds lib/<target>/")
# A program of anti.regex writes the notice of PCRE2, which it builds
# without a runtime archive before the link refuses.
set(pattern_program "import anti.regex;\n\nfn main() -> int\n{\n\tif re\"b\".find(\"abc\") != none {\n\t\treturn 1;\n\t}\n\treturn 0;\n}\n")
anti_message(dev_without_runtime_regex
    FILES main.anti "${pattern_program}"
    ARGS --dev -I "${RUNTIME}/std" main.anti
    ERR "antic: linking needs --runtime <dir>, the directory that holds lib/<target>/")

# A library file as the input of --dev.
anti_message(dev_library_missing
    ARGS ${tools} --dev none.antl
    ERR "antic: cannot open none.antl")
anti_message(dev_library_no_library_file
    FILES junk.antl "A text where the library file belongs.\n"
    ARGS ${tools} --dev junk.antl
    ERR "antic: `junk.antl` is not a library file")

# A tool that does not start. The system words the reason, so the cases
# hold a pattern of that line.
anti_message(archiver_does_not_start
    FILES com/example/lib.anti "${exporting}"
    ARGS ${tools} --lib static --llvm-ar ./none -I "${PROJECT}" -o lib.a
         "${PROJECT}/com/example/lib.anti"
    ERR_MATCH "antic: cannot run \\./none: [^\n]*\nantic: llvm-ar failed\n")
anti_message(opt_does_not_start
    FILES main.anti "${program}"
    ARGS --runtime "${RUNTIME}" --opt ./none -o main main.anti
    ERR_MATCH "antic: cannot run \\./none: [^\n]*\nantic: opt failed\n")
# -S without a runtime archive finds no llc, and opt does not start.
anti_message(llc_without_runtime
    FILES main.anti "${program}"
    ARGS -S --opt ./none main.anti
    ERR "antic: no runtime archive holds llc. The package holds it in bin/ beside antic.")
anti_message(llc_does_not_start
    FILES main.anti "${program}"
    ARGS --runtime "${RUNTIME}" --lto none --llc ./none -o main main.anti
    ERR_MATCH "antic: cannot run \\./none: [^\n]*\nantic: llc failed\n")

# Fault injection: each case makes one call of the system fail in
# antic_faults, through the variable ANTI_FAULT of src/rt/fault.h. A count
# names the call among those of its kind in the run, so a case names the
# run it counts in.

# text as a regular expression that matches the text alone.
function(literal_pattern out text)
    string(REGEX REPLACE "([][+.*()^$?|\\\\])" "\\\\\\1" text "${text}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# Memory that runs out ends antic with status 70, alloc.c. [TOOL-13]
anti_message(fault_out_of_memory
    FILES main.anti "${program}"
    FAULT alloc:1:ENOMEM
    STATUS 70
    ARGS ${tools} main.anti
    ERR "antic: out of memory")
# A source that opens and does not read, read_file of driver.c.
anti_message(fault_source_unread
    FILES main.anti "${program}"
    FAULT read:1:EIO
    ARGS ${tools} main.anti
    ERR "antic: cannot read main.anti")
# The library file of -c, whose open is the second, after the source, and
# whose write and close are the first of the run, driver_write_file of
# driver.c.
anti_message(fault_output_not_created
    FILES com/example/lib.anti "${library}"
    FAULT open:5:EACCES
    ARGS ${tools} -c -I "${PROJECT}" -o lib.antl
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot create lib.antl")
# An output in the top directory, whose directory is the separator
# alone. The fault keeps the file from being written there.
anti_message(fault_output_in_the_top_directory
    FILES com/example/lib.anti "${library}"
    FAULT open:2:EACCES
    ARGS ${tools} -c -I "${PROJECT}" -o /lib.antl
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot create /lib.antl")
anti_message(fault_output_not_written
    FILES com/example/lib.anti "${library}"
    FAULT write:1:ENOSPC
    ARGS ${tools} -c -I "${PROJECT}" -o lib.antl
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot write lib.antl")
anti_message(fault_output_not_closed
    FILES com/example/lib.anti "${library}"
    FAULT close:4:ENOSPC
    ARGS ${tools} -c -I "${PROJECT}" -o lib.antl
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot write lib.antl")
# The thread of the work, platform_run_on_stack of platform.c. Its join
# is the first wait of a run, and the thread is not waited for, so the
# case compiles a library, which starts no other program.
anti_message(fault_work_not_started
    FILES main.anti "${program}"
    FAULT thread:1:EACCES
    ARGS ${tools} main.anti
    ERR "antic: cannot start the thread of the work: Permission denied")
anti_message(fault_work_not_waited
    FILES com/example/lib.anti "${library}"
    FAULT wait:1:EINVAL
    ARGS ${tools} -c -I "${PROJECT}" -o lib.antl
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot wait for the thread of the work: Invalid argument")
# The run of opt, the first program a release build starts, spawn and
# wait_for of platform.c and run_opt of llvm_run.c. A wait that fails
# leaves opt running, and opt then writes a message of its own once antic
# removed its input, so the case matches the two lines of antic first.
anti_message(fault_opt_not_started
    FILES main.anti "${program}"
    FAULT run:1:EACCES
    ARGS ${tools} main.anti
    ERR "antic: cannot run ${RUNTIME}/bin/opt: Permission denied"
        "antic: opt failed")
literal_pattern(opt_pattern "${RUNTIME}/bin/opt")
anti_message(fault_opt_not_waited
    FILES main.anti "${program}"
    FAULT wait:2:ECHILD
    ARGS ${tools} main.anti
    ERR_MATCH "antic: waiting for ${opt_pattern}: No child processes\nantic: opt failed\n.*")
# -S runs opt and then llc for the assembly alone, llvm_run of
# llvm_run.c, and ends with 1 when either does not start, driver_run of
# driver.c.
anti_message(fault_assembly_opt_not_started
    FILES main.anti "${program}"
    FAULT run:1:EACCES
    ARGS ${tools} -S main.anti
    ERR "antic: cannot run ${RUNTIME}/bin/opt: Permission denied"
        "antic: opt failed")
anti_message(fault_assembly_llc_not_started
    FILES main.anti "${program}"
    FAULT run:2:EACCES
    ARGS ${tools} -S main.anti
    ERR "antic: cannot run ${RUNTIME}/bin/llc: Permission denied"
        "antic: llc failed")
# llc of --lto none writes into a directory of its own, so it runs in that
# directory by absolute paths, run_llc of llvm_run.c and platform_run_in
# of platform.c. The second program of the run is llc. The third and
# fourth stat make the absolute path of llc, realpath of the file and of
# its directory, and the fourth and fifth that of its input once the
# third gave the first.
file(REAL_PATH "${RUNTIME}/bin/llc" real_llc)
anti_message(fault_llc_not_forked
    FILES main.anti "${program}"
    DIRECTORIES out
    FAULT run:2:EACCES
    ARGS ${tools} --lto none -o out/main main.anti
    ERR "antic: cannot run ${real_llc}: Permission denied"
        "antic: llc failed")
# The child of the fork enters the directory and runs llc, the seventh
# open and the third program of the run, counted on in the child.
anti_message(fault_llc_not_entered
    FILES main.anti "${program}"
    DIRECTORIES out
    FAULT open:9:EACCES
    ARGS ${tools} --lto none -o out/main main.anti
    ERR "antic: cannot enter out/: Permission denied"
        "antic: llc failed")
anti_message(fault_llc_not_executed
    FILES main.anti "${program}"
    DIRECTORIES out
    FAULT run:3:EACCES
    ARGS ${tools} --lto none -o out/main main.anti
    ERR "antic: cannot run ${real_llc}: Permission denied"
        "antic: llc failed")
anti_message(fault_llc_path
    FILES main.anti "${program}"
    DIRECTORIES out
    FAULT stat:3:EACCES,stat:4:EACCES
    ARGS ${tools} --lto none -o out/main main.anti
    ERR "antic: llc failed")
anti_message(fault_llc_input_path
    FILES main.anti "${program}"
    DIRECTORIES out
    FAULT stat:4:EACCES,stat:5:EACCES
    ARGS ${tools} --lto none -o out/main main.anti
    ERR "antic: llc failed")
# Without --runtime antic takes the archive above the directory that holds
# it, platform_self_directory of platform.c: a copy in WORK/bin beside
# WORK/lib. The first stat asks the system for the path of antic and the
# second makes it absolute. Either one refused leaves antic without an
# archive.
function(lib_beside_the_copy)
    file(MAKE_DIRECTORY "${WORK}/lib")
endfunction()
anti_message(fault_self_path STATUS 2
    FILES main.anti "${program}"
    SETUP lib_beside_the_copy
    COPY
    ENV "XDG_DATA_HOME=${WORK}/data"
    FAULT stat:1:EACCES
    ARGS main.anti
    ERR "antic: linking needs --runtime <dir>, the directory that holds lib/<target>/<level>/")
anti_message(fault_self_directory STATUS 2
    FILES main.anti "${program}"
    SETUP lib_beside_the_copy
    COPY
    ENV "XDG_DATA_HOME=${WORK}/data"
    FAULT stat:2:EACCES
    ARGS main.anti
    ERR "antic: linking needs --runtime <dir>, the directory that holds lib/<target>/<level>/")
# The linker of the Mac, which xcrun names, platform_capture of
# platform.c and xcrun of driver_link.c. opt and llc run first.
if(CMAKE_HOST_APPLE)
    # The record of the upstream sources and the licence of PCRE2, which
    # the notice of a program of anti.regex reads. A program of musl on
    # Linux opens the texts of musl and mimalloc first.
    anti_message(fault_runtime_sources_unread
        FILES main.anti "${pattern_program}"
        FAULT open:11:EACCES
        ARGS ${tools} main.anti
        ERR "antic: cannot open ${RUNTIME}/licenses/sources.txt")
    anti_message(fault_native_license_unread
        FILES main.anti "${pattern_program}"
        FAULT open:12:EACCES
        ARGS ${tools} main.anti
        ERR "antic: cannot open ${RUNTIME}/licenses/pcre2.txt")
    # A record without the line of pcre2 ends the link of a program of
    # anti.regex, by Q3 of "Answers of 2026-11-11". The stand-in runtime
    # archive links every part of the real one but licenses/, which holds
    # the texts and the record.
    set(stand_in "${WORK}/runtime")
    function(stand_in_without_pcre2)
        file(MAKE_DIRECTORY "${stand_in}/licenses")
        file(GLOB parts RELATIVE "${RUNTIME}" "${RUNTIME}/*")
        foreach(part IN LISTS parts)
            if(NOT part STREQUAL "licenses")
                file(CREATE_LINK "${RUNTIME}/${part}" "${stand_in}/${part}"
                     SYMBOLIC)
            endif()
        endforeach()
        file(WRITE "${stand_in}/licenses/anti_rt.txt"
             "The licence of the runtime.\n")
        file(WRITE "${stand_in}/licenses/pcre2.txt" "The licence of PCRE2.\n")
        file(WRITE "${stand_in}/licenses/sources.txt"
             "# The record.\nmusl 1.2.6 https://musl.libc.org/releases/musl-1.2.6.tar.gz\n")
    endfunction()
    anti_message(runtime_sources_without_the_library
        FILES main.anti "${pattern_program}"
        SETUP stand_in_without_pcre2
        ARGS --runtime "${stand_in}" main.anti
        ERR "antic: ${stand_in}/licenses/sources.txt holds no line of pcre2")
    anti_message(fault_xcrun_no_pipe
        FILES main.anti "${program}"
        FAULT run:3:EACCES
        ARGS ${tools} --linker platform main.anti
        ERR "antic: pipe: Permission denied"
            "antic: xcrun --show-sdk-path failed")
    anti_message(fault_xcrun_not_started
        FILES main.anti "${program}"
        FAULT run:4:EACCES
        ARGS ${tools} --linker platform main.anti
        ERR "antic: cannot run xcrun: Permission denied"
            "antic: xcrun --show-sdk-path failed")
endif()
# A program that names frameworks links against Apple's SDK. The sysroot
# of the package holds none, and the listing of the SDKs of the Command
# Line Tools is the fifteenth open, apple_sdk of driver_link.c and
# apple_clt_sdk of applesdk.c. When it fails, the message names every
# framework and where the SDK comes from. [TOOL-11]
if(CMAKE_HOST_APPLE)
    anti_message(fault_frameworks_without_an_sdk
        FILES main.anti "${program}"
        FAULT open:17:EACCES
        ARGS ${tools} --framework CoreFoundation --framework Foundation
             main.anti
        ERR "antic: the frameworks CoreFoundation, Foundation link for ${HOST} against Apple's SDK, which no package holds and ${RUNTIME}/sysroot/${HOST}/sdk lacks. A Mac keeps the SDK in /Library/Developer/CommandLineTools/SDKs. Run anti sdk export on a Mac and anti sdk import here.")
endif()
# The build id of a program digests the runtime library it links,
# build_id and digest_file of driver.c, with the fifth open and read of a
# release build. A library that does not open adds nothing to the digest,
# and the link that needs it reports it, so a link that then opens it
# succeeds. A library that opens and does not read stops the build.
if(CMAKE_HOST_APPLE)
    set(runtime_library
        "${RUNTIME}/lib/${HOST}/${ANTIC_CPU_LEVEL_${HOST}}/bitcode/full/libanti_rt.a")
    anti_message(fault_runtime_unopened_for_id STATUS 0
        FILES main.anti "${program}"
        FAULT open:7:EACCES
        ARGS ${tools} main.anti)
    anti_message(fault_runtime_unread_for_id
        FILES main.anti "${program}"
        FAULT read:7:EIO
        ARGS ${tools} main.anti
        ERR "antic: cannot read ${runtime_library}")
endif()
# The licence text of the runtime, which the notice of every program
# holds, archive_package of driver.c. The open of the text is the fourth
# of a release build. T151: antic says it cannot open the text and links
# the program all the same, with a notice that lacks it.
anti_message(fault_runtime_license_unread
    FILES main.anti "${program}"
    FAULT open:6:EACCES
    ARGS ${tools} main.anti
    ERR "antic: cannot open ${RUNTIME}/licenses/anti_rt.txt")

# The links of driver_link.c.

# A stand-in runtime archive at WORK/runtime: every entry of the archive
# is a link into RUNTIME, but for the path that path names below it, whose
# directories hold links of every entry but the last part. The caller
# writes that last part.
set(stand_in "${WORK}/runtime")
function(stand_in_runtime path)
    set(from "${RUNTIME}")
    set(to "${stand_in}")
    string(REPLACE "/" ";" parts "${path}")
    foreach(part IN LISTS parts)
        file(MAKE_DIRECTORY "${to}")
        file(GLOB entries RELATIVE "${from}" "${from}/*")
        foreach(entry IN LISTS entries)
            if(NOT entry STREQUAL part)
                file(CREATE_LINK "${from}/${entry}" "${to}/${entry}"
                     SYMBOLIC)
            endif()
        endforeach()
        set(from "${from}/${part}")
        set(to "${to}/${part}")
    endforeach()
endfunction()

if(CMAKE_HOST_APPLE)
    # The second call of xcrun, for the version of the SDK, is the fifth
    # program of the run, after its pipe.
    anti_message(fault_xcrun_version_no_pipe
        FILES main.anti "${program}"
        FAULT run:5:EACCES
        ARGS ${tools} --linker platform main.anti
        ERR "antic: pipe: Permission denied"
            "antic: xcrun --show-sdk-version failed")
    # An xcrun that prints nothing, and an ld that fails, on PATH.
    function(empty_xcrun)
        foreach(tool xcrun ld)
            set(status 0)
            if(tool STREQUAL "ld")
                set(status 1)
            endif()
            file(WRITE "${PROJECT}/bin/${tool}" "#!/bin/sh\nexit ${status}\n")
            file(CHMOD "${PROJECT}/bin/${tool}"
                 PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
        endforeach()
    endfunction()
    anti_message(xcrun_without_output
        FILES main.anti "${program}"
        SETUP empty_xcrun
        ENV "PATH=${PROJECT}/bin"
        ARGS ${tools} --linker platform main.anti
        ERR "antic: the linker failed")
    # The version of the SDK in the sysroot of the Mac, link_facts of
    # driver_link.c, which the thirteenth open reads.
    anti_message(fault_sysroot_version_unread
        FILES main.anti "${program}"
        FAULT open:15:EACCES
        ARGS ${tools} main.anti
        ERR "antic: cannot open ${RUNTIME}/sysroot/${HOST}/sdk-version"
            "antic: linking for ${HOST} needs the sysroot ${RUNTIME}/sysroot/${HOST} of the package")
    # A version written with a carriage return, as a Windows editor
    # leaves it, links as the version alone.
    function(version_with_a_carriage_return)
        stand_in_runtime("sysroot/${HOST}/sdk-version")
        file(READ "${RUNTIME}/sysroot/${HOST}/sdk-version" version)
        string(STRIP "${version}" version)
        file(WRITE "${stand_in}/sysroot/${HOST}/sdk-version" "${version}\r\n")
    endfunction()
    anti_message(sdk_version_with_a_carriage_return STATUS 0
        FILES main.anti "${program}"
        SETUP version_with_a_carriage_return
        ARGS --runtime "${stand_in}" main.anti)
    # An SDK that anti sdk import laid into the sysroot, apple_sdk of
    # driver_link.c. When its version cannot be read, the fifteenth open,
    # the link takes the SDK of the Command Line Tools.
    function(imported_sdk)
        stand_in_runtime("sysroot/${HOST}/sdk")
        file(WRITE "${stand_in}/sysroot/${HOST}/sdk/sdk-version" "9.9\n")
    endfunction()
    anti_message(fault_imported_sdk_unread STATUS 0
        FILES main.anti "${program}"
        SETUP imported_sdk
        FAULT open:17:EACCES
        ARGS --runtime "${stand_in}" --framework CoreFoundation main.anti
        ERR "antic: cannot open ${stand_in}/sysroot/${HOST}/sdk/sdk-version")
endif()

# A native library built for the default level of an ARM64 target, and a
# program below it, native_level of driver_link.c.
anti_message(native_level_arm64
    FILES main.anti "${pattern_program}"
    ARGS ${tools} --target macos-arm64 --cpu armv8.2 main.anti
    ERR "antic: anti.regex is built for armv8.5, this program targets armv8.2")

# A Windows program, driver_windows_link_paths of driver_link.c.
set(windows_program --target windows-x86_64)
# The directory of the program, the third and the fourth stat, and a path
# of the link that keeps its form when the fifth and the sixth fail.
anti_message(fault_windows_directory_not_found
    FILES main.anti "${program}"
    FAULT stat:3:EACCES,stat:4:EACCES
    ARGS ${tools} ${windows_program} -o main.exe main.anti
    ERR "antic: cannot find the directory of main.exe")
anti_message(fault_windows_path_kept STATUS 0
    FILES main.anti "${program}"
    FAULT stat:5:EACCES,stat:6:EACCES
    ARGS ${tools} ${windows_program} -o main.exe main.anti)
# A Windows program of --memory-checks in the directory of the run, beside
# which the link copies the DLL of AddressSanitizer: its open, the
# fifteenth after the two checked files of the build id, and its write, the second.
anti_message(fault_memory_dll_unread
    FILES main.anti "${program}"
    FAULT open:15:EACCES
    ARGS ${tools} ${windows_program} --memory-checks -o main.exe main.anti
    ERR "antic: cannot open ${RUNTIME}/lib/windows-x86_64/clang_rt.asan_dynamic.dll")
anti_message(fault_memory_dll_not_written
    FILES main.anti "${program}"
    FAULT write:2:EACCES
    ARGS ${tools} ${windows_program} --memory-checks -o main.exe main.anti
    ERR "antic: cannot write clang_rt.asan_dynamic.dll")
# A macOS program of --memory-checks names the runtime directory of its
# target in its rpath, driver_link_inputs_of of driver_link.c, which the
# third and the fourth stat make absolute. T222.
if(CMAKE_HOST_APPLE)
    anti_message(fault_memory_checks_runtime_not_found
        FILES main.anti "${program}"
        FAULT stat:3:EACCES,stat:4:EACCES
        ARGS ${tools} --memory-checks main.anti
        ERR "antic: cannot find the directory of ${RUNTIME}/lib/${HOST}")
endif()

# T1456: an `export fn` with the name of a C function that the runtime calls
# is refused by each form of a build, from the list in lib/ of the runtime
# archive. An archive without the list, or with one that lacks the section, is
# refused where the module exports a function, as one without another file is.
# A module that exports none builds with it. [P-11]
include("${CMAKE_CURRENT_LIST_DIR}/../tools/c-names.cmake")
antic_c_names_file(c_names)
set(taken "//! A library.\n\nimport anti.c;\n\nexport fn strlen(x: c.int) -> c.int\n{\n\treturn x;\n}\n")
set(taken_error "antic: ${PROJECT}/com/example/lib.anti: `export fn strlen` has the name of a C function that the runtime uses")
foreach(form IN ITEMS "library_file|-c" "static_library|--lib|static"
        "shared_library|--lib|shared" "dev_object|--dev")
    string(REPLACE "|" ";" form "${form}")
    list(POP_FRONT form name)
    anti_message(runtime_name_in_a_${name}
        FILES com/example/lib.anti "${taken}"
        ARGS ${tools} ${form} -I "${PROJECT}" -o out
             "${PROJECT}/com/example/lib.anti"
        ERR "${taken_error}")
endforeach()
# T1459: a library compiled without a runtime archive gets no check, so each
# build with an archive checks the functions of the imported modules as well,
# and so does --dev of the library file itself. [P-11]
set(taken_module "//! A library.\n\nimport anti.c;\n\nexport fn fwrite(x: c.int) -> c.int\n{\n\treturn x;\n}\n")
set(taken_user "import anti.io;\nimport com.example.taken;\n\nfn main() -> int\n{\n\tio.println(\"text\");\n\treturn taken.fwrite(3) as int;\n}\n")
set(taken_library "//! A library.\n\nimport anti.c;\nimport com.example.taken;\n\nexport fn twice(x: c.int) -> c.int\n{\n\treturn taken.fwrite(x) * 2;\n}\n")
function(compile_without_a_runtime)
    execute_process(COMMAND "${ANTI}" -c -I "${PROJECT}"
            -o "${PROJECT}/com/example/taken.antl"
            "${PROJECT}/com/example/taken.anti"
        RESULT_VARIABLE status ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "antic -c without a runtime ended with ${status}\n${err}")
    endif()
endfunction()
foreach(form IN ITEMS "release" "dev|--dev" "assembly|-S")
    string(REPLACE "|" ";" form "${form}")
    list(POP_FRONT form name)
    anti_message(runtime_name_in_an_imported_module_${name}
        FILES com/example/taken.anti "${taken_module}" main.anti "${taken_user}"
        SETUP compile_without_a_runtime
        ARGS ${tools} ${form} -I "${PROJECT}" -o out main.anti
        ERR "antic: main.anti: `export fn fwrite` in module `com.example.taken` has the name of a C function that the runtime uses")
endforeach()
foreach(form IN ITEMS "library_file|-c" "static_library|--lib|static")
    string(REPLACE "|" ";" form "${form}")
    list(POP_FRONT form name)
    anti_message(runtime_name_in_an_import_of_a_${name}
        FILES com/example/taken.anti "${taken_module}"
              com/example/lib.anti "${taken_library}"
        SETUP compile_without_a_runtime
        ARGS ${tools} ${form} -I "${PROJECT}" -o out
             "${PROJECT}/com/example/lib.anti"
        ERR "antic: ${PROJECT}/com/example/lib.anti: `export fn fwrite` in module `com.example.taken` has the name of a C function that the runtime uses")
endforeach()
anti_message(runtime_name_in_a_library_file_in_dev_mode
    FILES com/example/taken.anti "${taken_module}"
    SETUP compile_without_a_runtime
    ARGS ${tools} --dev -I "${PROJECT}" -o out com/example/taken.antl
    ERR "antic: com/example/taken.antl: `export fn fwrite` has the name of a C function that the runtime uses")
# T1456: the names of C that a native library of the package calls are refused
# where the build links the library, in each form of a build. The module that
# exports the function need not import the one that brings the library, and the
# message then names it. A library file that imports neither builds. [P-11]
set(reading "//! A library.\n\nimport anti.c;\n\nexport fn read(x: c.int) -> c.int\n{\n\treturn x;\n}\n")
set(reading_and_drawing "//! A library.\n\nimport anti.c;\nimport anti.raylib;\n\nexport fn read(x: c.int) -> c.int\n{\n\traylib.CloseWindow();\n\treturn x;\n}\n")
set(reader "import anti.raylib;\nimport com.example.reading;\n\nfn main() -> int\n{\n\traylib.CloseWindow();\n\treturn reading.read(3) as int;\n}\n")
set(reading_library "//! A library.\n\nimport anti.c;\nimport anti.raylib;\nimport com.example.reading;\n\nexport fn twice(x: c.int) -> c.int\n{\n\traylib.CloseWindow();\n\treturn reading.read(x) * 2;\n}\n")
set(raylib_uses "has the name of a C function that raylib uses, and module `anti.raylib` links it")
function(compile_reading)
    execute_process(COMMAND "${ANTI}" ${tools} -c -I "${PROJECT}"
            -o "${PROJECT}/com/example/reading.antl"
            "${PROJECT}/com/example/reading.anti"
        RESULT_VARIABLE status ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "antic -c ended with ${status}\n${err}")
    endif()
endfunction()
foreach(form IN ITEMS "library_file|-c" "static_library|--lib|static"
        "shared_library|--lib|shared" "dev_object|--dev")
    string(REPLACE "|" ";" form "${form}")
    list(POP_FRONT form name)
    anti_message(native_name_in_a_${name}
        FILES com/example/lib.anti "${reading_and_drawing}"
        ARGS ${tools} ${form} -I "${PROJECT}" -o out
             "${PROJECT}/com/example/lib.anti"
        ERR "antic: ${PROJECT}/com/example/lib.anti: `export fn read` ${raylib_uses}")
    if(NOT name STREQUAL "dev_object")
        anti_message(native_name_in_an_import_of_a_${name}
            FILES com/example/reading.anti "${reading}"
                  com/example/lib.anti "${reading_library}"
            SETUP compile_reading
            ARGS ${tools} ${form} -I "${PROJECT}" -o out
                 "${PROJECT}/com/example/lib.anti"
            ERR "antic: ${PROJECT}/com/example/lib.anti: `export fn read` in module `com.example.reading` ${raylib_uses}")
    endif()
endforeach()
foreach(form IN ITEMS "release" "dev|--dev" "assembly|-S")
    string(REPLACE "|" ";" form "${form}")
    list(POP_FRONT form name)
    anti_message(native_name_in_an_imported_module_${name}
        FILES com/example/reading.anti "${reading}" main.anti "${reader}"
        SETUP compile_reading
        ARGS ${tools} ${form} -I "${PROJECT}" -o out main.anti
        ERR "antic: main.anti: `export fn read` in module `com.example.reading` ${raylib_uses}")
endforeach()
# --dev of a library file sees the modules it imports as well.
function(compile_reading_and_drawing)
    execute_process(COMMAND "${ANTI}" -c -I "${PROJECT}" -I "${RUNTIME}/std"
            -o "${PROJECT}/com/example/reading.antl"
            "${PROJECT}/com/example/reading.anti"
        RESULT_VARIABLE status ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "antic -c without a runtime ended with ${status}\n${err}")
    endif()
endfunction()
anti_message(native_name_in_a_library_file_in_dev_mode
    FILES com/example/reading.anti "${reading_and_drawing}"
    SETUP compile_reading_and_drawing
    ARGS ${tools} --dev -I "${PROJECT}" -o out com/example/reading.antl
    ERR "antic: com/example/reading.antl: `export fn read` ${raylib_uses}")
# The stand-in archive links every part of the real one but the list.
set(no_names "${WORK}/no-names")
function(stand_in_without_c_names)
    file(MAKE_DIRECTORY "${no_names}/lib")
    foreach(directory "" "lib/")
        file(GLOB parts RELATIVE "${RUNTIME}/${directory}"
             "${RUNTIME}/${directory}*")
        foreach(part IN LISTS parts)
            if(NOT part STREQUAL "lib" AND NOT part STREQUAL c_names)
                file(CREATE_LINK "${RUNTIME}/${directory}${part}"
                     "${no_names}/${directory}${part}" SYMBOLIC)
            endif()
        endforeach()
    endforeach()
endfunction()
function(stand_in_without_the_section)
    stand_in_without_c_names()
    file(WRITE "${no_names}/lib/${c_names}" "[other]\nstrlen\n")
endfunction()
anti_message(runtime_without_c_names
    FILES com/example/lib.anti "${exporting}"
    SETUP stand_in_without_c_names
    ARGS --runtime "${no_names}" -c -I "${PROJECT}" -o out
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: cannot open ${no_names}/lib/${c_names}")
anti_message(runtime_without_the_section_of_c_names
    FILES com/example/lib.anti "${exporting}"
    SETUP stand_in_without_the_section
    ARGS --runtime "${no_names}" -c -I "${PROJECT}" -o out
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: ${no_names}/lib/${c_names} holds no section [runtime]")
function(stand_in_without_the_section_of_raylib)
    stand_in_without_c_names()
    file(WRITE "${no_names}/lib/${c_names}" "[runtime]\nstrlen\n")
endfunction()
anti_message(runtime_without_the_section_of_a_native_library
    FILES com/example/lib.anti "${reading_and_drawing}"
    SETUP stand_in_without_the_section_of_raylib
    ARGS --runtime "${no_names}" -c -I "${PROJECT}" -o out
         "${PROJECT}/com/example/lib.anti"
    ERR "antic: ${no_names}/lib/${c_names} holds no section [raylib]")
anti_message(runtime_without_c_names_and_no_export STATUS 0
    FILES com/example/lib.anti "${library}"
    SETUP stand_in_without_c_names
    ARGS --runtime "${no_names}" -c -I "${PROJECT}" -o out
         "${PROJECT}/com/example/lib.anti")
