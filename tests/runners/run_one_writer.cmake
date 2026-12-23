# anti writes a file through files_replace or files_copy_program of
# src/anti/files.c and in no other way, by T1343 and T1346 of
# docs/audit/tests-findings.md. The test reads the sources and the headers of
# anti for each call that can open a file for writing. The list below names the
# ones that stand, with the reason for each, and the test fails for any other
# call and for a line of the list that no source holds.
#
#   cmake -DROOT=<repository> -P tests/runners/run_one_writer.cmake

cmake_minimum_required(VERSION 3.21)

# platform_open_new creates the file that takes the bytes, for POSIX and for
# Windows. The three calls of CreateFileW ask for the identity of a file, for
# its deletion and for reading, and the calls beside them read as well.
set(allowed
    "files.c|f = platform_open_new(text_cstr(&temporary))"
    "platform.c|handle = CreateFileW(wide, 0,"
    "platform.c|FILE *platform_open_new(const char *path)"
    "platform.h|FILE *platform_open_new(const char *path)"
    "platform.c|f = ANTI_FAULT(OPEN, NULL, _wfsopen(wide, L\"wbx\", _SH_DENYNO))"
    "platform.c|file = CreateFileW(from, DELETE | SYNCHRONIZE,"
    "platform.c|CreateFileW(wide, GENERIC_READ,"
    "platform.c|f = _fdopen(fd, \"rb\")"
    "platform.c|return ANTI_FAULT(OPEN, NULL, fopen(path, \"wbx\"))"
    "platform.c|ANTI_FAULT(OPEN, -1, open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC))"
    "platform.c|f = fdopen(fd, \"rb\")")

set(calls "platform_open_new|_?w?fopen(_s)?|_w?fsopen|_?f?d?reopen|_?fdopen|_w?s?open(_s)?|open|openat|creat|mkstemps?|tmpfile|CreateFile[AW]?|CreateFile2|CopyFile[A-Za-z]*|fcopyfile|copyfile|sendfile")
file(GLOB sources "${ROOT}/src/anti/*.[ch]")
if(sources STREQUAL "")
    message(FATAL_ERROR "no source of anti stands under ${ROOT}")
endif()
set(found "")
set(refused "")
foreach(source IN LISTS sources)
    get_filename_component(name "${source}" NAME)
    file(READ "${source}" text)
    # A list of CMake splits at a semicolon and at a line, so both go. The
    # brackets of C would join the elements between them.
    string(REPLACE "[" "<" text "${text}")
    string(REPLACE "]" ">" text "${text}")
    string(REPLACE ";" "" text "${text}")
    string(REPLACE "\\" "/" text "${text}")
    string(REPLACE "\n" ";" lines "${text}")
    foreach(line IN LISTS lines)
        if(NOT line MATCHES "(^|[^A-Za-z0-9_])(${calls}) *\\(")
            # An opening for reading says so on its own line, so a flag in a
            # variable or on the next line is refused.
            if(NOT line MATCHES "platform_open *\\(" OR
               line MATCHES "platform_open *\\(.*[ ,]false\\)")
                continue()
            endif()
        endif()
        string(STRIP "${line}" line)
        list(APPEND found "${name}|${line}")
        if(NOT "${name}|${line}" IN_LIST allowed)
            string(APPEND refused "src/anti/${name}: ${line}\n")
        endif()
    endforeach()
endforeach()
if(NOT refused STREQUAL "")
    message(FATAL_ERROR "write a file of anti with files_replace or "
                        "files_copy_program:\n${refused}")
endif()
foreach(entry IN LISTS allowed)
    if(NOT entry IN_LIST found)
        message(FATAL_ERROR "no source holds ${entry}")
    endif()
endforeach()
