# Drive `anti build` over a project that takes its dependency from a path
# and from a `file://` repository, and over a library for C. Run with
# cmake -P and these values:
#   ANTI     the anti executable
#   RUNTIME  the runtime archive
#   LLVM_AR  the archiver of a static library
#   FIXTURE  the directory that holds units/ and consumer/
#   HOST     the target name of this host
#   WORK     a directory this run writes into
#
# It covers the two shapes of `[dependencies]` in docs/tooling.md, the
# library files a library project writes, the repository layout and the
# lock file that names a version and its digest. [TOOL-2] [TOOL-3]

# The file:// URL of a directory: file:///tmp/repo, and file:///C:/repo
# for a Windows path, whose drive follows the third slash.

cmake_minimum_required(VERSION 3.21)

function(file_url path out)
    if(path MATCHES "^/")
        set(${out} "file://${path}" PARENT_SCOPE)
    else()
        set(${out} "file:///${path}" PARENT_SCOPE)
    endif()
endfunction()

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(COPY "${FIXTURE}/units" "${FIXTURE}/consumer" DESTINATION "${WORK}")

function(run_anti where out_status out_text)
    anti_run(status out err "${where}" ${ARGN})
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_text} "${out}${err}" PARENT_SCOPE)
endfunction()

function(build what where)
    run_anti("${where}" status text ${ARGN} --runtime "${RUNTIME}"
             --llvm-ar "${LLVM_AR}")
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "${what} failed with ${status}\n${text}")
    endif()
endfunction()

# A project without `main` is a library project, whose build writes the
# library file of each of its modules.
build("the library project" "${WORK}/units" build)
set(library "${WORK}/units/dist/${HOST}/dev/com/example/units.antl")
if(NOT EXISTS "${library}")
    message(FATAL_ERROR "the library project wrote no ${library}")
endif()

# A dependency of a path names a project, which is built first.
build("the consumer of a path" "${WORK}/consumer" build)
set(program "${WORK}/consumer/dist/${HOST}/dev/consumer")
program_expect("the consumer" COMMAND "${program}" STATUS 8
               OUT "consumer\n")
file(READ "${WORK}/consumer/anti.lock" lock)
if(NOT lock MATCHES "com.example.units")
    message(FATAL_ERROR "the lock file names no dependency:\n${lock}")
endif()

# A path may name a directory of library files, whose module path is the
# one the header of each file names. M339 of the audit: the resolver took
# it from the place of the file, so a file under another name gave the
# lock file a module that a dev build, which reads the header, did not
# name.
file(MAKE_DIRECTORY "${WORK}/flat")
file(COPY_FILE "${library}" "${WORK}/flat/units.antl")
file(COPY "${WORK}/consumer/" DESTINATION "${WORK}/flat-consumer"
     PATTERN "dist" EXCLUDE PATTERN "build" EXCLUDE
     PATTERN "anti.lock" EXCLUDE)
file(READ "${WORK}/flat-consumer/anti.toml" manifest)
string(REPLACE "../units" "../flat" manifest "${manifest}")
file(WRITE "${WORK}/flat-consumer/anti.toml" "${manifest}")
build("the consumer of a directory of library files"
      "${WORK}/flat-consumer" build)
program_expect("the consumer of a directory of library files"
               COMMAND "${WORK}/flat-consumer/dist/${HOST}/dev/consumer"
               STATUS 8 OUT "consumer\n")
file(READ "${WORK}/flat-consumer/anti.lock" lock)
if(NOT lock MATCHES "{ path = \"com\\.example\\.units\", sha256")
    message(FATAL_ERROR "the lock file names another module than the "
                        "header of its file:\n${lock}")
endif()
# Two files of the directory whose headers name one module are refused,
# since a build would take one of the two.
file(COPY_FILE "${library}" "${WORK}/flat/twice.antl")
file(REMOVE "${WORK}/flat-consumer/anti.lock")
run_anti("${WORK}/flat-consumer" status text build --runtime "${RUNTIME}"
         --llvm-ar "${LLVM_AR}")
