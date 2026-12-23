# Build one program of --memory-checks for Linux against runtime archives
# that differ in one file each, and read the build id of each program. The
# id follows every file of the runtime that the link takes, and none that
# it leaves. [TOOL-15]
# Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime directory
#   LLVM_AR   the llvm-ar executable
#   SOURCE    the .anti file
#   WORK      a directory for the archives and the executables
#
# A program of --memory-checks for Linux links the runtime of glibc and the
# checked files beside it. The runtime of musl stays out.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../build_id.cmake")

set(target linux-x86_64)
set(level v2)

# Make <out> the directory <from> with a link for each entry but <entry>.
function(links_beside from out entry)
    file(MAKE_DIRECTORY "${out}")
    file(GLOB names RELATIVE "${from}" "${from}/*")
    foreach(name IN LISTS names)
        if(NOT name STREQUAL entry)
            file(CREATE_LINK "${from}/${name}" "${out}/${name}" SYMBOLIC)
        endif()
    endforeach()
endfunction()

# The build id of SOURCE against the runtime archive runtime.
function(build_id out name runtime)
    file(MAKE_DIRECTORY "${WORK}/${name}")
    antic_build(--runtime "${runtime}" --target "${target}" --cpu "${level}"
                --memory-checks -o "${WORK}/${name}/program" "${SOURCE}")
    read_build_id(id error "${WORK}/${name}/program")
    if(NOT error STREQUAL "")
        message(FATAL_ERROR "${error}")
    endif()
    set(${out} "${id}" PARENT_SCOPE)
endfunction()

# The build id against an archive whose file <file> of lib/<dir>/<level>
# has one object more, or for an object some bytes after its end. No
# program takes either.
function(changed_id out dir file)
    set(name "${dir}-${file}")
    set(root "${WORK}/${name}/runtime")
    links_beside("${RUNTIME}" "${root}" lib)
    links_beside("${RUNTIME}/lib" "${root}/lib" "${dir}")
    links_beside("${RUNTIME}/lib/${dir}" "${root}/lib/${dir}" "${level}")
    set(from "${RUNTIME}/lib/${dir}/${level}")
    set(to "${root}/lib/${dir}/${level}")
    links_beside("${from}" "${to}" "${file}")
    file(COPY "${from}/${file}" DESTINATION "${to}")
    if(file MATCHES "\\.a$")
        file(COPY_FILE "${from}/anti_rt_license_stub.o"
             "${WORK}/${name}/one_more.o")
        tool_run("" "${LLVM_AR}" q "${to}/${file}"
                 "${WORK}/${name}/one_more.o")
    else()
        file(APPEND "${to}/${file}" "more")
    endif()
    build_id(id "${name}" "${root}")
    set(${out} "${id}" PARENT_SCOPE)
endfunction()

file(REMOVE_RECURSE "${WORK}")
build_id(plain plain "${RUNTIME}")
set(failures "")
foreach(file libanti_rt.a libanti_rt_checks.a anti_rt_object_checks.o)
    changed_id(id "${target}-glibc" "${file}")
    if(id STREQUAL plain)
        string(APPEND failures "  another ${file} of glibc gives the same id\n")
    endif()
endforeach()
changed_id(id "${target}" libanti_rt.a)
if(NOT id STREQUAL plain)
    string(APPEND failures "  another libanti_rt.a of musl, which the program "
                           "does not hold, gives another id\n")
endif()
if(NOT failures STREQUAL "")
    message(FATAL_ERROR "the build ids of ${SOURCE}:\n${failures}")
endif()
