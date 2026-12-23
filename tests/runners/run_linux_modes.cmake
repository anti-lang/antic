# Build a program in each Linux link mode with `anti build`, for both
# Linux targets. tests/anti-build/app imports nothing that names a
# library, so it links statically against musl.
# tests/anti-build/window imports anti.raylib and names no library. antic
# links it dynamically against glibc 2.35 with raylib and the system
# libraries raylib needs, which the sysroot holds. A Linux host runs the program of its own
# target. Run with cmake -P and these values:
#   ANTI     the anti executable
#   READOBJ  llvm-readobj of the pinned release
#   RUNTIME  the runtime archive
#   FIXTURE  tests/anti-build
#   HOST     the target name of this host
#   WORK     a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(COPY "${FIXTURE}/app" "${FIXTURE}/window" DESTINATION "${WORK}")

# The dynamic section and the program headers of exe.
function(read_elf exe out)
    execute_process(COMMAND "${READOBJ}" --needed-libs --program-headers
                            "${exe}"
        RESULT_VARIABLE status OUTPUT_VARIABLE text ERROR_VARIABLE err
        ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "${READOBJ} failed on ${exe}\n${text}${err}")
    endif()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

foreach(target linux-arm64 linux-x86_64)
    foreach(mode dev release)
        set(flag "")
        if(mode STREQUAL "release")
            set(flag --release)
        endif()
        foreach(project app window)
            anti_run(status out err "${WORK}/${project}" build ${flag}
                     --target "${target}" --runtime "${RUNTIME}")
            if(NOT status EQUAL 0)
                message(FATAL_ERROR "anti build ${flag} --target ${target} of "
                                    "${project} failed with ${status}\n"
                                    "${out}${err}")
            endif()
        endforeach()

        # The static program has no dynamic linker and loads nothing.
        set(app "${WORK}/app/dist/${target}/${mode}/app")
        read_elf("${app}" text)
        if(text MATCHES "PT_INTERP" OR text MATCHES "\\.so")
            message(FATAL_ERROR "${app} is not static\n${text}")
        endif()

        # The dynamic one names the dynamic linker of glibc and loads the
        # two libraries of raylib with libm and libc.
        set(window "${WORK}/window/dist/${target}/${mode}/window")
        read_elf("${window}" text)
        foreach(needed PT_INTERP libX11\\.so\\.6 libGL\\.so\\.1 libm\\.so\\.6
                       libc\\.so\\.6)
            if(NOT text MATCHES "${needed}")
                message(FATAL_ERROR "${window} lacks ${needed}\n${text}")
            endif()
        endforeach()

        if(NOT target STREQUAL HOST)
            continue()
        endif()
        program_expect("app ${mode}" COMMAND "${app}" STATUS 7 OUT "one\n")
        program_expect("window ${mode}" COMMAND "${window}"
                       OUT "no click\n")
    endforeach()
endforeach()
