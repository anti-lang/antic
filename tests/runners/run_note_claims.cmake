# Every claim of docs/notes/ and of docs/decisions.md that names a C
# file as the place of a function holds. A claim is a name in backquotes,
# or names joined by "and", followed by "of" or "in" and a .c or .h file
# in backquotes: "`check_hook` of `sema_class.c`". The file is a path from
# the root or the name of one file of the tree, and it holds every name
# as a word. The check refuses a claim whose file is gone, whose name
# stands for more than one file, or whose file lacks a name.
#
#   cmake -DROOT=<repository> -P tests/runners/run_note_claims.cmake
#
# DESIGN: a word of the file and not a definition. A definition of C has
# too many shapes, an entry of a table of macros among them, and a name
# that left its file is gone from it in every case the audit found. The
# files come from the disk, so the check reads an export of a commit,
# which has no .git, as it reads a work tree.

cmake_minimum_required(VERSION 3.21)

# The files the documents name that the tree does not hold. Each is
# outside the repository, or gone with the native back end, the plugins,
# the simd structs or the registry of v1, which the history of docs/decisions.md describes.
set(outside
    # mimalloc, under build/deps/.
    src/libc.c
    # raylib, under build/deps/.
    raudio.c
    # The C library.
    math.h
    # The native back end.
    src/antic/arm64.c
    src/antic/x86_64.c
    # The plugins of v1.
    src/rt/loaded.c
    src/rt/plugin.c
    # The simd structs of v1.
    lower_simd.c
    # The registry of the classes of v1.
    src/rt/registry.c)

# The functions the history of docs/decisions.md names in a file of the
# tree that they left with a feature of v1, as file:name. An entry holds
# for docs/decisions.md alone, and one that no claim of it names fails.
# GONE replaces the list, as the test of this runner does with its trees.
if(DEFINED GONE)
    set(gone ${GONE})
else()
    set(gone
        # `snapshot fn` and `own fn`.
        src/antic/sema_expr.c:require_owned
        src/antic/sema_expr.c:take_owned_part
        # The singletons, which step B2 of v2 deleted.
        src/antic/lower_class.c:singleton_instance
        # The operators at module level and the default `==` of a class,
        # which step B4b of v2 deleted.
        src/antic/sema_operator.c:symbol_is_operator
        src/antic/types.c:types_holds_union
        # `patch`, which step L5 of v2 deleted.
        src/rt/patterns.c:anti_rt_regex_patch
        # The moves, which step D12b of v2 deleted.
        src/antic/sema_value.c:moves_at_call
        # The allocators, which step D13 of v2 deleted.
        src/antic/rt_abi.h:MEM_ALLOC
        # The kept message of a SystemError, which step L3 of v2 deleted.
        src/rt/text.c:anti_rt_text_kept
        # `serialize` of a class, which step L7 of v2 deleted.
        src/rt/object.c:anti_rt_element_serialize)
endif()

set(documents "")
file(GLOB notes RELATIVE "${ROOT}" "${ROOT}/docs/notes/*.md")
list(APPEND documents ${notes} docs/decisions.md)
list(SORT documents)

set(sources "")
foreach(part src tests tools)
    file(GLOB_RECURSE part_sources RELATIVE "${ROOT}"
         "${ROOT}/${part}/*.c" "${ROOT}/${part}/*.h")
    list(APPEND sources ${part_sources})
endforeach()

set(name "[A-Za-z_][A-Za-z0-9_]*")
set(claim "(`${name}` and )*`${name}` (of|in) `[A-Za-z0-9_/.-]+\\.[ch]`")

set(failures "")
set(gone_used "")
set(count 0)
foreach(document IN LISTS documents)
    if(NOT EXISTS "${ROOT}/${document}")
        string(APPEND failures "\n${document}: missing")
        continue()
    endif()
    # A claim may stand across the end of a line.
    file(READ "${ROOT}/${document}" text)
    string(REGEX REPLACE "[ \t\r\n]+" " " text "${text}")
    string(REGEX MATCHALL "${claim}" found "${text}")
    foreach(one IN LISTS found)
        string(REGEX MATCH "`([A-Za-z0-9_/.-]+\\.[ch])`$" path "${one}")
        set(path "${CMAKE_MATCH_1}")
        if(path IN_LIST outside)
            continue()
        endif()
        set(holders "")
        if(EXISTS "${ROOT}/${path}" AND NOT IS_DIRECTORY "${ROOT}/${path}")
            set(holders "${path}")
        else()
            string(REPLACE "." "\\." path_pattern "${path}")
            foreach(source IN LISTS sources)
                if(source MATCHES "(^|/)${path_pattern}$")
                    list(APPEND holders "${source}")
                endif()
            endforeach()
        endif()
        list(LENGTH holders holder_count)
        if(holder_count EQUAL 0)
            string(APPEND failures "\n${document}: ${one}: no file ${path}")
            continue()
        elseif(holder_count GREATER 1)
            list(JOIN holders ", " holder_list)
            string(APPEND failures
                   "\n${document}: ${one}: ${path} names ${holder_list}")
            continue()
        endif()
        file(READ "${ROOT}/${holders}" body)
        string(REGEX REPLACE " (of|in) `[^`]*`$" "" names "${one}")
        string(REGEX MATCHALL "`${name}`" names "${names}")
        foreach(quoted IN LISTS names)
            string(REPLACE "`" "" word "${quoted}")
            math(EXPR count "${count} + 1")
            if(document STREQUAL "docs/decisions.md" AND
               "${holders}:${word}" IN_LIST gone)
                list(APPEND gone_used "${holders}:${word}")
                continue()
            endif()
            if(NOT body MATCHES "(^|[^A-Za-z0-9_])${word}([^A-Za-z0-9_]|$)")
                string(APPEND failures
                       "\n${document}: ${one}: ${holders} holds no ${word}")
            endif()
        endforeach()
    endforeach()
endforeach()

foreach(entry IN LISTS gone)
    if(NOT entry IN_LIST gone_used)
        string(APPEND failures
               "\ndocs/decisions.md: no claim names ${entry} of the list gone")
    endif()
endforeach()

if(count EQUAL 0)
    message(FATAL_ERROR "run_note_claims.cmake: no claim under ${ROOT}")
endif()
if(NOT failures STREQUAL "")
    message(FATAL_ERROR "run_note_claims.cmake:${failures}")
endif()
message(STATUS "${count} claims hold")
