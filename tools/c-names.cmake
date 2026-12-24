# The names of C that the runtime calls, one file in lib/ of the runtime
# archive for all targets. antic refuses an `export fn` with such a name, since
# the calls of the runtime would run the function of the user. The build runs
# this file as a script once every library of the runtime stands:
#
#   cmake -DREADOBJ=<llvm-readobj> -DLIST=<file> -DOUT=<file>
#         -P tools/c-names.cmake
#
# LIST names a file with the path of one library or object per line. The file
# OUT holds the section of the runtime, `[runtime]`, with one name per line. The
# names are sorted, so the order of LIST and the host change no byte.
#
# DESIGN: one list serves all targets, so a program that builds for one target
# builds for each. The name of a function of Windows is taken on macOS too.
#
# DESIGN: mimalloc and the native libraries have no section. mimalloc calls
# `read` on one target alone, and the tests of anti.audio replace the `dlopen`
# of miniaudio with an `export fn`. See P-11 under "Provisional" of
# docs/v2-decisions.md.

cmake_minimum_required(VERSION 3.21)

# DESIGN: the names that the back end calls by itself, written by hand. LLVM
# makes a loop or a copy of a struct into a call of one of them in the code of
# the user, on a target of its choice, so no library of the runtime shows them
# all. It turns a call of `printf` into one of `puts` or `putchar`, and
# `__bzero` is bzero of macOS on x86_64.
set(ANTIC_BACK_END_NAMES __bzero bcmp bzero memcmp memcpy memmove memset
    memset_pattern4 memset_pattern8 memset_pattern16 putchar puts strlen
    wcslen)

# Set out to the value of the define name of src/antic/shared.h, a text.
function(antic_shared_text out name)
    set(header "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../src/antic/shared.h")
    file(STRINGS "${header}" line REGEX "^#define ${name} ")
    if(NOT line MATCHES "^#define ${name} \"([a-z.-]+)\"$")
        message(FATAL_ERROR "${header} defines no ${name}")
    endif()
    set(${out} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

# Set out to the name of the file below lib/ of the runtime archive.
function(antic_c_names_file out)
    antic_shared_text(name RUNTIME_C_NAMES_FILE)
    set(${out} "${name}" PARENT_SCOPE)
endfunction()

# Set out to the libraries and objects of the runtime among the paths after it.
# The bitcode of a library calls the same functions and is left out.
function(antic_c_names_libraries out)
    set(files ${ARGN})
    list(FILTER files INCLUDE REGEX
         "/(lib)?anti_rt(_checks|_object_checks|_license_stub)?\\.(a|lib|o|obj)$")
    list(FILTER files EXCLUDE REGEX "/bitcode/")
    set(${out} "${files}" PARENT_SCOPE)
endfunction()

# Set out to the names of the symbols that library leaves undefined, as C
# writes them.
function(antic_c_names_of out library)
    execute_process(COMMAND "${READOBJ}" --symbols "${library}"
        RESULT_VARIABLE status OUTPUT_VARIABLE text ERROR_VARIABLE err
        ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "${READOBJ} --symbols ${library} failed:\n${err}")
    endif()
    # A symbol of Mach-O is `_` and the name of C.
    set(lead "")
    if(text MATCHES "Format: Mach-O")
        set(lead "_")
    endif()
    # A name line and the section line of the same symbol.
    string(REGEX MATCHALL "\n *(Name: [^\n]*|Section: [^\n]*)" lines "${text}")
    set(names "")
    set(name "")
    foreach(line IN LISTS lines)
        if(line MATCHES "Name: ([^ ]*)")
            set(name "${CMAKE_MATCH_1}")
        # ELF, COFF and Mach-O, which names no section.
        elseif(line MATCHES
               "Section: (Undefined|IMAGE_SYM_UNDEFINED| *\\(0x0\\))")
            # REGEX REPLACE takes `^` again after each match, so MATCHES takes
            # the lead away once.
            if(name MATCHES "^__imp_(.*)$")
                set(name "${CMAKE_MATCH_1}")
            elseif(name MATCHES "^${lead}(.*)$")
                set(name "${CMAKE_MATCH_1}")
            endif()
            # fopen$DARWIN_EXTSN is fopen in C.
            string(REGEX REPLACE "\\$.*$" "" name "${name}")
            list(APPEND names "${name}")
        endif()
    endforeach()
    list(REMOVE_DUPLICATES names)
    set(${out} "${names}" PARENT_SCOPE)
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    foreach(value READOBJ LIST OUT)
        if("${${value}}" STREQUAL "")
            message(FATAL_ERROR "tools/c-names.cmake takes -D${value}")
        endif()
    endforeach()
    file(STRINGS "${LIST}" libraries)
    if(libraries STREQUAL "")
        message(FATAL_ERROR "${LIST} names no library")
    endif()
    set(all ${ANTIC_BACK_END_NAMES})
    foreach(library IN LISTS libraries)
        antic_c_names_of(names "${library}")
        list(APPEND all ${names})
        list(REMOVE_DUPLICATES all)
    endforeach()
    # The names of the runtime itself have a rule of their own, and `main` is
    # the entry that the program defines. A name that C cannot write is that of
    # antic or of the compiler.
    list(FILTER all INCLUDE REGEX "^[A-Za-z_][A-Za-z0-9_]*$")
    list(FILTER all EXCLUDE REGEX "^(anti|_A[0-9])|^main$")
    list(SORT all)
    list(JOIN all "\n" text)
    antic_shared_text(section RUNTIME_C_NAMES_SECTION)
    file(WRITE "${OUT}"
        "# The names of C that the runtime calls, on any target.\n"
        "# tools/c-names.cmake writes them from its libraries.\n"
        "[${section}]\n${text}\n")
endif()
