# raylib, a library of the runtime archive, built for every target of
# ANTIC_MEDIA_TARGETS as lib/<target>/libraylib.a, or raylib.lib on
# Windows, and the module anti.raylib that binds it, std/anti/raylib.antl
# of the runtime archive.
#
# The source is the release that tools/raylib-pin names, which
# raylib-source.cmake fetches as ANTIC_RAYLIB_SOURCE.

set(ANTIC_RAYLIB_WORK "${CMAKE_BINARY_DIR}/native/raylib")

# DESIGN: LICENSE of the release names raylib alone. Its modules compile
# single-file libraries of src/external/ under the MIT licence as well, whose
# notice travels with every copy, and the loader of OpenGL holds a header of
# Khronos under the same terms. The licence text of raylib in the runtime
# tree carries them all, so a package and the notice of every program that
# links raylib do. Each copyright line comes from its source, and the test
# raylib_licenses names the files. The others of src/external/ are in the
# public domain, offer it as a choice or ask nothing of a binary.
set(antic_raylib_mit qoa.h qoaplay.c qoi.h par_shapes.h cgltf.h cgltf_write.h
    tinyobj_loader_c.h vox_loader.h m3d.h)
file(READ "${ANTIC_RAYLIB_SOURCE}/LICENSE" antic_raylib_text)
string(STRIP "${antic_raylib_text}" antic_raylib_text)
string(APPEND antic_raylib_text "\n\n"
    "raylib holds the libraries below, each under the MIT licence that "
    "follows them.\n\n")
foreach(file IN LISTS antic_raylib_mit)
    file(READ "${ANTIC_RAYLIB_SOURCE}/src/external/${file}" source)
    string(REGEX MATCHALL "Copyright \\([cC]\\) [0-9][^\n]*" lines "${source}")
    if(lines STREQUAL "")
        message(FATAL_ERROR "src/external/${file} of raylib names no copyright")
    endif()
    foreach(line IN LISTS lines)
        string(STRIP "${line}" line)
        string(APPEND antic_raylib_text "${file}: ${line}\n")
    endforeach()
endforeach()
file(READ "${ANTIC_RAYLIB_SOURCE}/src/external/vox_loader.h" source LIMIT 2048)
string(REGEX MATCH "Permission is hereby granted.*THE SOFTWARE\\." lines
       "${source}")
file(READ "${ANTIC_RAYLIB_SOURCE}/src/external/glad.h" source)
string(REGEX MATCH "\\*\\* Copyright \\(c\\) [-0-9]+ The Khronos.*IN THE MATERIALS\\."
       khronos "${source}")
if(lines STREQUAL "" OR khronos STREQUAL "")
    message(FATAL_ERROR "the sources of raylib hold no text of the MIT licence")
endif()
string(REGEX REPLACE "\n   " "\n" lines "${lines}")
string(REGEX REPLACE "^\\*\\* " "" khronos "${khronos}")
string(REGEX REPLACE "\n\\*\\* ?" "\n" khronos "${khronos}")
string(APPEND antic_raylib_text "\n${lines}\n\nglad.h: ${khronos}\n")
file(CONFIGURE OUTPUT "${ANTIC_RAYLIB_WORK}/licence.txt"
     CONTENT "@antic_raylib_text@" @ONLY NEWLINE_STYLE UNIX)
antic_native_license(raylib "${ANTIC_RAYLIB_WORK}/licence.txt")
# The four headers of raylib_public_headers in src/CMakeLists.txt of the
# release.
antic_native_headers(raylib "${ANTIC_RAYLIB_SOURCE}/src" raylib.h rcamera.h
    rlgl.h raymath.h)

