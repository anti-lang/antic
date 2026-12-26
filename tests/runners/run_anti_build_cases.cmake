# Drive `anti build` over one case of what it delivers and caches. Run with
# cmake -P and these values:
#   ANTI     the anti executable
#   CASE     the case
#   RUNTIME  the runtime archive
#   FIXTURES the directory tests/
#   HOST     the target name of this host
#   OTHER    a target name that is not this host's
#   WORK     a directory this run writes into
#
# The cases, each a defect of docs/audit/anti-tool.md:
#   windows_import_library  dist/ of a Windows DLL holds the import library
#                           a C program links against (defect 4)
#   path_target             a path dependency whose manifest names another
#                           default target is built for the host, where
#                           its consumer reads it (defect 2)
#   path_target_cpu         and a build for a target of the other processor
#                           with --cpu builds it at the level of the host
#                           (T144)
#   redirect_to_http        a redirect of an https:// repository to plain
#                           http:// of another host is refused (defect 11)
#   redirect_followed       and one to https:// is followed [TOOL-2]
#   redirect_to_loopback    and one to http:// of 127.0.0.1 as well
#   redirect_loop           and a server that redirects to itself is left
#                           after ten redirects
#   index_unchanged         an index checked again after the hour, which
#                           the server answers as unchanged by its entity
#                           tag, stays in the cache as it was
#   index_absent            an index the server does not hold gives the
#                           repository no version of the package
#   index_gone              and one the server answers with 410 as gone
#   lock_dropped            a package of the lock file that the manifest no
#                           longer reaches leaves the graph, the lock file
#                           and the notice, and is not fetched (defect 9)
#   cache_strip_docs        the cached library file of a build without
#                           --strip-docs is written again with it (defect 1)
#   cache_version           a new version of the manifest reaches the
#                           cached library file (defect 1)
#   cache_license           and a new licence identifier (defect 1)
#   cache_license_text      and a new text of the licence file (defect 1)
#   cache_attribution       and a new attribution line (defect 1)
#   cache_dependency        and a new dependency (defect 1)
#   cache_import_checked    a module is checked again when a module it
#                           imports changed its interface (defect 10,
#                           decision 15 of "Decisions of 2026-10-11")
#   cache_import_layout     and its object follows the new layout of a
#                           struct of that module (defect 10)
#   two_versions_of_a_generic  two library files that name two digests of
#                           one generic are refused
#   two_versions_of_a_private_function  and so are two that differ in a
#                           private function of the generic alone
#   new_project_without_a_warning  the project that `anti new` writes
#                           builds, runs and tests with no warning
#   guide_program           chapter 29 of the guide, followed from top to
#                           bottom: each file, each change and each command
#                           of the page, whose output is that of the page
#   lock_path_moved         the lock file names the new path of a
#                           dependency whose library holds the same
#                           digest (T298)
#   lock_package_without_a_version  a package of the lock file without
#                           its version reads the lock as none, and the
#                           build writes it again (T299)
#   lock_package_without_a_name     a package without its name
#                           (T299)
#   lock_module_without_a_digest    and a module without its digest
#                           (T299). Each gives a line that names the key
#                           it lacks, by G of "Answers of 2026-11-19"
#   path_chain_mixed        a project of a path whose manifest names a
#                           dependency of a repository and one of an
#                           absolute path

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

foreach(value ANTI CASE RUNTIME FIXTURES HOST WORK)
    if(NOT DEFINED ${value})
        message(FATAL_ERROR "${value} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

set(tools --runtime "${RUNTIME}")
set(exe "")
if(HOST MATCHES "^windows-")
    set(exe ".exe")
endif()

# A project at directory with the manifest text after its [package]
# lines, and one module of path module whose text is source.
function(write_project directory name manifest module source)
    file(WRITE "${directory}/anti.toml"
         "[package]\nname = \"${name}\"\nversion = \"1.0.0\"\n${manifest}")
    string(REPLACE "." "/" file "${module}")
    file(WRITE "${directory}/src/${file}.anti" "${source}")
endfunction()

# Run anti in a directory. The cache of the repositories is the user's,
# so the run names its own. ENV names more of the environment.
function(anti directory out_status out_text)
    cmake_parse_arguments(PARSE_ARGV 3 run "" "" "ENV")
    anti_run(status out err "${directory}" ENV ${run_ENV}
             COMMAND ${run_UNPARSED_ARGUMENTS})
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_text} "${out}${err}" PARENT_SCOPE)
endfunction()

# Run anti in a directory, and stop unless it ends with 0.
function(anti_passes what directory)
    anti("${directory}" status text ${ARGN})
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${what} ended with ${status}\n${text}")
    endif()
    set(anti_text "${text}" PARENT_SCOPE)
endfunction()

if(CASE STREQUAL "windows_import_library")
    file(COPY "${FIXTURES}/anti-build/shapes" DESTINATION "${WORK}")
    set(project "${WORK}/shapes")
    anti_passes("anti build --lib shared" "${project}" build --lib shared
                --target windows-x86_64 ${tools})
    set(dist "${project}/dist/windows-x86_64/dev")
    if(NOT EXISTS "${project}/build/windows-x86_64/dev/shapes.lib")
        message(FATAL_ERROR "the link wrote no import library shapes.lib")
    endif()
    file(GLOB found RELATIVE "${dist}" "${dist}/*")
    foreach(file shapes.dll shapes.h shapes.lib)
        if(NOT EXISTS "${dist}/${file}")
            message(FATAL_ERROR "dist/ of a Windows DLL holds no ${file}. It "
                                "holds: ${found}")
        endif()
    endforeach()
    return()
endif()

if(CASE STREQUAL "path_target")
    string(CONCAT dep_source
           "//! A library whose project builds for another target.\n\n"
           "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    string(CONCAT app_source
           "//! A program over the library of a path.\n\n"
           "import com.example.dep;\n\n"
           "fn main() -> int\n{\n\treturn dep.one();\n}\n")
    write_project("${WORK}/dep" "com.example.dep"
                  "\n[targets]\ndefault = [\"${OTHER}\"]\n"
                  "com.example.dep" "${dep_source}")
    write_project("${WORK}/app" "com.example.app"
                  "\n[dependencies]\n\"com.example.dep\" = { path = \"../dep\" }\n"
                  "com.example.app" "${app_source}")
    anti_passes("the build of the consumer" "${WORK}/app" build ${tools})
    if(NOT EXISTS "${WORK}/dep/dist/${HOST}/dev/com/example/dep.antl")
        message(FATAL_ERROR "the dependency was not built for the host")
    endif()
    program_expect("the program" COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 1 OUT "")
    return()