set(expected "anti: ./../flat/twice.antl and ./../flat/units.antl both hold the module com.example.units\n")
if(status EQUAL 0 OR NOT text STREQUAL expected)
    message(FATAL_ERROR "two files of one module gave ${status}:\n${text}")
endif()
file(REMOVE "${WORK}/flat/twice.antl")

# The same package from a repository, which is a URL prefix over static
# files. The index names every version with the digest of each module.
set(repo "${WORK}/repo/com.example.units")
file(MAKE_DIRECTORY "${repo}/1.2.0")
file(COPY "${library}" DESTINATION "${repo}/1.2.0")
file(RENAME "${repo}/1.2.0/units.antl" "${repo}/1.2.0/com.example.units.antl")
file(SHA256 "${repo}/1.2.0/com.example.units.antl" digest)
file(WRITE "${repo}/index.toml"
     "name = \"com.example.units\"\n"
     "revision = 1\n"
     "\n"
     "[[version]]\n"
     "version = \"1.1.0\"\n"
     "yanked = true\n"
     "modules = [{ path = \"com.example.units\", sha256 = \"${digest}\" }]\n"
     "dependencies = []\n"
     "\n"
     "[[version]]\n"
     "version = \"1.2.0\"\n"
     "modules = [{ path = \"com.example.units\", sha256 = \"${digest}\" }]\n"
     "dependencies = []\n")
file(REMOVE_RECURSE "${WORK}/fetched")
file(COPY "${FIXTURE}/consumer" DESTINATION "${WORK}/fetched")
file_url("${WORK}/repo" repo_url)
file(WRITE "${WORK}/fetched/consumer/anti.toml"
     "[package]\n"
     "name = \"com.example.consumer\"\n"
     "version = \"0.1.0\"\n"
     "\n"
     "[repositories]\n"
     "local = \"${repo_url}\"\n"
     "\n"
     "[dependencies]\n"
     "\"com.example.units\" = { version = \"1.2.0\", repo = \"local\" }\n")
build("the consumer of a repository" "${WORK}/fetched/consumer" build)
program_expect("the fetched consumer"
               COMMAND "${WORK}/fetched/consumer/dist/${HOST}/dev/consumer"
               STATUS 8 OUT "consumer\n")
file(READ "${WORK}/fetched/consumer/anti.lock" lock)
if(NOT lock MATCHES "${digest}" OR NOT lock MATCHES "file://")
    message(FATAL_ERROR "the lock file names no repository and digest:\n${lock}")
endif()

# S34 of the second audit. The stamp beside a cached index says when it was
# last checked. A stamp far below 0 overflowed `now - then` and passed for one
# written within the hour, so the index stayed as cached. It is refused now,
# and the build fetches the index again. The names of the index and its stamp
# are REPO_INDEX_FILE and REPO_STAMP_SUFFIX of src/anti/repo.c.
file(GLOB_RECURSE stamps "${WORK}/cache/*/index.toml.checked")
list(LENGTH stamps stamp_count)
if(NOT stamp_count EQUAL 1)
    message(FATAL_ERROR "the cache holds ${stamp_count} stamps: ${stamps}")
endif()
file(WRITE "${stamps}" "-9223372036000000000\n")
file(READ "${repo}/index.toml" index)
string(REPLACE "revision = 1" "revision = 2" index "${index}")
file(WRITE "${repo}/index.toml" "${index}")
file(WRITE "${WORK}/fetched/consumer/anti.lock" "version = 1\n")
build("the build after a damaged stamp" "${WORK}/fetched/consumer" build)
string(REGEX REPLACE "\\.checked$" "" cached "${stamps}")
file(READ "${cached}" index)
if(NOT index MATCHES "revision = 2")
    message(FATAL_ERROR "a stamp below 0 kept the cached index:\n${index}")