# DESIGN: anti.raylib is no file of the tree. anti bind --clang writes it
# from the headers of ANTIC_RAYLIB_BIND_HEADERS of the pinned raylib with
# the pinned clang of ANTIC_CLANG_DIR, which stands alone on PATH, where
# anti looks outside a development tree. A tree of ANTI_DEPS_DIR has no
# deps/clang beside it, and a VM may keep its clang elsewhere. antic
# compiles the module into std/anti/ of the runtime archive in the
# package of the standard library, where a program finds it without -I.
# Eddie decided this on 2026-10-28 under "Feature freeze of 2026-10-14"
# in docs/decisions.md, after "Bindings" there, and added rlgl.h,
# raymath.h and rcamera.h by Q4 of "Answers of 2026-11-01". The headers
# name the same items on all six targets, so the build binds them for
# the host alone. Under ANTIC_RAYLIB_BIND_DEFINES no function of them
# needs a shim, and a shim that no library of the archive holds would
# fail the test raylib_module_symbols.
set(ANTIC_RAYLIB_BINDING "${ANTIC_RAYLIB_WORK}/binding")
set(antic_raylib_module "${ANTIC_RAYLIB_BINDING}/anti/raylib.anti")
set(antic_raylib_library "${ANTIC_RUNTIME_DIR}/std/anti/raylib.antl")
set(antic_raylib_headers "")
foreach(header IN LISTS ANTIC_RAYLIB_BIND_HEADERS)
    list(APPEND antic_raylib_headers "${ANTIC_RAYLIB_SOURCE}/src/${header}")
endforeach()
set(antic_raylib_defines "")
foreach(define IN LISTS ANTIC_RAYLIB_BIND_DEFINES)
    list(APPEND antic_raylib_defines -D "${define}")
endforeach()
antic_target_pins(antic_raylib_pins "")
add_custom_command(OUTPUT "${antic_raylib_module}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${ANTIC_RAYLIB_BINDING}"
    COMMAND "${CMAKE_COMMAND}" -E env "PATH=${ANTIC_CLANG_DIR}/bin"
        "$<TARGET_FILE:anti>" bind --clang ${antic_raylib_headers}
        ${antic_raylib_defines}
        --runtime "${ANTIC_RUNTIME_DIR}" -o "${ANTIC_RAYLIB_BINDING}/anti"
    DEPENDS anti ${antic_raylib_headers} ${antic_raylib_pins}
    VERBATIM)
add_custom_command(OUTPUT "${antic_raylib_library}"
    COMMAND antic -c --anti-internal -I "${ANTIC_RAYLIB_BINDING}"
        -I "${ANTIC_RUNTIME_DIR}/std"
        --license 0BSD --license-text "${PROJECT_SOURCE_DIR}/src/std/LICENSE"
        -o "${antic_raylib_library}" "${antic_raylib_module}"
    DEPENDS antic "${antic_raylib_module}"
    VERBATIM)
add_custom_target(raylib_module ALL DEPENDS "${antic_raylib_library}")
add_dependencies(raylib_module anti_std)

# DESIGN: anti.graphics is a module of src/std/ that imports anti.raylib,
# so it compiles after the binding, here, and not in the list of the
# standard library of CMakeLists.txt. It is Anti classes over raylib, by
# "Standard interfaces" in docs/anti-language-additions.md, and a program
# finds it in std/anti/ of the runtime archive as it finds anti.raylib.
# anti.audio stands on the sound part of raylib the same way. The loop of
# anti.graphics updates its music, so it compiles before that module.
# A library file holds copies of the generics of the modules it imports, and
# a link refuses one made from another tree, so the two follow those files.
set(antic_media_modules "${antic_raylib_library}")
set(antic_media_imports "")
foreach(module IN ITEMS lang math)
    list(APPEND antic_media_imports
        "${ANTIC_RUNTIME_DIR}/std/anti/${module}.antl")
endforeach()
foreach(module audio graphics)
    set(library "${ANTIC_RUNTIME_DIR}/std/anti/${module}.antl")
    add_custom_command(OUTPUT "${library}"
        COMMAND antic -c --anti-internal -I "${PROJECT_SOURCE_DIR}/src/std"
            -I "${ANTIC_RUNTIME_DIR}/std"
            --license 0BSD --license-text "${PROJECT_SOURCE_DIR}/src/std/LICENSE"
            -o "${library}" "${ANTIC_STD_SOURCE_DIR}/${module}.anti"
        DEPENDS antic "${ANTIC_STD_SOURCE_DIR}/${module}.anti"
            ${antic_media_modules} ${antic_media_imports}
        VERBATIM)
    list(APPEND antic_media_modules "${library}")
endforeach()
add_custom_target(graphics_module ALL DEPENDS ${antic_media_modules})
add_dependencies(graphics_module raylib_module)
# The modules of the runtime archive that are built here, for the last step
# of CMakeLists.txt.
set(ANTIC_STD_NATIVE_MODULES raylib audio graphics PARENT_SCOPE)

