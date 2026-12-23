# Every `anti` block of a document goes through the front end of antic,
# so an example that stops compiling fails the suite. A block that
# declares `main` is built and run, a block marked `refused` must fail
# with the error it names, and an `llvm` or `asm` excerpt must stand in
# what antic writes for the block it names. Run with cmake -P and these
# values:
#   ANTIC         the antic executable
#   RUNTIME       the runtime archive
#   DOCUMENTS     the documents: .md files, and directories whose .md
#                 files are read in the order of their names
#   WORK          a directory the run may write into
#   ANTI          the anti executable, for a block marked `tested`
#   LLVM_OPT      opt of the pinned tools, for an `llvm` excerpt of a
#                 release build
#   LLVM_MC       llvm-mc of the pinned tools, for an `asm` excerpt
#   LLVM_OBJDUMP  llvm-objdump of the pinned tools, for an `asm` excerpt
#   SPECIFICATION ON for docs/v2-spec.md, whose blocks the run reads as
#                 "The specification" below says
#   OPEN          with SPECIFICATION, the examples that do not pass yet,
#                 tests/spec-examples-open.txt
#
# A block is a mix of items and statements. A line that starts with a
# word that opens an item, such as `fn`, `class` or `import`, begins an
# item, which runs until its braces close on a line that ends in `}` or
# `;`. A `const` that starts a line is an item, so that the functions of
# the block reach it, and one inside a body stays where it is. Every
# other line is a statement. The items stand at module level
# and the statements go into the body of one function. That function may
# fail when a statement forwards with `try` or writes `fail`.
# `import anti.lang;` stands first unless the block writes it.
#
# The marks of a block:
#   ```anti built
#       opens a program the run builds in release mode and does not start,
#       since it opens a window or the audio device. It imports
#       `anti.graphics`, `anti.audio` or `anti.raylib`, and no output block
#       follows it
#   ```anti tested
#       opens a module with a `tests` block, which the run hands to `anti
#       test`. The `text output` block after it holds what that prints
#   ```anti not-built
#       opens a block that shows a feature not built yet. The run skips it
#   Any other fence that starts with `anti` stops the run, such as a
#   misspelled mark or an indented one, since its block would pass unread.
#   A `text output` or a `text input` that follows no program stops it too.
#   <!-- overview: context, docs-style:ignore
#   ```anti
#   ...
#   ```
#   -->
#       hides a block from a reader. Its lines go before the next `anti`
#       block and are split the same way, so they declare the names the
#       example uses without showing them. `docs-style:ignore` keeps the
#       checker off the `!` of the comment. `examples: context` opens the
#       same comment. A context that no `anti` block follows fails the run.
#   //! name: <id>
#       on the first line of an `anti` block names it. The name is a
#       lowercase identifier and becomes the module path of the block, so
#       its functions are `<id>.<function>` in the LLVM text. A name
#       stands once per document, and an excerpt reaches a block by it.
#   ```anti refused
#       opens a block the compiler must refuse. Its line
#       `//! error: <text>` holds a text of the first error, which the run
#       looks for in the first line of antic's standard error that says
#       `error:`. The front end refuses most of them. A block it accepts
#       goes through a release build, as a program when it declares `main`
#       and with -S otherwise, so that a refusal of the lowering or of the
#       whole-program pass counts as well. The `//!` lines of a block are
#       marks for the run and never reach the module.
#   ```text output
#       right after a program holds what it prints. A block whose items
#       declare `fn main` is a program: the run builds it in release
#       mode, runs it and compares what it printed with the `text output`
#       block, or with a bare `text` block, which the overview writes, or
#       with nothing when neither follows. The program exits with 0.
#   ```text input
#       between a program and its `text output` block holds what the program
#       reads from its standard input, which is empty without the block
#   ```text output windows
#       right after the `text output` block holds what the program prints
#       on Windows, where it differs. A Windows host compares that block
#       and every other host the first one.
#   ```llvm excerpt=<id> target=<target> mode=<dev|release>
#   ```asm excerpt=<id> target=<target> mode=<dev|release>
#       holds up to 20 lines of what antic writes for the named block,
#       built for the target with `-S --keep-llvm`, and with `--dev` in
#       dev mode: for llvm the module llc receives, and for asm
#       llvm-objdump -d of the object. Each line of the excerpt must stand
#       in that output in the order shown: a line of the excerpt is found
#       in a line of the output, each line after it in the line after
#       that, and a line of `...` stands for any number of left-out lines.
#       Before the comparison, runs of blanks collapse to one space, blank
#       lines to one, and the numbered names of LLVM such as %12, the
#       labels of the assembler such as .LBB0_3 and a number that labels a
#       line are made equal. The mark `$$` with 8 hex digits at the end of
#       the symbol of a copy goes, since every change of its generic moves
#       the digits. The named block stands before its first excerpt.
#   ```llvm excerpt=<id> target=<target> mode=<mode> option=<option>
#   ```asm excerpt=<id> target=<target> mode=<mode> option=<option>
#       builds the named block with one more option of antic, so that a
#       document shows what the option changes in the code:
#       `memory-checks` is --memory-checks, `tests` is --tests, which keeps
#       the `tests` block, `debug` is -g, and `cpu-<level>` is
#       --cpu <level>, as in `cpu-v1`. A dump takes no option.
#   ```llvm excerpt=<id> target=<target> mode=release keep=functions
#   ```asm excerpt=<id> target=<target> mode=release keep=functions
#       shows the functions of the module level of the block, which opt
#       otherwise inlines into `main` and drops. `option=<option>` may
#       follow.
#   ```tokens excerpt=<id> target=<target> mode=<dev|release>
#   ```ast excerpt=<id> target=<target> mode=<dev|release>
#   ```types excerpt=<id> target=<target> mode=<dev|release>
#   ```ir excerpt=<id> target=<target> mode=<dev|release>
#   ```opt excerpt=<id> target=<target> mode=<dev|release>
#       holds up to 20 lines of what `antic --dump-<kind>` prints for the
#       named block, with `--dev` in dev mode, compared as the lines of
#       an `llvm` excerpt are. The number that labels a line is the line
#       of a token there, so a token of the excerpt matches by its
#       column, its kind and its text.
#
# The specification. With SPECIFICATION=ON the run reads a document as
# docs/v2-spec.md writes it:
#   - Of the marks above, `refused` with its `//! error: <text>` and the
#     `text` block of a program apply. Any other `anti` fence stops the
#     run, such as `anti not-built`, a misspelled word, an indented fence
#     or one of `~`, since its block would pass by OPEN. A hidden context
#     stops the run as well.
#   - An example is named by the rule it stands under and its place among
#     the `anti` blocks of that rule, counted from 1. `S-15.1` is the
#     first block after the paragraph that opens with `S-15`. and before
#     the next such paragraph or heading. A block under a heading with no
#     rule before it stops the run.
#   - A block is a whole module. It is written as it stands, with no
#     import added and no statement moved into a function, to `app.anti`
#     in a directory named after the example. Its module path is `app`,
#     which the outputs of the specification name, as in `app.Level`.
#   - An example passes when its block passes the front end with no
#     warning. A program passes when its release build succeeds with no
#     output and, when a `text` block after it holds its output, it prints
#     that output, writes nothing to its standard error and exits with 0.
#     A `refused` block passes when antic gives the error it names and
#     exits with 1. A crash of antic passes no example.
#   - Only blank lines may stand between a program and its `text` block.
#     With prose between them the block is no output of the program, which
#     is then built and not run.
#   - OPEN holds one key per line, such as `S-15.1`, and comment lines
#     that start with `#`. The run fails for an example that does not pass
#     and that OPEN does not list, for an example OPEN lists that passes,
#     for a line that names no example of the documents, for a key that
#     stands twice and for a line that is no key.
#
# DESIGN: a program of the specification without an output block is built
# and not run. Such programs open a window, as `LIB-26` does, or read a
# file that the run does not write, as `E-12` does, and the specification
# gives no output to compare. Every other program prints its result, by
# answer 1 of the fifth set of 2026-12-02 in docs/v2-decisions.md.
# A program of the overview and the guide runs in every case but the mark
# `anti built`, as above.
#
# DESIGN: what --keep-llvm keeps, read from driver_compile_llvm of
# src/antic/driver.c and llvm_run of src/antic/llvm_run.c. It keeps
# <output>.ll, the LLVM text antic writes, with <output> the path of -o as
# given, so `-o hello.s` keeps `hello.s.ll`. That text is the module
# before opt in both modes. Dev mode runs no opt and llc reads the text,
# so the `.ll` is the module llc receives. Release mode runs opt over the
# text with `default<O3>` and keeps its result as <output>.bc, the module
# after opt, which llc receives. A release program under the default
# `--lto full` runs opt with `lto-pre-link<O3>` into the object itself,
# writes no `.bc` and runs no llc, since the LTO of lld takes the rest.
# -S links nothing and takes the path of `--lto none` in release mode. An
# `llvm` excerpt therefore reads <output>.ll in dev mode, and in release
# mode the text of <output>.bc, which `opt -S` of the pinned tools prints
# without running a pass. No other pinned tool prints bitcode.
#
# DESIGN: a release excerpt shows the module of the block alone, after
# default<O3> and before any link. A function that opt inlined into every
# caller is gone from it, and so is one that nothing reaches, since a
# whole program keeps every function internal. The LTO link of a release
# program may inline the runtime into what the excerpt shows as a call.
#
# DESIGN: `keep=functions` shows the code of a function that takes a
# class. C sees no class, so no `export` keeps such a function, and a
# release build holds its own functions internal. The run then gives antic
# an opt that is a script. It writes `hidden` in place of `internal` on each
# function `<id>.<name>` of the LLVM text and starts the pinned opt with the
# arguments antic gave. Nothing else of the build changes. The script needs
# a shell, and a host without one skips the excerpt.
#
# DESIGN: an `asm` excerpt reads llvm-objdump -d of an object that
# llvm-mc assembles from the text llc wrote under -S, with the triple of
# the target from `antic --print-llvm-targets`. Dev mode writes the
# object of a module with `main` on its way to a link that needs the dev
# objects of the standard library, and release mode refuses a module
# without `main` unless -S or -c is given, and -c writes the library
# file alone. -S takes a block with or without `main` in both modes, and
# llc chooses the same instructions for -filetype=asm as for
# -filetype=obj, so the disassembly shows the code of the object.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# The lines become a list. A `;`, `[` or `]` of the text would split or
# join elements, so each stands as a control character until it is
# written out.
string(ASCII 1 semicolon)
string(ASCII 2 open_bracket)
string(ASCII 3 close_bracket)

