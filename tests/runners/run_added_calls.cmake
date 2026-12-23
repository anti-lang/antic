# The calls of a program in a release build, function by function, against
# the lines `// calls <function>: <callee>...` of its source. Run with
# cmake -P and these values:
#   ANTIC    the antic executable
#   RUNTIME  the runtime archive
#   SOURCE   the program, tests/dump/added_calls_<subject>.anti
#   ROOT     the directory tests/dump, the search root of a library module
#   LIBRARY  optional path of that module under ROOT, without .anti
#   WORK     a directory this run writes into
#
# M-18 of docs/v2-spec.md names every place where the compiler adds a call
# that the source does not show. The runner reads the LLVM text that antic
# writes, which holds no check of a dev build, and lists the calls of each
# function of the program. The copies it makes of a generic of the standard
# library are among them, and the functions that stand in the objects of
# the library itself are not. A dev build writes the object of the program
# alone, so its definitions tell the two apart. A copy that the release
# text alone defines passes unseen. A callee stands as often as it is
# called. A name leaves out the module of the program, a call through a
# pointer is `pointer`, and the function `start` stands for the
# constructors that run before main. A function without a line may hold no
# call, so a call that the compiler adds fails the test.
#
# DESIGN: the lists are written by hand. A step that adds a call on purpose
# does three things. It names the place in M-18 or in a provisional line of
# docs/v2-decisions.md. It adds a program added_calls_<subject>.anti whose
# lists show the call where its construct stands. And it changes no line of
# added_calls_none.anti, unless every program gets the call.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

# Calls in the LLVM text that are an instruction and no call of a program:
# the copy or the clear of a value, the life of a local and the conversion
# of a float to an integer. LLVM may end a large copy or clear as a call of
# memcpy, memmove or memset of C. The three pass alike, since each moves the
# bytes of a value that the source copies or sets. Any other name fails.
set(instructions
    "^llvm\\.(mem(cpy|move|set)|lifetime\\.(start|end)|fpto[su]i\\.sat)\\.")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
if(DEFINED LIBRARY)
    get_filename_component(directory "${WORK}/${LIBRARY}" DIRECTORY)
    file(MAKE_DIRECTORY "${directory}")
    antic_build(COMMAND -c -I "${ROOT}" --runtime "${RUNTIME}"
                -o "${WORK}/${LIBRARY}.antl" "${ROOT}/${LIBRARY}.anti")
endif()
antic_build(OUTPUT text COMMAND --dump-llvm -I "${WORK}"
            --runtime "${RUNTIME}" "${SOURCE}")
antic_build(OUTPUT object COMMAND --dev --dump-llvm -I "${WORK}"
            --runtime "${RUNTIME}" "${SOURCE}")
get_filename_component(program "${SOURCE}" NAME_WE)

# The name of a symbol as the source writes it: `$3c` is `<`, `$3e` is `>`,
# and the mark `$3awritten` of a function the compiler wrote leaves.
function(plain_name out symbol)
    string(REPLACE "\"" "" name "${symbol}")
    # The digest of the tree in the symbol of a copy.
    string(REGEX REPLACE "[$][$][0-9a-f]+$" "" name "${name}")
    string(REPLACE "$3awritten" "" name "${name}")
    string(REPLACE "$3c" "<" name "${name}")
    string(REPLACE "$3e" ">" name "${name}")
    string(REGEX REPLACE "^${program}\\." "" name "${name}")
    set(${out} "${name}" PARENT_SCOPE)
endfunction()

# The text holds `[`, `]` and `;`, which a list of CMake reads as its own.
string(REGEX REPLACE "[][;]" " " text "${text}")
string(REPLACE "\n" ";" lines "${text}")
string(REGEX REPLACE "[][;]" " " object "${object}")
string(REPLACE "\n" ";" object "${object}")
set(own "")
foreach(line IN LISTS object)
    if(line MATCHES "^define [^@]*@([^( ]+)\\(")
        plain_name(name "${CMAKE_MATCH_1}")
        list(APPEND own "${name}")
    endif()
endforeach()
set(got "")
set(function "")
foreach(line IN LISTS lines)
    if(line MATCHES "^define [^@]*@([^( ]+)\\(")
        plain_name(function "${CMAKE_MATCH_1}")
    elseif(line MATCHES "^@llvm\\.global_ctors ")
        string(REGEX MATCHALL "ptr @[^, ]+" starts "${line}")
        foreach(start IN LISTS starts)
            string(REPLACE "ptr @" "" start "${start}")
            plain_name(name "${start}")
            list(APPEND got "start: ${name}")
        endforeach()
    elseif(line MATCHES "^ .*(call|invoke) " AND
           (NOT function MATCHES "^anti\\." OR function IN_LIST own))
        if(line MATCHES " @([^( ]+)\\(")
            plain_name(name "${CMAKE_MATCH_1}")
        else()
            set(name pointer)
        endif()
        if(NOT name MATCHES "${instructions}")
            list(APPEND got "${function}: ${name}")
        endif()
    endif()
endforeach()
if(function STREQUAL "")
    message(FATAL_ERROR "the text of ${program} defines no function")
endif()

file(STRINGS "${SOURCE}" written REGEX "^// calls ")
set(wanted "")
foreach(line IN LISTS written)
    if(NOT line MATCHES "^// calls ([^ ]+): (.+)$")
        message(FATAL_ERROR "no list of calls: ${line}")
    endif()
    set(function "${CMAKE_MATCH_1}")
    string(REPLACE " " ";" names "${CMAKE_MATCH_2}")
    foreach(name IN LISTS names)
        list(APPEND wanted "${function}: ${name}")
    endforeach()
endforeach()
list(SORT got)
list(SORT wanted)
list(JOIN got "\n" got)
list(JOIN wanted "\n" wanted)
expect_same_text("the calls of ${program}" "${wanted}\n" "${got}\n")