# The seven modules of the library. rglfw.c holds GLFW, and raudio.c the
# audio module over miniaudio. ANTIC_RAYLIB_CORE is compiled for rcore: it
# includes rcore.c of the release and adds the function that anti.graphics
# takes the flags of a closed window away with. Its header says why. It ends up
# in the programs of a user, so it stands in src/rt/ under 0BSD, and this
# recipe alone compiles it.
set(ANTIC_RAYLIB_SOURCES rcore rshapes rtextures rtext rmodels raudio rglfw)
set(ANTIC_RAYLIB_CORE "${PROJECT_SOURCE_DIR}/src/rt/raylib_core.c")

# DESIGN: raylib takes the ma_ functions from libminiaudio of the runtime
# tree, so a program that calls raylib's audio and miniaudio of its own
# holds one copy of each. raudio.c defines MINIAUDIO_IMPLEMENTATION before
# it includes miniaudio.h, and -Dminiaudio_c is the guard with which that
# header marks its implementation as included already, so raudio.c reads
# the declarations alone. The header it reads is raylib's copy in
# src/external/, which the test raylib_miniaudio_pin holds byte for byte
# equal to the header of the pinned miniaudio. The defines of raudio.c
# that shape the implementation, MA_NO_JACK, MA_NO_GENERATION and the
# others, and MA_COINIT_VALUE of 2, then shape nothing: the library is
# miniaudio.c as released, with every back end and COM initialised as a
# multithreaded apartment on Windows. A program of raylib links
# libminiaudio after libraylib.
set(ANTIC_RAYLIB_AUDIO -Dminiaudio_c)

# DESIGN: the desktop back end over GLFW with OpenGL 3.3, the default of
# raylib's own Makefile, with its flags, ANTIC_RAYLIB_CONFIGURATION of
# raylib-source.cmake. On Linux GLFW takes X11 alone and Wayland stays
# out, as docs/decisions.md records. The configuration is raylib's
# config.h, unchanged.
set(ANTIC_RAYLIB_DEFINES "")
foreach(define IN LISTS ANTIC_RAYLIB_CONFIGURATION)
    list(APPEND ANTIC_RAYLIB_DEFINES "-D${define}")
endforeach()

# DESIGN: raylib compiles with the warnings of its own Makefile,
# ANTIC_RAYLIB_WARNINGS of src/native/warnings.cmake. -fwrapv-pointer
# keeps the bounds check of stb_vorbis.c, which compares a pointer after
# an addition that may overflow, and which clang would otherwise fold to
# false.
set(ANTIC_RAYLIB_OPTIONS -fno-strict-aliasing -fwrapv-pointer)

# The system libraries a program of <target> links for raylib, beyond the
# C library that antic links for every program. On Linux they are the
# libraries of link_raylib_linux of src/antic/linker.c, so a program needs libGL.so.1 at
# start, by Q1 of "Answers of 2026-11-01" in docs/decisions.md. GLFW loads
# the extensions of X11 at run time. On macOS Cocoa and IOKit resolve
# every symbol, and GLFW loads OpenGL at run time. The frameworks below
# are the ones anti bind names for raylib.
set(ANTIC_RAYLIB_LIBS_linux GL,m,pthread,dl,rt,X11)
set(ANTIC_RAYLIB_FRAMEWORKS Cocoa IOKit CoreVideo OpenGL)