# Set `out` to `text` with the three characters replaced, so that it can
# be split into a list.
function(escape out text)
    string(REPLACE ";" "${semicolon}" text "${text}")
    string(REPLACE "[" "${open_bracket}" text "${text}")
    string(REPLACE "]" "${close_bracket}" text "${text}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# Give `text` back the characters the list form replaced.
function(restore out text)
    string(REPLACE "${semicolon}" ";" text "${text}")
    string(REPLACE "${open_bracket}" "[" text "${text}")
    string(REPLACE "${close_bracket}" "]" text "${text}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

set(documents "")
foreach(entry IN LISTS DOCUMENTS)
    if(IS_DIRECTORY "${entry}")
        file(GLOB pages LIST_DIRECTORIES false "${entry}/*.md")
        list(SORT pages)
        list(APPEND documents ${pages})
    else()
        list(APPEND documents "${entry}")
    endif()
endforeach()
if(documents STREQUAL "")
    message(FATAL_ERROR "no document to read in `${DOCUMENTS}`")
endif()

# The keys OPEN lists, and the keys of the examples the run found among
# them.
set(open_keys "")
set(open_seen "")
set(open_wrong "")
if(SPECIFICATION)
    if(NOT DEFINED OPEN)
        message(FATAL_ERROR "SPECIFICATION=ON needs OPEN, the list of the examples that do not pass yet")
    endif()
    file(STRINGS "${OPEN}" open_lines)
    foreach(line IN LISTS open_lines)
        string(STRIP "${line}" line)
        if(line STREQUAL "" OR line MATCHES "^#")
            continue()
        endif()
        if(NOT line MATCHES "^[A-Z]+-[0-9]+\\.[0-9]+$")
            string(APPEND open_wrong "\nthe line `${line}` of ${OPEN} is no key such as `S-15.1`")
        elseif(line IN_LIST open_keys)
            string(APPEND open_wrong "\nthe key `${line}` stands twice in ${OPEN}")
        else()
            list(APPEND open_keys "${line}")
        endif()
    endforeach()
endif()

# Record what the example `key`, written at `where`, gave: "" when it
# passes, and the reason when it does not. The run fails for an example
# that does not pass and that OPEN does not list, and for one that passes
# and that OPEN lists.
function(settle_example key where result)
    set(text "${failures}")
    list(FIND open_keys "${key}" at)
    if(at EQUAL -1)
        if(NOT result STREQUAL "")
            string(APPEND text
                "\nthe example ${key} at ${where} does not pass, and ${OPEN} does not list it:\n${result}")
        endif()
    else()
        set(seen ${open_seen} "${key}")
        set(open_seen "${seen}" PARENT_SCOPE)
        if(result STREQUAL "")
            string(APPEND text
                "\nthe example ${key} at ${where} passes, so its line leaves ${OPEN}")
        endif()
    endif()
    set(failures "${text}" PARENT_SCOPE)
endfunction()

# Build the program `module` of the specification into `exe`, and set
# `out` to "" when it passes and to the reason otherwise. With `run` TRUE
# the program runs, prints `wanted`, writes nothing to its standard error
# and exits with 0. Nothing here stops the run, so an example that OPEN
# lists may fail.
function(spec_program out module exe wanted run)
    antic_run(status stdout stderr COMMAND --runtime "${RUNTIME}" -o "${exe}" "${module}")
    # The two lines of a sanitizer build of antic, as antic_build of
    # program_output.cmake drops them.
    string(REGEX REPLACE
           "==[0-9]+==WARN: No external symbolizers found[^\n]*\n==[0-9]+==HINT: Is PATH set[^\n]*\n"
           "" stderr "${stderr}")
    if(NOT status EQUAL 0 OR NOT stdout STREQUAL "" OR NOT stderr STREQUAL "")
        set(${out} "the release build gave ${status} and printed:\n${stdout}${stderr}" PARENT_SCOPE)
        return()
    endif()
    if(NOT run)
        set(${out} "" PARENT_SCOPE)
        return()
    endif()
    # The output goes to a file and is compared as its bytes, by the rule
    # of run_raw_output.cmake.
    execute_process(COMMAND "${exe}" RESULT_VARIABLE code TIMEOUT 60
                    OUTPUT_FILE "${exe}.stdout" ERROR_FILE "${exe}.stderr")
    file(READ "${exe}.stdout" got_hex HEX)
    file(READ "${exe}.stderr" err_hex HEX)
    string(HEX "${wanted}" wanted_hex)
    if(NOT code EQUAL 0 OR NOT got_hex STREQUAL wanted_hex OR
       NOT err_hex STREQUAL "")
        file(READ "${exe}.stdout" got)
        file(READ "${exe}.stderr" got_err)
        set(${out} "the program gave `${code}`\nstandard output:\n${got}\nstandard error:\n${got_err}\nwhere the document holds:\n${wanted}" PARENT_SCOPE)
        return()
    endif()
    set(${out} "" PARENT_SCOPE)
endfunction()

set(item_start "^(import|pub|const|fn|extern|export|struct|packed|union|enum|class|interface|abstract|final|worker|link|tests|operator)( |$)")
set(checked 0)
set(skipped 0)
set(programs 0)
set(built 0)
set(refusals 0)
set(excerpts 0)
set(spec_blocks 0)
set(failures "")

# Split `text`, a list of lines, into items and statements, and write the
# module to `path`.
function(write_module text path)
    set(imports "")
    set(items "")
    set(statements "")
    set(in_item FALSE)
    set(depth 0)
    foreach(line IN LISTS text)
        # The imports of a module stand before its items, and a context and
        # its example may both name one.
        if(NOT in_item AND line MATCHES "^import .*${semicolon}$")
            string(FIND "\n${imports}" "\n${line}\n" at)
            if(at EQUAL -1)
                string(APPEND imports "${line}\n")
            endif()
            continue()
        endif()
        if(NOT in_item AND line MATCHES "${item_start}")
            set(in_item TRUE)
            set(depth 0)
        endif()
        if(in_item)
            string(APPEND items "${line}\n")
            string(REGEX MATCHALL "{" opened "${line}")
            string(REGEX MATCHALL "}" closed "${line}")
            list(LENGTH opened n_opened)
            list(LENGTH closed n_closed)
            math(EXPR depth "${depth} + ${n_opened} - ${n_closed}")
            string(STRIP "${line}" stripped)
            if(depth EQUAL 0 AND stripped MATCHES "[}${semicolon}]$")
                set(in_item FALSE)
            endif()
        elseif(NOT line STREQUAL "")
            string(APPEND statements "\t${line}\n")
        endif()
    endforeach()
    set(source "")
    if(NOT imports MATCHES "(^|\n)import anti\\.lang${semicolon}")
        string(APPEND source "import anti.lang${semicolon}\n\n")
    endif()
    string(APPEND source "${imports}${items}")
    if(NOT statements STREQUAL "")
        set(fails "")
        if(statements MATCHES "(^|[^a-z_.])(try [^{]|fail[ ${semicolon}])")
            set(fails " may fail")
        endif()
        string(APPEND source
            "\nfn overview_example() -> int${fails}\n{\n${statements}\treturn 0${semicolon}\n}\n")
    endif()
    restore(source "${source}")
    file(WRITE "${path}" "${source}")
endfunction()

# Build the program `module` into `exe` and run it. It prints `wanted` and
# exits with 0. The program goes through program_expect, which reads what
# it wrote as bytes.
function(run_program module exe wanted)
    antic_build(--runtime "${RUNTIME}" -o "${exe}" "${module}")
    get_filename_component(label "${exe}" NAME)
    if(NOT EXISTS "${exe}.input")
        file(WRITE "${exe}.input" "")
    endif()
    if(wanted STREQUAL "")
        program_expect("${label}" COMMAND "${exe}" INPUT "${exe}.input")
    else()
        program_expect("${label}" COMMAND "${exe}" INPUT "${exe}.input"
                       OUT "${wanted}")
    endif()
endfunction()

# Run the `tests` block of `module` with `anti test`, which prints `wanted`
# and exits with 0. Its files go beside the module. The standard error holds
# the warning on a module path of one segment, which a named block has.
function(run_tests module exe wanted)
    if(NOT DEFINED ANTI)
        message(FATAL_ERROR "a block marked `tested` needs ANTI")
    endif()
    get_filename_component(label "${exe}" NAME)
    program_expect("${label}" COMMAND "${ANTI}" test --runtime "${RUNTIME}"
                   --work "${exe}.tests" "${module}"
                   OUT "${wanted}" ANY_ERR)
endfunction()

# Set `out` to the LLVM triple of `target`, from the table antic prints.
function(target_triple out target)
    get_property(table GLOBAL PROPERTY llvm_targets)
    if("${table}" STREQUAL "")
        antic_build(OUTPUT table COMMAND --print-llvm-targets)
        set_property(GLOBAL PROPERTY llvm_targets "${table}")
    endif()
    if(NOT table MATCHES "(^|\n)target ${target} [^ ]+ ([^ ]+) ")
        message(FATAL_ERROR "antic compiles for no target `${target}`")
    endif()
    set(${out} "${CMAKE_MATCH_2}" PARENT_SCOPE)
endfunction()

# The kinds of excerpt that read a dump of antic, each the word after
# `--dump-` of its option.
set(dump_kinds "tokens|ast|types|ir|opt")

# Build the module `module` of the block named `id` for `target` in
# `mode`, unless this run built it already, and set `out` to the file a
# `kind` excerpt reads: the module llc receives for llvm, the disassembly
# for asm and what antic prints for a dump. `option` is "" or the name of
# the one option of antic the build takes on top. The files stand in `dir`
# as <id>.<mode>.<target>.s and beside it, with the option after the
# target where there is one. With `keep` set, the functions of the block
# keep their code.
function(excerpt_output out kind id module target mode keep option dir)
    set(base "${dir}/${id}.${mode}.${target}")
    set(extra "")
    if(option STREQUAL "debug")
        set(base "${base}.${option}")
        set(extra -g)
    elseif(option MATCHES "^cpu-(.+)$")
        set(base "${base}.${option}")
        set(extra --cpu "${CMAKE_MATCH_1}")
    elseif(NOT option STREQUAL "")
        set(base "${base}.${option}")
        set(extra "--${option}")
    endif()
    set(dev "")
    if(mode STREQUAL "dev")
        set(dev --dev)
    endif()
    if(keep)
        set(base "${base}.keep")
        list(APPEND extra --opt "${base}.sh")
        file(WRITE "${base}.sh" "#!/bin/sh
for text; do :; done
sed 's/^define internal \\(.*@${id}\\.[A-Za-z0-9_]*(\\)/define hidden \\1/' \"$text\" > \"$text.kept\"
mv \"$text.kept\" \"$text\"
exec \"${LLVM_OPT}\" \"$@\"
")
        file(CHMOD "${base}.sh" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
    endif()
    if(kind MATCHES "^(${dump_kinds})$")
        if(NOT EXISTS "${base}.${kind}")
            antic_build(OUTPUT_FILE "${base}.${kind}"
                        COMMAND ${dev} "--dump-${kind}" --target "${target}"
                                --runtime "${RUNTIME}" "${module}")
        endif()
        set(${out} "${base}.${kind}" PARENT_SCOPE)
        return()
    endif()
    if(NOT EXISTS "${base}.s")
        antic_build(${dev} ${extra} -S --keep-llvm --target "${target}"
                    --runtime "${RUNTIME}" -o "${base}.s" "${module}")
    endif()
    if(kind STREQUAL "llvm" AND mode STREQUAL "dev")
        set(${out} "${base}.s.ll" PARENT_SCOPE)
        return()
    endif()
    if(kind STREQUAL "llvm")
        if(NOT EXISTS "${base}.opt.ll")
            if(NOT DEFINED LLVM_OPT)
                message(FATAL_ERROR
                    "an llvm excerpt of a release build needs LLVM_OPT")
            endif()
            execute_process(
                COMMAND "${LLVM_OPT}" -S -o "${base}.opt.ll" "${base}.s.bc"
                RESULT_VARIABLE status)
            if(NOT status EQUAL 0)
                message(FATAL_ERROR "opt refuses ${base}.s.bc")
            endif()
        endif()
        set(${out} "${base}.opt.ll" PARENT_SCOPE)
        return()
    endif()
    if(NOT EXISTS "${base}.dis")
        if(NOT DEFINED LLVM_MC OR NOT DEFINED LLVM_OBJDUMP)
            message(FATAL_ERROR
                "an asm excerpt needs LLVM_MC and LLVM_OBJDUMP")
        endif()
        target_triple(triple "${target}")
        # DESIGN: llc writes the instructions of the level of the target,
        # and llvm-mc knows the base level of a triple alone. macos-arm64
        # builds at armv8.5, so its text holds `ldaddal` and `casal`,
        # which llvm-mc refuses without the feature. `+all` makes the
        # assembler of arm64 take every instruction. It chooses none: the
        # text is what llc wrote. x86_64 has no such feature and needs
        # none, since its assembler takes every instruction as it is.
        set(mc_features "")
        if(triple MATCHES "^(arm64|aarch64)")
            set(mc_features "-mattr=+all")
        endif()
        execute_process(
            COMMAND "${LLVM_MC}" "-triple=${triple}" ${mc_features}
                    -filetype=obj -o "${base}.o" "${base}.s"
            RESULT_VARIABLE status
            OUTPUT_VARIABLE mc_out
            ERROR_VARIABLE mc_err
            ENCODING NONE)
        if(NOT status EQUAL 0)
            message(FATAL_ERROR
                "llvm-mc refuses ${base}.s:\n${mc_out}${mc_err}")
        endif()
        execute_process(
            COMMAND "${LLVM_OBJDUMP}" -d "${base}.o"
            RESULT_VARIABLE status
            OUTPUT_FILE "${base}.dis"
            ERROR_VARIABLE dump_err
            ENCODING NONE)
        if(NOT status EQUAL 0)
            message(FATAL_ERROR
                "llvm-objdump refuses ${base}.o:\n${dump_err}")
        endif()
    endif()
    set(${out} "${base}.dis" PARENT_SCOPE)
endfunction()

# Set `out` to the lines of `text` as a list, with the differences an
# excerpt may ignore removed: a run of blanks is one space, a line has no
# blank at either end, a run of blank lines is one, and the numbered
# names of LLVM, the labels of the assembler and a number that labels a
# line are N. Every line starts with the marker L, so that a blank line
# stays an element of the list.
function(normalize_lines out text)
    escape(text "${text}")
    string(REGEX REPLACE "[ \t]+" " " text "${text}")
    string(REGEX REPLACE "(^|\n) " "\\1" text "${text}")
    string(REGEX REPLACE " (\n|$)" "\\1" text "${text}")
    string(REGEX REPLACE "\n\n+" "\n\n" text "${text}")
    string(REGEX REPLACE "%[0-9]+" "%N" text "${text}")
    set(hex "[0-9a-f][0-9a-f]")
    string(REGEX REPLACE "[$][$]${hex}${hex}${hex}${hex}" "" text "${text}")
    string(REGEX REPLACE "\\.LBB[0-9]+_[0-9]+" ".LBBN_N" text "${text}")
    string(REGEX REPLACE "(^|\n)[0-9]+:" "\\1N:" text "${text}")
    string(REPLACE "\n" ";L" text "L${text}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# Check that the lines of `excerpt`, a list, stand in the file `path` as
# the header says. Set `out` to "" when they do, and otherwise to the
# first line of the run of lines that does not.
function(excerpt_missing out excerpt path)
    file(READ "${path}" text)
    normalize_lines(output "${text}")
    list(JOIN excerpt "\n" wanted)
    normalize_lines(wanted "${wanted}")
    # The segments: the runs of lines between the `...` lines, each a
    # list of its own.
    set(count 0)
    set(segment_0 "")
    foreach(line IN LISTS wanted)
        if(line STREQUAL "L...")
            if(NOT segment_${count} STREQUAL "")
                math(EXPR count "${count} + 1")
                set(segment_${count} "")
            endif()
        else()
            list(APPEND segment_${count} "${line}")
        endif()
    endforeach()
    if(NOT segment_${count} STREQUAL "")
        math(EXPR count "${count} + 1")
    endif()
    # One pass over the output. The window holds the last lines, as many
    # as the segment has, and the segment is found where every line of
    # the window holds the line of the segment at its place. A segment
    # found earliest leaves the most room for the next.
    set(k 0)
    set(window "")
    foreach(line IN LISTS output)
        if(k EQUAL count)
            break()
        endif()
        list(LENGTH segment_${k} m)
        list(APPEND window "${line}")
        list(LENGTH window w)
        if(w GREATER m)
            list(REMOVE_AT window 0)
            set(w ${m})
        endif()
        if(w LESS m)
            continue()
        endif()
        set(ok TRUE)
        set(i 0)
        foreach(want IN LISTS segment_${k})
            list(GET window ${i} have)
            string(SUBSTRING "${want}" 1 -1 want)
            string(SUBSTRING "${have}" 1 -1 have)
            if(want STREQUAL "")
                if(NOT have STREQUAL "")
                    set(ok FALSE)
                    break()
                endif()
            else()
                string(FIND "${have}" "${want}" at)
                if(at EQUAL -1)
                    set(ok FALSE)
                    break()
                endif()
            endif()
            math(EXPR i "${i} + 1")
        endforeach()
        if(ok)
            math(EXPR k "${k} + 1")
            set(window "")
        endif()
    endforeach()
    if(k LESS count)
        list(GET segment_${k} 0 line)
        string(SUBSTRING "${line}" 1 -1 line)
        restore(line "${line}")
        set(${out} "${line}" PARENT_SCOPE)
    else()
        set(${out} "" PARENT_SCOPE)
    endif()
endfunction()

set(document_index 0)
foreach(document IN LISTS documents)
    math(EXPR document_index "${document_index} + 1")
    get_filename_component(stem "${document}" NAME_WE)
    set(dir "${WORK}/${stem}")
    file(MAKE_DIRECTORY "${dir}")
    file(READ "${document}" content)
    escape(content "${content}")
    string(REPLACE "\n" ";" lines "${content}")

    set(number 0)
    set(state outside)
    set(skip FALSE)
    set(refuse FALSE)
    set(build_only FALSE)
    set(tested FALSE)
    set(context_line 0)
    set(context "")
    set(block "")
    set(block_line 0)
    # The program of the last block, which waits for the `text` blocks
    # that hold its output, and that output. pending_wanted holds the
    # output this host compares, and output_host the host of the block
    # being read, empty for the block of every host.
    set(pending_module "")
    set(pending_exe "")
    set(pending_output FALSE)
    set(pending_wanted "")
    # Whether the waiting block runs its tests and no `main`.
    set(pending_tests FALSE)
    set(output_host "")
    set(wanted "")
    # The header of the excerpt being read.
    set(excerpt_kind "")
    set(excerpt_id "")
    set(excerpt_target "")
    set(excerpt_mode "")
    set(excerpt_keep "")
    set(excerpt_option "")
    # With SPECIFICATION: the rule the blocks stand under, the number of
    # its blocks so far, whether a fence of another kind is open, and the
    # key and the place of the program that waits for its output.
    set(rule "")
    set(rule_blocks 0)
    set(other_fence FALSE)
    set(pending_key "")
    set(pending_where "")
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        if(state STREQUAL "output")
            if(line STREQUAL "```")
                set(state outside)
                restore(wanted "${wanted}")
                # The program runs at the next line that is no block of
                # its output.
                if(output_host STREQUAL "" OR CMAKE_HOST_WIN32)
                    set(pending_wanted "${wanted}")
                endif()
                set(pending_output TRUE)
                set(wanted "")
            else()
                string(APPEND wanted "${line}\n")
            endif()
            continue()
        endif()
        if(state STREQUAL "input")
            if(line STREQUAL "```")
                set(state outside)
            else()
                restore(typed "${line}")
                file(APPEND "${pending_exe}.input" "${typed}\n")
            endif()
            continue()
        endif()
        if(state STREQUAL "excerpt")
            if(NOT line STREQUAL "```")
                list(APPEND block "${line}")
                continue()
            endif()
            set(state outside)
            list(LENGTH block n_lines)
            if(n_lines EQUAL 0)
                message(FATAL_ERROR
                    "the excerpt at line ${block_line} of ${document} is empty")
            endif()
            if(n_lines GREATER 20)
                message(FATAL_ERROR
                    "the excerpt at line ${block_line} of ${document} has ${n_lines} lines, and an excerpt has at most 20")
            endif()
            if(failures)
                message(FATAL_ERROR "an example does not compile:${failures}")
            endif()
            if(NOT DEFINED module_${document_index}_${excerpt_id})
                message(FATAL_ERROR
                    "the excerpt at line ${block_line} of ${document} names the block `${excerpt_id}`, and no `anti` block before it carries that name")
            endif()
            if(NOT excerpt_keep STREQUAL "" AND CMAKE_HOST_WIN32)
                math(EXPR skipped "${skipped} + 1")
                set(block "")
                continue()
            endif()
            excerpt_output(path "${excerpt_kind}" "${excerpt_id}"
                           "${module_${document_index}_${excerpt_id}}"
                           "${excerpt_target}" "${excerpt_mode}"
                           "${excerpt_keep}"
                           "${excerpt_option}" "${dir}")
            excerpt_missing(missing "${block}" "${path}")
            if(NOT missing STREQUAL "")
                message(FATAL_ERROR
                    "the ${excerpt_kind} excerpt at line ${block_line} of ${document}: the line `${missing}` does not stand in ${path} where the excerpt puts it")
            endif()
            math(EXPR excerpts "${excerpts} + 1")
            set(block "")
            continue()
        endif()
        if(state STREQUAL "outside" AND NOT pending_module STREQUAL "")
            if(line STREQUAL "")
                continue()
            elseif(NOT pending_output AND line MATCHES "^```text( output)?$")
                set(state output)
                continue()
            elseif(NOT pending_output AND NOT SPECIFICATION AND
                   line STREQUAL "```text input")
                set(state input)
                file(WRITE "${pending_exe}.input" "")
                continue()
            elseif(pending_output AND output_host STREQUAL "" AND
                   line STREQUAL "```text output windows")
                set(state output)
                set(output_host windows)
                continue()
            endif()
            if(SPECIFICATION)
                spec_program(result "${pending_module}" "${pending_exe}"
                             "${pending_wanted}" ${pending_output})
                settle_example("${pending_key}" "${pending_where}" "${result}")
            elseif(pending_tests)
                run_tests("${pending_module}" "${pending_exe}" "${pending_wanted}")
            else()
                run_program("${pending_module}" "${pending_exe}" "${pending_wanted}")
            endif()
            set(pending_module "")
            set(pending_output FALSE)
            set(pending_wanted "")
            set(output_host "")
        endif()
        if(state STREQUAL "context")
            if(line STREQUAL "-->")
                set(state outside)
            elseif(NOT line MATCHES "^```")
                list(APPEND context "${line}")
            endif()
        elseif(state STREQUAL "block")
            if(NOT line STREQUAL "```")
                list(APPEND block "${line}")
                continue()
            endif()
            set(state outside)
            if(skip)
                math(EXPR skipped "${skipped} + 1")
                set(context_line 0)
                set(context "")
                set(block "")
                continue()
            endif()
            # The `//!` lines are marks of the run, read here and left
            # out of the module.
            set(name "")
            set(error_text "")
            set(source "")
            set(first TRUE)
            foreach(l IN LISTS block)
                if(l MATCHES "^//! name: (.*)$")
                    set(name "${CMAKE_MATCH_1}")
                    if(NOT first)
                        message(FATAL_ERROR
                            "the name of the block at line ${block_line} of ${document} stands on its first line")
                    endif()
                    if(NOT name MATCHES "^[a-z][a-z0-9_]*$")
                        message(FATAL_ERROR
                            "`${name}` names the block at line ${block_line} of ${document}, and a name is a lowercase identifier")
                    endif()
                elseif(l MATCHES "^//! error: (.*)$")
                    if(NOT refuse)
                        message(FATAL_ERROR
                            "the block at line ${block_line} of ${document} names an error and is not marked `refused`")
                    endif()
                    set(error_text "${CMAKE_MATCH_1}")
                else()
                    list(APPEND source "${l}")
                endif()
                set(first FALSE)
            endforeach()
            if(SPECIFICATION)
                if(rule STREQUAL "")
                    message(FATAL_ERROR
                        "the block at line ${block_line} of ${document} stands under no rule")
                endif()
                math(EXPR rule_blocks "${rule_blocks} + 1")
                set(key "${rule}.${rule_blocks}")
                set(where "line ${block_line} of ${document}")
                math(EXPR spec_blocks "${spec_blocks} + 1")
                file(MAKE_DIRECTORY "${dir}/${key}")
                set(module "${dir}/${key}/app.anti")
                set(exe "${dir}/${key}/app")
                list(JOIN source "\n" text)
                restore(text "${text}")
                file(WRITE "${module}" "${text}\n")
                antic_run(status out err COMMAND --front-end --tests --runtime
                          "${RUNTIME}" "${module}")
                set(result "")
                if(refuse)
                    if(error_text STREQUAL "")
                        message(FATAL_ERROR
                            "the refused block at line ${block_line} of ${document} names no error: write `//! error: <text>`")
                    endif()
                    if(status EQUAL 0)
                        set(later -S -o "${exe}.s")
                        if("${source}" MATCHES "(^|;)fn main\\(")
                            set(later -o "${exe}")
                        endif()
                        antic_run(status out err COMMAND --runtime "${RUNTIME}"
                                  ${later} "${module}")
                    endif()
                    restore(error_text "${error_text}")
                    string(REGEX MATCH "(^|\n)[^\n]*error:[^\n]*" first_error "${err}")
                    if(first_error STREQUAL "")
                        set(first_error "${err}")
                    endif()
                    string(FIND "${first_error}" "${error_text}" at)
                    if(status EQUAL 0)
                        set(result "it is marked `refused` and compiles")
                    elseif(NOT status EQUAL 1)
                        set(result "antic gave `${status}`, and a refusal gives 1:\n${err}")
                    elseif(at EQUAL -1)
                        set(result "it fails with another error than `${error_text}`:\n${err}")
                    endif()
                    settle_example("${key}" "${where}" "${result}")
                elseif(NOT status EQUAL 0 OR err MATCHES "warning")
                    # The status makes the reason of a failure never
                    # empty, since a crash of antic prints nothing.
                    settle_example("${key}" "${where}"
                                   "the front end gave `${status}` and printed:\n${out}${err}")
                elseif("${source}" MATCHES "(^|;)fn main\\(")
                    set(pending_module "${module}")
                    set(pending_exe "${exe}")
                    set(pending_key "${key}")
                    set(pending_where "${where}")
                else()
                    settle_example("${key}" "${where}" "")
                endif()
                set(block "")
                continue()
            endif()
            if(name STREQUAL "")
                set(module "${dir}/block_${block_line}.anti")
                set(exe "${dir}/block_${block_line}")
            else()
                if(DEFINED module_${document_index}_${name})
                    message(FATAL_ERROR
                        "the name `${name}` stands twice in ${document}, at line ${line_${document_index}_${name}} and at line ${block_line}")
                endif()
                set(module "${dir}/${name}.anti")
                set(exe "${dir}/${name}")
            endif()
            write_module("${context};${source}" "${module}")
            antic_run(status out err COMMAND --front-end --tests --runtime
                      "${RUNTIME}" "${module}")
            if(refuse AND status EQUAL 0)
                # The front end accepts the block, so a later pass of a
                # release build is the one that refuses it.
                set(later -S -o "${exe}.s")
                if("${source}" MATCHES "(^|;)fn main\\(")
                    set(later -o "${exe}")
                endif()
                antic_run(status out err COMMAND --runtime "${RUNTIME}"
                          ${later} "${module}")
            endif()
            if(refuse)
                if(status EQUAL 0)
                    message(FATAL_ERROR
                        "the block at line ${block_line} of ${document} is marked `refused` and compiles")
                endif()
                if(error_text STREQUAL "")
                    message(FATAL_ERROR
                        "the refused block at line ${block_line} of ${document} names no error: write `//! error: <text>`")
                endif()
                restore(error_text "${error_text}")
                string(REGEX MATCH "(^|\n)[^\n]*error:[^\n]*" first_error "${err}")
                if(first_error STREQUAL "")
                    set(first_error "${err}")
                endif()
                string(FIND "${first_error}" "${error_text}" at)
                if(at EQUAL -1)
                    message(FATAL_ERROR
                        "the refused block at line ${block_line} of ${document} fails with another error than `${error_text}`:\n${err}")
                endif()
                math(EXPR refusals "${refusals} + 1")
            elseif(NOT status EQUAL 0 OR err MATCHES "warning")
                string(APPEND failures
                    "\nthe block at line ${block_line} of ${document}, written as ${module}:\n${err}")
            else()
                math(EXPR checked "${checked} + 1")
                if(NOT name STREQUAL "")
                    set(module_${document_index}_${name} "${module}")
                    set(line_${document_index}_${name} ${block_line})
                endif()
                set(is_program FALSE)
                if("${source}" MATCHES "(^|;)fn main\\(")
                    set(is_program TRUE)
                endif()
                if(tested)
                    math(EXPR programs "${programs} + 1")
                    set(pending_module "${module}")
                    set(pending_exe "${exe}")
                    set(pending_tests TRUE)
                elseif(build_only AND NOT is_program)
                    message(FATAL_ERROR
                        "the block at line ${block_line} of ${document} is marked `built` and declares no `main`")
                elseif(build_only AND NOT "${source}" MATCHES
                       "(^|;)import anti\\.(graphics|audio|raylib)[^a-z0-9_]")
                    message(FATAL_ERROR
                        "the block at line ${block_line} of ${document} is marked `built` and imports none of `anti.graphics`, `anti.audio` and `anti.raylib`")
                elseif(build_only)
                    antic_build(--runtime "${RUNTIME}" -o "${exe}" "${module}")
                    math(EXPR built "${built} + 1")
                elseif(is_program)
                    set(pending_tests FALSE)
                    math(EXPR programs "${programs} + 1")
                    set(pending_module "${module}")
                    set(pending_exe "${exe}")
                endif()
            endif()
            set(context_line 0)
            set(context "")
            set(block "")
        elseif(line MATCHES "^<!-- (overview|examples): context")
            set(context_line ${number})
            set(state context)
        elseif(SPECIFICATION AND line MATCHES "^[ \t]*(```|~~~)[`~]*[ \t]*anti" AND
               NOT line MATCHES "^```anti( refused)?$")
            message(FATAL_ERROR
                "the fence `${line}` at line ${number} of ${document}: a block of the specification opens with ```anti or ```anti refused")
        elseif(line MATCHES "^```anti( not-built| refused| built| tested)?$")
            set(skip FALSE)
            set(refuse FALSE)
            set(build_only FALSE)
            set(tested FALSE)
            if(CMAKE_MATCH_1 STREQUAL " built")
                set(build_only TRUE)
            elseif(CMAKE_MATCH_1 STREQUAL " tested")
                set(tested TRUE)
            elseif(CMAKE_MATCH_1 STREQUAL " not-built")
                set(skip TRUE)
            elseif(CMAKE_MATCH_1 STREQUAL " refused")
                set(refuse TRUE)
            endif()
            set(state block)
            math(EXPR block_line "${number} + 1")
        elseif(line MATCHES "^[ \t]*(```|~~~)[`~]*[ \t]*anti([^a-z0-9]|$)")
            message(FATAL_ERROR
                "the fence `${line}` at line ${number} of ${document} opens no block of an example: write ```anti, alone or with `built`, `tested`, `refused` or `not-built`")
        elseif(NOT SPECIFICATION AND line MATCHES "^```text (output|input)")
            message(FATAL_ERROR
                "the block `${line}` at line ${number} of ${document} belongs to no program that runs")
        elseif(line MATCHES "^```(llvm|asm|${dump_kinds}) excerpt=([a-z][a-z0-9_]*) target=([a-z0-9_-]+) mode=(dev|release)( keep=functions)?( option=(memory-checks|tests|debug|cpu-[a-z0-9.]+))?$")
            set(excerpt_kind "${CMAKE_MATCH_1}")
            set(excerpt_id "${CMAKE_MATCH_2}")
            set(excerpt_target "${CMAKE_MATCH_3}")
            set(excerpt_mode "${CMAKE_MATCH_4}")
            set(excerpt_keep "${CMAKE_MATCH_5}")
            set(excerpt_option "${CMAKE_MATCH_7}")
            if(NOT excerpt_option STREQUAL "" AND
               excerpt_kind MATCHES "^(${dump_kinds})$")
                message(FATAL_ERROR
                    "the ${excerpt_kind} excerpt at line ${number} of ${document} names an option, and a dump takes none")
            endif()
            if(NOT excerpt_keep STREQUAL "" AND
               (excerpt_mode STREQUAL "dev" OR
                excerpt_kind MATCHES "^(${dump_kinds})$"))
                message(FATAL_ERROR
                    "the ${excerpt_kind} excerpt at line ${number} of ${document} keeps functions, which an llvm or asm excerpt of a release build does alone")
            endif()
            set(state excerpt)
            set(block "")
            math(EXPR block_line "${number} + 1")
        elseif(line MATCHES "^```(llvm|asm|${dump_kinds}) ")
            message(FATAL_ERROR
                "the excerpt at line ${number} of ${document} is not written as `${CMAKE_MATCH_1} excerpt=<id> target=<target> mode=<dev|release>`, with `keep=functions` after a release mode and `option=<memory-checks|tests|debug|cpu-<level>>` after it for llvm and asm alone")
        elseif(line MATCHES "^```" AND NOT context_line EQUAL 0)
            message(FATAL_ERROR
                "the context at line ${context_line} of ${document} stands before a block that is not `anti`")
        elseif(SPECIFICATION AND line MATCHES "^```")
            # A fence of another kind, such as the list of reserved words,
            # opens or closes. A line inside it opens no rule.
            if(other_fence)
                set(other_fence FALSE)
            else()
                set(other_fence TRUE)
            endif()
        elseif(SPECIFICATION AND NOT other_fence AND
               line MATCHES "^`([A-Z]+-[0-9]+)`\\.")
            set(rule "${CMAKE_MATCH_1}")
            set(rule_blocks 0)
        elseif(SPECIFICATION AND NOT other_fence AND line MATCHES "^#")
            set(rule "")
        endif()
    endforeach()
    if(NOT pending_module STREQUAL "" AND SPECIFICATION)
        spec_program(result "${pending_module}" "${pending_exe}"
                     "${pending_wanted}" ${pending_output})
        settle_example("${pending_key}" "${pending_where}" "${result}")
    elseif(NOT pending_module STREQUAL "" AND pending_tests)
        run_tests("${pending_module}" "${pending_exe}" "${pending_wanted}")
    elseif(NOT pending_module STREQUAL "")
        run_program("${pending_module}" "${pending_exe}" "${pending_wanted}")
    endif()
    if(NOT context_line EQUAL 0)
        message(FATAL_ERROR
            "the context at line ${context_line} of ${document} has no block after it")
    endif()
    if(NOT state STREQUAL "outside")
        message(FATAL_ERROR
            "the block at line ${block_line} of ${document} does not close")
    endif()
endforeach()
if(SPECIFICATION)
    foreach(key IN LISTS open_keys)
        if(NOT key IN_LIST open_seen)
            string(APPEND open_wrong "\nthe key `${key}` of ${OPEN} names no example of ${DOCUMENTS}")
        endif()
    endforeach()
    if(spec_blocks EQUAL 0)
        message(FATAL_ERROR "no `anti` block in ${DOCUMENTS}")
    endif()
    if(failures OR open_wrong)
        message(FATAL_ERROR "the examples of the specification:${failures}${open_wrong}")
    endif()
    list(LENGTH open_keys n_open)
    math(EXPR n_pass "${spec_blocks} - ${n_open}")
    message(STATUS "${n_pass} examples pass and ${n_open} stand in ${OPEN}")
    return()
endif()
if(failures)
    message(FATAL_ERROR "an example does not compile:${failures}")
endif()
if(checked EQUAL 0 AND refusals EQUAL 0)
    message(FATAL_ERROR "no `anti` block in ${DOCUMENTS}")
endif()
message(STATUS "${checked} blocks compiled, ${programs} programs run, ${built} built alone, ${refusals} refused as marked, ${excerpts} excerpts found, ${skipped} skipped as not built")
