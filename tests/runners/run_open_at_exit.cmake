# [LIB-3]. The runtime closes every open handle at exit. A dev build reports an
# open file and a job that was never joined, beside a leak, and says nothing of
# a window, a texture, a font, a sound or music. A release build reports
# nothing. run_handles.cmake and run_rt_handles.cmake hold that each one closes.
# Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/open_at_exit.anti
#   MUSIC     a sound file
#   STD_OBJECTS  the dev objects of the standard library, separated by commas
#   MEMORY    ON where the target has the memory checks
#   WORK      a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
string(REPLACE "," ";" objects "${STD_OBJECTS}")
antic_program("${WORK}/release" "${SOURCE}")
antic_program("${WORK}/dev" "${SOURCE}" --dev ${objects})
set(checked dev)
if(MEMORY)
    antic_program("${WORK}/memory" "${SOURCE}" --dev --memory-checks
                  ${objects})
    list(APPEND checked memory)
endif()

string(CONCAT report "anti: a `Job` was never joined\n"
                     "anti: a `File` was never closed\n")
set(files "${MUSIC}" "${WORK}/written.txt")
program_expect("release all" COMMAND "${WORK}/release" all ${files}
               OUT "end\n")
foreach(build IN LISTS checked)
    program_expect("${build} quiet" COMMAND "${WORK}/${build}" quiet ${files}
                   OUT "end\n")
    program_expect("${build} all" COMMAND "${WORK}/${build}" all ${files}
                   OUT "end\n" ERR "${report}")
endforeach()
if(MEMORY AND NOT CMAKE_HOST_WIN32)
    program_expect("memory leak" COMMAND "${WORK}/memory" leak ${files}
                   STATUS 1 OUT "end\n"
                   ERR_MATCH "^${report}.*LeakSanitizer: detected memory leaks.*: 16 byte\\(s\\) leaked in 1 allocation\\(s\\)")
endif()