endif()

# DESIGN: the consumer is a library project, which links nothing, so the
# case needs no sysroot of the other target.
if(CASE STREQUAL "path_target_cpu")
    if(OTHER MATCHES "x86_64$")
        set(level v1)
    else()
        set(level armv8.0)
    endif()
    string(CONCAT dep_source
           "//! A library of a path.\n\n"
           "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    string(CONCAT app_source
           "//! A library over the library of a path.\n\n"
           "import com.example.dep;\n\n"
           "/// Two.\npub fn two() -> int\n{\n\treturn dep.one() + 1;\n}\n")
    write_project("${WORK}/dep" "com.example.dep" "" "com.example.dep"
                  "${dep_source}")
    write_project("${WORK}/app" "com.example.app"
                  "\n[dependencies]\n\"com.example.dep\" = { path = \"../dep\" }\n"
                  "com.example.app" "${app_source}")
    anti_passes("the build of the consumer for ${OTHER} at ${level}"
                "${WORK}/app" build --target ${OTHER} --cpu ${level} ${tools})
    foreach(file "dep/dist/${HOST}/dev/com/example/dep.antl"
                 "app/dist/${OTHER}/dev/com/example/app.antl")
        if(NOT EXISTS "${WORK}/${file}")
            message(FATAL_ERROR "the build wrote no ${file}")
        endif()
    endforeach()
    return()
endif()

# DESIGN: no test reaches a server, so the redirect cases put a curl of
# their own first on the path. It answers as the servers of the case
# would: https://repo.example redirects every file to the same path under
# the URL of FAKE_REDIRECT, and mirror.example serves the files under
# FAKE_SERVED, with no regard to the scheme. It follows a redirect when
# it is given -L, as curl does, and it writes each URL it is asked for
# into FAKE_LOG. It saves the checksum of a file it serves as its entity
# tag, and answers 304 with no byte for a file whose tag the request
# names. A shell script stands for it, so Windows runs none of these
# cases.
set(fake_curl [=[#!/bin/sh
out=
format=
follow=no
url=
compare=
save=
while [ $# -gt 0 ]; do
    case "$1" in
    -o) out=$2; shift 2 ;;
    -w) format=$2; shift 2 ;;
    --etag-compare) compare=$2; shift 2 ;;
    --etag-save) save=$2; shift 2 ;;
    -*L*) follow=yes; shift ;;
    -*) shift ;;
    *) url=$1; shift ;;
    esac
done
while :; do
    echo "$url" >> "$FAKE_LOG"
    location=
    case "$url" in
    https://repo.example/*)
        code=302
        location="$FAKE_REDIRECT/${url#https://repo.example/}" ;;
    *://mirror.example/*|http://127.0.0.1/*)
        file="$FAKE_SERVED/${url#*://*/}"
        if [ -f "$file" ]; then
            tag=$(cksum < "$file")
            if [ -n "$compare" ] && [ -f "$compare" ] &&
               [ "$(cat "$compare")" = "$tag" ]; then
                code=304
                : > "$out"
            else
                code=200
                cp "$file" "$out"
                [ -z "$save" ] || printf '%s' "$tag" > "$save"
            fi
        else
            code=${FAKE_ABSENT:-404}
        fi ;;
    *) code=404 ;;
    esac
    if [ "$code" = 302 ] && [ "$follow" = yes ]; then
        url=$location
        continue
    fi
    break
done
printf '%s' "$format" | sed -e "s|%{http_code}|$code|" -e "s|%{redirect_url}|$location|"
[ "$code" -lt 400 ] || exit 22
]=])

# The library project units, served from WORK/served as version 1.0.0 of
# its package, and a program over it whose repository is
# https://repo.example. Each run of anti puts the fake curl first on the
# path, with the target of its redirects.
function(redirect_project redirect)
    string(CONCAT units_source
           "//! A library served over HTTP.\n\n"
           "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    string(CONCAT app_source
           "//! A program over the library of a repository.\n\n"
           "import com.example.units;\n\n"
           "fn main() -> int\n{\n\treturn units.one();\n}\n")
    write_project("${WORK}/units" "com.example.units" "" "com.example.units"
                  "${units_source}")
    anti_passes("the build of the library" "${WORK}/units" build ${tools})
    set(served "${WORK}/served/com.example.units")
    file(MAKE_DIRECTORY "${served}/1.0.0")
    file(COPY_FILE "${WORK}/units/dist/${HOST}/dev/com/example/units.antl"
         "${served}/1.0.0/com.example.units.antl")
    file(SHA256 "${served}/1.0.0/com.example.units.antl" digest)
    file(WRITE "${served}/index.toml"
         "name = \"com.example.units\"\nrevision = 1\n\n[[version]]\n"
         "version = \"1.0.0\"\n"
         "modules = [{ path = \"com.example.units\", sha256 = \"${digest}\" }]\n")
    write_project("${WORK}/app" "com.example.app"
                  "\n[repositories]\nremote = \"https://repo.example\"\n\n[dependencies]\n\"com.example.units\" = { version = \"1.0.0\", repo = \"remote\" }\n"
                  "com.example.app" "${app_source}")
    file(WRITE "${WORK}/bin/curl" "${fake_curl}")
    file(CHMOD "${WORK}/bin/curl" PERMISSIONS OWNER_READ OWNER_WRITE
         OWNER_EXECUTE)
    set(redirect_env "PATH=${WORK}/bin:$ENV{PATH}"
        "FAKE_REDIRECT=${redirect}" "FAKE_SERVED=${WORK}/served"
        "FAKE_LOG=${WORK}/curl.log" PARENT_SCOPE)
endfunction()