set(antic_raylib_probe "${PROJECT_SOURCE_DIR}/tests/abi/raylib_probe.c")
foreach(target IN LISTS ANTIC_MEDIA_TARGETS)
    antic_media_target(triple flags "${target}")
    antic_media_pins(pins "${target}")
    antic_static_library(name raylib "${target}")
    set(work "${ANTIC_RAYLIB_WORK}/${target}")
    set(library "${ANTIC_RUNTIME_DIR}/lib/${target}/${name}")
    antic_runtime_lib_file("${library}")
    set(platform "")
    if(target MATCHES "^linux-")
        set(platform -D_GLFW_X11)
    elseif(target MATCHES "^macos-")
        set(platform ${ANTIC_RAYLIB_WARNINGS_macos})
    else()
        set(platform ${ANTIC_RAYLIB_WARNINGS_windows} -DUNICODE)
    endif()
    set(compile "${CMAKE_C_COMPILER}" --target=${triple} -std=c99 -O2
        ${flags}
        "-ffile-prefix-map=${ANTIC_RAYLIB_SOURCE}=."
        "-ffile-prefix-map=${CMAKE_BINARY_DIR}=."
        "-ffile-prefix-map=${PROJECT_SOURCE_DIR}=.")
    set(objects "")
    foreach(source IN LISTS ANTIC_RAYLIB_SOURCES)
        set(input "${ANTIC_RAYLIB_SOURCE}/src/${source}.c")
        set(object "${work}/${source}.o")
        # raudio.c reads the declarations of miniaudio alone.
        set(module "")
        if(source STREQUAL "raudio")
            set(module ${ANTIC_RAYLIB_AUDIO})
        endif()
        # GLFW's Cocoa back end is Objective-C, which rglfw.c includes.
        # DESIGN: the pinned clang calls a class method through a stub
        # objc_msgSendClass$<selector>$<class> that the linker writes.
        # ld64.lld 23.1.1 writes the stubs of objc_msgSend$ and not these,
        # so the calls go through objc_msgSend as Apple's clang compiles
        # them for macOS 11.
        if(source STREQUAL "rglfw" AND target MATCHES "^macos-")
            set(module -x objective-c
                -fno-objc-msgsend-class-selector-stubs)
        endif()
        set(depends "${input}")
        set(check "")
        if(source STREQUAL "rcore")
            list(APPEND depends "${ANTIC_RAYLIB_CORE}")
            set(input "${ANTIC_RAYLIB_CORE}")
            # DESIGN: raylib compiles with its own warning flags, and the
            # lines of ours in the same file must be clean under ours. A
            # second reading of the file takes raylib as a system header,
            # which clang gives no warning for, and writes nothing.
            set(check COMMAND ${compile} ${ANTIC_C_WARNINGS}
                ${ANTIC_RAYLIB_OPTIONS} ${ANTIC_RAYLIB_DEFINES} ${platform}
                -isystem "${ANTIC_RAYLIB_SOURCE}/src"
                -isystem "${ANTIC_RAYLIB_SOURCE}/src/external/glfw/include"
                -fsyntax-only "${input}")
        endif()
        set(command ${compile} ${ANTIC_RAYLIB_WARNINGS} ${ANTIC_RAYLIB_OPTIONS}
            ${ANTIC_RAYLIB_DEFINES} ${platform}
            -I "${ANTIC_RAYLIB_SOURCE}/src"
            -I "${ANTIC_RAYLIB_SOURCE}/src/external/glfw/include"
            ${module} -c "${input}" -o "${object}")
        antic_native_compiled(raylib "${target}" ${command})
        add_custom_command(OUTPUT "${object}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${work}"
            ${check}
            COMMAND ${command}
            DEPENDS ${depends} ${pins}
            VERBATIM)
        list(APPEND objects "${object}")
    endforeach()
    add_custom_command(OUTPUT "${library}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${ANTIC_RUNTIME_DIR}/lib/${target}"
        COMMAND "${CMAKE_COMMAND}" -E rm -f "${library}"
        COMMAND "${ANTIC_LLVM_AR}" rcs "${library}" ${objects}
        DEPENDS ${objects}
        VERBATIM)

    # The C half of the test, compiled as a program of that target would
    # compile C against the library, with the headers of include/raylib/
    # of the runtime tree. On Linux it carries its own main.
    set(probe "${work}/raylib_probe.o")
    set(probe_main "")
    if(target MATCHES "^linux-")
        set(probe_main -DRAYLIB_PROBE_MAIN)
    endif()
    add_custom_command(OUTPUT "${probe}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${work}"
        COMMAND ${compile} ${ANTIC_C_WARNINGS} ${probe_main}
            -isystem "${ANTIC_RUNTIME_DIR}/include/raylib"
            -c "${antic_raylib_probe}" -o "${probe}"
        DEPENDS "${antic_raylib_probe}"
            "${ANTIC_RUNTIME_DIR}/include/raylib/raylib.h" ${pins}
        VERBATIM)
    add_custom_target(raylib_${target} ALL DEPENDS "${library}" "${probe}")
    antic_static_library(miniaudio_name miniaudio "${target}")
    set(miniaudio "${ANTIC_RUNTIME_DIR}/lib/${target}/${miniaudio_name}")

    set(expected "${PROJECT_SOURCE_DIR}/tests/abi/raylib_link.expected")
    if(target MATCHES "^linux-")
        antic_media_glibc_test(raylib_link_${target} "${target}"
            "${probe}" "${library},${miniaudio}" "${ANTIC_RAYLIB_LIBS_linux}"
            "${expected}")
        continue()
    endif()
    # The library links for every other target through antic, and on the
    # host the program runs.
    set(source "${PROJECT_SOURCE_DIR}/tests/abi/raylib_link.anti")
    set(options "")
    if(target MATCHES "^macos-")
        foreach(framework IN LISTS ANTIC_RAYLIB_FRAMEWORKS)
            string(APPEND options ",--framework,${framework}")
        endforeach()
        string(SUBSTRING "${options}" 1 -1 options)
    endif()
    antic_native_tests(raylib_run raylib_link "${target}"
        SOURCE "${source}"
        OBJECTS "${probe}" "${library}" "${miniaudio}"
        WORK "${ANTIC_RAYLIB_WORK}"
        OPTIONS "${options}")
