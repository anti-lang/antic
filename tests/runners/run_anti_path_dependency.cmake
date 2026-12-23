# Run the commands of anti in a project whose dependencies stand on disk.
# Run with cmake -P and these values:
#   ANTI      the anti executable
#   RUNTIME   the runtime archive
#   HOST      the target name of the host
#   WORK      a directory for the projects
#   CASE      what the run shows, one of the names below
#
# T1340 of docs/audit/tests-findings.md. The project `app` holds
# `com.example.app`, `com.example.app.labels`, which imports a module of the
# path dependency `units`, and a module of `test/` that does the same. The
# project `units` has the path dependency `base`. No case builds a project
# first, so each command finds the library files on its own.
#   check                 the front end takes every module
#   check_all_targets     the same with --targets all
#   check_file            one file of the project on the command line
#   check_error           a call the dependency does not declare is refused,
#                         so the check reads the library file
#   check_cycle           two projects that name each other are refused with
#                         the message of the build
#   beside_build          a build and three checks at once, eight rounds,
#                         every second one with a changed dependency. Each
#                         writes the library files the others read (T1343)
#   doc                   a page of each of the two modules of `src/`
#   doc_file              one file of the project on the command line, whose
#                         page takes the module path below `src/` (T1341)
#   check_file_sibling, doc_file_sibling
#                         one file that imports a module of the project
#                         which the command line does not name (T1342)
#   check_file_chain      the same through two modules, the first of which
#                         gets a warning. It is no file of the check, so the
#                         warning is printed and fails nothing (T1342)
#   check_file_sibling_error
#                         the module the file imports does not compile, and
#                         the check fails
#   lock_file             `anti check` and `anti doc` write anti.lock
#   doc_library           the page of the library file of the dependency,
#                         which the graph of the project holds as well
#   check_dependency_source, doc_dependency_source
#                         a source of the dependency on the command line,
#                         whose library file the graph holds as well (T1344)
#   library_under_another_key
#                         a library file in build/ that is older than its
#                         key, as two builds of two versions of a source may
#                         leave it, is written again
#   object_under_another_key
#                         the same for the object of a module in a dev build
#   program_under_another_key, release_under_another_key,
#   runner_under_another_key
#                         the same for the program of a dev build, for that of
#                         a release build and for the runner of a test, and
#                         for each file that the same link left beside it
#   library_key_without_digest
#                         a key without the digest of its library file does
#                         not hold, and the build writes the whole key
#   links_out             a build in which anti.lock and a library file are
#                         links to a file outside the project leaves that
#                         file alone
#   check_unread_module, doc_unread_module
#                         a module that does not parse, or that its own check
#                         refuses, gives its one message, and the module that
#                         imports it gives none
#   check_fetch, doc_fetch
#                         a project whose dependency stands in a repository,
#                         with an empty cache of the user: the run fetches the
#                         index and the library file and writes anti.lock
#   links_build, links_release, links_library, links_test, links_doc
#                         every file that a run of the command left in build/
#                         and dist/ becomes a link to a file outside the
#                         project, and so do the files a run deletes at its
#                         end. The next run over changed sources writes none
#                         of the files outside
#   fmt_link              fmt of a source that is a link writes the file the
#                         link leads to and keeps the link. A link that
#                         fmt finds itself becomes a plain file, and the file
#                         it leads to keeps its bytes
#   doc_damaged_library   a file that is no library file has one message
#   test                  the tests of a module that imports the dependency
#   fmt                   the form of the files, which imports nothing
#   no_dependency         `anti check` and `anti doc` of a project without a
#                         dependency write neither anti.lock nor dist/

cmake_minimum_required(VERSION 3.21)

set(here "${WORK}/app")

# One command of the case beside_build, which starts this script again. Its
# output is kept, since a command that prints into the next one of
# execute_process is stopped when the next one has ended.
if(DEFINED ONE)
    execute_process(
        COMMAND "${ANTI}" ${ONE} --runtime "${RUNTIME}"
        WORKING_DIRECTORY "${here}"
        RESULT_VARIABLE status
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
        ENCODING NONE)
    if(NOT status EQUAL 0 OR NOT err STREQUAL "")
        message(FATAL_ERROR "anti ${ONE}: status ${status}\n${err}")
    endif()
    return()
