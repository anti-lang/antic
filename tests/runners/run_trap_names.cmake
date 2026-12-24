# A dev build names the frames of a trap and of an error it prints: the
# function and the file and line of each, after its address. [B-2] [B-6] [E-8]
# Run with cmake -P and these values:
#   ANTI     the anti executable
#   RUNTIME  the runtime archive
#   STRIP    llvm-strip
#   CLANG    the pinned clang
#   LLD      ld64.lld
#   HOST     the target name of this host
#   CASE     one of
#     program  a trap of the library in a program of `anti build`
#     checked  the same in a program of --memory-checks
#     run      the same through `anti run`
#     test     the same in a test of `anti test`
#     error    the frames of an error that `catch fatal` prints
#     printed  the same of an error that `print` writes
#     no_fail  a program that prints an error and has no `fail`, in dev, in
#              release and with --lto none
#     thread   a trap on a thread. `main` waits at a channel, since a `join`
#              runs a job itself that no thread has taken
#     stack    a trap with little stack left writes raw frames
#     text     StackTrace.text stays raw
#     resolve  `anti symbols resolve` leaves a trace with names as it is
#     release  a release build with --anti.backtrace stays raw
#     moved    a program that moved, whose build directory is gone, keeps
#              its names and has no lines
#     stripped a program without its symbols writes raw frames
#     rebuilt  a program that waits while `anti build` writes its objects
#              again names no line of a module that changed
#     rebuilt_c  the same for a changed C source
#     copied   the same for a copy of the program from before the build
#     library  a stripped library of C names no function it lost
#     close    `export fn close` of a program stands beside the names of a
#              trap, and does not run
#     close_printed  the same beside the names of an error that it prints
#   WORK     a directory for the files

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../../tools/target-compile.cmake")

file(REMOVE_RECURSE "${WORK}")
set(project "${WORK}/app")
file(WRITE "${project}/anti.toml" "[package]\nname = \"com.example.app\"\nversion = \"1.0.0\"\n")
file(WRITE "${project}/src/com/example/app.anti" "//! Picks past the end of a list.

import anti.collection.{List};
import anti.io;
import anti.lang;
import anti.text;
import anti.thread;

fn pick(l: *List<int>, i: int) -> int
{
	return l[i];
}

worker fn late(i: int) -> int
{
	let l = List<int> { };
	return pick(&l, i);
}

fn deep(l: *List<int>, n: int) -> int
{
	let part: [128]byte = [1; 128];
	if n == 0 {
		return pick(l, 9);
	}
	return deep(l, n - 1) + part[n % 128] as int;
}

fn refuse(n: int) -> int may fail
{
	if n > 0 { fail alloc lang.Error(4, \"refused\"); }
	return n;
}

fn main(args: []str) -> int
{
	let l = List<int> { };
	l.push(1);
	if args[1] == \"error\" {
		return refuse(args.len) catch fatal;
	}
	if args[1] == \"print\" {
		let n = refuse(args.len) catch e {
			e.print();
			yield 5;
		};
		return n;
	}
	if args[1] == \"text\" {
		let t = lang.StackTrace.capture();
		defer delete(t);
		io.println(t.text());
		return 0;
	}
	if args[1] == \"thread\" {
		let job = thread.start(late, 9);
		let never = thread.Channel<int>(1);
		return never.recv() ?? job.join();
	}
	if args[1] == \"stack\" {
		let n = text.parse_int(args[2]) catch fatal;
		return deep(&l, n);
	}
	return pick(&l, 9);
}

tests
{
	fn picks()
	{
		let l = List<int> { };
		let n = pick(&l, 9);
		assert(n == 0);
	}
}
")
set(address "0x[0-9a-f]+ [0-9]+\\+0x[0-9a-f]+")
set(modules "module 0 [^\n]*\n(module [^\n]*\n)*")
set(raw_form "${modules}(${address}\n)+")
set(trap "trap: index out of bounds: index 9, length [01] at anti/collection\\.anti:[0-9]+:[0-9]+\n")
string(CONCAT picked "${address} anti\\.collection\\.List<int>\\.index anti/collection\\.anti:[0-9]+\n"
                     "${address} com\\.example\\.app\\.pick com/example/app\\.anti:11\n")
# The entry of the runtime, the C of the runtime and the loader follow. None
# of them has a line, and the loader of a system may have no name.
set(below "(${address}( [A-Za-z_.]+)?\n)+")
set(named "${modules}${picked}${address} com\\.example\\.app\\.main com/example/app\\.anti:64\n${below}")

function(build)
    anti_run(status out err "${project}" build ${ARGN} --runtime "${RUNTIME}")
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the build gave ${status}\n${out}${err}")
    endif()
endfunction()