endforeach()

# A program that calls raylib's audio and miniaudio of its own links both
# libraries. The test media_audio_link_<target> links such a program for
# every target, and media_audio_run runs the one of the host.
set(antic_media_audio_probe "${PROJECT_SOURCE_DIR}/tests/abi/media_audio_probe.c")
foreach(target IN LISTS ANTIC_MEDIA_TARGETS)
    antic_media_target(triple flags "${target}")
    antic_media_pins(pins "${target}")
    antic_static_library(raylib_name raylib "${target}")
    antic_static_library(miniaudio_name miniaudio "${target}")
    set(work "${ANTIC_RAYLIB_WORK}/${target}")
    set(libraries "${ANTIC_RUNTIME_DIR}/lib/${target}/${raylib_name}"
        "${ANTIC_RUNTIME_DIR}/lib/${target}/${miniaudio_name}")
    set(probe "${work}/media_audio_probe.o")
    set(probe_main "")
    if(target MATCHES "^linux-")
        set(probe_main -DMEDIA_AUDIO_PROBE_MAIN)
    endif()
    add_custom_command(OUTPUT "${probe}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${work}"
        COMMAND "${CMAKE_C_COMPILER}" --target=${triple} -std=c99 -O2 ${flags}
            "-ffile-prefix-map=${CMAKE_BINARY_DIR}=."
            "-ffile-prefix-map=${PROJECT_SOURCE_DIR}=."
            ${ANTIC_C_WARNINGS} ${probe_main}
            -isystem "${ANTIC_RUNTIME_DIR}/include/raylib"
            -isystem "${ANTIC_RUNTIME_DIR}/include/miniaudio"
            -c "${antic_media_audio_probe}" -o "${probe}"
        DEPENDS "${antic_media_audio_probe}"
            "${ANTIC_RUNTIME_DIR}/include/raylib/raylib.h"
            "${ANTIC_RUNTIME_DIR}/include/miniaudio/miniaudio.h" ${pins}
        VERBATIM)
    add_custom_target(media_audio_${target} ALL DEPENDS "${probe}")

    set(expected "${PROJECT_SOURCE_DIR}/tests/abi/media_audio_link.expected")
    if(target MATCHES "^linux-")
        list(JOIN libraries "," libraries)
        antic_media_glibc_test(media_audio_link_${target} "${target}"
            "${probe}" "${libraries}" "${ANTIC_RAYLIB_LIBS_linux}"
            "${expected}")
        continue()
    endif()
    set(source "${PROJECT_SOURCE_DIR}/tests/abi/media_audio_link.anti")
    set(options "")
    if(target MATCHES "^macos-")
        foreach(framework IN LISTS ANTIC_RAYLIB_FRAMEWORKS)
            string(APPEND options ",--framework,${framework}")
        endforeach()
        string(SUBSTRING "${options}" 1 -1 options)
    endif()
    list(JOIN libraries "," libraries)
    antic_native_tests(media_audio_run media_audio_link "${target}"
        SOURCE "${source}"
        OBJECTS "${probe}" "${libraries}"
        WORK "${ANTIC_RAYLIB_WORK}/media_audio"
        OPTIONS "${options}")
endforeach()

