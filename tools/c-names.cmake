# The names of C that the runtime and the native libraries call, one file in
# lib/ of the runtime archive for all targets. antic refuses an `export fn` with
# such a name, since those calls would run the function of the user. The build
# runs this file as a script once every library of the archive stands:
#
#   cmake -DREADOBJ=<llvm-readobj> -DLIST=<file> -DOUT=<file>
#         -P tools/c-names.cmake
#
# LIST names a file with the path of one library or object per line. The file
# OUT holds the section of the runtime, `[runtime]`, with one name per line,
# and one for each native library that antic links, `[miniaudio]`, `[pcre2]` and
# `[raylib]`. The names are sorted, so the order of LIST and the host change no
# byte.
#
# DESIGN: one list serves all targets, so a program that builds for one target
# builds for each. The name of a function of Windows is taken on macOS too.
#
# DESIGN: a name of a native library is taken where the program links that
# library alone. mimalloc has no section. A program for Linux always links it, so
# its names would be taken in every program, `read`, `open` and `sleep` among
# them. SQLite and Mbed TLS have none, since antic links neither. See P-11 under
# "Provisional" of docs/v2-decisions.md.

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
    if(NOT line MATCHES "^#define ${name} \"([a-z0-9.-]+)\"$")
        message(FATAL_ERROR "${header} defines no ${name}")
    endif()
    set(${out} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

# Set out to the name of the file below lib/ of the runtime archive.
function(antic_c_names_file out)
    antic_shared_text(name RUNTIME_C_NAMES_FILE)
    set(${out} "${name}" PARENT_SCOPE)
endfunction()

# The defines of src/antic/shared.h that name the sections, in their order.
set(ANTIC_C_NAMES_SECTIONS RUNTIME_C_NAMES_SECTION MINIAUDIO_PACKAGE
    PCRE2_PACKAGE RAYLIB_PACKAGE)

# The files of each section. The glue of anti.regex links with PCRE2 alone.
set(ANTIC_C_NAMES_RUNTIME_C_NAMES_SECTION
    "anti_rt(_checks|_object_checks|_license_stub)?")
set(ANTIC_C_NAMES_MINIAUDIO_PACKAGE "miniaudio")
set(ANTIC_C_NAMES_PCRE2_PACKAGE "(pcre2-8|anti_rt_regex)")
set(ANTIC_C_NAMES_RAYLIB_PACKAGE "raylib")

# Set out to the libraries and objects of section, a word of
# ANTIC_C_NAMES_SECTIONS, among the paths after it. The bitcode of a library
# calls the same functions and is left out.
function(antic_c_names_section out section)
    set(files ${ARGN})
    list(FILTER files INCLUDE REGEX
         "/(lib)?${ANTIC_C_NAMES_${section}}\\.(a|lib|o|obj)$")
    list(FILTER files EXCLUDE REGEX "/bitcode/")
    set(${out} "${files}" PARENT_SCOPE)
endfunction()

# The same for every section.
function(antic_c_names_libraries out)
    set(all "")
    foreach(section IN LISTS ANTIC_C_NAMES_SECTIONS)
        antic_c_names_section(files ${section} ${ARGN})
        list(APPEND all ${files})
    endforeach()
    set(${out} "${all}" PARENT_SCOPE)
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
            # fopen$DARWIN_EXTSN is fopen in C. OBJC_CLASS_$_NSWindow is no
            # name of C.
            string(REGEX REPLACE "\\$[A-Z].*$" "" name "${name}")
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
    set(text "")
    foreach(section IN LISTS ANTIC_C_NAMES_SECTIONS)
        antic_c_names_section(files ${section} ${libraries})
        # A tree without a native library has no section of it.
        if(files STREQUAL "")
            continue()
        endif()
        set(all "")
        if(section STREQUAL "RUNTIME_C_NAMES_SECTION")
            set(all ${ANTIC_BACK_END_NAMES})
        endif()
        foreach(library IN LISTS files)
            antic_c_names_of(names "${library}")
            list(APPEND all ${names})
            list(REMOVE_DUPLICATES all)
        endforeach()
        # The names of the runtime itself have a rule of their own, and `main`
        # is the entry that the program defines. A name that C cannot write is
        # that of antic or of the compiler.
        list(FILTER all INCLUDE REGEX "^[A-Za-z_][A-Za-z0-9_]*$")
        list(FILTER all EXCLUDE REGEX "^(anti|_A[0-9])|^main$")
        list(SORT all)
        list(JOIN all "\n" names)
        antic_shared_text(name ${section})
        string(APPEND text "[${name}]\n${names}\n")
    endforeach()
    file(WRITE "${OUT}"
        "# The names of C that the runtime and the native libraries call, on any\n"
        "# target. tools/c-names.cmake writes them from the libraries.\n"
        "${text}")
endif()