endif()

file(REMOVE_RECURSE "${WORK}")

file(WRITE "${WORK}/base/anti.toml"
     "[package]\nname = \"com.example.base\"\nversion = \"0.1.0\"\n")
file(WRITE "${WORK}/base/src/com/example/base.anti"
     "//! The base.\n\n/// A length.\npub struct Length\n{\n\tmetres: int,\n}\n")
file(WRITE "${WORK}/units/anti.toml"
     "[package]\nname = \"com.example.units\"\nversion = \"0.1.0\"\n\n"
     "[dependencies]\n\"com.example.base\" = { path = \"../base\" }\n")
file(WRITE "${WORK}/units/src/com/example/units.anti"
     "//! Units.\n\nimport com.example.base;\n\n/// n kilometres.\n"
     "pub fn kilometres(n: int) -> base.Length\n{\n"
     "\treturn base.Length { metres: n * 1000 };\n}\n")
file(WRITE "${here}/anti.toml"
     "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\n\n"
     "[dependencies]\n\"com.example.units\" = { path = \"../units\" }\n")
file(WRITE "${here}/src/com/example/app.anti"
     "//! The program.\n\nimport anti.io;\nimport com.example.app.labels;\n\n"
     "fn main() -> int\n{\n\tio.println(f\"{labels.metres(2)}\");\n"
     "\treturn 0;\n}\n")
file(WRITE "${here}/src/com/example/app/labels.anti"
     "//! Labels.\n\nimport com.example.units;\n\n/// n kilometres in metres.\n"
     "pub fn metres(n: int) -> int\n{\n"
     "\tlet l = units.kilometres(n);\n\treturn l.metres;\n}\n\n"
     "tests\n{\n\tfn two_kilometres()\n\t{\n"
     "\t\tlet n = metres(2);\n\t\tassert(n == 2000);\n\t}\n}\n")
file(WRITE "${here}/test/com/example/extra.anti"
     "//! A module of the test directory.\n\nimport com.example.units;\n\n"
     "/// One kilometre in metres.\npub fn one() -> int\n{\n"
     "\tlet l = units.kilometres(1);\n\treturn l.metres;\n}\n")

# Run anti in the project, and give the status and both streams.
function(run_anti out_status out_text)
    execute_process(
        COMMAND "${ANTI}" ${ARGN}
        WORKING_DIRECTORY "${here}"
        RESULT_VARIABLE status
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
        ENCODING NONE)
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_text} "${out}${err}" PARENT_SCOPE)
endfunction()

# The run ends with want and prints text and nothing else.
function(expect_run want text)
    run_anti(status got ${ARGN})
    if(NOT status EQUAL want OR NOT got STREQUAL text)
        message(FATAL_ERROR "anti ${ARGN}: status ${status}, expected ${want}, "
                            "and the output\n${got}\nexpected\n${text}")
    endif()
endfunction()

function(expect_file path needle)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "there is no ${path}")
    endif()
    file(READ "${path}" text)
    string(FIND "${text}" "${needle}" at)
    if(at LESS 0)
        message(FATAL_ERROR "no `${needle}` in ${path}:\n${text}")
    endif()
endfunction()

set(tools --runtime "${RUNTIME}")

