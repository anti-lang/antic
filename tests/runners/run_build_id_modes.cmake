# Build one program once per option that changes its code, and read the
# build id of each from its licence notice. Builds with other code carry
# other ids, and two equal builds carry one. [TOOL-15]
# Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime directory
#   SOURCE    the .anti file
#   TARGET    the target of every build
#   WORK      a directory for the executables

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../build_id.cmake")

# The build id of SOURCE built into the directory dir with the options of
# ARGN.
function(build_id out dir)
    file(MAKE_DIRECTORY "${WORK}/${dir}")
    antic_build(--runtime "${RUNTIME}" --target "${TARGET}" ${ARGN}
                -o "${WORK}/${dir}/program" "${SOURCE}")
    read_build_id(id error "${WORK}/${dir}/program")
    if(NOT error STREQUAL "")
        message(FATAL_ERROR "${error}")
    endif()
    set(${out} "${id}" PARENT_SCOPE)
endfunction()

# A level of the target that is not its default.
set(level v2)
if("${TARGET}" MATCHES "arm64$")
    set(level armv8.2)
endif()

file(REMOVE_RECURSE "${WORK}")
build_id(lto_full lto-full --lto full)
build_id(lto_none lto-none --lto none)
build_id(dev dev --dev)
build_id(memory_checks memory-checks --memory-checks)
build_id(cpu cpu --cpu "${level}")
build_id(again again --lto none)
build_id(debug debug --lto none -g)

set(failures "")
set(modes lto_full lto_none dev memory_checks cpu)
foreach(mode IN LISTS modes)
    foreach(other IN LISTS modes)
        if(mode STRLESS other AND ${mode} STREQUAL ${other})
            string(APPEND failures
                   "  ${mode} and ${other} carry one id, ${${mode}}\n")
        endif()
    endforeach()
endforeach()
foreach(equal again debug)
    if(NOT lto_none STREQUAL ${equal})
        string(APPEND failures "  lto_none carries ${lto_none} and ${equal} "
                               "carries ${${equal}}\n")
    endif()
endforeach()
if(NOT failures STREQUAL "")
    message(FATAL_ERROR "the build ids of ${SOURCE}:\n${failures}")
endif()
