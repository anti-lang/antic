# The package alone links a Linux program against glibc, from any host:
# a program of anti.raylib with anti build, and one that antic links on its
# own. A Linux host runs both.
#
#   cmake -DROOT=<repository> -DHOST=<host> -DPACKAGE=<dir of package_pack>
#         -DWORK=<dir> -P tests/runners/run_package_glibc.cmake

# DESIGN: the package alone links a Linux program against glibc, from any
# host, which the step glibc of docs/work-order-distribution.md built. A
# program of anti.raylib, tests/anti-build/window, builds with anti build,
# and antic links the same source on its own. antic adds raylib of the
# package and the system libraries raylib needs. Both name libX11 and libGL
# of the glibc sysroot. A Linux host runs the two programs of its own target. No
# display serves them, so the program asks for a mouse button, which
# reads the state of rcore and opens no window.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../package_tree.cmake")

file(COPY "${ROOT}/tests/anti-build/window" DESTINATION "${WORK}")
foreach(target linux-x86_64 linux-arm64)
    run_alone("anti build --target ${target} of a program of anti.raylib"
              "${WORK}/window" "${package_bin}/anti${suffix}" build
              --target "${target}")
    set(window "${WORK}/window/dist/${target}/dev/window")
    set(game "${WORK}/game-${target}")
    run_alone("a raylib program for ${target}" "${WORK}/window"
              "${package_bin}/antic${suffix}" --target "${target}"
              -o "${game}" "${WORK}/window/src/com/example/window.anti")
    foreach(exe "${window}" "${game}")
        run_alone("llvm-readobj of ${exe}" "${WORK}"
                  "${package_bin}/llvm-readobj${suffix}" --needed-libs
                  --program-headers "${exe}")
        foreach(needed PT_INTERP libX11\\.so\\.6 libGL\\.so\\.1 libc\\.so\\.6)
            if(NOT alone_out MATCHES "${needed}")
                message(FATAL_ERROR "${exe} of the package lacks ${needed}\n"
                                    "${alone_out}")
            endif()
        endforeach()
    endforeach()
    if(target STREQUAL HOST)
        foreach(exe "${window}" "${game}")
            run_alone("the raylib program ${exe}" "${WORK}" "${exe}")
            if(NOT alone_out MATCHES "no click\n$")
                message(FATAL_ERROR "the raylib program ${exe} of the "
                                    "package prints '${alone_out}'")
            endif()
        endforeach()
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