set(program "${project}/dist/${HOST}/dev/app")
if(CASE STREQUAL "program")
    build()
    program_expect(trap COMMAND "${program}" trap ABORTS
                   ERR_MATCH "^${trap}${named}$")
elseif(CASE STREQUAL "checked")
    build(--memory-checks)
    program_expect(trap COMMAND "${program}" trap ABORTS
                   ERR_MATCH "^${trap}${named}$")
elseif(CASE STREQUAL "run")
    anti_run(status out err "${project}" run --runtime "${RUNTIME}" -- trap)
    if(NOT err MATCHES "^${trap}${named}anti: [^\n]* ended by signal 6\n$")
        message(FATAL_ERROR "anti run gave ${status}\n${err}")
    endif()
elseif(CASE STREQUAL "test")
    anti_run(status out err "${project}" test --runtime "${RUNTIME}")
    if(NOT err MATCHES "FAIL com\\.example\\.app\\.picks\n${trap}${modules}${picked}${address} com\\.example\\.app\\.picks com/example/app\\.anti:72\n")
        message(FATAL_ERROR "anti test gave ${status}\n${err}")
    endif()
elseif(CASE STREQUAL "thread")
    build()
    program_expect(trap COMMAND "${program}" thread ABORTS ERR_MATCH
                   "^${trap}${modules}${picked}${address} com\\.example\\.app\\.late com/example/app\\.anti:17\n${address} anti\\.thread\\.JobCall<int, int>\\.run anti/thread\\.anti:[0-9]+\n${below}$")
elseif(CASE STREQUAL "stack")
    # Deeper calls of the program, until its stack of 512 KB is full. The
    # names go first, then the raw frames, and the line of the trap last.
    build()
    set(named 0)
    set(raw 0)
    foreach(n RANGE 100 4000 100)
        execute_process(COMMAND sh -c "ulimit -s 512 && exec \"$0\" stack ${n}"
                                "${program}"
                        RESULT_VARIABLE status OUTPUT_FILE "${WORK}/out"
                        ERROR_FILE "${WORK}/err" TIMEOUT 10)
        file(READ "${WORK}/err" err)
        if(NOT status STREQUAL "Subprocess aborted")
            break()
        elseif(err MATCHES "^${trap}${modules}${picked}")
            math(EXPR named "${named} + 1")
        elseif(err MATCHES "^${trap}${raw_form}$")
            math(EXPR raw "${raw} + 1")
        else()
            message(FATAL_ERROR "${n} calls gave ${status}\n${err}")
        endif()
    endforeach()
    message(STATUS "${named} traps with names, ${raw} without, then ${status}")
    if(named EQUAL 0 OR raw EQUAL 0 OR n EQUAL 4000 OR
       NOT err MATCHES "^(${trap})?$")
        message(FATAL_ERROR "the stack of ${n} calls gave ${status}\n${err}")
    endif()
elseif(CASE STREQUAL "error" OR CASE STREQUAL "printed")
    build()
    if(CASE STREQUAL "error")
        set(way error STATUS 4)
        set(line 40)
    else()
        set(way print STATUS 5)
        set(line 43)
    endif()
    program_expect(error COMMAND "${program}" ${way} ERR_MATCH
                   "^error 4: refused\n${modules}${address} com\\.example\\.app\\.refuse com/example/app\\.anti:31\n${address} com\\.example\\.app\\.main com/example/app\\.anti:${line}\n${below}$")
