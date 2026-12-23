# The digest in the symbol of a copy, by `G-10` of docs/v2-spec.md. Each
# case writes a generic, compiles modules that copy it, and reads the
# symbols of their objects. Run with cmake -P and these values:
#   ANTIC      the antic executable
#   RUNTIME    the runtime directory
#   READOBJ    the llvm-readobj executable
#   CC         the C compiler of the build, with its options
#   HOST_LINK  the options of a link of a program of this host
#   TARGET     the target of this host
#   WORK       a directory for the files
#   CASE       two_trees        a changed body gives another symbol, on
#                               each object format
#              private_function a changed private function that the body
#                               reaches in turn gives another symbol, and
#                               a change of any other function gives none
#              variable         a module variable has one symbol
#              one_tree         the source, the library file and another
#                               module give one symbol, and a program
#                               over them holds one body
#              static           a C program links two libraries that each
#                               hold a copy of another tree
#              readers          no text that a person reads holds it

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(exe "")
if("${TARGET}" MATCHES "^windows-")
    set(exe ".exe")
endif()

# Set <out> to the symbols of the object <file> that match <pattern>, each
# once and in order. A `;` stands in no symbol.
function(symbols_of out file pattern)
    tool_run("" "${READOBJ}" --symbols "${file}")
    string(REGEX MATCHALL "Name: [^ \n]+" names "${tool_stdout}")
    list(TRANSFORM names REPLACE "^Name: " "")
    list(FILTER names INCLUDE REGEX "${pattern}")
    list(REMOVE_DUPLICATES names)
    list(SORT names)
    set(${out} "${names}" PARENT_SCOPE)
endfunction()

