# The public items of the standard library are those of the table of
# `LIB-5` in docs/v2-spec.md, and no other, and the functions that may fail
# are those of its third cell, as `LIB-4` says. Run with cmake -P and these
# values:
#   SPEC     docs/v2-spec.md
#   LIBRARY  src/std/anti
#   OPEN     tests/library-items-open.txt
#
# An item is a declaration that starts a line of a module with `pub`. A row
# of the table names a module in its first cell and its items in the second,
# each in backquotes. A cell may name rules in place of items, `LIB-9`, or
# ranges of them, `LIB-16` to `LIB-26`. Every word in backquotes or in an
# example of such a rule may then be an item. Two rules name a set in words,
# and the runner reads them so: a name of `LIB-9` stands with `_F64` after it
# as well, and a constant of type `Color` is a named colour of `LIB-24`. OPEN holds one line per item
# that differs, `<module>.<item>` without `anti.`, one per function whose
# failure differs, `<module>.<function> may fail`, and comment lines that
# start with `#`.
#
# The third cell names a function of the module, `open`, a member of a type,
# `File.read`, or a type alone, `Reader`, of which one public function or more
# may fail. "The three user directories" of `anti.os` are the items
# `user_*_dir` of the second cell. The runner reads the public functions of
# the module and of its public types, with each `construct`, which `T(args)`
# calls whether it is `pub` or not, and each function of an interface.
# An item that OPEN lists as one the table lacks needs no second line for its
# failure.
#
# The test fails when
#   - a module has a public item that neither its row nor OPEN names
#   - a row names an item that the module lacks and OPEN does not name
#   - a module of LIBRARY has no row, unless OPEN names each of its items
#   - a public function may fail and the third cell does not name it, or the
#     cell names one that cannot fail or is not there, and OPEN names neither
#   - a line of OPEN names an item that is public and stands in the table,
#     or neither, stands twice or has another form

cmake_minimum_required(VERSION 3.21)

foreach(value IN ITEMS SPEC LIBRARY OPEN)
    if(NOT DEFINED ${value})
        message(FATAL_ERROR "run_library_items.cmake needs ${value}")
    endif()
endforeach()

# What the compiler declares itself, so no source of the library does: names
# of `anti.lang`, and the module `anti.c`. The build writes `anti.raylib`
# from the header of raylib, by `LIB-33`.
set(DECLARED_BY_ANTIC lang.Object lang.Default lang.Float lang.Regex lang.Match)
set(NO_SOURCE c raylib)

# A line of the table holds `|`, and a list of CMake ends an item at `;`.
file(READ "${SPEC}" spec)
string(REPLACE ";" " " spec "${spec}")
string(REPLACE "[" "(" spec "${spec}")
string(REPLACE "]" ")" spec "${spec}")
string(REPLACE "\n" ";" spec "${spec}")