if(CASE STREQUAL "check")
    expect_run(0 "anti check: front end: 3 files, 1 target, 0 warnings
anti check: formatting: 3 files
" check ${tools})
elseif(CASE STREQUAL "check_all_targets")
    expect_run(0 "anti check: front end: 3 files, 6 targets, 0 warnings
anti check: formatting: 3 files
" check --targets all ${tools})
elseif(CASE STREQUAL "check_file")
    expect_run(0 "anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
" check src/com/example/app/labels.anti ${tools})
elseif(CASE STREQUAL "check_error")
    file(WRITE "${here}/test/com/example/extra.anti"
         "//! A module of the test directory.\n\nimport com.example.units;\n\n"
         "/// One mile in metres.\npub fn one() -> int\n{\n"
         "\tlet l = units.miles(1);\n\treturn l.metres;\n}\n")
    run_anti(status got check ${tools})
    string(FIND "${got}" "`units` has no public item `miles`" at)
    if(NOT status EQUAL 1 OR at LESS 0)
        message(FATAL_ERROR "status ${status} and the output\n${got}")
    endif()
elseif(CASE STREQUAL "check_cycle")
    file(APPEND "${WORK}/base/anti.toml"
         "\n[dependencies]\n\"com.example.app\" = { path = \"../app\" }\n")
    expect_run(1 "anti: the path dependencies form a cycle: com.example.app -> com.example.units -> com.example.base -> com.example.app
" check ${tools})
elseif(CASE STREQUAL "beside_build")
    set(values "-DANTI=${ANTI}" "-DRUNTIME=${RUNTIME}" "-DWORK=${WORK}")
    set(check ${values} -DONE=check -P "${CMAKE_CURRENT_LIST_FILE}")
    foreach(round RANGE 1 8)
        math(EXPR odd "${round} % 2")
        if(odd)
            file(APPEND "${WORK}/base/src/com/example/base.anti"
                 "\n/// Round ${round}.\npub fn round_${round}() -> int\n{\n"
                 "\treturn ${round};\n}\n")
        endif()
        # The commands of one call run at the same time.
        execute_process(
            COMMAND "${CMAKE_COMMAND}" ${values} -DONE=build
                    -P "${CMAKE_CURRENT_LIST_FILE}"
            COMMAND "${CMAKE_COMMAND}" ${check}
            COMMAND "${CMAKE_COMMAND}" ${check}
            COMMAND "${CMAKE_COMMAND}" ${check}
            RESULTS_VARIABLE statuses
            OUTPUT_VARIABLE out
            ERROR_VARIABLE err
            ENCODING NONE)
        if(NOT "${statuses}" STREQUAL "0;0;0;0" OR NOT err STREQUAL "")
            message(FATAL_ERROR
                    "round ${round}: the statuses ${statuses} and the "
                    "messages\n${err}")
        endif()
    endforeach()
    file(GLOB_RECURSE left "${WORK}/*.new")
    if(left)
        message(FATAL_ERROR "the runs left ${left}")
    endif()
elseif(CASE STREQUAL "doc")
    expect_run(0 "doc: 2 modules into build/doc\n" doc ${tools})
    expect_file("${here}/build/doc/com.example.app.labels.html"
                "n kilometres in metres.")
    expect_file("${here}/build/doc/com.example.app.html" "The program.")
elseif(CASE STREQUAL "doc_file")
    expect_run(0 "doc: 1 module into build/doc\n"
               doc src/com/example/app/labels.anti ${tools})
    expect_file("${here}/build/doc/com.example.app.labels.html"
                "n kilometres in metres.")
elseif(CASE STREQUAL "check_file_sibling")
    expect_run(0 "anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
" check src/com/example/app.anti ${tools})
elseif(CASE STREQUAL "doc_file_sibling")
    expect_run(0 "doc: 1 module into build/doc\n"
               doc src/com/example/app.anti ${tools})
    expect_file("${here}/build/doc/com.example.app.html" "The program.")
    if(EXISTS "${here}/build/doc/com.example.app.labels.html")
        message(FATAL_ERROR "anti doc wrote a page of a module that the "
                            "command line does not name")
    endif()
elseif(CASE STREQUAL "check_file_chain")
    file(WRITE "${here}/src/com/example/app/chain.anti"
         "//! A chain.\n\nimport com.example.app.labels;\n\n"
         "allow(assert-call, \"no assert calls a function\");\n\n"
         "/// Two kilometres in metres.\npub fn two() -> int\n{\n"
         "\treturn labels.metres(2);\n}\n")
    file(WRITE "${here}/src/com/example/app.anti"
         "//! The program.\n\nimport anti.io;\nimport com.example.app.chain;\n\n"
         "fn main() -> int\n{\n\tio.println(f\"{chain.two()}\");\n"
         "\treturn 0;\n}\n")
    expect_run(0 "anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
src/com/example/app/chain.anti:5:1: warning: `allow(assert-call)` silences nothing [unused-allow]
" check src/com/example/app.anti ${tools})
elseif(CASE STREQUAL "check_file_sibling_error")
    file(WRITE "${here}/src/com/example/app/labels.anti"
         "//! Labels.\n\n/// n kilometres in metres.\n"
         "pub fn metres(n: int) -> int\n{\n\treturn missing;\n}\n")
    run_anti(status got check src/com/example/app.anti ${tools})
    string(FIND "${got}"
           "src/com/example/app/labels.anti:6:9: error: " at)
    if(NOT status EQUAL 1 OR at LESS 0)
        message(FATAL_ERROR "status ${status} and the output\n${got}")
    endif()
elseif(CASE STREQUAL "lock_file")
    foreach(command check doc)
        file(REMOVE "${here}/anti.lock")
        run_anti(status got ${command} ${tools})
        if(NOT status EQUAL 0)
            message(FATAL_ERROR "status ${status} and the output\n${got}")
        endif()
        expect_file("${here}/anti.lock" "com.example.units")
    endforeach()
elseif(CASE STREQUAL "doc_library")
    # The first run writes the library file. The second names it by a path
    # that is not the one the graph holds.
    expect_run(0 "doc: 2 modules into build/doc\n" doc ${tools})
    set(library "${WORK}/units/dist/${HOST}/dev/com/example/units.antl")
    expect_run(0 "doc: 1 module into build/doc\n" doc "${library}" ${tools})
    expect_file("${here}/build/doc/com.example.units.html" "n kilometres.")
    # The graph holds a module that imports this one.
    set(library "${WORK}/base/dist/${HOST}/dev/com/example/base.antl")
    expect_run(0 "doc: 1 module into build/doc\n" doc "${library}" ${tools})
elseif(CASE STREQUAL "check_dependency_source")
    expect_run(0 "anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
" check -I ../base/src ../base/src/com/example/base.anti ${tools})
elseif(CASE STREQUAL "doc_dependency_source")
    expect_run(0 "doc: 1 module into build/doc\n"
               doc -I ../base/src ../base/src/com/example/base.anti ${tools})
    expect_file("${here}/build/doc/com.example.base.html" "A length.")
elseif(CASE STREQUAL "library_under_another_key")
    set(here "${WORK}/base")
    set(library "${here}/build/${HOST}/dev/lib/com/example/base.antl")
    run_anti(status got build ${tools})
    file(COPY_FILE "${library}" "${WORK}/old.antl")
    file(APPEND "${here}/src/com/example/base.anti"
         "\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    run_anti(status got build ${tools})
    file(SHA256 "${library}" new)
    file(COPY_FILE "${WORK}/old.antl" "${library}")
    run_anti(status got build ${tools})
    file(SHA256 "${library}" after)
    if(NOT status EQUAL 0 OR NOT after STREQUAL new)
        message(FATAL_ERROR "status ${status}, and the build kept the older "
                            "library file\n${got}")
    endif()
elseif(CASE STREQUAL "object_under_another_key")
    set(object "${here}/build/${HOST}/dev/obj/com/example/app/labels.o")
    run_anti(status got build ${tools})
    file(COPY_FILE "${object}" "${WORK}/old.o")
    file(APPEND "${here}/src/com/example/app/labels.anti"
         "\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    run_anti(status got build ${tools})
    file(SHA256 "${object}" new)
    file(COPY_FILE "${WORK}/old.o" "${object}")
    run_anti(status got build ${tools})
    file(SHA256 "${object}" after)
    if(NOT status EQUAL 0 OR NOT after STREQUAL new)
        message(FATAL_ERROR "status ${status}, and the build kept the older "
                            "object\n${got}")
    endif()
elseif(CASE MATCHES "^(program|release|runner)_under_another_key$")
    set(command_program build)
    set(command_release build --release)
    set(command_runner test)
    set(command ${command_${CMAKE_MATCH_1}} ${tools})
    set(dir "${here}/build/${HOST}/dev")
    set(files app app.o app.links)
    if(CASE MATCHES "^release")
        set(dir "${here}/build/${HOST}/release")
        set(files app app.debug app.map
            app.debug.dSYM/Contents/Resources/DWARF/app.debug)
    elseif(CASE MATCHES "^runner")
        set(dir "${dir}-memory-checks")
        set(files obj/com/example/app/labels.runner)
    endif()
    run_anti(status got ${command})
    file(COPY "${dir}/" DESTINATION "${WORK}/old")
    foreach(source app.anti app/labels.anti)
        file(READ "${here}/src/com/example/${source}" text)
        string(REPLACE "l.metres;" "l.metres + n / 1000000;" text "${text}")
        file(WRITE "${here}/src/com/example/${source}" "${text}"
             "\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    endforeach()
    run_anti(status got ${command})
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the second run: status ${status}\n${got}")
    endif()
    set(changed 0)
    foreach(file IN LISTS files)
        if(NOT EXISTS "${WORK}/old/${file}")
            continue()
        endif()
        file(SHA256 "${WORK}/old/${file}" old)
        file(SHA256 "${dir}/${file}" new)
        if(old STREQUAL new)
            continue()
        endif()
        math(EXPR changed "${changed} + 1")
        file(COPY_FILE "${WORK}/old/${file}" "${dir}/${file}")
        run_anti(status got ${command})
        file(SHA256 "${dir}/${file}" after)
        if(NOT status EQUAL 0 OR after STREQUAL old)
            message(FATAL_ERROR "status ${status}, and the run kept the "
                                "older ${file}\n${got}")
        endif()
    endforeach()
    if(changed EQUAL 0)
        message(FATAL_ERROR "no file differs between the two sources")
    endif()
    file(GLOB_RECURSE left LIST_DIRECTORIES true "${here}/*.new")
    # CMake lists every directory on the way as well.
    list(FILTER left INCLUDE REGEX "[.]new$")
    if(left)
        message(FATAL_ERROR "the runs left ${left}")
    endif()
elseif(CASE STREQUAL "library_key_without_digest")
    set(here "${WORK}/base")
    set(key "${here}/build/${HOST}/dev/lib/com/example/base.antl.key")
    run_anti(status got build ${tools})
    file(READ "${key}" whole)
    string(REGEX REPLACE "output [0-9a-f]+\n" "" short "${whole}")
    if(short STREQUAL whole)
        message(FATAL_ERROR "the key names no output\n${whole}")
    endif()
    file(WRITE "${key}" "${short}")
    run_anti(status got build ${tools})
    file(READ "${key}" after)
    if(NOT status EQUAL 0 OR NOT after STREQUAL whole)
        message(FATAL_ERROR "status ${status}, and the key is\n${after}")
    endif()
elseif(CASE MATCHES "^(check|doc)_unread_module$")
    set(command "${CMAKE_MATCH_1}")
    set(broken "${here}/src/com/example/app/labels.anti")
    set(parse "pub fn metres(n: int) -> int\n{\n\treturn n +;\n}\n")
    set(sema "pub fn metres(n: int) -> int\n{\n\treturn missing;\n}\n")
    foreach(form parse sema)
        file(WRITE "${broken}" "//! Labels.\n\n/// n kilometres in metres.\n"
             "${${form}}")
        foreach(files "" src/com/example/app.anti)
            file(REMOVE_RECURSE "${here}/build")
            run_anti(status got ${command} ${files} ${tools})
            string(REGEX MATCHALL "[^\n]*error: [^\n]*" errors "${got}")
            list(LENGTH errors count)
            if(NOT status EQUAL 1 OR NOT count EQUAL 1 OR
               NOT got MATCHES "app/labels.anti:6:")
                message(FATAL_ERROR "${form}, `${command} ${files}`: status "
                                    "${status}, ${count} errors\n${got}")
            endif()
        endforeach()
    endforeach()
elseif(CASE MATCHES "^(check|doc)_fetch$")
    set(command "${CMAKE_MATCH_1}")
    set(here "${WORK}/base")
    expect_run(0 "" build ${tools})
    set(package "${WORK}/repo/com.example.base")
    file(COPY_FILE "${here}/dist/${HOST}/dev/com/example/base.antl"
         "${WORK}/base.antl")
    file(MAKE_DIRECTORY "${package}/0.1.0")
    file(RENAME "${WORK}/base.antl" "${package}/0.1.0/com.example.base.antl")
    file(SHA256 "${package}/0.1.0/com.example.base.antl" digest)
    file(WRITE "${package}/index.toml"
         "name = \"com.example.base\"\nrevision = 1\n\n[[version]]\n"
         "version = \"0.1.0\"\nmodules = [{ path = \"com.example.base\", "
         "sha256 = \"${digest}\" }]\ndependencies = []\n")
    if(WORK MATCHES "^/")
        set(url "file://${WORK}/repo")
    else()
        set(url "file:///${WORK}/repo")
    endif()
    set(here "${WORK}/units")
    file(WRITE "${here}/anti.toml"
         "[package]\nname = \"com.example.units\"\nversion = \"0.1.0\"\n\n"
         "[repositories]\nlocal = \"${url}\"\n\n[dependencies]\n"
         "\"com.example.base\" = { version = \"0.1.0\", repo = \"local\" }\n")
    set(ENV{XDG_CACHE_HOME} "${WORK}/cache")
    set(ENV{LOCALAPPDATA} "${WORK}/cache")
    if(command STREQUAL "check")
        expect_run(0 "anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
" check ${tools})
    else()
        expect_run(0 "doc: 1 module into build/doc\n" doc ${tools})
    endif()
    file(GLOB_RECURSE fetched "${WORK}/cache/*com.example.base.antl")
    if(fetched STREQUAL "")
        message(FATAL_ERROR "the cache holds no com.example.base.antl")
    endif()
    file(SHA256 "${fetched}" got)
    if(NOT got STREQUAL digest)
        message(FATAL_ERROR "the cache holds another com.example.base.antl")
    endif()
    expect_file("${here}/anti.lock" "${digest}")
elseif(CASE STREQUAL "links_out")
    set(library "${here}/build/${HOST}/dev/lib/com/example/app/labels.antl")
    file(WRITE "${WORK}/mine" "the file of the user\n")
    get_filename_component(dir "${library}" DIRECTORY)
    file(MAKE_DIRECTORY "${dir}")
    foreach(link "${here}/anti.lock" "${library}" "${library}.key")
        file(CREATE_LINK "${WORK}/mine" "${link}" SYMBOLIC)
    endforeach()
    # What anti says of the file it reads as anti.lock is not the subject.
    run_anti(status got build ${tools})
    file(READ "${WORK}/mine" text)
    if(NOT text STREQUAL "the file of the user\n")
        message(FATAL_ERROR "the build wrote through a link:\n${text}")
    endif()
    # A lock that reads as one, which the build has to write again.
    file(REMOVE "${here}/anti.lock")
    file(WRITE "${WORK}/mine" "")
    file(CREATE_LINK "${WORK}/mine" "${here}/anti.lock" SYMBOLIC)
    run_anti(status got build ${tools})
    file(READ "${WORK}/mine" text)
    if(NOT status EQUAL 0 OR NOT text STREQUAL "" OR
       IS_SYMLINK "${here}/anti.lock" OR IS_SYMLINK "${library}")
        message(FATAL_ERROR "status ${status}, and the file holds\n${text}\n"
                            "${got}")
    endif()
elseif(CASE MATCHES "^links_(build|release|library|test|doc)$")
    set(command_build build)
    set(command_release build --release)
    set(command_library build --lib shared)
    set(command_test test)
    set(command_doc doc)
    set(command ${command_${CMAKE_MATCH_1}} ${tools})
    if(CASE STREQUAL "links_library")
        set(here "${WORK}/base")
        file(APPEND "${here}/src/com/example/base.anti"
             "\n/// One.\nexport fn one() -> int\n{\n\treturn 1;\n}\n")
    endif()
    run_anti(status got ${command})
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the first run: status ${status}\n${got}")
    endif()
    file(GLOB_RECURSE made "${here}/build/*" "${here}/dist/*")
    # What antic writes and removes again stands beside the object or the
    # program it belongs to.
    foreach(file IN LISTS made)
        if(file MATCHES "/obj/.*\\.o$" OR file MATCHES "/(dev|release)/[^/]*app[^/.]*$")
            string(REGEX REPLACE "\\.o$" "" base "${file}")
            foreach(suffix .o .ll .bc .s)
                if(NOT EXISTS "${base}${suffix}")
                    list(APPEND made "${base}${suffix}")
                endif()
            endforeach()
        endif()
    endforeach()
    set(outside)
    set(at 0)
    foreach(file IN LISTS made)
        math(EXPR at "${at} + 1")
        file(WRITE "${WORK}/outside/${at}" "the file ${at} of the user\n")
        file(REMOVE "${file}")
        file(CREATE_LINK "${WORK}/outside/${at}" "${file}" SYMBOLIC)
    endforeach()
    # Every source changes, so every output is written again.
    file(GLOB_RECURSE sources "${WORK}/*/src/*.anti")
    foreach(file IN LISTS sources)
        file(APPEND "${file}" "\n/// One more.\npub fn more() -> int\n{\n\treturn 1;\n}\n")
    endforeach()
    run_anti(status got ${command})
    set(written "")
    set(at 0)
    foreach(file IN LISTS made)
        math(EXPR at "${at} + 1")
        file(READ "${WORK}/outside/${at}" text)
        if(NOT text STREQUAL "the file ${at} of the user\n")
            string(APPEND written "${file}\n")
        endif()
    endforeach()
    if(NOT status EQUAL 0 OR NOT written STREQUAL "")
        message(FATAL_ERROR "anti ${command}: status ${status}\n${got}\n"
                            "written through a link:\n${written}")
    endif()
elseif(CASE STREQUAL "fmt_link")
    set(source "${here}/src/com/example/app/labels.anti")
    file(READ "${source}" formed)
    string(REPLACE "\n\treturn l.metres;" "\nreturn   l.metres;" text "${formed}")
    file(WRITE "${WORK}/labels.anti" "${text}")
    file(REMOVE "${source}")
    file(CREATE_LINK "${WORK}/labels.anti" "${source}" SYMBOLIC)
    run_anti(status got fmt "${source}")
    file(READ "${WORK}/labels.anti" text)
    if(NOT status EQUAL 0 OR NOT IS_SYMLINK "${source}" OR
       NOT text STREQUAL formed)
        message(FATAL_ERROR "status ${status}\n${got}\n${text}")
    endif()
    # The start file of a shell lexes as Anti.
    file(WRITE "${WORK}/mine" "export PATH=/x\n")
    file(REMOVE "${source}")
    file(CREATE_LINK "${WORK}/mine" "${source}" SYMBOLIC)
    run_anti(status got fmt)
    file(READ "${WORK}/mine" text)
    if(NOT status EQUAL 0 OR IS_SYMLINK "${source}" OR
       NOT text STREQUAL "export PATH=/x\n")
        message(FATAL_ERROR "status ${status}\n${got}\n${text}")
    endif()
elseif(CASE STREQUAL "doc_damaged_library")
    file(WRITE "${here}/one.antl" "text")
    expect_run(1 "anti: one.antl: is not a library file\n" doc one.antl ${tools})
elseif(CASE STREQUAL "test")
    expect_run(0 "ok com.example.app.labels.two_kilometres
anti test: 1 tests in 1 modules, 0 modules failed
" test --no-memory-checks ${tools})
elseif(CASE STREQUAL "fmt")
    expect_run(0 "" fmt --check)
elseif(CASE STREQUAL "no_dependency")
    set(here "${WORK}/base")
    expect_run(0 "anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
" check ${tools})
    expect_run(0 "doc: 1 module into build/doc\n" doc ${tools})
    foreach(name anti.lock dist)
        if(EXISTS "${here}/${name}")
            message(FATAL_ERROR "the run wrote ${here}/${name}")
        endif()
    endforeach()
else()
    message(FATAL_ERROR "no case ${CASE}")
endif()