endif()
# An empty stamp, one that no 64 bits hold and one after the present time
# are no stamps either, and each build fetches the index again.
set(revision 2)
foreach(stamp "" "99999999999999999999" "9000000000000000000")
    math(EXPR revision "${revision} + 1")
    file(WRITE "${stamps}" "${stamp}")
    file(READ "${repo}/index.toml" index)
    string(REGEX REPLACE "revision = [0-9]+" "revision = ${revision}" index
           "${index}")
    file(WRITE "${repo}/index.toml" "${index}")
    file(WRITE "${WORK}/fetched/consumer/anti.lock" "version = 1\n")
    build("the build after the stamp '${stamp}'" "${WORK}/fetched/consumer"
          build)
    file(READ "${cached}" index)
    if(NOT index MATCHES "revision = ${revision}")
        message(FATAL_ERROR "the stamp '${stamp}' kept the cached index:\n"
                            "${index}")
    endif()
endforeach()
# --offline reads the cached index whatever its stamp says, so a stamp of
# 1970 and a new revision in the repository leave it as it was.
file(WRITE "${stamps}" "0\n")
file(READ "${repo}/index.toml" index)
string(REGEX REPLACE "revision = [0-9]+" "revision = 9" index "${index}")
file(WRITE "${repo}/index.toml" "${index}")
file(WRITE "${WORK}/fetched/consumer/anti.lock" "version = 1\n")
build("the offline build over the cached index" "${WORK}/fetched/consumer"
      build --offline)
file(READ "${cached}" index)
if(NOT index MATCHES "revision = ${revision}")
    message(FATAL_ERROR "the offline build fetched the index again:\n"
                        "${index}")
endif()

# The second build reads the lock file and contacts no repository, which
# --offline proves.
build("the offline build" "${WORK}/fetched/consumer" build --offline)

# A constraint that no version of the index satisfies is refused, and a
# yanked version is no answer to one.
file(WRITE "${WORK}/fetched/consumer/anti.lock" "version = 1\n")
file(APPEND "${WORK}/fetched/consumer/anti.toml" "")
file(READ "${WORK}/fetched/consumer/anti.toml" manifest)
string(REPLACE "version = \"1.2.0\", repo" "version = \"=1.1.0\", repo"
       manifest "${manifest}")
file(WRITE "${WORK}/fetched/consumer/anti.toml" "${manifest}")
run_anti("${WORK}/fetched/consumer" status text build --runtime "${RUNTIME}"
         --llvm-ar "${LLVM_AR}")
if(status EQUAL 0 OR NOT text MATCHES "satisfies every constraint")
    message(FATAL_ERROR "the yanked version answered the constraint: ${text}")
endif()

# A library for C: the archive or the shared library, and the header
# beside it. [P-11]
build("the static library" "${WORK}/units" build --lib static)
if(NOT EXISTS "${WORK}/units/dist/${HOST}/dev/libunits.a" AND
   NOT EXISTS "${WORK}/units/dist/${HOST}/dev/units.lib")
    message(FATAL_ERROR "--lib static wrote no archive")
endif()
if(NOT EXISTS "${WORK}/units/dist/${HOST}/dev/units.h")
    message(FATAL_ERROR "--lib static wrote no header")
endif()
# The header of the archive goes first, so the one checked is written anew.
file(REMOVE_RECURSE "${WORK}/units/dist")
build("the shared library" "${WORK}/units" build --lib shared)
set(shared "")
foreach(name libunits.dylib libunits.so units.dll)
    if(EXISTS "${WORK}/units/dist/${HOST}/dev/${name}")
        set(shared "${name}")
    endif()
endforeach()
if(shared STREQUAL "")
    message(FATAL_ERROR "--lib shared wrote no library")
endif()
if(NOT EXISTS "${WORK}/units/dist/${HOST}/dev/units.h")
    message(FATAL_ERROR "--lib shared wrote no header")
endif()