if(CASE STREQUAL "redirect_to_http")
    redirect_project("http://mirror.example")
    anti("${WORK}/app" status text build ${tools} ENV ${redirect_env})
    # The resolver adds that the repository gave no version.
    string(CONCAT expected
           "anti: https://repo.example/com.example.units/index.toml: the server redirects to http://mirror.example/com.example.units/index.toml, which is no https:// URL and no http:// URL of 127.0.0.1 or localhost"
           "\n"
           "anti: https://repo.example has no version of com.example.units that satisfies every constraint on it"
           "\n")
    if(NOT status STREQUAL "1" OR NOT text STREQUAL expected)
        message(FATAL_ERROR "the build over a redirect to http:// ended with "
                            "${status} and printed\n${text}\nand the case "
                            "expects 1 and\n${expected}")
    endif()
    file(READ "${WORK}/curl.log" asked)
    if(asked MATCHES "mirror")
        message(FATAL_ERROR "the build asked the target of the redirect:\n"
                            "${asked}")
    endif()
    return()
endif()

if(CASE STREQUAL "redirect_loop")
    redirect_project("https://repo.example")
    anti("${WORK}/app" status text build ${tools} ENV ${redirect_env})
    string(CONCAT expected
           "anti: https://repo.example/com.example.units/index.toml: the server redirects more than 10 times"
           "\n"
           "anti: https://repo.example has no version of com.example.units that satisfies every constraint on it"
           "\n")
    if(NOT status STREQUAL "1" OR NOT text STREQUAL expected)
        message(FATAL_ERROR "the build over a loop of redirects ended with "
                            "${status} and printed\n${text}\nand the case "
                            "expects 1 and\n${expected}")
    endif()
    file(STRINGS "${WORK}/curl.log" asked)
    list(LENGTH asked count)
    if(NOT count EQUAL 11)
        message(FATAL_ERROR "the build asked ${count} times, and the case "
                            "expects the first request and ten redirects")
    endif()
    return()
endif()

# redirect_to_loopback follows a redirect to http:// of the machine as
# redirect_followed follows one to https://.
if(CASE STREQUAL "redirect_followed" OR CASE STREQUAL "redirect_to_loopback")
    set(target "https://mirror.example")
    if(CASE STREQUAL "redirect_to_loopback")
        set(target "http://127.0.0.1")
    endif()
    redirect_project("${target}")
    anti_passes("the build over a redirect to ${target}" "${WORK}/app" build
                ${tools} ENV ${redirect_env})
    program_expect("the program" COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 1 OUT "")
    file(READ "${WORK}/curl.log" asked)
    if(NOT asked MATCHES "${target}/com.example.units/1.0.0/")
        message(FATAL_ERROR "the build fetched no library file from the "
                            "target of the redirect:\n${asked}")
    endif()
    return()
endif()

# The second build of index_unchanged finds no lock file and a stamp of
# its index from 1970, so it asks for the index again with the tag the
# first build saved, and the server answers that nothing changed.
if(CASE STREQUAL "index_unchanged")
    redirect_project("https://mirror.example")
    anti_passes("the first build" "${WORK}/app" build ${tools}
                ENV ${redirect_env})
    file(GLOB cached "${WORK}/cache/anti/index/*/com.example.units/index.toml")
    if(cached STREQUAL "")
        message(FATAL_ERROR "the first build cached no index")
    endif()
    file(READ "${cached}" before)
    file(WRITE "${cached}.checked" "0\n")
    file(REMOVE "${WORK}/app/anti.lock" "${WORK}/curl.log")
    anti_passes("the second build" "${WORK}/app" build ${tools}
                ENV ${redirect_env})
    file(READ "${WORK}/curl.log" asked)
    if(NOT asked MATCHES "https://mirror.example/com.example.units/index.toml")
        message(FATAL_ERROR "the second build asked for no index:\n${asked}")
    endif()
    file(READ "${cached}" after)
    if(NOT after STREQUAL before)
        message(FATAL_ERROR "the cached index changed:\n${after}")
    endif()
    return()
endif()

# The server of index_absent holds no index of the package and answers
# 404, and that of index_gone answers 410.
if(CASE STREQUAL "index_absent" OR CASE STREQUAL "index_gone")
    redirect_project("https://mirror.example")
    file(REMOVE "${WORK}/served/com.example.units/index.toml")
    if(CASE STREQUAL "index_gone")
        list(APPEND redirect_env "FAKE_ABSENT=410")
    endif()
    anti("${WORK}/app" status text build ${tools} ENV ${redirect_env})
    set(expected "anti: https://repo.example has no version of com.example.units that satisfies every constraint on it\n")
    if(NOT status STREQUAL "1" OR NOT text STREQUAL expected)
        message(FATAL_ERROR "the build over an index the server lacks "
                            "ended with ${status} and printed\n${text}\nand "
                            "the case expects 1 and\n${expected}")
    endif()
    return()
endif()

# The file:// URL of a directory: file:///tmp/repo, and file:///C:/repo
# for a Windows path, whose drive follows the third slash.
function(file_url path out)
    if(path MATCHES "^/")
        set(${out} "file://${path}" PARENT_SCOPE)
    else()
        set(${out} "file:///${path}" PARENT_SCOPE)
    endif()
endfunction()

