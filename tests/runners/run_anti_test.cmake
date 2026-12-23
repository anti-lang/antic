# Drive `anti test` over the modules of tests/anti-test and check what it
# reports. Run with cmake -P and these values:
#   ANTI      the anti executable
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   MODULES   the directory that holds com/example/*.anti
#   WORK      a directory for the library files, the objects and the runner
#
# The run covers what the block promises: every function of it is a test
# that runs once and in order, two tests share a private function of the
# module, the tests of a module reach another module, and a failed assertion
# is reported with its file and its line, since `anti test` is dev mode [B-1].
# It then compiles the same module without --tests and shows that no name of
# the block reaches the assembly or the library file.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(run_tests source release out_status out_text)
    set(extra "")
    if(release)
        set(extra --release)
    endif()
    execute_process(
        COMMAND "${ANTI}" test ${extra} --work "${WORK}" -I "${MODULES}"
                --runtime "${RUNTIME}"
                "${MODULES}/${source}"
        RESULT_VARIABLE status
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
        ENCODING NONE)
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_text} "${out}${err}" PARENT_SCOPE)
endfunction()

function(expect text needle what)
    string(FIND "${text}" "${needle}" at)
    if(at LESS 0)
        message(FATAL_ERROR "${what}: no `${needle}` in\n${text}")
    endif()
endfunction()

function(refuse text needle what)
    string(FIND "${text}" "${needle}" at)
    if(NOT at LESS 0)
        message(FATAL_ERROR "${what}: `${needle}` is in\n${text}")
    endif()
endfunction()

# A module whose tests share one private function. Every function of the
# block is a test, which runs once and where it stands, whatever its name.
run_tests(com/example/stack.anti OFF status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "anti test failed with ${status}\n${text}")
endif()
expect("${text}" "the first
ok com.example.stack.setup
ok com.example.stack.push_grows
ok com.example.stack.top_is_last
the last
ok com.example.stack.teardown
" "the four tests")
run_tests(com/example/stack.anti ON status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "anti test --release failed with ${status}\n${text}")
endif()
expect("${text}" "ok com.example.stack.teardown" "the last test in release mode")

# A module whose tests reach another module. A dev build compiles one
# module into its own object, so the runner links an object of every
# library file the module needs.
run_tests(com/example/greeting.anti OFF status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "anti test failed with ${status}\n${text}")
endif()
expect("${text}" "ok com.example.greeting.greeting_knows_its_word"
       "the test of an importing module")

# [K-11]. The tests run in a dev build, which reports two locks taken in
# opposite orders. The report fails no test.
run_tests(com/example/locks.anti OFF status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "anti test failed with ${status}\n${text}")
endif()
expect("${text}" "ok com.example.locks.opposite_orders" "the test of the locks")
expect("${text}" "anti: the lock of `queue` taken after `stats` at com/example/locks.anti:16, and before it at com/example/locks.anti:13"
       "the report of the locks")

# A failed assertion names the test, then the file and the line the
# compiler wrote into the message.
run_tests(com/example/failing.anti OFF status text)
if(status EQUAL 0)
    message(FATAL_ERROR "a failing test reported success\n${text}")
endif()
expect("${text}" "ok com.example.failing.two_is_two" "the passing test")
# [TOOL-6]
expect("${text}" "FAIL com.example.failing.two_is_three" "the failing test")
expect("${text}" "FAIL com.example.failing.two_is_three\ntrap: assertion failed: n == 3 at com/example/failing.anti:24:10\n"
       "the position of the assertion")

# A check of a dev build names the test first as well.
run_tests(com/example/out_of_range.anti OFF status text)
if(status EQUAL 0)
    message(FATAL_ERROR "a test past the length reported success\n${text}")
endif()
expect("${text}" "ok com.example.out_of_range.first_of_two" "the passing test")
expect("${text}" "FAIL com.example.out_of_range.third_of_two\ntrap: index out of bounds: index 2, length 2 at com/example/out_of_range.anti:6:11\nmodule 0 "
       "the trap of the index")

# --release runs the same tests with the assertions off, so the module
# that fails in dev mode passes.
run_tests(com/example/failing.anti ON status text)
if(NOT status EQUAL 0)
    message(FATAL_ERROR
        "--release ran the assertions after all, with ${status}\n${text}")
endif()
refuse("${text}" "FAIL" "the release run")

# A build that is not `anti test` drops the block. Neither the assembly nor
# the library file holds a name of it.
antic_build(--runtime "${RUNTIME}" -I "${MODULES}" -S -o "${WORK}/plain.s"
            "${MODULES}/com/example/stack.anti")
file(READ "${WORK}/plain.s" assembly)
foreach(name push_grows top_is_last setup teardown)
    refuse("${assembly}" "${name}" "the assembly without --tests")
endforeach()

antic_build(--runtime "${RUNTIME}" -I "${MODULES}" -c -o "${WORK}/plain.antl"
            "${MODULES}/com/example/stack.anti")
file(READ "${WORK}/plain.antl" library HEX)
foreach(name push_grows top_is_last setup teardown)
    string(HEX "${name}" needle)
    refuse("${library}" "${needle}" "the library file without --tests")
endforeach()