# Write the module lib.shelf into <root>, with the bodies the arguments
# name, and compile it to its library file.
#   low     what the private function at the end of the chain adds
#   body    what the generic adds
#   other   what a public function adds that the generic calls
function(write_shelf root low body other)
    file(MAKE_DIRECTORY "${root}/lib")
    file(WRITE "${root}/lib/shelf.anti" "//! A generic over private functions.

let calls: int = 0;

fn low(n: int) -> int
{
	return n + ${low};
}

fn middle(n: int) -> int
{
	if n > 9 {
		return middle(n - 1);
	}
	return low(n);
}

/// The other.
pub fn other(n: int) -> int
{
	return n + ${other};
}

/// The count.
pub fn count<T>(n: int) -> int
{
	calls += 1;
	return middle(n) + other(n) + ${body};
}

/// Three more, through a copy of this module.
pub fn three() -> int
{
	return count<int>(3);
}
")
    antic_build(-c -I "${root}" --runtime "${RUNTIME}"
                -o "${root}/lib/shelf.antl" "${root}/lib/shelf.anti")
endfunction()

# Compile a module <name> to an object <name>-<target> in <root>, and set
# <out> to its symbols of the module lib.shelf. It calls the copy that the
# library file of the shelf holds and makes one of its own.
function(user_symbols out root name target)
    set(suffix ".o")
    if(target MATCHES "^windows-")
        set(suffix ".obj")
    endif()
    file(WRITE "${root}/lib/${name}.anti" "//! A copy of the count.

import lib.shelf;

/// Both copies.
pub fn both() -> int
{
	return shelf.count<int>(4) + shelf.count<bool>(4);
}
")
    antic_build(--dev --target "${target}" -I "${root}" --runtime "${RUNTIME}"
                -o "${root}/${name}-${target}" "${root}/lib/${name}.anti")
    symbols_of(symbols "${root}/${name}-${target}${suffix}" "shelf")
    set(${out} "${symbols}" PARENT_SCOPE)
endfunction()

# Fail unless <list> holds the symbol of the copy over each of the types
# ARGN, once and with the mark at its end.
function(marked what list)
    foreach(type IN LISTS ARGN)
        set(copy ${list})
        set(name "count[$]3c${type}[$]3e")
        list(FILTER copy INCLUDE REGEX "${name}")
        if(NOT copy MATCHES
           "^_?(lib[.]shelf[.]|_A3lib5shelf_)${name}[$][$][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$")
            message(FATAL_ERROR "${what} has the symbols `${list}`")
        endif()
    endforeach()
endfunction()

if(CASE STREQUAL "two_trees")
    write_shelf("${WORK}/one" 1 1 1)
    write_shelf("${WORK}/two" 1 2 1)
    foreach(target macos-arm64 linux-x86_64 windows-x86_64)
        foreach(tree one two)
            user_symbols(${tree} "${WORK}/${tree}" user ${target})
            marked("tree ${tree} for ${target}" "${${tree}}" int bool)
            list(FILTER ${tree} INCLUDE REGEX "count")
        endforeach()
        foreach(symbol IN LISTS one)
            if(symbol IN_LIST two)
                message(FATAL_ERROR "two trees have one symbol: ${symbol}")
            endif()
        endforeach()
    endforeach()
elseif(CASE STREQUAL "private_function")
    write_shelf("${WORK}/one" 1 1 1)
    write_shelf("${WORK}/low" 2 1 1)
    write_shelf("${WORK}/other" 1 1 2)
    foreach(name one low other)
        user_symbols(${name} "${WORK}/${name}" user ${TARGET})
    endforeach()
    if(one STREQUAL low)
        message(FATAL_ERROR "a changed private function left the symbol: "
                            "${one}")
    endif()
    if(NOT one STREQUAL other)
        message(FATAL_ERROR "a changed public function changed the symbol: "
                            "${one} and ${other}")
    endif()
elseif(CASE STREQUAL "variable")
    foreach(body 1 2)
        write_shelf("${WORK}/${body}" 1 ${body} 1)
        user_symbols(all "${WORK}/${body}" user ${TARGET})
        list(FILTER all INCLUDE REGEX "calls")
        if(NOT all MATCHES "^_?(lib[.]shelf[.]|_A3lib5shelf_)calls$")
            message(FATAL_ERROR "the variable has the symbols `${all}`")
        endif()
    endforeach()
elseif(CASE STREQUAL "one_tree")
    write_shelf("${WORK}" 1 1 1)
    set(suffix ".o")
    if("${TARGET}" MATCHES "^windows-")
        set(suffix ".obj")
    endif()
    user_symbols(user "${WORK}" user ${TARGET})
    user_symbols(more "${WORK}" more ${TARGET})
    if(NOT user STREQUAL more)
        message(FATAL_ERROR "two modules name the copies `${user}` and "
                            "`${more}`")
    endif()
    antic_build(--dev -I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/source" "${WORK}/lib/shelf.anti")
    antic_build(--dev -I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/library" "${WORK}/lib/shelf.antl")
    foreach(object source library)
        symbols_of(made "${WORK}/${object}${suffix}" "count[$]3c")
        marked("the ${object}" "${made}" int)
        if(NOT made IN_LIST user)
            message(FATAL_ERROR "the ${object} names the copy `${made}` and "
                                "another module `${user}`")
        endif()
    endforeach()
    foreach(module user more)
        antic_build(-c -I "${WORK}" --runtime "${RUNTIME}"
                    -o "${WORK}/lib/${module}.antl"
                    "${WORK}/lib/${module}.anti")
    endforeach()
    file(WRITE "${WORK}/app.anti" "import lib.shelf;
import lib.more;
import lib.user;

fn main() -> int
{
	return shelf.three() + user.both() + more.both() - 53;
}
")
    antic_build(--dev -I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/app${exe}"
                "${WORK}/app.anti" "${WORK}/library${suffix}"
                "${WORK}/user-${TARGET}${suffix}"
                "${WORK}/more-${TARGET}${suffix}")
    tool_run("the program" "${WORK}/app${exe}")
    # llvm-readobj reads no symbols of a PE image, whose link folded the
    # two COMDATs or refused them.
    if(NOT "${TARGET}" MATCHES "^windows-")
        tool_run("" "${READOBJ}" --symbols
                 "${WORK}/app${exe}")
        string(REGEX MATCHALL "Name: [^ \n]*count[$]3cbool[^ \n]*" bodies
               "${tool_stdout}")
        list(LENGTH bodies count)
        if(NOT count EQUAL 1)
            message(FATAL_ERROR "the program holds `${bodies}`")
        endif()
    endif()
elseif(CASE STREQUAL "static")
    set(prefix lib)
    set(suffix ".a")
    if("${TARGET}" MATCHES "^windows-")
        set(prefix "")
        set(suffix ".lib")
    endif()
    set(libraries "")
    foreach(name one two)
        set(body 1)
        if(name STREQUAL "two")
            set(body 2)
        endif()
        # The table of the class keeps the copy a function of its own.
        file(MAKE_DIRECTORY "${WORK}/${name}/lib")
        file(WRITE "${WORK}/${name}/lib/shelf.anti" "//! A generic class.

/// A count.
pub class Cell<T>
{
	/// The start.
	pub n: int,

	/// The count.
	pub fn count(self) -> int
	{
		return self.n + ${body};
	}
}
")
        antic_build(-c -I "${WORK}/${name}" --runtime "${RUNTIME}"
                    -o "${WORK}/${name}/lib/shelf.antl"
                    "${WORK}/${name}/lib/shelf.anti")
        file(WRITE "${WORK}/${name}/${name}.anti" "//! A library for C.

import lib.shelf;

/// The count of ${name}.
export fn count_${name}(n: int) -> int
{
	let c = alloc shelf.Cell<int> { n: n };
	defer delete(c);
	return c.count();
}
")
        set(library "${WORK}/${prefix}${name}${suffix}")
        antic_build(OUTPUT line COMMAND --lib static --lto none
                    -I "${WORK}/${name}" --runtime "${RUNTIME}"
                    -o "${library}" "${WORK}/${name}/${name}.anti")
        symbols_of(held "${library}" "Cell[$]3cint[$]3e[.]count")
        if(NOT held MATCHES "[.]count[$][$][0-9a-f]+$")
            message(FATAL_ERROR "the library ${name} has the symbols `${held}`")
        endif()
        set(${name} "${held}")
        list(APPEND libraries "${library}")
    endforeach()
    if(one STREQUAL two)
        message(FATAL_ERROR "two libraries over two trees hold one symbol: "
                            "${one}")
    endif()
    file(WRITE "${WORK}/main.c" "#include \"one.h\"
#include \"two.h\"

int main(void)
{
    return count_one(5) == 6 && count_two(5) == 7 ? 0 : 1;
}
")
    string(REGEX MATCH "[^ ]*(lib)?anti_rt[.](a|lib)" runtime "${line}")
    tool_run("" ${CC} -I "${WORK}" "${WORK}/main.c" ${libraries} ${runtime}
             ${HOST_LINK} -o "${WORK}/main${exe}")
    tool_run("the C program" "${WORK}/main${exe}")
elseif(CASE STREQUAL "readers")
    file(WRITE "${WORK}/readers.anti" "import anti.io;
import anti.json;
import anti.lang;
import anti.text.{Builder};

class Box<T>
{
	pub value: T,

	pub fn trace(self)
	{
		let t = lang.StackTrace.capture(0);
		defer delete(t);
		let named = t.symbolize();
		io.println(named[0].function);
	}
}

fn main() -> int
{
	let b = Box<int> { value: 3 };
	b.trace();
	io.println(b.type_name());
	let out = Builder { };
	json.write(&b, &out);
	io.println(out.text());
	return 0;
}
")
    foreach(mode "" -g)
        antic_build(${mode} --runtime "${RUNTIME}"
                    -o "${WORK}/readers${exe}"
                    "${WORK}/readers.anti")
        tool_run("the program" "${WORK}/readers${exe}")
        expect_same_text("the output of the program"
                         "readers.Box<int>.trace\nreaders.Box<int>\n{\"type\":\"readers.Box<int>\",\"value\":3}\n"
                         "${tool_stdout}")
    endforeach()
    antic_build(OUTPUT dump --dump-ir --runtime "${RUNTIME}"
                "${WORK}/readers.anti")
    if(NOT dump MATCHES "readers[.]Box<int>[.]trace[(]")
        message(FATAL_ERROR "the dump of the IR names no copy")
    endif()
    string(FIND "${dump}" "$$" at)
    if(NOT at LESS 0)
        message(FATAL_ERROR "the dump of the IR holds a digest")
    endif()
else()
    message(FATAL_ERROR "no case ${CASE}")
endif()
