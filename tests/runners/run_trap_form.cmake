# The one form of a trap, `trap: <check> at <file>:<line>:<column>` and the
# frames, for every check that antic writes into a dev build, by B-2 of
# docs/v2-spec.md. [B-2] The values of a check stand before its place. Run
# with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/trap_form.anti, whose argument names a case
#   OBJECTS   the dev objects of the standard library, separated by commas
#   WORK      a directory for the files

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

string(REPLACE "," ";" objects "${OBJECTS}")
file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/dev" "${SOURCE}" --dev ${objects})

# The frames of a trap, each an address and its place in a module.
string(CONCAT frames "module 0 [^\n]*\n(module [^\n]*\n)*"
                     "(0x[0-9a-f]+ [^\n]*\n)+")

# The case stops with the check, at the line and the column.
function(stops case place check)
    string(REGEX REPLACE "([][+*.?()|^$])" "\\\\\\1" text
           "trap: ${check} at trap_form.anti:${place}")
    program_expect("${case}" COMMAND "${WORK}/dev" ${case} ABORTS
                   ERR_MATCH "^${text}\n${frames}$")
endfunction()

stops(index 21:11 "index out of bounds: index 4, length 2")
stops(negative 21:11 "index out of bounds: index -1, length 2")
stops(end 26:9 "slice end out of bounds: index 3, length 2")
stops(start 26:9 "slice start out of bounds: index 2, length 1")
stops(add 31:9 "overflow in +: left 9223372036854775807, right 1")
stops(compound 37:2 "overflow in -: left -128, right 1")
stops(negate 43:13 "overflow in -: value -9223372036854775808")
stops(divide 48:9 "division by zero in /: left 7")
stops(least 48:9 "overflow in /: left -9223372036854775808, right -1")
stops(shift 53:9 "shift count out of range for <<: count 64, width 64")
stops(narrow 58:14 "value out of range for byte: value 300")
stops(float 63:9 "value out of range for int: value 1e+30")
stops(char 68:9 "value out of range for char: value 1114112")
stops(enum 73:9 "value not declared by Way: value 7")
stops(bits 78:24 "value out of range for the 3 bits of three: value 9")
stops(store 85:2 "value out of range for the 3 bits of low: value -5")
stops(alloc 90:16 "negative count of alloc: value -1")
stops(walk 97:2
      "`l` was changed while `for` walked it: changed at trap_form.anti:98")
stops(assert 104:9 "assertion failed: n > 0")
stops(message 109:9 "assertion failed: n is above zero")
stops(dispatch 166:17 "table not set: the object is no trap_form.Shape")
stops(as? 167:18 "table not set: the object is no trap_form.Shape")

# No buffer cuts the text of a check. This one is 3000 bytes long.
string(REPEAT "long" 750 long)
file(WRITE "${WORK}/long.anti"
     "fn main() -> int\n{\n\tassert(false, \"${long}\");\n\treturn 0;\n}\n")
antic_program("${WORK}/long" "${WORK}/long.anti" --dev ${objects})
program_expect(long COMMAND "${WORK}/long" ABORTS ERR_MATCH
    "^trap: assertion failed: ${long} at long\\.anti:3:9\n${frames}$")
