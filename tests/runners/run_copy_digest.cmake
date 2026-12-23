# The digest in the symbol of a copy, [G-10], and the records of what a
# library file was built against, [P-7]. Each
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
#              one_definition   so do types with every kind of default
#              static           a C program links two libraries that each
#                               hold a copy of another tree
#              readers          no text that a person reads holds it
#              definition_<kind>  a module holds a copy whose generic names
#                               a type, the definition of the type changes
#                               as the table of the kinds says, and the
#                               program over both is refused
#              keeps_<kind>     a change of the type that no copy holds
#                               refuses nothing
#              plain_<kind>     the same change under a function that is no
#                               generic is refused
#              argument_object  so is a change of a type that a module
#                               passes as an argument, over its object
#              argument_hook    so is an operator that such a type gains,
#                               over the library files alone
#              folded_<kind>    a change of a constant that a module folded,
#                               or of the default of a parameter that one of
#                               its calls left out, is refused
#              harmless_<kind>  a change beside the definition of a type and
#                               the values that a file uses does not refuse
#                               the file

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

# The kinds of definition: what the type is before the change, what it is
# after, and the body of the generic `built` that names it. An empty third
# value takes the generic type `Pair` of the declaration itself.
function(kind name before after body)
    if(CASE MATCHES "^(definition|keeps)_${name}$")
        set(before "${before}" PARENT_SCOPE)
        set(after "${after}" PARENT_SCOPE)
        set(body "${body}" PARENT_SCOPE)
    endif()
endfunction()

