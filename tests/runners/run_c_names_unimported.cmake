# A project whose modules do not all import each other. [P-11]
# One module exports a function with the name of a C function, and another
# imports the module that calls that function: `read` of raylib, and `ferror` of
# `anti.fs`. A module compiles beside one it does not import. A program holds
# the exported functions of every module it is linked with, since C may call
# them, and the other modules that it reaches by its imports. So it is refused
# where it reaches the caller, in one step or in two, and builds and runs where
# it does not. Run with cmake -P and these values:
#   ANTIC    the antic executable
#   ANTI     the anti executable
#   RUNTIME  the runtime archive
#   TOOL     antic, with every library file on the command line, or anti
#   MODE     dev or release. antic links in release mode, and compiles the
#            object of each module in dev mode
#   WORK     a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")

# Run the command, which exits with the status and says ERR, or nothing of an
# error where that is empty.
function(expect case status err)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${project}"
        RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE text
        ENCODING NONE)
    if(NOT code EQUAL status)
        message(FATAL_ERROR "${case}: ended with ${code}\n${out}${text}")
    endif()
    string(FIND "${text}" "${err}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${case}: expected ${err}\ngot ${text}")
    endif()
endfunction()

# Build the program <name> of the modules <function>, the exporter, <caller>,
# which imports the calling module, and <over>, which imports <caller>. imports
# are the modules that main imports. error is the refusal, or empty.
function(build name function caller_import caller_use imports error)
    set(project "${WORK}/${name}")
    set(source "${project}/src/com/ex")
    write_bytes("${project}/anti.toml"
        "[package]\nname = \"com.ex.app\"\nversion = \"0.1.0\"\n")
    write_bytes("${source}/exporter.anti"
        "import anti.c;\n\nexport fn ${function}(x: c.int) -> c.int\n{\n\treturn x + 1;\n}\n")
    write_bytes("${source}/caller.anti"
        "${caller_import}\n\npub fn use_it() -> bool\n{\n\t${caller_use}\n}\n")
    write_bytes("${source}/over.anti"
        "import com.ex.caller;\n\npub fn use_it() -> bool\n{\n\treturn caller.use_it();\n}\n")
    set(lines "import anti.io;\n")
    set(value "")
    foreach(module IN LISTS imports)
        string(APPEND lines "import com.ex.${module};\n")
        if(module STREQUAL "exporter")
            string(APPEND value " {exporter.${function}(1)}")
        else()
            string(APPEND value " {${module}.use_it()}")
        endif()
    endforeach()
    write_bytes("${source}/app.anti"
        "${lines}\nfn main() -> int\n{\n\tio.println(f\"${name}${value}\");\n\treturn 0;\n}\n")
    set(status 0)
    if(NOT error STREQUAL "")
        set(status 1)
        set(error "app.anti: `export fn ${function}` in module `com.ex.exporter` ${error}")
    endif()
    if(TOOL STREQUAL "anti")
        set(mode "")
        if(MODE STREQUAL "release")
            set(mode --release)
        endif()
        expect("${name}" ${status} "${error}" "${ANTI}" build ${mode}
               --runtime "${RUNTIME}")
        file(GLOB program "${project}/build/*/${MODE}/app"
             "${project}/build/*/${MODE}/app.exe")
    else()
        # Each module compiles with the files of those before it, which it
        # does not all import.
        set(files "")
        foreach(module exporter caller over)
            set(file "${project}/${module}.antl")
            expect("${name} ${module}" 0 "" "${ANTIC}" --runtime "${RUNTIME}"
                   -c -I src -o "${file}" "${source}/${module}.anti" ${files})
            list(APPEND files "${file}")
        endforeach()
        set(program "${project}/app")
        if(MODE STREQUAL "dev")
            foreach(module exporter caller over)
                set(rest ${files})
                list(REMOVE_ITEM rest "${project}/${module}.antl")
                expect("${name} object of ${module}" 0 "" "${ANTIC}"
                       --runtime "${RUNTIME}" --dev -o "${project}/${module}"
                       "${project}/${module}.antl" ${rest})
            endforeach()
        endif()
        expect("${name}" ${status} "${error}" "${ANTIC}" --runtime "${RUNTIME}"
               -I src -o "${program}" "${source}/app.anti" ${files})
    endif()
    if(NOT error STREQUAL "")
        return()
    endif()
    string(REPLACE "{exporter.${function}(1)}" "2" value "${value}")
    string(REGEX REPLACE "{[a-z]+.use_it\\(\\)}" "false" value "${value}")
    program_expect("${name}" COMMAND "${program}" OUT "${name}${value}\n")
endfunction()

set(raylib_error "has the name of a C function that raylib uses, and module `anti.raylib` links it")
set(fs_error "has the name of a C function that module `anti.fs` uses")

function(cases name function import use error)
    build(${name}_neither ${function} "${import}" "${use}" "" "")
    build(${name}_exporter ${function} "${import}" "${use}" "exporter" "")
    build(${name}_caller ${function} "${import}" "${use}" "caller" "${error}")
    build(${name}_both ${function} "${import}" "${use}" "exporter;caller"
          "${error}")
    build(${name}_two_steps ${function} "${import}" "${use}"
          "exporter;over" "${error}")
endfunction()
cases(raylib read "import anti.raylib as rl;" "return rl.IsWindowReady();"
      "${raylib_error}")
cases(fs ferror "import anti.fs;"
      "let b = fs.read_file(\"none\") catch { return false; }; delete(b); return true;"
      "${fs_error}")
# The start of a program compiles the patterns of every module it is linked
# with, so PCRE2 runs without an import of the module that writes one.
build(pcre2_neither toupper "" "return re\"a\".find(\"a\") != none;" ""
      "has the name of a C function that PCRE2 uses, and module `anti.regex` links it")

# Two modules with one symbol. Each compiles beside the other, and so does a
# module that imports neither. The program would hold both.
set(project "${WORK}/one_symbol")
set(files "")
foreach(module one two)
    write_bytes("${project}/src/com/ex/${module}.anti"
        "import anti.c;\n\nexport fn draw(x: c.int) -> c.int\n{\n\treturn x;\n}\n")
endforeach()
write_bytes("${project}/src/com/ex/three.anti"
    "pub fn three() -> int\n{\n\treturn 3;\n}\n")
write_bytes("${project}/src/com/ex/app.anti"
    "fn main() -> int\n{\n\treturn 0;\n}\n")
if(TOOL STREQUAL "antic")
    foreach(module one two three)
        expect("one symbol ${module}" 0 "" "${ANTIC}" --runtime "${RUNTIME}"
               -c -I src -o "${project}/${module}.antl"
               src/com/ex/${module}.anti ${files})
        list(APPEND files "${project}/${module}.antl")
    endforeach()
    expect("one symbol in a program" 1
           "`draw` in module `com.ex.two` has the symbol of" "${ANTIC}"
           --runtime "${RUNTIME}" -I src -o "${project}/app"
           src/com/ex/app.anti ${files})
endif()
