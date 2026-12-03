# Drive `anti doc` over the fixture of tests/doc and read what it writes.
# Run with cmake -P and these values:
#   ANTI     the anti executable
#   ANTIC    the antic executable
#   RENAME   the antl_rename helper, which writes a hostile library file
#   RUNTIME  the runtime archive, which holds the library file of anti.lang
#   FIXTURE  the directory that holds src/ and the expected pages
#   WORK     a directory for the pages this run writes
#
# [TOOL-9]
# The run writes the pages and the index of two modules, as HTML and as
# Markdown, from the sources and from the library files, which give the same
# pages.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

set(SRC "${FIXTURE}/src")
set(SHAPES "${SRC}/com/example/shapes.anti")
set(APP "${SRC}/com/example/app.anti")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/lib/com/example")

function(run_doc arguments out_status out_text)
    execute_process(
        COMMAND "${ANTI}" doc --runtime "${RUNTIME}" ${arguments}
        RESULT_VARIABLE status
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
        ENCODING NONE)
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_text} "${out}${err}" PARENT_SCOPE)
endfunction()

function(same_file got expected what)
    file(READ "${got}" a)
    file(READ "${expected}" b)
    expect_same_text("${what}, against ${expected}," "${b}" "${a}")
endfunction()

# The pages of the two sources.
run_doc("-I;${SRC};--work;${WORK}/w1;-o;${WORK}/user;${SHAPES};${APP}"
        status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "doc failed with ${status}\n${text}")
endif()
same_file("${WORK}/user/com.example.shapes.html"
          "${FIXTURE}/shapes.expected.html" "the page of the source")
same_file("${WORK}/user/index.html" "${FIXTURE}/index.expected.html"
          "the index")

# The same two modules as library files, which give the same pages.
antic_build(-c --runtime "${RUNTIME}" -I "${SRC}" -o
            "${WORK}/lib/com/example/shapes.antl" "${SHAPES}")
antic_build(-c --runtime "${RUNTIME}" -I "${SRC}" -I "${WORK}/lib" -o
            "${WORK}/lib/com/example/app.antl" "${APP}")
run_doc("-I;${WORK}/lib;--work;${WORK}/w2;-o;${WORK}/library;${WORK}/lib/com/example/shapes.antl;${WORK}/lib/com/example/app.antl"
        status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "doc on a library file failed with ${status}\n${text}")
endif()
foreach(page com.example.shapes.html com.example.app.html index.html)
    same_file("${WORK}/library/${page}" "${WORK}/user/${page}"
              "the page of the library file ${page}")
endforeach()

# A type of another module stands as the source spells it, the base after
# `inherits` among them, by 1 of "Answers of 2026-11-23" and the second
# set of that day. The page of the library file of foreign is the page of
# its source.
set(FOREIGN "${SRC}/com/example/foreign.anti")
antic_build(-c --runtime "${RUNTIME}" -I "${SRC}" -o
            "${WORK}/lib/com/example/foreign.antl" "${FOREIGN}")
run_doc("--markdown;-I;${WORK}/lib;--work;${WORK}/w7;-o;${WORK}/foreign;${WORK}/lib/com/example/foreign.antl"
        status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "doc on the library file of foreign failed with ${status}\n${text}")
endif()
same_file("${WORK}/foreign/com.example.foreign.md"
          "${FIXTURE}/foreign.expected.md"
          "the page of the library file of foreign")

# Markdown passes the doc text through unchanged.
run_doc("--markdown;-I;${SRC};--work;${WORK}/w3;-o;${WORK}/md;${SHAPES};${APP}"
        status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "doc --markdown failed with ${status}\n${text}")
endif()
same_file("${WORK}/md/com.example.shapes.md" "${FIXTURE}/shapes.expected.md"
          "the Markdown page")

# An `internal` item stands in the library file, for the modules of its
# package, and in no page. A private item stands in neither.
file(READ "${WORK}/user/com.example.shapes.html" page)
foreach(name START helper secret private_note)
    string(FIND "${page}" "${name}" at)
    if(NOT at LESS 0)
        message(FATAL_ERROR "the page carries ${name}")
    endif()
endforeach()

# M14 of the first audit. A library file from a repository names its own module
# path and its item names. A module path that is not the grammar of one becomes
# no file name, and an item name with markup reaches the page escaped.
set(hostile "${WORK}/hostile")
file(MAKE_DIRECTORY "${hostile}/lib/com/example" "${hostile}/out/a/b")
execute_process(
    COMMAND "${RENAME}" "${WORK}/lib/com/example/shapes.antl"
            "${hostile}/lib/com/example/shapes.antl"
            "com.example.shapes" "../../../escaped.x"
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err
    ENCODING NONE)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "antl_rename failed\n${out}${err}")
endif()
run_doc("--work;${hostile}/w1;-o;${hostile}/out/a/b;${hostile}/lib/com/example/shapes.antl"
        status text)
if(status EQUAL 0 OR NOT text MATCHES "which is no module path")
    message(FATAL_ERROR "doc took the module path ../../../escaped.x: ${text}")
endif()
file(GLOB escaped "${hostile}/escaped*" "${hostile}/out/escaped*"
     "${hostile}/out/a/escaped*")
if(NOT escaped STREQUAL "")
    message(FATAL_ERROR "doc wrote ${escaped}")
endif()

execute_process(
    COMMAND "${RENAME}" "${WORK}/lib/com/example/shapes.antl"
            "${hostile}/lib/com/example/shapes.antl" "Canvas" "<i>Cv<"
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err
    ENCODING NONE)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "antl_rename failed\n${out}${err}")
endif()
run_doc("--work;${hostile}/w2;-o;${hostile}/marked;${hostile}/lib/com/example/shapes.antl"
        status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "doc on the renamed item failed with ${status}\n${text}")
endif()
file(READ "${hostile}/marked/com.example.shapes.html" page)
string(FIND "${page}" "<i>" at)
if(NOT at LESS 0)
    message(FATAL_ERROR "the page carries the markup of an item name:\n${page}")
endif()
string(FIND "${page}" "&lt;i&gt;Cv&lt;" at)
if(at LESS 0)
    message(FATAL_ERROR "the page lacks the escaped item name:\n${page}")
endif()
