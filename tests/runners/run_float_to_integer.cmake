# A float converted to an integer type by `as`, at both limits of each type
# and one float beyond them, in a dev build and in a release build of one
# program. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/float_to_integer.anti
#   OBJECTS   the dev objects that the dev build links, separated by commas
#   WORK      a directory for the files
#
# A dev build stops at a number the type cannot hold and names it [B-1], and
# a release build gives the nearest limit, or 0 for NaN [B-3]. A number that
# truncates into the range is held in both. The greatest i64 and u64 are no
# floats, so the first number beyond them is the power of two.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

# A number the type holds: the float type, the integer type, the number and
# the integer after `>`.
set(held
    "f64 i8 127.99999999999999>127"
    "f64 i8 -0.5>0"
    "f64 i8 2.8999999999999999>2"
    "f64 i8 -128>-128"
    "f64 i8 -128.00000000000003>-128"
    "f64 i8 -128.99999999999997>-128"
    "f64 i16 32767.999999999996>32767"
    "f64 i16 -0.5>0"
    "f64 i16 2.8999999999999999>2"
    "f64 i16 -32768>-32768"
    "f64 i16 -32768.000000000007>-32768"
    "f64 i16 -32768.999999999993>-32768"
    "f64 i32 2147483647.9999998>2147483647"
    "f64 i32 -0.5>0"
    "f64 i32 2.8999999999999999>2"
    "f64 i32 -2147483648>-2147483648"
    "f64 i32 -2147483648.0000005>-2147483648"
    "f64 i32 -2147483648.9999995>-2147483648"
    "f64 i64 9.2233720368547748e+18>9223372036854774784"
    "f64 i64 -0.5>0"
    "f64 i64 2.8999999999999999>2"
    "f64 i64 -9.2233720368547758e+18>-9223372036854775808"
    "f64 u8 255.99999999999997>255"
    "f64 u8 -0.5>0"
    "f64 u8 2.8999999999999999>2"
    "f64 u8 -0.99999999999999989>0"
    "f64 u8 255.90000000000001>255"
    "f64 u16 65535.999999999993>65535"
    "f64 u16 -0.5>0"
    "f64 u16 2.8999999999999999>2"
    "f64 u16 -0.99999999999999989>0"
    "f64 u32 4294967295.9999995>4294967295"
    "f64 u32 -0.5>0"
    "f64 u32 2.8999999999999999>2"
    "f64 u32 -0.99999999999999989>0"
    "f64 u64 1.844674407370955e+19>18446744073709549568"
    "f64 u64 -0.5>0"
    "f64 u64 2.8999999999999999>2"
    "f64 u64 -0.99999999999999989>0"
    "f64 c.long 9.2233720368547748e+18>9223372036854774784"
    "f64 c.long -0.5>0"
    "f64 c.long 2.8999999999999999>2"
    "f64 c.long -9.2233720368547758e+18>-9223372036854775808"
    "f64 c.ulong 1.844674407370955e+19>18446744073709549568"
    "f64 c.ulong -0.5>0"
    "f64 c.ulong 2.8999999999999999>2"
    "f64 c.ulong -0.99999999999999989>0"
    "f64 c.wchar 2147483647.9999998>2147483647"
    "f64 c.wchar -0.5>0"
    "f64 c.wchar 2.8999999999999999>2"
    "f64 c.wchar -2147483648>-2147483648"
    "f64 c.wchar -2147483648.0000005>-2147483648"
    "f64 c.wchar -2147483648.9999995>-2147483648"
    "f32 i8 127.99999237060547>127"
    "f32 i8 -0.5>0"
    "f32 i8 2.9000000953674316>2"
    "f32 i8 -128>-128"
    "f32 i8 -128.00001525878906>-128"
    "f32 i32 2147483520>2147483520"
    "f32 i32 -0.5>0"
    "f32 i32 2.9000000953674316>2"
    "f32 i32 -2147483648>-2147483648"
    "f32 i64 9.2233714870989619e+18>9223371487098961920"
    "f32 i64 -0.5>0"
    "f32 i64 2.9000000953674316>2"
    "f32 i64 -9.2233720368547758e+18>-9223372036854775808"
    "f32 u8 255.99998474121094>255"
    "f32 u8 -0.5>0"
    "f32 u8 2.9000000953674316>2"
    "f32 u8 -0.99999994039535522>0"
    "f32 u8 255.89999389648438>255"
    "f32 u64 1.8446742974197924e+19>18446742974197923840"
    "f32 u64 -0.5>0"
    "f32 u64 2.9000000953674316>2"
    "f32 u64 -0.99999994039535522>0")

