# Link one program twice and another once, and read the build id of each
# from its licence notice. Then refuse a link with an object that cannot
# be read, which would give the program a digest of less than its code.
# [TOOL-15]
# Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime directory
#   SOURCE    the .anti file linked twice
#   OTHER     another .anti file
#   OPTIONS   optional options of antic for every build, separated by |
#   WORK      a directory for the executables
#
# The id is the line "build <64 digits>" after the begin marker. The two
# links of SOURCE give one id, since the digest is of the code, and OTHER
# gives another. A -g link of SOURCE gives that same id, because the
# digest leaves the debug directives and the debug sections out. The
# search takes that whole form, because src/rt/license.c holds the constant
# "build " that it reads the notice with, and a program of anti.license
# carries its object.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/../build_id.cmake")

string(REPLACE "|" ";" options "${OPTIONS}")

function(build_id out dir source)
    file(MAKE_DIRECTORY "${WORK}/${dir}")
    antic_build(--runtime "${RUNTIME}" ${options}
                ${ARGN} -o "${WORK}/${dir}/program" "${source}")
    read_build_id(id error "${WORK}/${dir}/program")
    if(NOT error STREQUAL "")
        message(FATAL_ERROR "${error}")
    endif()
    set(${out} "${id}" PARENT_SCOPE)
endfunction()

file(REMOVE_RECURSE "${WORK}")
build_id(first first "${SOURCE}")
build_id(second second "${SOURCE}")
build_id(debug debug "${SOURCE}" -g)
build_id(other other "${OTHER}")
if(NOT first STREQUAL second)
    message(FATAL_ERROR "two links of one program carry two ids: ${first} and "
                        "${second}")
endif()
# A -g build carries the lines of the program and the same code, so
# `anti symbols` matches a trace of the plain build to the archive of the
# debug build by this id.
if(NOT first STREQUAL debug)
    message(FATAL_ERROR "a -g link carries the id ${debug} and a plain link "
                        "carries ${first}")
endif()
if(first STREQUAL other)
    message(FATAL_ERROR "two programs carry one id: ${first}")
endif()

# An object that opens and then fails to read is refused, where a short
# digest would give the program the id of other code. A directory opens
# for reading on macOS and Linux, and its first read fails.
file(MAKE_DIRECTORY "${WORK}/unreadable.o")
antic_run(status ignored_out err COMMAND --runtime
          "${RUNTIME}" ${options} -o "${WORK}/unreadable" "${SOURCE}"
          "${WORK}/unreadable.o")
if(status EQUAL 0)
    message(FATAL_ERROR "antic linked an object it cannot read")
endif()
if(NOT err MATCHES "antic: cannot read [^\n]*unreadable\\.o\n")
    message(FATAL_ERROR "antic did not name the object it cannot read\n${err}")
endif()