if(CASE STREQUAL "lock_dropped")
    # Three packages in a repository. The index of a says that a needs
    # c, so the lock file holds c through a alone.
    set(repo "${WORK}/repo")
    foreach(package a b c)
        string(CONCAT source
               "//! A package of a repository.\n\n"
               "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
        write_project("${WORK}/${package}" "com.example.${package}" ""
                      "com.example.${package}" "${source}")
        anti_passes("the build of ${package}" "${WORK}/${package}" build
                    ${tools})
        set(at "${repo}/com.example.${package}")
        file(MAKE_DIRECTORY "${at}/1.0.0")
        file(COPY_FILE
             "${WORK}/${package}/dist/${HOST}/dev/com/example/${package}.antl"
             "${at}/1.0.0/com.example.${package}.antl")
        file(SHA256 "${at}/1.0.0/com.example.${package}.antl" digest)
        set(needs "")
        if(package STREQUAL "a")
            set(needs "{ name = \"com.example.c\", version = \"1.0.0\" }")
        endif()
        file(WRITE "${at}/index.toml"
             "name = \"com.example.${package}\"\nrevision = 1\n\n"
             "[[version]]\nversion = \"1.0.0\"\n"
             "modules = [{ path = \"com.example.${package}\", sha256 = \"${digest}\" }]\n"
             "dependencies = [${needs}]\n")
    endforeach()
    file_url("${repo}" repo_url)
    set(head "\n[repositories]\nlocal = \"${repo_url}\"\n\n[dependencies]\n")
    set(on_a "\"com.example.a\" = { version = \"1.0.0\", repo = \"local\" }\n")
    set(on_b "\"com.example.b\" = { version = \"1.0.0\", repo = \"local\" }\n")
    string(CONCAT both
           "//! A program over a and b.\n\n"
           "import com.example.a;\nimport com.example.b;\n\n"
           "fn main() -> int\n{\n\treturn a.one() + b.one();\n}\n")
    write_project("${WORK}/app" "com.example.app" "${head}${on_a}${on_b}"
                  "com.example.app" "${both}")
    anti_passes("the build over a and b" "${WORK}/app" build ${tools})
    file(READ "${WORK}/app/anti.lock" lock)
    foreach(package a b c)
        if(NOT lock MATCHES "name = \"com.example.${package}\"")
            message(FATAL_ERROR "the first lock file names no "
                                "com.example.${package}:\n${lock}")
        endif()
    endforeach()

    # The manifest drops b, and b leaves the repository and the cache.
    string(CONCAT one
           "//! A program over a.\n\n"
           "import com.example.a;\n\n"
           "fn main() -> int\n{\n\treturn a.one();\n}\n")
    write_project("${WORK}/app" "com.example.app" "${head}${on_a}"
                  "com.example.app" "${one}")
    file(REMOVE_RECURSE "${repo}/com.example.b" "${WORK}/cache")
    anti_passes("the build over a alone" "${WORK}/app" build ${tools})
    file(READ "${WORK}/app/anti.lock" lock)
    if(lock MATCHES "com.example.b")
        message(FATAL_ERROR "the lock file keeps com.example.b, which the "
                            "manifest no longer names:\n${lock}")
    endif()
    foreach(package a c)
        if(NOT lock MATCHES "name = \"com.example.${package}\"")
            message(FATAL_ERROR "the lock file names no "
                                "com.example.${package}:\n${lock}")
        endif()
    endforeach()
    file(READ "${WORK}/app/dist/${HOST}/dev/NOTICE.txt" notice)
    if(notice MATCHES "com.example.b")
        message(FATAL_ERROR "the notice names com.example.b:\n${notice}")
    endif()
    program_expect("the program" COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 1 OUT "")

    # The lock file of a and c answers the manifest, so the next build
    # reads it and writes nothing about it.
    anti_passes("the build after" "${WORK}/app" build ${tools})
    if(NOT anti_text STREQUAL "")
        message(FATAL_ERROR "the build over the new lock file printed\n"
                            "${anti_text}")
    endif()
    return()
endif()

# The printable strings of the library file that the library project at
# directory delivered for the host.
function(library_strings directory out)
    set(library "${directory}/dist/${HOST}/dev/com/example/shapes.antl")
    if(NOT EXISTS "${library}")
        message(FATAL_ERROR "the build wrote no ${library}")
    endif()
    file(STRINGS "${library}" lines)
    string(JOIN "\n" text ${lines})
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

function(holds text needle what)
    string(FIND "${text}" "${needle}" at)
    if(at LESS 0)
        message(FATAL_ERROR "${what} holds no `${needle}`:\n${text}")
    endif()
endfunction()

function(lacks text needle what)
    string(FIND "${text}" "${needle}" at)
    if(NOT at LESS 0)
        message(FATAL_ERROR "${what} holds `${needle}`:\n${text}")
    endif()
endfunction()

if(CASE STREQUAL "two_versions_of_a_generic" OR
   CASE STREQUAL "two_versions_of_a_private_function")
    # [G-10] The package shelf was built against the first list, whose
    # library file a later one replaces. The body of the generic differs,
    # or that of a private function that its body reaches in turn.
    foreach(version 1 2)
        set(bodies "/// The count of a list.\npub fn count<T>(n: int) -> int\n{\n\treturn n * ${version};\n}\n")
        if(CASE STREQUAL "two_versions_of_a_private_function")
            set(bodies "fn low(n: int) -> int\n{\n\treturn n * ${version};\n}\n\nfn middle(n: int) -> int\n{\n\treturn low(n);\n}\n\n/// The count of a list.\npub fn count<T>(n: int) -> int\n{\n\treturn middle(n);\n}\n")
        endif()
        write_project("${WORK}/list${version}" "com.example.list" ""
                      "com.example.list"
                      "//! A list.\n\n${bodies}")
        anti_passes("the build of list ${version}" "${WORK}/list${version}"
                    build ${tools})
    endforeach()
    write_project("${WORK}/shelf" "com.example.shelf"
                  "\n[dependencies]\n\"com.example.list\" = { path = \"../list1\" }\n"
                  "com.example.shelf"
                  "//! A shelf.\n\nimport com.example.list;\n\n/// The count of a shelf.\npub fn held<T>(n: int) -> int\n{\n\treturn list.count<T>(n);\n}\n")
    anti_passes("the build of the shelf" "${WORK}/shelf" build ${tools})
    foreach(version 1 2)
        file(MAKE_DIRECTORY "${WORK}/files${version}")
        file(COPY_FILE
             "${WORK}/list${version}/dist/${HOST}/dev/com/example/list.antl"
             "${WORK}/files${version}/list.antl")
        file(MAKE_DIRECTORY "${WORK}/shelves")
        file(COPY_FILE
             "${WORK}/shelf/dist/${HOST}/dev/com/example/shelf.antl"
             "${WORK}/shelves/shelf.antl")
        write_project("${WORK}/app${version}" "com.example.app"
                      "\n[dependencies]\n\"com.example.list\" = { path = \"../files${version}\" }\n\"com.example.shelf\" = { path = \"../shelves\" }\n"
                      "com.example.app"
                      "//! A program over both.\n\nimport com.example.shelf;\n\nfn main() -> int\n{\n\treturn shelf.held<int>(3) - 3;\n}\n")
    endforeach()
    anti_passes("the build over the list of the shelf" "${WORK}/app1" build
                ${tools})
    anti("${WORK}/app2" status text build ${tools})
    if(status EQUAL 0)
        message(FATAL_ERROR "anti build took two versions of `count`")
    endif()
    holds("${text}" "so two versions of `count` reach this program"
          "the refusal")
    return()
endif()

if(CASE STREQUAL "lock_path_moved")
    # T298: the same library at another path holds the same digest, and
    # the lock file names the path as the manifest gives it, by F of
    # "Answers of 2026-11-19" in docs/decisions.md.
    string(CONCAT dep_source
           "//! A library of a path.\n\n"
           "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    string(CONCAT app_source
           "//! A program over the library of a path.\n\n"
           "import com.example.dep;\n\n"
           "fn main() -> int\n{\n\treturn dep.one();\n}\n")
    foreach(where dep moved)
        write_project("${WORK}/${where}" "com.example.dep" ""
                      "com.example.dep" "${dep_source}")
    endforeach()
    write_project("${WORK}/app" "com.example.app"
                  "\n[dependencies]\n\"com.example.dep\" = { path = \"../dep\" }\n"
                  "com.example.app" "${app_source}")
    anti_passes("the build over ../dep" "${WORK}/app" build ${tools})
    file(READ "${WORK}/app/anti.lock" lock)
    holds("${lock}" "path = \"../dep\"\n" "the first lock file")
    write_project("${WORK}/app" "com.example.app"
                  "\n[dependencies]\n\"com.example.dep\" = { path = \"../moved\" }\n"
                  "com.example.app" "${app_source}")
    anti_passes("the build over ../moved" "${WORK}/app" build ${tools})
    file(READ "${WORK}/app/anti.lock" lock)
    holds("${lock}" "path = \"../moved\"\n" "the lock file after the move")
    lacks("${lock}" "../dep/" "the lock file after the move")
    return()
endif()

if(CASE STREQUAL "lock_package_without_a_version" OR
   CASE STREQUAL "lock_package_without_a_name" OR
   CASE STREQUAL "lock_module_without_a_digest")
    # T299: an entry of the lock file that lacks a key. Three packages of
    # a repository, where a needs c, and a program over a and b. The
    # lock file written by the first build loses one key, and the next
    # build reads it as none, resolves again and writes it again.
    set(repo "${WORK}/repo")
    foreach(package a b c)
        string(CONCAT source
               "//! A package of a repository.\n\n"
               "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
        write_project("${WORK}/${package}" "com.example.${package}" ""
                      "com.example.${package}" "${source}")
        anti_passes("the build of ${package}" "${WORK}/${package}" build
                    ${tools})
        set(at "${repo}/com.example.${package}")
        file(MAKE_DIRECTORY "${at}/1.0.0")
        file(COPY_FILE
             "${WORK}/${package}/dist/${HOST}/dev/com/example/${package}.antl"
             "${at}/1.0.0/com.example.${package}.antl")
        file(SHA256 "${at}/1.0.0/com.example.${package}.antl" digest)
        set(needs "")
        if(package STREQUAL "a")
            set(needs "{ name = \"com.example.c\", version = \"1.0.0\" }")
        endif()
        file(WRITE "${at}/index.toml"
             "name = \"com.example.${package}\"\nrevision = 1\n\n"
             "[[version]]\nversion = \"1.0.0\"\n"
             "modules = [{ path = \"com.example.${package}\", sha256 = \"${digest}\" }]\n"
             "dependencies = [${needs}]\n")
    endforeach()
    file_url("${repo}" repo_url)
    string(CONCAT manifest
           "\n[repositories]\nlocal = \"${repo_url}\"\n\n[dependencies]\n"
           "\"com.example.a\" = { version = \"1.0.0\", repo = \"local\" }\n"
           "\"com.example.b\" = { version = \"1.0.0\", repo = \"local\" }\n")
    string(CONCAT both
           "//! A program over a and b.\n\n"
           "import com.example.a;\nimport com.example.b;\n\n"
           "fn main() -> int\n{\n\treturn a.one() + b.one();\n}\n")
    write_project("${WORK}/app" "com.example.app" "${manifest}"
                  "com.example.app" "${both}")
    anti_passes("the first build" "${WORK}/app" build ${tools})
    file(READ "${WORK}/app/anti.lock" written)
    if(CASE STREQUAL "lock_package_without_a_version")
        # The package c, which the manifest reaches through a, loses its
        # version.
        string(REGEX REPLACE
               "(name = \"com.example.c\"\n)version = \"1.0.0\"\n" "\\1"
               damaged "${written}")
        set(said "anti: ./anti.lock holds the package com.example.c without its `version`, so ./anti.lock is not read")
    elseif(CASE STREQUAL "lock_package_without_a_name")
        # The package c loses its name.
        string(REGEX REPLACE "name = \"com.example.c\"\n" ""
               damaged "${written}")
        set(said "anti: ./anti.lock holds a package without its `name`, so ./anti.lock is not read")
    else()
        # The module of a loses its digest.
        string(REGEX REPLACE
               "(path = \"com.example.a\"), sha256 = \"[0-9a-f]+\"" "\\1"
               damaged "${written}")
        set(said "anti: ./anti.lock holds a module of the package com.example.a without its `sha256`, so ./anti.lock is not read")
    endif()
    if(damaged STREQUAL written)
        message(FATAL_ERROR "the case found no key to drop in:\n${written}")
    endif()
    file(WRITE "${WORK}/app/anti.lock" "${damaged}")
    file(REMOVE_RECURSE "${WORK}/cache")
    anti_passes("the build over the damaged lock file" "${WORK}/app" build
                ${tools})
    # G of "Answers of 2026-11-19" in docs/decisions.md: the damaged entry
    # gets a line of its own, which names the key it lacks.
    holds("${anti_text}" "${said}" "the output of the build")
    file(READ "${WORK}/app/anti.lock" lock)
    if(NOT lock STREQUAL written)
        message(FATAL_ERROR "the build left the lock file as\n${lock}\n"
                            "and not as\n${written}")
    endif()
    file(READ "${WORK}/app/dist/${HOST}/dev/NOTICE.txt" notice)
    foreach(package a b c)
        holds("${notice}" "package com.example.${package} 1.0.0" "the notice")
    endforeach()
    program_expect("the program" COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 2 OUT "")
    return()
endif()

# [TOOL-1] The starter shows a new user the language, so it holds nothing
# that antic warns about, in a build with its `tests` block as in one
# without.
if(CASE STREQUAL "new_project_without_a_warning")
    anti_passes("anti new" "${WORK}" new com.example.demo)
    foreach(command check build run test)
        anti_passes("anti ${command}" "${WORK}/demo" ${command} ${tools})
        if(anti_text MATCHES "warning:")
            message(FATAL_ERROR "anti ${command} of the project of anti new "
                                "printed\n${anti_text}")
        endif()
    endforeach()
    return()
endif()

if(CASE STREQUAL "guide_program")
    # DESIGN: the page is the one copy of the program. The case walks it from
    # top to bottom and does what its reader does, so every stage builds on
    # the one before. The line before a block says what the block is:
    #   This is `<path>`:              the whole file
    #   In `<path>`, `<name>` becomes: a function or a class of the file, with
    #                                  the comment above it
    #   In `<path>`, the imports become:
    # A block that starts with `$ ` holds commands, each with its output.
    # `...` there stands for any lines, and process ids, addresses and the
    # numbers of frames may differ. Every other block of Anti is refused, so
    # no code of the page escapes the case.
    set(name docs/site/developers-guide/29-a-whole-program.md)
    file(READ "${FIXTURES}/../${name}" page)
    set(project "${WORK}/spend")
    set(program "${project}/dist/${HOST}/dev/spend${exe}")
    set(fresh FALSE)
    set(commands 0)

    # Set <out> to <text> without what differs from run to run.
    function(steady text out)
        string(REGEX REPLACE "0x[0-9a-f]+" "0x" text "${text}")
        string(REGEX REPLACE "==[0-9]+==" "==" text "${text}")
        string(REGEX REPLACE "    #[0-9]+ " "    # " text "${text}")
        string(REGEX REPLACE " at pc 0x[^\n]*" "" text "${text}")
        set(${out} "${text}" PARENT_SCOPE)
    endfunction()

    # Put <text> in the place of the part of the file <path> that <pattern>
    # finds, up to the first <end> after it.
    function(replace_part path pattern end text)
        file(READ "${project}/${path}" old)
        if(NOT old MATCHES "${pattern}")
            message(FATAL_ERROR "${name} changes a part of ${path} that the "
                                "file does not have, before\n${text}")
        endif()
        set(found "${CMAKE_MATCH_0}")
        string(FIND "${old}" "${found}" at)
        string(SUBSTRING "${old}" 0 ${at} before)
        string(SUBSTRING "${old}" ${at} -1 rest)
        string(FIND "${rest}" "${end}" stop)
        string(LENGTH "${end}" length)
        math(EXPR stop "${stop} + ${length}")
        string(SUBSTRING "${rest}" ${stop} -1 rest)
        file(WRITE "${project}/${path}" "${before}\n${text}${rest}")
    endfunction()

    # Run <line> of a block as the shell of the reader does, and compare
    # what it prints with <wanted>.
    function(run_line line wanted)
        if(line MATCHES "^cd ")
            return()
        endif()
        set(input "")
        if(line MATCHES "^(.*) < (.*)$")
            set(line "${CMAKE_MATCH_1}")
            set(input INPUT_FILE "${project}/${CMAKE_MATCH_2}")
        endif()
        separate_arguments(words UNIX_COMMAND "${line}")
        list(POP_FRONT words first)
        set(directory "${project}")
        if(first STREQUAL "anti")
            list(POP_FRONT words verb)
            if(verb STREQUAL "new")
                set(directory "${WORK}")
                set(command "${ANTI}" new ${words})
            elseif(verb STREQUAL "run" AND fresh)
                # Nothing changed since `anti run` built the program.
                list(POP_FRONT words)
                set(command "${program}" ${words})
            else()
                set(command "${ANTI}" ${verb} ${tools} ${words})
            endif()
            if(verb STREQUAL "run")
                set(fresh TRUE PARENT_SCOPE)
            endif()
        else()
            string(REPLACE "dist/macos-arm64/" "dist/${HOST}/" first
                   "${first}")
            set(command "${project}/${first}${exe}" ${words})
        endif()
        execute_process(COMMAND "${CMAKE_COMMAND}" -E env
                                "XDG_CACHE_HOME=${WORK}/cache"
                                "LOCALAPPDATA=${WORK}/cache" ${command}
                        ${input} WORKING_DIRECTORY "${directory}"
                        RESULT_VARIABLE status
                        OUTPUT_FILE "${WORK}/printed"
                        ERROR_FILE "${WORK}/printed")
        file(READ "${WORK}/printed" got)
        set(fails FALSE)
        if(wanted MATCHES "(^|\n)(spend|trap): |(^|\n)FAIL |(error|ERROR): ")
            set(fails TRUE)
        endif()
        if((fails AND status STREQUAL "0") OR
           (NOT fails AND NOT status STREQUAL "0"))
            message(FATAL_ERROR "`${line}` ended with ${status}\n${got}")
        endif()
        if(NOT "\n${wanted}" MATCHES "\n\\.\\.\\.\n")
            expect_same_text("the output of `${line}`" "${wanted}" "${got}")
            return()
        endif()
        steady("${wanted}" wanted)
        steady("\n${got}" rest)
        # <rest> starts with the end of the line before it. A line of the page
        # is a whole line there, and the next one unless `...` came before.
        set(skip FALSE)
        while(NOT wanted STREQUAL "")
            string(FIND "${wanted}" "\n" end)
            string(SUBSTRING "${wanted}" 0 ${end} part)
            math(EXPR end "${end} + 1")
            string(SUBSTRING "${wanted}" ${end} -1 wanted)
            if(part STREQUAL "...")
                set(skip TRUE)
                continue()
            endif()
            string(FIND "${rest}" "\n${part}\n" at)
            if(at EQUAL -1 OR (at GREATER 0 AND NOT skip))
                message(FATAL_ERROR "`${line}` does not print, at its place, "
                                    "the line\n${part}\nIt printed\n${got}")
            endif()
            string(LENGTH "${part}" length)
            math(EXPR at "${at} + ${length} + 1")
            string(SUBSTRING "${rest}" ${at} -1 rest)
            set(skip FALSE)
        endwhile()
        if(NOT skip AND NOT rest STREQUAL "\n")
            message(FATAL_ERROR "`${line}` prints more than the page:\n${rest}")
        endif()
    endfunction()

    while(TRUE)
        string(FIND "${page}" "\n```" at)
        if(at EQUAL -1)
            break()
        endif()
        string(SUBSTRING "${page}" 0 ${at} before)
        math(EXPR at "${at} + 1")
        string(SUBSTRING "${page}" ${at} -1 page)
        string(FIND "${page}" "\n" line)
        string(SUBSTRING "${page}" 0 ${line} fence)
        math(EXPR line "${line} + 1")
        string(SUBSTRING "${page}" ${line} -1 page)
        string(FIND "${page}" "\n```" end)
        math(EXPR end "${end} + 1")
        string(SUBSTRING "${page}" 0 ${end} text)
        math(EXPR end "${end} + 3")
        string(SUBSTRING "${page}" ${end} -1 page)

        if(before MATCHES "This is `([^`]+)`:\n$")
            file(WRITE "${project}/${CMAKE_MATCH_1}" "${text}")
            set(fresh FALSE)
        elseif(before MATCHES "In `([^`]+)`, `([A-Za-z_]+)` becomes:\n$")
            replace_part("${CMAKE_MATCH_1}"
                "\n(///[^\n]*\n)*(pub )?(fn|class|struct) ${CMAKE_MATCH_2}[^A-Za-z0-9_]"
                "\n}\n" "${text}")
            set(fresh FALSE)
        elseif(before MATCHES "In `([^`]+)`, the imports become:\n$")
            replace_part("${CMAKE_MATCH_1}" "\nimport [^\n]*\n" "\n\n"
                         "${text}\n")
            set(fresh FALSE)
        elseif(text MATCHES "^\\$ ")
            string(SUBSTRING "${text}" 2 -1 text)
            while(NOT text STREQUAL "")
                string(FIND "${text}" "\n" line)
                string(SUBSTRING "${text}" 0 ${line} command)
                math(EXPR line "${line} + 1")
                string(SUBSTRING "${text}" ${line} -1 text)
                string(FIND "\n${text}" "\n$ " next)
                if(next EQUAL -1)
                    set(wanted "${text}")
                    set(text "")
                else()
                    string(SUBSTRING "${text}" 0 ${next} wanted)
                    math(EXPR next "${next} + 2")
                    string(SUBSTRING "${text}" ${next} -1 text)
                endif()
                run_line("${command}" "${wanted}")
                math(EXPR commands "${commands} + 1")
            endwhile()
        elseif(fence MATCHES "^```anti")
            message(FATAL_ERROR "${name} does not say in which file this "
                                "block stands:\n${text}")
        endif()
    endwhile()
    if(commands LESS 20)
        message(FATAL_ERROR "${name} holds ${commands} commands")
    endif()
    return()
endif()

if(CASE STREQUAL "path_chain_mixed")
    # A project of a path whose own manifest names a dependency of a
    # repository and one of an absolute path. The consumer reaches both
    # through it, and its lock file names both.
    string(CONCAT one_source
           "//! A library.\n\n"
           "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    write_project("${WORK}/leaf" "com.example.leaf" "" "com.example.leaf"
                  "${one_source}")
    write_project("${WORK}/far" "com.example.far" "" "com.example.far"
                  "${one_source}")
    anti_passes("the build of far" "${WORK}/far" build ${tools})
    set(at "${WORK}/repo/com.example.far")
    file(MAKE_DIRECTORY "${at}/1.0.0")
    file(COPY_FILE "${WORK}/far/dist/${HOST}/dev/com/example/far.antl"
         "${at}/1.0.0/com.example.far.antl")
    file(SHA256 "${at}/1.0.0/com.example.far.antl" digest)
    file(WRITE "${at}/index.toml"
         "name = \"com.example.far\"\nrevision = 1\n\n"
         "[[version]]\nversion = \"1.0.0\"\n"
         "modules = [{ path = \"com.example.far\", sha256 = \"${digest}\" }]\n")
    file_url("${WORK}/repo" repo_url)
    string(CONCAT mid_source
           "//! A library over two others.\n\n"
           "import com.example.far;\nimport com.example.leaf;\n\n"
           "/// Two.\npub fn two() -> int\n{\n\treturn far.one() + leaf.one();\n}\n")
    write_project("${WORK}/mid" "com.example.mid"
                  "\n[repositories]\nlocal = \"${repo_url}\"\n\n[dependencies]\n\"com.example.far\" = { version = \"1.0.0\", repo = \"local\" }\n\"com.example.leaf\" = { path = '${WORK}/leaf' }\n"
                  "com.example.mid" "${mid_source}")
    string(CONCAT app_source
           "//! A program over the library of a path.\n\n"
           "import com.example.mid;\n\n"
           "fn main() -> int\n{\n\treturn mid.two();\n}\n")
    write_project("${WORK}/app" "com.example.app"
                  "\n[dependencies]\n\"com.example.mid\" = { path = \"../mid\" }\n"
                  "com.example.app" "${app_source}")
    anti_passes("the build of the consumer" "${WORK}/app" build ${tools})
    file(READ "${WORK}/app/anti.lock" lock)
    foreach(package far leaf mid)
        holds("${lock}" "name = \"com.example.${package}\""
              "the lock file of the consumer")
    endforeach()
    program_expect("the program" COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 2 OUT "")
    return()
endif()

# The library project tests/anti-build/shapes, built once into the cache,
# then changed by replacing from with to in the file named, and built
# again. Each case reads the library file of the second build.
function(cached_twice file from to)
    file(COPY "${FIXTURES}/anti-build/shapes" DESTINATION "${WORK}")
    set(project "${WORK}/shapes")
    anti_passes("the first build" "${project}" build ${tools})
    file(READ "${project}/${file}" text)
    string(REPLACE "${from}" "${to}" text "${text}")
    file(WRITE "${project}/${file}" "${text}")
    anti_passes("the second build" "${project}" build ${ARGN} ${tools})
    library_strings("${project}" second)
    set(second "${second}" PARENT_SCOPE)
endfunction()

if(CASE STREQUAL "cache_strip_docs")
    set(doc "The area of a rectangle of `w` by `h`.")
    cached_twice(anti.toml "" "" --strip-docs)
    lacks("${second}" "${doc}" "the library file of --strip-docs")
    return()
endif()

if(CASE STREQUAL "cache_version")
    cached_twice(anti.toml "version = \"2.0.1\"" "version = \"3.4.5\"")
    holds("${second}" "3.4.5" "the library file of the new version")
    lacks("${second}" "2.0.1" "the library file of the new version")
    return()
endif()

if(CASE STREQUAL "cache_license")
    cached_twice(anti.toml "BSD-3-Clause" "MIT")
    lacks("${second}" "BSD-3-Clause" "the library file of the new licence")
    return()
endif()

if(CASE STREQUAL "cache_license_text")
    cached_twice(LICENSE "Redistribution and use" "Copying and use")
    holds("${second}" "Copying and use" "the library file of the new text")
    return()
endif()

if(CASE STREQUAL "cache_attribution")
    cached_twice(anti.toml "The Shapes Authors" "The Area Authors")
    holds("${second}" "Copyright 2026 The Area Authors"
          "the library file of the new attribution")
    return()
endif()

if(CASE STREQUAL "cache_dependency")
    string(CONCAT dep_source
           "//! A library of a path.\n\n"
           "/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    write_project("${WORK}/dep" "com.example.dep" "" "com.example.dep"
                  "${dep_source}")
    cached_twice(anti.toml "attribution"
                 "[dependencies]\n\"com.example.dep\" = { path = \"../dep\" }\n\n[package]\nattribution")
    holds("${second}" "com.example.dep" "the library file of the new dependency")
    return()
endif()

# A program over a module a, which imports a module b of the same
# project. b is changed between two dev builds.
function(import_project b_source a_source)
    string(CONCAT app_source
           "//! A program over a.\n\n"
           "import com.example.a;\n\n"
           "fn main() -> int\n{\n\treturn a.value();\n}\n")
    write_project("${WORK}/app" "com.example.app" "" "com.example.app"
                  "${app_source}")
    file(WRITE "${WORK}/app/src/com/example/a.anti" "${a_source}")
    file(WRITE "${WORK}/app/src/com/example/b.anti" "${b_source}")
endfunction()

if(CASE STREQUAL "cache_import_checked")
    string(CONCAT a_source
           "//! The module that imports b.\n\n"
           "import com.example.b;\n\n"
           "/// Twice the number of b.\n"
           "pub fn value() -> int\n{\n\treturn b.number() * 2;\n}\n")
    string(CONCAT b_source
           "//! The module that a imports.\n\n"
           "/// A number.\npub fn number() -> int\n{\n\treturn 3;\n}\n")
    import_project("${b_source}" "${a_source}")
    anti_passes("the first build" "${WORK}/app" build ${tools})
    program_expect("the first program"
                   COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 6 OUT "")
    # number gives a bool now, which a may not multiply.
    string(REPLACE "-> int\n{\n\treturn 3;" "-> bool\n{\n\treturn true;"
           b_source "${b_source}")
    file(WRITE "${WORK}/app/src/com/example/b.anti" "${b_source}")
    anti("${WORK}/app" status text build ${tools})
    if(status STREQUAL "0" OR NOT text MATCHES "a\\.anti:8:22: error: ")
        message(FATAL_ERROR "the build after b changed its interface ended "
                            "with ${status} and printed\n${text}\nThe case "
                            "expects a.anti to be checked again and refused")
    endif()
    return()
endif()

if(CASE STREQUAL "cache_import_layout")
    string(CONCAT a_source
           "//! The module that imports b.\n\n"
           "import com.example.b;\n\n"
           "/// The size of the pair of b.\n"
           "pub fn value() -> int\n{\n\treturn size_of(b.Pair) as int;\n}\n")
    string(CONCAT b_source
           "//! The module that a imports.\n\n"
           "/// A pair.\npub struct Pair\n{\n\tleft: i64,\n\tright: i64,\n}\n")
    import_project("${b_source}" "${a_source}")
    anti_passes("the first build" "${WORK}/app" build ${tools})
    program_expect("the first program"
                   COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 16 OUT "")
    string(REPLACE "\tright: i64,\n" "\tright: i64,\n\tthird: i64,\n"
           b_source "${b_source}")
    file(WRITE "${WORK}/app/src/com/example/b.anti" "${b_source}")
    anti_passes("the build after b grew its pair" "${WORK}/app" build ${tools})
    program_expect("the program after b grew its pair"
                   COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 24 OUT "")
    return()
endif()

# The program uses a, which uses b, and b hands its `T` to c. Only c changes,
# so the tree of b stays the same and its flag alone moves.
if(CASE STREQUAL "cache_import_in_place")
    string(CONCAT a_source
           "//! The module that gives b a class.\n\n"
           "import com.example.b;\n\n"
           "class Enemy\n{\n\tpub hp: int = 7,\n}\n\n"
           "/// The number of a value in place.\n"
           "pub fn value() -> int\n{\n"
           "\tlet e = Enemy { };\n\tb.hand(&e);\n\treturn e.hp;\n}\n")
    string(CONCAT b_source
           "//! The module between.\n\n"
           "import com.example.c;\n\n"
           "/// Hand `p` on.\n"
           "pub fn hand<T>(p: *T)\n{\n\tc.read(p);\n}\n")
    string(CONCAT c_source
           "//! The module that b hands its `T` to.\n\n"
           "/// Read what `p` points to.\n"
           "pub fn read<T>(p: *T)\n{\n\tlet x = p;\n}\n")
    import_project("${b_source}" "${a_source}")
    file(WRITE "${WORK}/app/src/com/example/c.anti" "${c_source}")
    anti_passes("the first build" "${WORK}/app" build ${tools})
    program_expect("the first program"
                   COMMAND "${WORK}/app/dist/${HOST}/dev/app${exe}"
                   STATUS 7 OUT "")
    string(REPLACE "let x = p;" "let x = *p;" c_source "${c_source}")
    file(WRITE "${WORK}/app/src/com/example/c.anti" "${c_source}")
    anti("${WORK}/app" status text build ${tools})
    if(status STREQUAL "0" OR
       NOT text MATCHES "a\\.anti:14:2: error: `hand<T>` copies `T`, so `Enemy`")
        message(FATAL_ERROR "the build after c copied its T ended with "
                            "${status} and printed\n${text}\nThe case expects "
                            "a.anti to be compiled again and refused")
    endif()
    return()
endif()

message(FATAL_ERROR "no case ${CASE}")
