# Change the body of a function so that it stores a part of what it gets,
# and build again. The signature stays, and the module that calls it hands
# it the address of a local in an object. `anti build` compiles that module
# again and refuses it, and the change taken back builds again. Run with
# cmake -P and these values:
#   ANTI     the anti executable
#   RUNTIME  the runtime archive
#   WORK     a directory this run writes into
#   CASE     direct, where the program imports the module that changes, or
#            through, where it imports one that imports it

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

if(CASE STREQUAL "direct")
    set(import "low")
    set(imports "import com.example.low;")
    set(line 3)
elseif(CASE STREQUAL "through")
    set(import "middle")
    set(imports "import com.example.low;\nimport com.example.middle;")
    set(line 4)
else()
    message(FATAL_ERROR "no case ${CASE}")
endif()

set(sources "${WORK}/src/com/example")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${sources}")
file(WRITE "${WORK}/anti.toml"
     "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\n")

# The module below, whose take runs body.
function(write_low body)
    file(WRITE "${sources}/low.anti"
"pub struct Holder
{
	p: *int,
}

pub let seen: ?*int = none;
pub let count: int = 0;

pub fn take(h: *Holder)
{
	${body}
}
")
endfunction()

file(WRITE "${sources}/middle.anti"
"import com.example.low;

pub fn take(h: *low.Holder)
{
	low.take(h);
}
")
file(WRITE "${sources}/app.anti"
"${imports}

fn hold(p: *int) -> *low.Holder
{
	return alloc low.Holder { p: p };
}

fn main() -> int
{
	let x = 1;
	${import}.take(hold(&x));
	return 0;
}
")

function(build what expected)
    anti_run(status out err "${WORK}" build --runtime "${RUNTIME}")
    if(expected STREQUAL "")
        if(NOT status EQUAL 0)
            message(FATAL_ERROR
                "${what} failed with ${status}\n${out}${err}")
        endif()
    else()
        string(FIND "${out}${err}" "${expected}" at)
        if(status EQUAL 0 OR at EQUAL -1)
            message(FATAL_ERROR "${what} ended with ${status} and not with "
                                "the message\n${expected}\n${out}${err}")
        endif()
    endif()
endfunction()

set(refused "stores `h.p`, which is `&x`, and `x` ends at line 1${line}, put `x` in an object of `alloc` [escaping-local]")
write_low("count += *h.p;")
build("the first build" "")
write_low("seen = h.p;")
build("the build with a store" "${refused}")
write_low("count += *h.p;")
build("the build after the undo" "")
