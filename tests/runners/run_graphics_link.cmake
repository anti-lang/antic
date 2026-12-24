# Link the programs of anti.graphics and anti.audio for TARGET with antic
# and no option beyond the target and the runtime archive, as the first
# program of docs/notes/graphics.md and the Pythagoras tree of its sketch.
# The import of anti.raylib in the two modules takes libraylib, libminiaudio
# and the system libraries of raylib into the link. The programs call every
# public function of the two modules, so each of them links for the target.
# A program that draws and plays nothing holds no code of raylib's streams,
# although the loop of frames() keeps music filled.
# No program runs, since one opens a window. Run with cmake -P and these
# values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime directory
#   SOURCES   the programs, separated by commas
#   MODULES   the two modules in src/std/anti/, separated by commas
#   TARGET    the target name
#   CLANG     the pinned clang, which compiles the function of C that a test
#             of sound calls
#   OBJDUMP   llvm-objdump of the runtime archive
#   WORK      a directory for the executables

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../../tools/target-compile.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
string(REPLACE "," ";" sources "${SOURCES}")
# audio_recorder calls refused_libraries of tests/std/audio_no_library.c. No
# program runs here, so an object with that function alone completes the link.
antic_target_triple(triple "${TARGET}")
write_bytes("${WORK}/refused.c"
    "int refused_libraries(void);\nint refused_libraries(void) { return 0; }\n")
execute_process(COMMAND "${CLANG}" "--target=${triple}" -c
                        "${WORK}/refused.c" -o "${WORK}/refused.o"
                RESULT_VARIABLE status ERROR_VARIABLE error ENCODING NONE)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "clang failed: ${error}")
endif()
set(texts "")
foreach(source IN LISTS sources)
    file(READ "${source}" text)
    string(APPEND texts "${text}")
    get_filename_component(name "${source}" NAME_WE)
    set(exe "${WORK}/${name}-${TARGET}")
    if("${TARGET}" MATCHES "^windows-")
        string(APPEND exe ".exe")
    endif()
    antic_build(--target "${TARGET}" --runtime "${RUNTIME}" -o "${exe}"
                "${source}" "${WORK}/refused.o")
    if(NOT EXISTS "${exe}")
        message(FATAL_ERROR "antic wrote no executable of ${name} for ${TARGET}")
    endif()
endforeach()

# The symbols of a program name what the link kept. A PE executable carries
# none. audio_recorder plays music, so its count shows that the name is right.
if(NOT "${TARGET}" MATCHES "^windows-")
    foreach(name graphics_hello audio_recorder)
        execute_process(COMMAND "${OBJDUMP}" --syms
                                "${WORK}/${name}-${TARGET}"
            RESULT_VARIABLE status OUTPUT_VARIABLE symbols
            ERROR_VARIABLE error ENCODING NONE)
        if(NOT status EQUAL 0)
            message(FATAL_ERROR "llvm-objdump failed on ${name}: ${error}")
        endif()
        string(REGEX MATCH "[ _]UpdateMusicStream" found_${name} "${symbols}")
    endforeach()
    if(found_audio_recorder STREQUAL "")
        message(FATAL_ERROR "audio_recorder holds no UpdateMusicStream")
    endif()
    if(NOT found_graphics_hello STREQUAL "")
        message(FATAL_ERROR "graphics_hello plays nothing and holds "
                            "UpdateMusicStream")
    endif()
endif()

string(REPLACE "," ";" modules "${MODULES}")
set(uncalled "")
foreach(module IN LISTS modules)
    get_filename_component(name "${module}" NAME_WE)
    file(READ "${module}" text)
    string(REGEX MATCHALL "\npub fn [a-z_0-9]+|\n\tpub fn [a-z_0-9]+" functions
           "${text}")
    if(NOT functions)
        message(FATAL_ERROR "${module} holds no public function")
    endif()
    foreach(function IN LISTS functions)
        string(REGEX REPLACE ".* " "" function "${function}")
        # The sink of a private class, which `text` of a canvas writes to.
        if(function STREQUAL "write")
            continue()
        endif()
        if(NOT texts MATCHES "[^a-z_0-9]${function}\\(")
            string(APPEND uncalled "\n  ${function} of anti.${name}")
        endif()
    endforeach()
endforeach()
if(uncalled)
    message(FATAL_ERROR "no program that links calls:${uncalled}")
endif()