if(CASE MATCHES "^(definition|keeps)_")
    set(before "")
    kind(generic_default "pub struct Pair<T> { v: T, n: int = 7, }"
         "pub struct Pair<T> { v: T, n: int = 70, }" "")
    kind(enum_value "pub enum Level { Low = 1, High = 5, }"
         "pub enum Level { Low = 1, High = 6, }"
         "return Level.High as int;")
    kind(enum_name "pub enum Level { Low, High, }"
         "pub enum Level { Low, Top, }"
         "let n = 1; let l = n as Level; io.println(f\"{l}\"); return 0;")
    kind(struct_default "pub struct Size { n: int = 7, }"
         "pub struct Size { n: int = 70, }"
         "let s = Size { }; return s.n;")
    kind(class_default "pub class Size { pub n: int = 7, }"
         "pub class Size { pub n: int = 70, }"
         "let s = Size { }; return s.n;")
    kind(private_default "pub class Size { n: int = 7, }"
         "pub class Size { n: int = 70, }"
         "let s = Size { }; return s.n;")
    kind(function_default
         "fn one() -> int { return 1; } fn two() -> int { return 2; } pub class Size { pub f: fn() -> int = one, }"
         "fn one() -> int { return 1; } fn two() -> int { return 2; } pub class Size { pub f: fn() -> int = two, }"
         "let s = Size { }; return s.f();")
    kind(struct_order "pub struct Size { a: int = 1, b: u8 = 2, }"
         "pub struct Size { b: u8 = 2, a: int = 1, }"
         "let s = Size { }; return s.a;")
    kind(class_field "pub class Size { pub a: int = 1, }"
         "pub class Size { pub more: int = 1, pub a: int = 1, }"
         "let s = Size { }; return s.a;")
    kind(field_type "pub struct Size { a: i32 = 1, }"
         "pub struct Size { a: i64 = 1, }"
         "let s = Size { }; return s.a as int;")
    kind(field_bits "pub struct Size { a: u32 : 4 = 1, b: u32 : 4 = 2, }"
         "pub struct Size { a: u32 : 5 = 1, b: u32 : 4 = 2, }"
         "let s = Size { }; return s.b as int;")
    kind(packed "pub struct Size { a: u8 = 1, b: int = 2, }"
         "pub packed struct Size { a: u8 = 1, b: int = 2, }"
         "let s = Size { }; return s.b;")
    kind(align "pub struct Size { a: u8 = 1, }"
         "pub struct Size align(16) { a: u8 = 1, }"
         "return size_of(Size);")
    kind(union "pub union Size { a: u8, b: u16, }"
         "pub union Size { a: u8, b: u32, }"
         "return size_of(Size);")
    kind(base "pub class Under { pub a: int = 1, } pub class Size inherits Under { pub b: int = 2, }"
         "pub class Under { pub a: int = 1, pub c: int = 3, } pub class Size inherits Under { pub b: int = 2, }"
         "let s = Size { }; return s.b;")
    kind(inner "pub struct Deep { n: int = 7, } pub struct Inner { d: [2]Deep, } pub struct Size { i: Inner, }"
         "pub struct Deep { n: int = 70, } pub struct Inner { d: [2]Deep, } pub struct Size { i: Inner, }"
         "let s = Size { i: Inner { d: [Deep { }, Deep { }] } }; return s.i.d[1].n;")
    # The default of the array is that of each element, by T-15.
    kind(array_default "pub class Deep { pub n: int = 7, } pub class Size { pub d: [2]Deep, }"
         "pub class Deep { pub n: int = 70, } pub class Size { pub d: [2]Deep, }"
         "let s = Size { }; return s.d[1].n;")
    kind(cycle "pub struct Size { next: ?*Other = none, a: int = 1, } pub struct Other { size: ?*Size = none, n: int = 1, }"
         "pub struct Size { next: ?*Other = none, a: int = 1, } pub struct Other { more: int = 0, size: ?*Size = none, n: int = 1, }"
         "let s = Size { }; if let o = s.next { return o.n; } return s.a;")
    kind(own "pub class Under { pub a: int = 1, } pub class Size { pub p: ?*Under = none, }"
         "pub class Under { pub a: int = 1, } pub class Size { pub own p: ?*Under = none, }"
         "let s = Size { }; if let p = s.p { return p.a; } return 0;")
    kind(argument "pub struct Deep { n: int = 7, } pub struct Cell<T> { v: T, }"
         "pub struct Deep { n: int = 70, } pub struct Cell<T> { v: T, }"
         "let s = Cell<Deep> { v: Deep { } }; return s.v.n;")
    # The caller passes the value, as a number of the old width, to the copy
    # that the later file holds.
    kind(enum_base "pub enum Level: u8 { Low, High, }"
         "pub enum Level: u16 { Low, High, }" "return l as int;")
    # What the lowering of a copy calls, which no tree names.
    kind(destruct
         "pub class Plain { pub n: int = 3, }"
         "pub class Plain { pub n: int = 3, fn destruct(self) { used += 1; } }"
         "{ let p = Plain { }; } return used;")
    kind(destruct_held
         "pub class Plain { pub n: int = 3, } pub class Size { pub p: Plain, }"
         "pub class Plain { pub n: int = 3, fn destruct(self) { used += 1; } } pub class Size { pub p: Plain, }"
         "{ let s = Size { p: Plain { } }; } return used;")
    kind(destruct_base
         "pub class Plain { pub n: int = 3, } pub class Size inherits Plain { pub m: int = 1, }"
         "pub class Plain { pub n: int = 3, fn destruct(self) { used += 1; } } pub class Size inherits Plain { pub m: int = 1, }"
         "{ let s = Size { }; } return used;")
    kind(destruct_elements
         "pub class Plain { pub n: int = 3, }"
         "pub class Plain { pub n: int = 3, fn destruct(self) { used += 1; } }"
         "{ let s = [Plain { }, Plain { }]; } return used;")
    kind(construct_base
         "pub class Under { pub a: int = 1, } pub class Size inherits Under { pub b: int = 1, }"
         "pub class Under { pub a: int = 1, fn construct(self) { self.a = 9; } } pub class Size inherits Under { pub b: int = 1, }"
         "let s = Size { }; return s.a;")
    kind(concrete
         "fn told<U: Named>(u: U) -> int { return u.nm(); } pub interface Named { fn nm(self) -> int; } pub class Under implements Named { pub a: int = 1, pub fn nm(self) -> int { return 1; } } pub class Size inherits Under { pub b: int = 1, }"
         "fn told<U: Named>(u: U) -> int { return u.nm(); } pub interface Named { fn nm(self) -> int; } pub class Under implements Named { pub a: int = 1, pub fn nm(self) -> int { return 1; } } pub class Size inherits Under { pub b: int = 1, concrete fn nm(self) -> int { return 2; } }"
         "let s = Size { }; return told<*Size>(&s);")
    kind(hook
         "fn same<U: eq>(u: *U, v: *U) -> bool { return *u == *v; } pub struct Size { a: int = 1, b: int = 1, }"
         "fn same<U: eq>(u: *U, v: *U) -> bool { return *u == *v; } pub struct Size { a: int = 1, b: int = 1, operator fn eq(self, o: Size) -> bool { return self.a == o.a; } }"
         "let s = Size { }; let t = Size { b: 2 }; if same<Size>(&s, &t) { return 1; } return 0;")
    # What no copy holds.
    kind(unnamed "pub struct Size { n: int = 7, }"
         "pub struct Size { n: int = 70, }" "return 1;")
    kind(text "pub struct Size { /// The count.\nn: int = 7, }"
         "pub struct Size { /// How many.\nn: int = 7, }"
         "let s = Size { }; return s.n;")
    kind(level "pub struct Size { n: int = 7, pub fn more(self) -> int { return 1; } }"
         "pub struct Size { n: int = 7, pub fn more(self) -> int { return 2; } }"
         "let s = Size { }; return s.n;")
    if(before STREQUAL "")
        message(FATAL_ERROR "no kind of the case ${CASE}")
    endif()
    set(generic built)
    set(call "shelf.built<int>()")
    set(function "/// Built.\npub fn built<T>() -> int { ${body} }\n")
    if(CASE STREQUAL "definition_enum_base")
        set(call "shelf.built<int>(shelf.Level.High)")
        string(REPLACE "<T>()" "<T>(l: Level)" function "${function}")
        string(APPEND function "\n/// The copy of the later file.\npub fn new() -> int { return built<int>(Level.High); }\n")
    endif()
    if(body STREQUAL "")
        set(generic Pair)
        set(call "shelf.Pair<int> { v: 1 }.n")
        set(function "")
    endif()
    file(MAKE_DIRECTORY "${WORK}/lib")
    foreach(state before after)
        file(WRITE "${WORK}/lib/shelf.anti"
             "//! A generic over a type.\n\nimport anti.io;\n\nlet used: int = 0;\n\n${${state}}\n\n${function}")
        antic_build(-c -I "${WORK}" --runtime "${RUNTIME}"
                    -o "${WORK}/lib/shelf.antl" "${WORK}/lib/shelf.anti")
        if(state STREQUAL "before")
            file(WRITE "${WORK}/lib/user.anti"
                 "//! A copy.\n\nimport lib.shelf;\n\n/// The copy.\npub fn old() -> int { return ${call}; }\n")
            antic_build(-c -I "${WORK}" --runtime "${RUNTIME}"
                        -o "${WORK}/lib/user.antl" "${WORK}/lib/user.anti")
        endif()
    endforeach()
    file(WRITE "${WORK}/main.anti"
         "//! A program over both.\n\nimport lib.shelf;\nimport lib.user;\n\nfn main() -> int { return user.old() - user.old(); }\n")
    antic_run(status out err COMMAND -I "${WORK}" --runtime "${RUNTIME}"
              -o "${WORK}/main${exe}" "${WORK}/main.anti")
    if(CASE MATCHES "^keeps_")
        if(NOT status STREQUAL "0")
            message(FATAL_ERROR "the program is refused:\n${out}${err}")
        endif()
    elseif(NOT status STREQUAL "1" OR NOT err MATCHES
           "user[.]antl` was built against another `lib[.]shelf[.]${generic}`, so two versions of `${generic}` reach this program")
        message(FATAL_ERROR "the program ended with ${status} and is not "
                            "refused for `${generic}`:\n${out}${err}")
    endif()
    return()
