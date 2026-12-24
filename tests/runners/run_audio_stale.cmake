# A call on a handle of anti.audio that names nothing open. [LIB-2]
# tests/std/audio_stale.anti runs the case its argument names, and the
# program ends at the call with the name of the function. Run with cmake -P
# and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/std/audio_stale.anti
#   OBJECT    the object of tests/std/audio_no_library.c
#   MUSIC     a sound file
#   WORK      a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/stale" "${SOURCE}" "${OBJECT}")

function(stale case operation)
    program_expect("${case}" COMMAND "${WORK}/stale" "${MUSIC}" ${case} ABORTS
                   OUT "${case}\n"
                   ERR "FAIL audio\nanti: stale handle in `${operation}`\n")
endfunction()

foreach(function play stop set_volume set_pitch set_pan playing unload)
    stale(${function} "Sound.${function}")
endforeach()
stale(empty "Sound.play")
foreach(function play stop pause resume set_volume playing unload)
    stale(music_${function} "Music.${function}")
endforeach()
stale(music_empty "Music.play")

program_expect("unloaded at the end" COMMAND "${WORK}/stale" "${MUSIC}" none
               STATUS 0 OUT "none\n")