# A program that imports anti.raylib links for every target with no
# option beyond the target, and loads the system libraries of raylib.
# raylib_math_link_<target> links one that calls into raymath, rcamera
# and rlgl, by Q4 of "Answers of 2026-11-01" in docs/decisions.md.
foreach(target IN LISTS ANTIC_MEDIA_TARGETS)
    foreach(test "raylib_module_link|raylib" "raylib_math_link|raylib_math")
        string(REPLACE "|" ";" parts "${test}")
        list(GET parts 0 name)
        list(GET parts 1 program)
        add_test(NAME ${name}_${target}
            COMMAND "${CMAKE_COMMAND}" "-DANTIC=$<TARGET_FILE:antic>"
                "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                "-DSOURCE=${PROJECT_SOURCE_DIR}/tests/std/${program}.anti"
                "-DOBJDUMP=${ANTIC_RUNTIME_DIR}/bin/llvm-objdump${CMAKE_EXECUTABLE_SUFFIX}"
                "-DREADOBJ=${ANTIC_RUNTIME_DIR}/bin/llvm-readobj${CMAKE_EXECUTABLE_SUFFIX}"
                "-DTARGET=${target}"
                "-DWORK=${ANTIC_RAYLIB_WORK}/${program}/${target}"
                -P "${ANTIC_RUNNERS}/run_raylib_module.cmake")
    endforeach()
endforeach()

# Every example of docs/notes/graphics.md links for every target:
# graphics_hello is its first program and graphics_tree holds the sketch of
# the tree, which the test graphics_note_examples finds word for word.
# audio_bounce is the program of docs/v2-spec.md that draws and sounds. The
# programs together call every public function of anti.graphics and
# anti.audio.
set(antic_graphics_sources "")
foreach(name graphics_hello graphics_tree graphics_colors graphics_recorder
        graphics_window graphics_window_points graphics_input graphics_text_width
        graphics_sprites graphics_paint
        audio_bounce audio_recorder)
    list(APPEND antic_graphics_sources
        "${PROJECT_SOURCE_DIR}/tests/std/${name}.anti")
endforeach()
list(JOIN antic_graphics_sources "," antic_graphics_sources)
foreach(target IN LISTS ANTIC_MEDIA_TARGETS)
    add_test(NAME graphics_link_${target}
        COMMAND "${CMAKE_COMMAND}" "-DANTIC=$<TARGET_FILE:antic>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DSOURCES=${antic_graphics_sources}"
            "-DMODULES=${ANTIC_STD_SOURCE_DIR}/audio.anti,${ANTIC_STD_SOURCE_DIR}/graphics.anti"
            "-DTARGET=${target}"
            "-DCLANG=${CMAKE_C_COMPILER}"
            "-DOBJDUMP=${ANTIC_RUNTIME_DIR}/bin/llvm-objdump${CMAKE_EXECUTABLE_SUFFIX}"
            "-DWORK=${ANTIC_RAYLIB_WORK}/graphics/${target}"
            -P "${ANTIC_RUNNERS}/run_graphics_link.cmake")
endforeach()

# Every function of anti.raylib resolves at the link on every target, by
# Q4 of "Answers of 2026-11-01": libraylib or libminiaudio of lib/<target>/
# defines it, so the module needs no shim.
list(JOIN ANTIC_MEDIA_TARGETS "," antic_raylib_targets)
add_test(NAME raylib_module_symbols
    COMMAND "${CMAKE_COMMAND}"
        "-DMODULE=${antic_raylib_module}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DOBJDUMP=${ANTIC_RUNTIME_DIR}/bin/llvm-objdump${CMAKE_EXECUTABLE_SUFFIX}"
        "-DTARGETS=${antic_raylib_targets}"
        -P "${ANTIC_RUNNERS}/run_raylib_symbols.cmake")

add_test(NAME raylib_licenses
    COMMAND "${CMAKE_COMMAND}" "-DRAYLIB=${ANTIC_RAYLIB_SOURCE}"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DWORK=${ANTIC_RAYLIB_WORK}/licenses"
            -P "${ANTIC_RUNNERS}/run_raylib_licenses.cmake")

add_test(NAME raylib_miniaudio_pin
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
            "-DRAYLIB=${ANTIC_RAYLIB_SOURCE}"
            "-DMINIAUDIO=${ANTIC_MINIAUDIO_SOURCE}"
            -P "${ANTIC_RUNNERS}/run_raylib_miniaudio_pin.cmake")