elseif(CASE STREQUAL "no_fail")
    file(WRITE "${project}/src/com/example/app.anti" "import anti.lang;

fn main() -> int
{
	let e = lang.Error(3, \"no fail\");
	e.print();
	return 0;
}
")
    foreach(mode "dev" "release" "release;--lto;none")
        list(GET mode 0 dir)
        set(options ${mode})
        list(TRANSFORM options PREPEND "--" REGEX "^release$")
        list(REMOVE_ITEM options dev)
        build(${options})
        program_expect(printed COMMAND "${project}/dist/${HOST}/${dir}/app"
                       STATUS 0 ERR "error 3: no fail\n")
    endforeach()
elseif(CASE STREQUAL "text")
    build()
    program_expect(text COMMAND "${program}" text OUT_MATCH "^${raw_form}$")
elseif(CASE STREQUAL "resolve")
    build(--release)
    build()
    program_expect(trap COMMAND "${program}" trap ABORTS ANY_ERR)
    anti_run(status out err "${WORK}" symbols resolve trap.stderr --symbols
             "${project}/dist/${HOST}/release/app-symbols.zip")
    if(NOT status EQUAL 0 OR NOT out STREQUAL program_stderr OR
       NOT out MATCHES "app\\.anti:11\n")
        message(FATAL_ERROR "resolve gave ${status}\n${out}${err}")
    endif()
elseif(CASE STREQUAL "release")
    build(--release)
    # Every byte of the raw form but the values: an address has 16 digits and
    # a build id 64.
    string(REPEAT "[0-9a-f]" 16 digits)
    set(exact "0x${digits}")
    string(CONCAT exact_modules
           "module 0 ${digits}${digits}${digits}${digits} ${exact} [^\n]*/release/app\n"
           "(module [1-9] - ${exact} /[^\n]*\n)*")
    program_expect(error
                   COMMAND "${project}/dist/${HOST}/release/app" error
                           --anti.backtrace
                   STATUS 4 ERR_MATCH
                   "^error 4: refused\n${exact_modules}(${exact} [0-9]+\\+0x[1-9a-f][0-9a-f]*\n)+$")
elseif(CASE STREQUAL "moved")
    build()
    file(RENAME "${program}" "${WORK}/elsewhere")
    file(REMOVE_RECURSE "${project}")
    program_expect(trap COMMAND "${WORK}/elsewhere" trap ABORTS
                   ERR_MATCH "^${trap}${modules}${address} anti\\.collection\\.List<int>\\.index\n${address} com\\.example\\.app\\.pick\n${below}$")
elseif(CASE STREQUAL "stripped")
    build()
    execute_process(COMMAND "${STRIP}" "${program}" COMMAND_ERROR_IS_FATAL ANY)
    # The loader keeps the names of its own.
    program_expect(trap COMMAND "${program}" trap ABORTS ERR_MATCH
                   "^${trap}${modules}(0x[0-9a-f]+ 0\\+0x[0-9a-f]+\n)+(${address}[^\n]*\n)*$")
    if(program_stderr MATCHES "\n0x[0-9a-f]+ 0\\+0x[0-9a-f]+ ")
        message(FATAL_ERROR "a stripped program names a frame\n${program_stderr}")
    endif()
elseif(CASE MATCHES "^(rebuilt|rebuilt_c|copied|library|close|close_printed)$")
    # Anti calls C, C calls Anti back, and that traps.
    antic_target_triple(TRIPLE "${HOST}")
    file(APPEND "${project}/anti.toml" "\n[c]\nsources = [\"c/go.c\"]\ncompiler = \"${CLANG}\"\nflags = [\"--target=${TRIPLE}\", \"-g\"]\n")
    set(lib "//! Picks an element.

/// The element \`i\` of a list of two.
export fn at(i: i32) -> i32
{
	let a = [1, 2];
	let l: []int = a[0..2];
	return l[i as int] as i32;
}
")
    set(go "int at(int i);\nint go(int i);\nint go(int i)\n{\n    return at(i) + 1;\n}\n")
    file(WRITE "${project}/src/com/example/lib.anti" "${lib}")
    file(WRITE "${project}/c/go.c" "${go}")
    set(extra "")
    set(body "	return go(9) as int;")
    if(CASE STREQUAL "close_printed")
        set(body "	let n = refuse(go(0)) catch e {
		e.print();
		yield 5;
	};
	return n;")
    endif()
    if(CASE MATCHES "^close")
        set(extra "/// A name of C that the runtime leaves to a program.
export fn close(n: i32) -> i32
{
	io.println(\"closed\");
	return n;
}

/// Fail with the number \`n\`.
fn refuse(n: i32) -> int may fail
{
	if n > 0 { fail alloc lang.Error(n as int, \"refused\"); }
	return n as int;
}

")
    endif()
    file(WRITE "${project}/src/com/example/app.anti" "//! Waits for its input and picks past the end.

import anti.io;
import anti.lang;
import com.example.lib;

extern fn go(i: i32) -> i32;
extern fn getchar() -> i32;
extern fn fflush(file: ?*byte) -> i32;

${extra}fn main() -> int
{
	io.println(\"started\");
	fflush(none);
	while getchar() != -1 do {
	}
${body}
}
")
    set(at "trap: index out of bounds: index 9, length 2 at com/example/lib\\.anti:8:[0-9]+\n${modules}")
    set(anti "${address} at")
    set(c "${address} go")
    set(main "${address} com\\.example\\.app\\.main com/example/app\\.anti:[0-9]+\n${below}$")
    build()
    file(WRITE "${WORK}/empty" "")
    if(CASE STREQUAL "close")
        program_expect(trap COMMAND "${program}" INPUT "${WORK}/empty" ABORTS
                       OUT "started\n" ERR_MATCH
                       "^${at}${anti} com/example/lib\\.anti:8\n${c} [^\n]*c/go\\.c:5\n${main}")
        return()
    endif()
    if(CASE STREQUAL "close_printed")
        # The first of the two elements is 1, and `go` adds 1.
        program_expect(printed COMMAND "${program}" INPUT "${WORK}/empty"
                       STATUS 5 OUT "started\n" ERR_MATCH
                       "^error 2: refused\n${modules}${address} com\\.example\\.app\\.refuse com/example/app\\.anti:[0-9]+\n${main}")
        return()
    endif()
    if(CASE STREQUAL "library")
        # The library has a static function before the one it exports, and
        # its own symbols hide nothing. After the strip that function has no
        # name, and the exported one must not lend its own.
        file(WRITE "${WORK}/plug.c" "int plug_first(void);\nint plug_first(void)\n{\n    return 3;\n}\nstatic __attribute__((noinline)) int helper(int (*f)(int), int i)\n{\n    return f(i) + 1;\n}\nint plug_go(int (*f)(int), int i);\nint plug_go(int (*f)(int), int i)\n{\n    return helper(f, i) + 1;\n}\n")
        file(WRITE "${project}/c/go.c" "void *dlopen(const char *path, int mode);\nvoid *dlsym(void *library, const char *name);\nint at(int i);\nint go(int i);\nint go(int i)\n{\n    int (*plug)(int (*)(int), int) = (int (*)(int (*)(int), int))dlsym(dlopen(\"${WORK}/libplug.dylib\", 2), \"plug_go\");\n    return plug(at, i) + 1;\n}\n")
        string(REGEX REPLACE "-.*" "" arch "${TRIPLE}")
        execute_process(COMMAND "${CLANG}" "--target=${TRIPLE}" -c
                                "${WORK}/plug.c" -o "${WORK}/plug.o"
                        COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND "${LLD}" -dylib -arch "${arch}"
                                -platform_version macos 13.0 13.0
                                "${WORK}/plug.o" -o "${WORK}/libplug.dylib"
                        COMMAND_ERROR_IS_FATAL ANY)
        build()
        program_expect(whole COMMAND "${program}" INPUT "${WORK}/empty" ABORTS
                       OUT "started\n" ERR_MATCH
                       "${address} helper\n${address} plug_go\n${c} ")
        execute_process(COMMAND "${STRIP}" -x "${WORK}/libplug.dylib"
                        COMMAND_ERROR_IS_FATAL ANY)
        program_expect(stripped COMMAND "${program}" INPUT "${WORK}/empty"
                       ABORTS OUT "started\n" ERR_MATCH
                       "lib\\.anti:8\n${address}\n${address}( plug_go)?\n${c} ")
        return()
    endif()
    # The program waits until its input ends, which is after the build.
    if(CASE STREQUAL "rebuilt_c")
        file(WRITE "${WORK}/new.c" "/* One.\n   Two. */\n${go}")
        set(change "${WORK}/new.c" "${project}/c/go.c")
        string(CONCAT frames "${anti} com/example/lib\\.anti:8\n${c}\n")
    else()
        string(REPLACE "/// The" "/// One.\n/// Two.\n/// The" lib "${lib}")
        file(WRITE "${WORK}/new.anti" "${lib}")
        set(change "${WORK}/new.anti" "${project}/src/com/example/lib.anti")
        string(CONCAT frames "${anti}\n${c} [^\n]*c/go\\.c:5\n")
    endif()
    if(CASE STREQUAL "copied")
        file(COPY_FILE "${program}" "${WORK}/copy")
        file(COPY_FILE ${change})
        build()
        # The copy is the newest file of all.
        file(TOUCH "${WORK}/copy")
        program_expect(trap COMMAND "${WORK}/copy" INPUT "${WORK}/empty"
                       ABORTS OUT "started\n"
                       ERR_MATCH "^${at}${frames}${main}")
        return()
    endif()
    file(WRITE "${WORK}/wait.sh" "mkfifo \"$1\"
{ read started < \"$1\"; cp \"$2\" \"$3\"; cd \"$4\" && \"$5\" build --runtime \"$6\" > \"$1.log\" 2>&1; echo $? >> \"$1.log\"; } | \"$7\" > \"$1\"
")
    set(ENV{XDG_CACHE_HOME} "${WORK}/cache")
    execute_process(COMMAND sh "${WORK}/wait.sh" "${WORK}/up" ${change}
                            "${project}" "${ANTI}" "${RUNTIME}" "${program}"
                    ERROR_FILE "${WORK}/err" TIMEOUT 60)
    file(READ "${WORK}/up.log" log)
    if(NOT log MATCHES "(^|\n)0\n$")
        message(FATAL_ERROR "the build beside the program failed\n${log}")
    endif()
    # The shell may say how the program ended after the last frame.
    string(REPLACE "$" "" main "${main}")
    file(READ "${WORK}/err" err)
    if(NOT err MATCHES "^${at}${frames}${main}")
        message(FATAL_ERROR "the program that waited wrote\n${err}")
    endif()
endif()
