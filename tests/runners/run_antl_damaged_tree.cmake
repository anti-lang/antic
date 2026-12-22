# antic refuses a library file with one damaged byte in what lowering and
# the back end rely on: the checked tree of a generic, the base of a class
# and the tables of the IR. Each case changes a byte that the reader alone
# would take, and antic says that the file is damaged. Run with cmake -P and
# these values:
#   ANTIC     the antic executable
#   POKE      the poke_byte executable
#   RUNTIME   the runtime archive
#   WORK      a scratch directory

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/good/lib")
file(WRITE "${WORK}/good/lib/generic.anti" [==[
//! Generics whose trees a case damages.

/** The array whose length a case damages. */
pub let table: [3]int = [1, 2, 3];

/** A class with a base. */
pub class Low
{
	pub n: int = 1,
}

/** The class above it. */
pub class High inherits Low
{
}

/** A copy of the value, through a local. */
pub fn same<T>(x: T) -> T
{
	let y = x;
	return y;
}

/** Fails for a k above 3. */
pub fn risky<T>(x: T, k: int) -> T may fail
{
	if k > 3 {
		fail "big";
	}
	return x;
}

/** Takes a value of each form that a rule reads. */
pub fn forms<T>(x: T, k: int) -> int
{
	const LAST: int = 2;
	let list = [1, 2, 3];
	let got = risky(k, 1) catch e {
		return 1;
	};
	let hash = (k, 2).hash();
	let near = &k;
	let first = *near;
	let maybe: ?int = k;
	let real = maybe ?? 4;
	if k > 2 && first < 3 {
		list[LAST] += real;
	}
	let high = alloc High { n: got };
	real = high.n;
	delete(high);
	return real + (k as int) + (hash as int) + list.len;
}

/** Calls a function that holds the inner `n`. */
pub fn holds<T>(x: T, n: int) -> int
{
	let step = n;
	{
		let n = step + 1;
		let add = fn(v: int) -> int { return v + n; };
		return add(2);
	}
}

/** The array whose elements a case widens. */
pub let small: [3]u8 = [1, 2, 3];

/** A struct with a length that the target decides. */
pub struct Raw
{
	bytes: [size_of(Low)]u8,
}

/** Reads through such a length. */
pub fn first(r: *Raw) -> int
{
	return r.bytes[0] as int;
}

/** A class whose `construct` can fail. */
pub class Box
{
	pub n: int = 1,

	fn construct(self, n: int) may fail
	{
		if n > 9 {
			fail "big";
		}
		self.n = n;
	}
}

/** Builds it, and takes 0 where that fails. */
pub fn boxed<T>(x: T, n: int) -> int
{
	let made = alloc Box(n) catch e {
		return 0;
	};
	let kept = made.n;
	delete(made);
	return kept;
}
]==])
file(WRITE "${WORK}/user.anti" [==[
import lib.generic;

fn main() -> int
{
	return generic.same(0) + generic.forms(0, generic.table[0]) +
		generic.holds(true, generic.small[0] as int) + generic.boxed(0, 2);
}
]==])
antic_build(-c --runtime "${RUNTIME}" -I "${WORK}/good" -o "${WORK}/good/lib/generic.antl"
            "${WORK}/good/lib/generic.anti")
file(READ "${WORK}/good/lib/generic.antl" hex HEX)

# A case names what the byte stands for. Then come the bytes before the
# changed one, the changed one, the bytes after it and the value that takes
# its place.
set(faults "")
foreach(case IN ITEMS
        "a statement that is not there|0001000000|02|0000000014|0"
        "a `let` without a value|0000000000|01|00000002000000000000000000|0"
        "a local of the kind of a constant|0000000000|00|0100000079|2"
        "a `fail` that names another maker|0004000000|00|00008009|1"
        "a handler without its block|0000000000|01|010000006526|2"
        "a call marked as the default hash|0000000000|00|0000000000010000000000000007|1"
        "an array element that is not there|010000005b|01|00000000|0"
        "an assignment to a value|0300000059|1f|00000022|3"
        "a name of another local|6b00000000|02|0000000000ffffffffffffffff010000006b0a|8"
        "an operand of another type|0800000000|07|34000000|4"
        "a condition of another type|ffffffff50|19|0000001c|3"
        "a base class under another name|770000000000000000000002000000050000007375|70|65720300|4"
        "an array of the IR with a length past its items|030000000000|00|0000ffffffff00|16"
        "a class of the IR with a huge alignment|0000000000|00|000000000000000000000000020000000400000070|8"
        "a name that the closure around it does not capture|6e00000000|04|00000000|2"
        "a function in the place of a number|6e00000000|04|00000000|6"
        "a field of the base read from the class|ffffffffff|28|00000001|41"
        "an item of the IR wider than its field|0f00000001|01|01000000|4"
        "an address of the IR in a field of a number|0070617468|07|ffffffff|4"
        "a closure that stands in itself|0000000000000000|01|000000010000000400000039|2"
        "a build whose callee is no `construct`|0000426f78|18|00000003|21"
        "an integer literal of an aggregate type|0e0000000100000031|00|00000000|4"
        "an operator of another kind|ffffffffff|50|19000000|1"
        "a dereference of a value|ffffffffff|46|13000000|0"
        "a cast to an aggregate|0000006173|00|000000000000000000ffffffffffffffff31|1"
        "a `delete` that gives a number|ff2b000000|00|00000007|4"
        "an array of the IR with a length the target decides|0000000000|09|0000000100000033010000000000000001|5")
    string(REPLACE "|" ";" case "${case}")
    list(GET case 0 what)
    list(GET case 1 before)
    list(GET case 2 old)
    list(GET case 3 after)
    list(GET case 4 value)
    string(FIND "${hex}" "${before}${old}${after}" at)
    if(at LESS 0)
        message(FATAL_ERROR "no ${before}${old}${after} in the library file, "
                            "for ${what}")
    endif()
    string(LENGTH "${before}" n)
    math(EXPR byte "(${at} + ${n}) / 2")
    set(dir "${WORK}/${byte}")
    file(MAKE_DIRECTORY "${dir}/lib")
    execute_process(
        COMMAND "${POKE}" "${WORK}/good/lib/generic.antl" "${dir}/lib/generic.antl"
                "${byte}" "${value}"
        RESULT_VARIABLE status)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "poke_byte failed with ${status}")
    endif()
    antic_run(status out err COMMAND -S --runtime "${RUNTIME}" -I "${dir}"
              -o "${dir}/user.s" "${WORK}/user.anti")
    if(NOT status EQUAL 1 OR NOT err MATCHES "is damaged")
        string(APPEND faults "${what}, byte ${byte} set to ${value}: antic gave "
                             "`${status}`\n${err}")
    endif()
endforeach()
if(faults)
    message(FATAL_ERROR "antic does not refuse a damaged file\n${faults}")
endif()