# A number it cannot hold: the same with the digits that the dev build
# prints before the integer of the release build.
set(stopped
    "f64 i8 nan>nan>0"
    "f64 i8 inf>inf>127"
    "f64 i8 -inf>-inf>-128"
    "f64 i8 128>128>127"
    "f64 i8 -129>-129>-128"
    "f64 i16 nan>nan>0"
    "f64 i16 inf>inf>32767"
    "f64 i16 -inf>-inf>-32768"
    "f64 i16 32768>32768>32767"
    "f64 i16 -32769>-32769>-32768"
    "f64 i32 nan>nan>0"
    "f64 i32 inf>inf>2147483647"
    "f64 i32 -inf>-inf>-2147483648"
    "f64 i32 2147483648>2147483648>2147483647"
    "f64 i32 -2147483649>-2147483649>-2147483648"
    "f64 i64 nan>nan>0"
    "f64 i64 inf>inf>9223372036854775807"
    "f64 i64 -inf>-inf>-9223372036854775808"
    "f64 i64 9.2233720368547758e+18>9.223372036854776e+18>9223372036854775807"
    "f64 i64 -9.2233720368547779e+18>-9.223372036854778e+18>-9223372036854775808"
    "f64 u8 nan>nan>0"
    "f64 u8 inf>inf>255"
    "f64 u8 -inf>-inf>0"
    "f64 u8 256>256>255"
    "f64 u8 -1>-1>0"
    "f64 u16 nan>nan>0"
    "f64 u16 inf>inf>65535"
    "f64 u16 -inf>-inf>0"
    "f64 u16 65536>65536>65535"
    "f64 u16 -1>-1>0"
    "f64 u32 nan>nan>0"
    "f64 u32 inf>inf>4294967295"
    "f64 u32 -inf>-inf>0"
    "f64 u32 4294967296>4294967296>4294967295"
    "f64 u32 -1>-1>0"
    "f64 u64 nan>nan>0"
    "f64 u64 inf>inf>18446744073709551615"
    "f64 u64 -inf>-inf>0"
    "f64 u64 1.8446744073709552e+19>1.8446744073709552e+19>18446744073709551615"
    "f64 u64 -1>-1>0"
    "f64 c.long nan>nan>0"
    "f64 c.long inf>inf>9223372036854775807"
    "f64 c.long -inf>-inf>-9223372036854775808"
    "f64 c.long 9.2233720368547758e+18>9.223372036854776e+18>9223372036854775807"
    "f64 c.long -9.2233720368547779e+18>-9.223372036854778e+18>-9223372036854775808"
    "f64 c.ulong nan>nan>0"
    "f64 c.ulong inf>inf>18446744073709551615"
    "f64 c.ulong -inf>-inf>0"
    "f64 c.ulong 1.8446744073709552e+19>1.8446744073709552e+19>18446744073709551615"
    "f64 c.ulong -1>-1>0"
    "f64 c.wchar nan>nan>0"
    "f64 c.wchar inf>inf>2147483647"
    "f64 c.wchar -inf>-inf>-2147483648"
    "f64 c.wchar 2147483648>2147483648>2147483647"
    "f64 c.wchar -2147483649>-2147483649>-2147483648"
    "f32 i8 nan>nan>0"
    "f32 i8 inf>inf>127"
    "f32 i8 -inf>-inf>-128"
    "f32 i8 128>128>127"
    "f32 i8 -129>-129>-128"
    "f32 i32 nan>nan>0"
    "f32 i32 inf>inf>2147483647"
    "f32 i32 -inf>-inf>-2147483648"
    "f32 i32 2147483648>2147483648>2147483647"
    "f32 i32 -2147483904>-2147483904>-2147483648"
    "f32 i64 nan>nan>0"
    "f32 i64 inf>inf>9223372036854775807"
    "f32 i64 -inf>-inf>-9223372036854775808"
    "f32 i64 9.2233720368547758e+18>9.223372036854776e+18>9223372036854775807"
    "f32 i64 -9.2233731363664036e+18>-9.223373136366404e+18>-9223372036854775808"
    "f32 u8 nan>nan>0"
    "f32 u8 inf>inf>255"
    "f32 u8 -inf>-inf>0"
    "f32 u8 256>256>255"
    "f32 u8 -1>-1>0"
    "f32 u64 nan>nan>0"
    "f32 u64 inf>inf>18446744073709551615"
    "f32 u64 -inf>-inf>0"
    "f32 u64 1.8446744073709552e+19>1.8446744073709552e+19>18446744073709551615"
    "f32 u64 -1>-1>0")

file(MAKE_DIRECTORY "${WORK}")
string(REPLACE "," ";" objects "${OBJECTS}")
antic_program("${WORK}/release" "${SOURCE}")
antic_program("${WORK}/dev" "${SOURCE}" --dev ${objects})

foreach(case IN LISTS held)
    string(REGEX MATCH "^([^ ]+) ([^ ]+) ([^>]+)>(.+)$" matched "${case}")
    set(words ${CMAKE_MATCH_1} ${CMAKE_MATCH_2} ${CMAKE_MATCH_3})
    set(result "${CMAKE_MATCH_4}")
    foreach(mode dev release)
        program_expect("${mode} ${words}" COMMAND "${WORK}/${mode}" ${words}
                       OUT "${result}\n")
    endforeach()
endforeach()

# A message names `int` for `i64` and `byte` for `u8`, which are one type
# each. [T-1]
set(named_i64 int)
set(named_u8 byte)
foreach(case IN LISTS stopped)
    string(REGEX MATCH "^([^ ]+) ([^ ]+) ([^>]+)>([^>]+)>(.+)$" matched
           "${case}")
    set(to "${CMAKE_MATCH_2}")
    set(words ${CMAKE_MATCH_1} ${to} ${CMAKE_MATCH_3})
    set(digits "${CMAKE_MATCH_4}")
    set(result "${CMAKE_MATCH_5}")
    program_expect("release ${words}" COMMAND "${WORK}/release" ${words}
                   OUT "${result}\n")
    set(name "${to}")
    if(DEFINED named_${to})
        set(name "${named_${to}}")
    endif()
    string(REGEX REPLACE "([.+])" "\\\\\\1" pattern
           "value out of range for ${name}: value ${digits}")
    program_expect("dev ${words}" COMMAND "${WORK}/dev" ${words} ABORTS
                   ERR_MATCH "^trap: ${pattern} at float_to_integer\\.anti:[0-9]+:[0-9]+\n")
endforeach()