# The rows of the table, and the words of each rule LIB-n.
set(rows "")
set(rule "")
set(in_table FALSE)
set(in_example FALSE)
foreach(line IN LISTS spec)
    if(line MATCHES "^`([A-Z]+-[0-9]+)`\\.")
        set(rule "${CMAKE_MATCH_1}")
    elseif(line MATCHES "^#" AND NOT in_example)
        set(rule "")
    endif()
    if(NOT rule MATCHES "^LIB-")
        continue()
    endif()
    if(line MATCHES "^```")
        if(in_example)
            set(in_example FALSE)
        else()
            set(in_example TRUE)
        endif()
        continue()
    endif()
    if(rule STREQUAL "LIB-5" AND line MATCHES "^\\| `anti\\.([a-z]+)` \\| ([^|]*) \\|([^|]*)\\|")
        list(APPEND rows "${CMAKE_MATCH_1}")
        set(cell_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
        set(fails_${CMAKE_MATCH_1} "${CMAKE_MATCH_3}")
        continue()
    endif()
    if(in_example)
        set(quoted "${line}")
    else()
        string(REGEX MATCHALL "`[^`]+`" quoted "${line}")
    endif()
    string(REGEX MATCHALL "[A-Za-z_][A-Za-z_0-9]*" words "${quoted}")
    list(APPEND words_${rule} ${words})
endforeach()
if(rows STREQUAL "")
    message(FATAL_ERROR "${SPEC} holds no table of LIB-5")
endif()

set(problems "")

file(STRINGS "${OPEN}" open_lines)
set(open "")
foreach(line IN LISTS open_lines)
    if(line STREQUAL "" OR line MATCHES "^#")
        continue()
    endif()
    if(NOT line MATCHES "^[a-z]+\\.[A-Za-z_][A-Za-z_0-9]*$" AND
       NOT line MATCHES "^[a-z]+(\\.[A-Za-z_][A-Za-z_0-9]*)+ may fail$")
        string(APPEND problems "\nthe line `${line}` of ${OPEN} is no `<module>.<item>`")
    elseif(line IN_LIST open)
        string(APPEND problems "\n${line} stands twice in ${OPEN}")
    else()
        list(APPEND open "${line}")
    endif()
endforeach()

# Set <out> to the public functions of the module <file>, `f` or `T.f`, that
# may fail, and <all> to every public function. A signature ends at the line
# that opens the body, or at the `;` of a function without one.
function(library_functions out all file)
    file(READ "${file}" text)
    string(REPLACE ";" "@" text "${text}")
    string(REPLACE "[" "(" text "${text}")
    string(REPLACE "]" ")" text "${text}")
    string(REPLACE "\n" ";" text "${text}")
    set(failing "")
    set(functions "")
    set(type "")
    set(name "")
    foreach(line IN LISTS text)
        if(name STREQUAL "")
            if(line MATCHES "^}")
                set(type "")
            elseif(line MATCHES "^(pub )?[a-z ]*(struct|class|interface|enum|union) +([A-Za-z_][A-Za-z_0-9]*)")
                # A type without `pub` has no public function.
                set(type "-")
                set(kind "${CMAKE_MATCH_2}")
                if(NOT CMAKE_MATCH_1 STREQUAL "")
                    set(type "${CMAKE_MATCH_3}")
                endif()
            elseif(line MATCHES "^pub [a-z ]*fn +([A-Za-z_][A-Za-z_0-9]*)")
                set(name "${CMAKE_MATCH_1}")
            elseif(type MATCHES "^-?$")
                continue()
            elseif(line MATCHES "^\tpub [a-z ]*fn +([A-Za-z_][A-Za-z_0-9]*)")
                set(name "${type}.${CMAKE_MATCH_1}")
            elseif(kind STREQUAL "interface" AND
                   line MATCHES "^\tfn +([A-Za-z_][A-Za-z_0-9]*)")
                set(name "${type}.${CMAKE_MATCH_1}")
            elseif(line MATCHES "^\tfn +construct\\(")
                set(name "${type}.construct")
            endif()
            if(name STREQUAL "")
                continue()
            endif()
            list(APPEND functions "${name}")
        endif()
        if(line MATCHES "may fail *@?$")
            list(APPEND failing "${name}")
        endif()
        if(line MATCHES "^\t*{" OR line MATCHES "@$")
            set(name "")
        endif()
    endforeach()
    set(${out} "${failing}" PARENT_SCOPE)
    set(${all} "${functions}" PARENT_SCOPE)
endfunction()

file(GLOB sources "${LIBRARY}/*.anti")
set(modules "")
foreach(source IN LISTS sources)
    get_filename_component(module "${source}" NAME_WE)
    list(APPEND modules "${module}")
endforeach()

set(differ "")
set(n_items 0)
foreach(module IN LISTS modules rows)
    if(module IN_LIST NO_SOURCE OR DEFINED seen_${module})
        continue()
    endif()
    set(seen_${module} TRUE)
    set(public "")
    if(module IN_LIST modules)
        file(STRINGS "${LIBRARY}/${module}.anti" lines REGEX "^pub ")
        foreach(line IN LISTS lines)
            if(module STREQUAL "graphics" AND line MATCHES "^pub const [A-Z]+: Color ")
                continue()
            endif()
            if(line MATCHES "^pub [a-z ]*(fn|struct|class|interface|enum|union|const|let) +([A-Za-z_][A-Za-z_0-9]*)")
                list(APPEND public "${CMAKE_MATCH_2}")
            else()
                string(APPEND problems "\nthe runner reads no item in `${line}` of anti.${module}")
            endif()
        endforeach()
    endif()
    # The names of the row alone must be there, those of a rule may.
    set(must "")
    set(may "")
    if(DEFINED cell_${module})
        # The ranges first, so that what is left names one rule each.
        set(cell "${cell_${module}}")
        set(rules "")
        set(range "`LIB-([0-9]+)` to `LIB-([0-9]+)`")
        while(cell MATCHES "${range}")
            foreach(n RANGE ${CMAKE_MATCH_1} ${CMAKE_MATCH_2})
                list(APPEND rules "${n}")
            endforeach()
            string(REPLACE "${CMAKE_MATCH_0}" "" cell "${cell}")
        endwhile()
        string(REGEX MATCHALL "`[^`]+`" quoted "${cell}")
        foreach(one IN LISTS quoted)
            if(one MATCHES "^`LIB-([0-9]+)`$")
                list(APPEND rules "${CMAKE_MATCH_1}")
            elseif(one MATCHES "^`[A-Z]+-[0-9]+`$")
                continue()
            elseif(one MATCHES "^`([A-Za-z_][A-Za-z_0-9]*)")
                list(APPEND must "${CMAKE_MATCH_1}")
            endif()
        endforeach()
        foreach(n IN LISTS rules)
            list(APPEND may ${words_LIB-${n}})
            if("_F64" IN_LIST words_LIB-${n})
                foreach(word IN LISTS words_LIB-${n})
                    list(APPEND may "${word}_F64")
                endforeach()
            endif()
        endforeach()
    endif()
    foreach(item IN LISTS public)
        math(EXPR n_items "${n_items} + 1")
        if(NOT item IN_LIST must AND NOT item IN_LIST may)
            list(APPEND differ "${module}.${item}")
            if(NOT "${module}.${item}" IN_LIST open)
                string(APPEND problems "\nanti.${module} has the public item `${item}`, which the table of LIB-5 does not name")
            endif()
        endif()
    endforeach()
    foreach(item IN LISTS must)
        if(NOT item IN_LIST public AND NOT "${module}.${item}" IN_LIST DECLARED_BY_ANTIC)
            list(APPEND differ "${module}.${item}")
            if(NOT "${module}.${item}" IN_LIST open)
                string(APPEND problems "\nthe table of LIB-5 names `${item}` of anti.${module}, which has no such public item")
            endif()
        endif()
    endforeach()

    # The functions that may fail, by `LIB-4`.
    set(failing "")
    set(functions "")
    if(module IN_LIST modules)
        library_functions(failing functions "${LIBRARY}/${module}.anti")
    endif()
    set(told "")
    set(told_types "")
    string(REGEX MATCHALL "`[^`]+`" quoted "${fails_${module}}")
    foreach(one IN LISTS quoted)
        string(REPLACE "`" "" one "${one}")
        if(one IN_LIST functions OR NOT one MATCHES "^[A-Z][A-Za-z]*$")
            list(APPEND told "${one}")
        else()
            list(APPEND told_types "${one}")
        endif()
    endforeach()
    if(fails_${module} MATCHES "the three user directories")
        foreach(item IN LISTS must)
            if(item MATCHES "^user_.*_dir$")
                list(APPEND told "${item}")
            endif()
        endforeach()
    endif()
    foreach(function IN LISTS failing)
        string(REGEX REPLACE "\\..*" "" item "${function}")
        if("${module}.${item}" IN_LIST differ OR function IN_LIST told OR
           item IN_LIST told_types)
            continue()
        endif()
        list(APPEND differ "${module}.${function} may fail")
        if(NOT "${module}.${function} may fail" IN_LIST open)
            string(APPEND problems "\n`${function}` of anti.${module} may fail, and the table of LIB-5 does not say so")
        endif()
    endforeach()
    foreach(type IN LISTS told_types)
        set(of_type "${failing}")
        list(FILTER of_type INCLUDE REGEX "^${type}\\.")
        if(of_type STREQUAL "" AND NOT "${module}.${type}" IN_LIST differ)
            list(APPEND told "${type}")
        endif()
    endforeach()
    foreach(function IN LISTS told)
        string(REGEX REPLACE "\\..*" "" item "${function}")
        if(NOT function IN_LIST failing AND
           NOT "${module}.${item}" IN_LIST differ)
            list(APPEND differ "${module}.${function} may fail")
            if(NOT "${module}.${function} may fail" IN_LIST open)
                string(APPEND problems "\nthe table of LIB-5 says that `${function}` of anti.${module} may fail, and it does not")
            endif()
        endif()
    endforeach()
endforeach()

foreach(line IN LISTS open)
    if(NOT line IN_LIST differ)
        string(APPEND problems "\n${line} agrees with the table of LIB-5 or names nothing, so its line leaves ${OPEN}")
    endif()
endforeach()

if(NOT problems STREQUAL "")
    message(FATAL_ERROR "the public items of the library:${problems}")
endif()
list(LENGTH open n_open)
message(STATUS "${n_items} public items, ${n_open} in ${OPEN}")