endif()

# Compile the module `lib.<name>` of WORK to its library file.
function(library name)
    antic_build(-c -I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/lib/${name}.antl" "${WORK}/lib/${name}.anti")
endfunction()

# Build main.anti with <arguments>, and hold the program to the exit status
# 11, which both modules on one definition give, or antic to a refusal.
function(one_definition)
    antic_run(status out err COMMAND ${ARGN} -I "${WORK}"
              --runtime "${RUNTIME}" -o "${WORK}/main${exe}")
    if(status STREQUAL "1" AND err MATCHES
       "user[.]antl` was built against another `lib[.]shelf[.]Size`, so two versions of `Size` reach this program[.] Compile `lib[.]user` again")
        return()
    elseif(NOT status STREQUAL "0")
        message(FATAL_ERROR "antic ended with ${status}:\n${out}${err}")
    endif()
    execute_process(COMMAND "${WORK}/main${exe}" RESULT_VARIABLE status)
    message(FATAL_ERROR "the program holds two definitions of one type and "
                        "gives ${status}")
endfunction()

if(CASE MATCHES "^plain_(.*)$")
    set(kind "${CMAKE_MATCH_1}")
    if(kind STREQUAL "default")
        set(before "pub struct Size { n: int = 2, }")
        set(after "pub struct Size { n: int = 1, }")
        set(body "let s = shelf.Size { }; return s.n;")
    elseif(kind STREQUAL "enum")
        set(before "pub enum Size { Low = 2, }")
        set(after "pub enum Size { Low = 1, }")
        set(body "return shelf.Size.Low as int;")
    elseif(kind STREQUAL "enum_base")
        set(before "pub enum Size: u8 { Low = 1, }")
        set(after "pub enum Size: u16 { Low = 1, }")
        set(body "return s as int;")
    elseif(kind STREQUAL "inferred")
        set(before "pub struct Size { a: int = 1, b: int = 2, }\npub fn made() -> Size { return Size { }; }")
        set(after "pub struct Size { b: int = 2, a: int = 1, }\npub fn made() -> Size { return Size { }; }")
        set(body "return shelf.made().a;")
    elseif(kind STREQUAL "constant")
        set(before "pub enum Size { Low = 2, }")
        set(after "pub enum Size { Low = 1, }")
        set(body "return KEPT;")
    elseif(kind STREQUAL "destruct")
        set(before "pub class Size { pub n: int = 1, }")
        set(after "pub class Size { pub n: int = 1, fn destruct(self) { } }")
        set(body "let s = shelf.Size { }; return s.n;")
    elseif(kind STREQUAL "inner")
        set(before "pub struct Part { n: int = 2, }\npub struct Size { p: Part = Part { }, }")
        set(after "pub struct Part { n: int = 1, }\npub struct Size { p: Part = Part { }, }")
        set(body "let s = shelf.Size { }; return s.p.n;")
    elseif(kind STREQUAL "array_default")
        set(before "pub class Part { pub n: int = 2, }\npub class Size { pub p: [2]Part, }")
        set(after "pub class Part { pub n: int = 1, }\npub class Size { pub p: [2]Part, }")
        set(body "let s = shelf.Size { }; return s.p[1].n;")
    elseif(kind STREQUAL "unused")
        set(before "pub class Size { pub n: int = 1, }")
        set(after "pub class Size { pub n: int = 1, fn destruct(self) { } }")
        set(body "return size_of(shelf.Size) / size_of(shelf.Size);")
    elseif(kind STREQUAL "custom")
        # A private interface decides the shape that a copy of json.write takes.
        set(before "import anti.json;\npub struct Size implements json.Custom { n: int = 1, pub fn write_json(self, w: *json.Writer) { w.whole(2); } pub fn read_json(self, r: *json.Reader) may fail { self.n = try r.whole(); } }")
        set(after "pub struct Size { n: int = 1, }")
        set(body "let s = shelf.Size { }; return s.n;")
    elseif(kind STREQUAL "text")
        # Only a struct that implements `Text` meets the constraint `Text`.
        set(before "import anti.lang;\npub struct Size implements lang.Text { n: int = 1, pub fn to_text(self, out: *lang.Sink) { } }")
        set(after "import anti.lang;\npub struct Size { n: int = 1, pub fn to_text(self, out: *lang.Sink) { } }")
        set(body "let s = shelf.Size { }; return s.n;")
    elseif(kind STREQUAL "text_of_a_class")
        # A copy over `T: Text` calls the function, which no text names.
        set(before "import anti.lang;\npub class Size { pub n: int = 1, }")
        set(after "import anti.lang;\npub class Size { pub n: int = 1, concrete fn to_text(self, out: *lang.Sink) { } }")
        set(body "let s = shelf.Size { }; return s.n;")
    elseif(kind STREQUAL "calls_base")
        set(before "pub class Base { pub n: int = 1, pub fn construct(self) { } }\npub class Size inherits Base { pub m: int = 1, pub fn construct(self) { self.super.construct(); } }")
        set(after "pub class Base { pub n: int = 1, pub fn construct(self) { } }\npub class Size inherits Base { pub m: int = 1, pub fn construct(self) { self.m = 1; } }")
        set(body "let s = shelf.Size(); return s.n;")
    elseif(kind STREQUAL "keep")
        set(before "pub class Size { pub n: ?*int = none, pub fn construct(self, n: ?*int) { } }")
        set(after "pub class Size { pub n: ?*int = none, pub fn construct(self, keep n: ?*int) { self.n = n; } }")
        set(body "let s = shelf.Size(none); return size_of(shelf.Size) / size_of(shelf.Size);")
    elseif(kind STREQUAL "implied")
        # `Size()` stands in no text, and the field makes it, by C-3.
        set(before "pub class Size { pub n: int = 1, pub fn construct(self) { self.n = 2; } }")
        set(after "pub class Size { pub n: int = 1, }")
        set(body "let m = Mine { }; return m.s.n;")
    elseif(kind STREQUAL "order")
        set(before "pub struct Size { a: int = 1, b: int = 2, }")
        set(after "pub struct Size { b: int = 2, a: int = 1, }")
        set(body "return s.a;")
    else()
        message(FATAL_ERROR "no kind ${kind}")
    endif()
    set(parameter "")
    set(argument "")
    set(now "${body}")
    if(kind STREQUAL "enum_base")
        set(parameter "s: shelf.Size")
        set(argument "shelf.Size.Low")
        set(now "return 1;")
    endif()
    if(kind STREQUAL "order")
        set(parameter "s: *shelf.Size")
        set(argument "&s")
        set(now "return 1;")
    endif()
    set(constant "")
    if(kind STREQUAL "implied")
        set(constant "class Mine { s: shelf.Size, m: int = 1, }\n\n")
        set(now "return 1;")
    endif()
    if(kind STREQUAL "constant")
        set(constant "const KEPT: int = shelf.Size.Low as int;\n\n")
        set(now "return shelf.Size.Low as int;")
    endif()
    file(WRITE "${WORK}/lib/shelf.anti" "//! A type.\n\n${before}\n")
    library(shelf)
    file(WRITE "${WORK}/lib/user.anti"
         "//! A plain function.\n\nimport lib.shelf;\n\n${constant}/// The value.\npub fn old(${parameter}) -> int { ${body} }\n")
    library(user)
    file(WRITE "${WORK}/lib/shelf.anti" "//! A type.\n\n${after}\n")
    library(shelf)
    set(local "")
    if(kind STREQUAL "order")
        set(local "let s = shelf.Size { };")
    endif()
    file(WRITE "${WORK}/main.anti"
         "import lib.shelf;\nimport lib.user;\n\nfn now() -> int { ${now} }\n\nfn main() -> int { ${local} return user.old(${argument}) * 10 + now(); }\n")
    one_definition("${WORK}/main.anti")
    return()
endif()

if(CASE MATCHES "^folded_(.*)$")
    set(kind "${CMAKE_MATCH_1}")
    # The items of the module, its value that changes from 2 to 1 as `@`,
    # what the user declares, the value of the user and the name that the
    # message gives.
    set(item "/// One.\npub const ONE: int = @;\n")
    set(own "")
    set(value "shelf.ONE")
    set(named ONE)
    set(third "")
    set(later "")
    set(lacks FALSE)
    if(kind STREQUAL "constant")
    elseif(kind STREQUAL "body_constant")
        set(item "/// One.\npub struct Size { n: int = 1, pub const ONE: int = @; }\n")
        set(value "shelf.Size.ONE")
        set(named Size.ONE)
    elseif(kind STREQUAL "generic_constant")
        set(item "/// One.\npub struct Size<T> { n: ?*T = none, pub const ONE: int = @; }\n")
        set(value "shelf.Size<u8>.ONE")
        set(named Size.ONE)
    elseif(kind STREQUAL "third_constant")
        set(third "/// One.\npub const BASE: int = @;\n")
        set(item "import lib.third;\n\n/// One.\npub const ONE: int = third.BASE + 0;\n")
    elseif(kind STREQUAL "own_constant")
        set(own "/// Mine.\npub const MINE: int = shelf.ONE;\n\n")
        set(value "MINE")
    elseif(kind STREQUAL "length")
        set(own "let items: [shelf.ONE]int = [0, 0];\n\n")
        set(value "items.len as int")
    elseif(kind STREQUAL "enum")
        set(own "enum Mine: int { Only = shelf.ONE, }\n\n")
        set(value "Mine.Only as int")
    elseif(kind STREQUAL "case")
        set(own "fn pick(n: int) -> int { switch n { shelf.ONE => { return 2; }, else => { return 1; }, } }\n\n")
        set(value "pick(2)")
    elseif(kind STREQUAL "text")
        set(item "/// One.\npub const ONE: str = \"@\";\n")
        set(value "shelf.ONE[0] as int - 48")
    elseif(kind STREQUAL "field")
        set(own "struct Mine { n: int = shelf.ONE, }\n\n")
        set(value "Mine { }.n")
    elseif(kind STREQUAL "argument")
        set(item "/// One.\npub fn one(n: int = @) -> int { return n; }\n")
        set(value "shelf.one()")
        set(named one)
    elseif(kind STREQUAL "second_argument")
        set(item "/// One.\npub fn one(m: int = 0, n: int = @) -> int { return m + n; }\n")
        set(value "shelf.one(0)")
        set(named one)
    elseif(kind STREQUAL "argument_constant")
        string(APPEND item "\n/// One.\npub fn one(n: int = ONE) -> int { return n; }\n")
        set(value "shelf.one()")
        set(named one)
    elseif(kind STREQUAL "method_argument")
        set(item "/// One.\npub struct Size { n: int = 0, pub fn one(self, n: int = @) -> int { return self.n + n; } }\n")
        set(value "shelf.Size { }.one()")
        set(named Size.one)
    elseif(kind STREQUAL "hook_argument")
        set(item "/// One.\npub struct Size { n: int = 0, pub operator fn index(self, n: int = @) -> int { return self.n + n; } }\n")
        set(value "shelf.Size { }.index()")
        set(named Size.index)
    elseif(kind MATCHES "^(gone|private)_(constant|body_constant|argument)$")
        # The later file lacks the item, or keeps it for its own module.
        set(form "${CMAKE_MATCH_1}")
        set(lacks TRUE)
        if(kind MATCHES "_body_constant$")
            set(item "/// One.\npub struct Size { n: int = 1, pub const ONE: int = 1; }\n")
            set(value "shelf.Size.ONE")
            set(named Size.ONE)
            set(what "pub const ONE: int = 1;")
        elseif(kind MATCHES "_constant$")
            set(what "pub const ONE: int = 1;")
            set(item "/// One.\n${what}\n")
        else()
            set(what "pub fn one(n: int = 1) -> int { return n; }")
            set(item "/// One.\n${what}\n")
            set(value "shelf.one()")
            set(named one)
        endif()
        if(form STREQUAL "gone")
            string(REPLACE "${what}" "" later "${item}")
            string(REPLACE "/// One.\n\n" "/// Two.\npub const TWO: int = 2;\n" later "${later}")
        else()
            string(REPLACE "${what}" "PRIVATE" later "${item}")
            string(REPLACE "pub " "" what "${what}")
            string(REPLACE "PRIVATE" "${what}" later "${later}")
        endif()
    elseif(kind STREQUAL "construct_argument")
        set(item "/// One.\npub class Size { pub n: int = 0, pub fn construct(self, n: int = @) { self.n = n; } }\n")
        set(own "fn made() -> int { let s = shelf.Size(); return s.n; }\n\n")
        set(value "made()")
        set(named Size.construct)
    elseif(kind MATCHES "^(super|alloc)_construct_argument$")
        set(item "/// One.\npub class Size { pub n: int = 0, pub fn construct(self, a: int, n: int = @) { self.n = n; } }\n")
        if(kind MATCHES "^super")
            set(own "class Mine inherits shelf.Size { fn construct(self, a: int) { self.super.construct(a); } }\n\nfn made() -> int { let s = Mine(1); return s.n; }\n\n")
        else()
            set(own "fn made() -> int { let s = alloc shelf.Size(1); return s.n; }\n\n")
        endif()
        set(value "made()")
        set(named Size.construct)
    elseif(kind MATCHES "^omitted_(.*)$")
        # The user names the function alone, whose default is a value of
        # the type that changes.
        set(form "${CMAKE_MATCH_1}")
        set(item "/// S.\npub struct Size { a: int = 1, b: int = 2, }\n\n/// One.\npub fn one(s: Size = Size { }) -> int { return s.a * 10 + s.b; }\n")
        set(value "shelf.one()")
        set(named Size)
        if(form STREQUAL "order")
            string(REPLACE "a: int = 1, b: int = 2," "b: int = 2, a: int = 1,"
                   later "${item}")
        elseif(form STREQUAL "added")
            string(REPLACE "b: int = 2," "b: int = 2, c: int = 3," later
                   "${item}")
        elseif(form STREQUAL "removed")
            string(REPLACE "b: int = 2," "" later "${item}")
            string(REPLACE " + s.b" "" later "${later}")
        elseif(form STREQUAL "enum")
            set(item "/// S.\npub enum Size { A = 1, B = 2, }\n\n/// One.\npub fn one(s: Size = Size.B) -> int { return s as int; }\n")
            string(REPLACE "A = 1, B = 2" "A = 2, B = 1" later "${item}")
        else()
            message(FATAL_ERROR "no form ${form}")
        endif()
    else()
        message(FATAL_ERROR "no kind ${kind}")
    endif()
    foreach(number 2 1)
        if(number EQUAL 1 AND NOT later STREQUAL "")
            set(item "${later}")
        endif()
        if(NOT third STREQUAL "")
            string(REPLACE "@" "${number}" text "${third}")
            file(WRITE "${WORK}/lib/third.anti" "//! A value.\n\n${text}")
            library(third)
        endif()
        string(REPLACE "@" "${number}" text "${item}")
        file(WRITE "${WORK}/lib/shelf.anti" "//! A value.\n\n${text}")
        library(shelf)
        if(number EQUAL 2)
            file(WRITE "${WORK}/lib/user.anti"
                 "//! A plain function.\n\nimport lib.shelf;\n\n${own}/// The value.\npub fn old() -> int { return ${value}; }\n")
            library(user)
        endif()
    endforeach()
    file(WRITE "${WORK}/main.anti"
         "import lib.user;\n\nfn main() -> int { return user.old(); }\n")
    antic_run(status out err COMMAND "${WORK}/main.anti" -I "${WORK}"
              --runtime "${RUNTIME}" -o "${WORK}/main${exe}")
    if(lacks)
        set(needs "needs constant `lib.shelf.")
        if(kind MATCHES "_argument$")
            set(needs "needs function `lib.shelf.")
        endif()
        string(FIND "${err}" "user.antl` ${needs}${named}`" at)
        if(NOT status STREQUAL "1" OR at EQUAL -1)
            message(FATAL_ERROR "antic ended with ${status} and does not say "
                                "what the file lacks:\n${out}${err}")
        endif()
        return()
    endif()
    if(NOT status STREQUAL "1" OR NOT err MATCHES
       "user[.]antl` was built against another `lib[.]shelf[.]${named}`, so two versions of `${named}` reach this program[.]")
        message(FATAL_ERROR "antic ended with ${status} and does not refuse "
                            "the old value of `${named}`:\n${out}${err}")
    endif()
    return()
endif()

if(CASE MATCHES "^harmless_(.*)$")
    set(kind "${CMAKE_MATCH_1}")
    set(size "/// A size.\npub class Size\n{\n\tpub n: int = 1,\n\n\tfn destruct(self)\n\t{\n\t}\n\n\t/// The size and more.\n\tpub fn more(self, by: int) -> int\n\t{\n\t\treturn self.n + by - 1;\n\t}\n}\n")
    set(other "/// Another.\npub struct Other\n{\n\tm: int = 1,\n}\n")
    set(before "${size}\n${other}")
    set(after "${before}")
    if(kind STREQUAL "function")
        set(after "${before}\n/// One more.\npub fn added() -> int\n{\n\treturn 1;\n}\n")
    elseif(kind STREQUAL "parameter")
        string(REPLACE "by: int" "extra: int" after "${after}")
        string(REPLACE "+ by" "+ extra" after "${after}")
    elseif(kind STREQUAL "body")
        string(REPLACE "self.n + by - 1" "by + self.n - 1" after "${after}")
    elseif(kind STREQUAL "comment")
        string(REPLACE "/// A size." "/// A size\n/// of a thing." after
               "${after}")
        string(APPEND after "\n// Below.\n")
    elseif(kind STREQUAL "declarations")
        set(after "${other}\n${size}")
    elseif(kind STREQUAL "length_order")
        # The fields of the class are declared before those of the type its
        # length needs, and after them.
        string(REPLACE "n: int = 1," "n: int = 1,\n\tpub parts: [PARTS[0].m]int = [1; 1]," size "${size}")
        set(parts "const PARTS: [1]Other = [Other { }];\n")
        set(before "${size}\n${other}\n${parts}")
        set(after "${parts}\n${other}\n${size}")
    elseif(kind STREQUAL "constant")
        string(APPEND before "\n/// Another.\npub const OTHER: int = 2;\n")
        string(REPLACE "OTHER: int = 2" "OTHER: int = 1" after "${before}")
    elseif(kind STREQUAL "body_constant")
        string(REPLACE "1,\n\n" "1,\n\n\tpub const OTHER: int = 2;\n\n" before
               "${before}")
        string(REPLACE "OTHER: int = 2" "OTHER: int = 1" after "${before}")
    elseif(kind STREQUAL "argument")
        string(REPLACE "by: int" "by: int = 2" before "${before}")
        string(REPLACE "by: int = 2" "by: int = 1" after "${before}")
    elseif(kind STREQUAL "earlier_argument")
        string(REPLACE "by: int" "by: int = 2, last: int = 0" before
               "${before}")
        string(REPLACE "by: int = 2" "by: int = 1" after "${before}")
    elseif(kind STREQUAL "unnamed")
        string(REPLACE "m: int = 1" "m: int = 2" after "${after}")
    else()
        message(FATAL_ERROR "no kind ${kind}")
    endif()
    if(after STREQUAL before)
        message(FATAL_ERROR "the kind ${kind} changes nothing")
    endif()
    file(WRITE "${WORK}/lib/shelf.anti" "//! A type.\n\n${before}")
    library(shelf)
    file(WRITE "${WORK}/lib/user.anti"
         "//! A plain function.\n\nimport lib.shelf;\n\n/// The value.\npub fn old() -> int { let s = shelf.Size { }; return s.more(1); }\n")
    library(user)
    file(WRITE "${WORK}/lib/shelf.anti" "//! A type.\n\n${after}")
    library(shelf)
    file(WRITE "${WORK}/main.anti"
         "import lib.shelf;\nimport lib.user;\n\nfn main() -> int { let s = shelf.Size { }; return user.old() - s.n; }\n")
    antic_build(-I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/main${exe}" "${WORK}/main.anti")
    tool_run("the program" "${WORK}/main${exe}")
    return()
endif()

if(CASE STREQUAL "argument_object")
    set(suffix ".o")
    if("${TARGET}" MATCHES "^windows-")
        set(suffix ".obj")
    endif()
    file(WRITE "${WORK}/lib/size.anti"
         "//! A generic.\n\n/// The size.\npub fn words<T>() -> int { return size_of(T) / 8; }\n")
    library(size)
    file(WRITE "${WORK}/lib/shelf.anti"
         "//! A type.\n\npub struct Size { n: int = 1, m: int = 1, }\n")
    library(shelf)
    file(WRITE "${WORK}/lib/user.anti"
         "//! A copy.\n\nimport lib.shelf;\nimport lib.size;\n\n/// The size.\npub fn old() -> int { return size.words<shelf.Size>(); }\n")
    library(user)
    antic_build(--dev -I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/user" "${WORK}/lib/user.anti")
    file(WRITE "${WORK}/lib/shelf.anti"
         "//! A type.\n\npub struct Size { n: int = 1, }\n")
    library(shelf)
    foreach(module size shelf)
        antic_build(--dev -I "${WORK}" --runtime "${RUNTIME}"
                    -o "${WORK}/${module}" "${WORK}/lib/${module}.antl")
    endforeach()
    file(WRITE "${WORK}/main.anti"
         "import lib.shelf;\nimport lib.size;\nimport lib.user;\n\nfn main() -> int { return user.old() * 10 + size.words<shelf.Size>(); }\n")
    one_definition(--dev "${WORK}/main.anti" "${WORK}/user${suffix}"
                   "${WORK}/size${suffix}" "${WORK}/shelf${suffix}")
    return()
endif()

if(CASE STREQUAL "argument_hook")
    file(WRITE "${WORK}/lib/size.anti"
         "//! A generic.\n\n/// Whether two are equal.\npub fn same<T: eq>(x: *T, y: *T) -> bool { return *x == *y; }\n")
    library(size)
    set(fields "n: int = 1, m: int = 1,")
    file(WRITE "${WORK}/lib/shelf.anti"
         "//! A type.\n\npub struct Size { ${fields} }\n")
    library(shelf)
    set(equal "let a = shelf.Size { }; let b = shelf.Size { m: 2 }; if size.same<shelf.Size>(&a, &b) { return 1; } return 0;")
    file(WRITE "${WORK}/lib/user.anti"
         "//! A copy.\n\nimport lib.shelf;\nimport lib.size;\n\n/// Whether two are equal.\npub fn old() -> int { ${equal} }\n")
    library(user)
    file(WRITE "${WORK}/lib/shelf.anti"
         "//! A type.\n\npub struct Size { ${fields} operator fn eq(self, o: Size) -> bool { return self.n == o.n; } }\n")
    library(shelf)
    file(WRITE "${WORK}/main.anti"
         "import lib.shelf;\nimport lib.size;\nimport lib.user;\n\nfn now() -> int { ${equal} }\n\nfn main() -> int { return user.old() * 10 + now(); }\n")
    one_definition("${WORK}/main.anti")
    return()
endif()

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
elseif(CASE STREQUAL "one_definition")
    set(suffix ".o")
    if("${TARGET}" MATCHES "^windows-")
        set(suffix ".obj")
    endif()
    file(COPY "${CMAKE_CURRENT_LIST_DIR}/../modules/copy_definitions/com"
         DESTINATION "${WORK}")
    set(module "${WORK}/com/example/rich")
    antic_build(-c -I "${WORK}" --runtime "${RUNTIME}"
                -o "${module}.antl" "${module}.anti")
    antic_build(--dev -I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/source" "${module}.anti")
    antic_build(--dev -I "${WORK}" --runtime "${RUNTIME}"
                -o "${WORK}/library" "${module}.antl")
    foreach(object source library)
        symbols_of(${object} "${WORK}/${object}${suffix}" "[$][$]")
    endforeach()
    if(source STREQUAL "" OR NOT source STREQUAL library)
        message(FATAL_ERROR "the source names the copies `${source}` and the "
                            "library file `${library}`")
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
	json.write(&out, &b);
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
                         "readers.Box<int>.trace\nreaders.Box<int>\n{\"$type\": \"readers.Box<int>\", \"value\": 3}\n"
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
