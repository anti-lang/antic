# tests/runners/run_library_items.cmake accepts a library whose public items
# are those of the table of `LIB-5` or stand in the list of the open ones, and
# refuses every other one with a text that names the fault. Run with
# cmake -P and these values:
#   RUNNER  tests/runners/run_library_items.cmake
#   WORK    a directory for the trees
#
# Each case writes a specification, two modules and a list, and runs the
# runner on them. A case that must be refused names a text of the message, so
# a refusal for another reason fails the case.

cmake_minimum_required(VERSION 3.21)

string(CONCAT spec
    "`LIB-5`. The modules:\n\n"
    "| Module | Public items | May fail |\n|---|---|---|\n"
    "| `anti.shop` | `open`, `Till` | |\n"
    "| `anti.sums` | the functions of `LIB-9` | |\n"
    "| `anti.c` | the C types | |\n\n"
    "`LIB-9`. `add(a, b)` adds, and `LIMIT` has a twin with `_F64`:\n\n"
    "```anti\nlet x = sums.half(3);\n```\n\n")
set(shop "import anti.c;\n\npub fn open() -> int\n{\n\treturn 1;\n}\n\npub class Till\n{\n\tpub n: int,\n}\n\nfn hidden()\n{\n}\n")
set(sums "pub fn add(a: int, b: int) -> int\n{\n\treturn a + b;\n}\n\npub fn half(x: int) -> int\n{\n\treturn x / 2;\n}\n\npub const LIMIT: f32 = 1.0;\npub const LIMIT_F64: f64 = 1.0;\n")
set(open "# open\n")

set(failures "")
# items_case(<name> accept|<text of the refusal> [SHOP <text>] [SUMS <text>]
#            [EXTRA <text>] [OPEN <text>])
# SHOP and SUMS replace a module, EXTRA adds the module anti.extra, and OPEN
# replaces the list.
function(items_case name verdict)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "SHOP;SUMS;EXTRA;OPEN" "")
    foreach(value SHOP SUMS OPEN)
        if(NOT DEFINED arg_${value})
            string(TOLOWER "${value}" variable)
            set(arg_${value} "${${variable}}")
        endif()
    endforeach()
    set(dir "${WORK}/${name}")
    file(REMOVE_RECURSE "${dir}")
    file(WRITE "${dir}/spec.md" "${spec}")
    file(WRITE "${dir}/anti/shop.anti" "${arg_SHOP}")
    file(WRITE "${dir}/anti/sums.anti" "${arg_SUMS}")
    if(DEFINED arg_EXTRA)
        file(WRITE "${dir}/anti/extra.anti" "${arg_EXTRA}")
    endif()
    file(WRITE "${dir}/open.txt" "${arg_OPEN}")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSPEC=${dir}/spec.md"
                            "-DLIBRARY=${dir}/anti" "-DOPEN=${dir}/open.txt"
                            -P "${RUNNER}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err
                    ENCODING NONE)
    # CMake breaks a long message into lines.
    string(REGEX REPLACE "[ \n]+" " " err "${err}")
    if(verdict STREQUAL "accept")
        if(NOT status EQUAL 0)
            set(failures "${failures}\n${name}: refused: ${err}" PARENT_SCOPE)
        endif()
    elseif(status EQUAL 0)
        set(failures "${failures}\n${name}: accepted" PARENT_SCOPE)
    else()
        string(FIND "${err}" "${verdict}" at)
        if(at EQUAL -1)
            set(failures "${failures}\n${name}: another text: ${err}" PARENT_SCOPE)
        endif()
    endif()
endfunction()

items_case(agree accept)
items_case(more "anti.shop has the public item `close`"
           SHOP "${shop}pub fn close()\n{\n}\n")
items_case(more_listed accept SHOP "${shop}pub fn close()\n{\n}\n"
           OPEN "shop.close\n")
items_case(fewer "names `Till` of anti.shop, which has no such public item"
           SHOP "pub fn open() -> int\n{\n\treturn 1;\n}\n")
items_case(fewer_listed accept SHOP "pub fn open() -> int\n{\n\treturn 1;\n}\n"
           OPEN "shop.Till\n")
items_case(more_than_the_rule "anti.sums has the public item `mul`"
           SUMS "${sums}pub fn mul(a: int) -> int\n{\n\treturn a;\n}\n")
items_case(module_without_a_row "anti.extra has the public item `one`"
           EXTRA "pub fn one()\n{\n}\n")
items_case(list_agrees "shop.open agrees with the table of LIB-5"
           OPEN "shop.open\n")
items_case(list_names_nothing "shop.gone agrees with the table of LIB-5 or names nothing"
           OPEN "shop.gone\n")
items_case(list_twice "shop.close stands twice"
           SHOP "${shop}pub fn close()\n{\n}\n" OPEN "shop.close\nshop.close\n")
items_case(list_form "is no `<module>.<item>`" OPEN "close\n")

if(NOT failures STREQUAL "")
    message(FATAL_ERROR "run_library_items.cmake:${failures}")
endif()
