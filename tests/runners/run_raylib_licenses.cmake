# raylib holds single-file libraries of other authors in src/external/, and a
# program that links raylib links some of them. The licence text of raylib in
# the runtime tree carries the notice of each one whose licence asks for it.
# The lists below name every file of src/external/ that a module or a platform
# file of raylib includes, apart from GLFW, whose zlib licence asks nothing of
# a binary. A release that brings another file fails here until someone read
# its licence. Modules written into WORK show first that each form of an
# include is found.
#
#   cmake -DRAYLIB=<raylib release> -DRUNTIME=<runtime tree> -DWORK=<dir>
#         -P tests/runners/run_raylib_licenses.cmake

cmake_minimum_required(VERSION 3.21)

# The notice travels with every copy: each file with its copyright line.
set(notices
    "qoa.h|Copyright (c) 2023, Dominic Szablewski"
    "qoaplay.c|Copyright (c) 2023 Dominic Szablewski"
    "qoi.h|Copyright (c) 2021, Dominic Szablewski"
    "par_shapes.h|Copyright (c) 2019 Philip Rideout"
    "cgltf.h|Copyright (c) 2018-2021 Johannes Kuhlmann"
    "cgltf.h|Copyright (c) 2010 Serge A. Zaitsev"
    "cgltf_write.h|Copyright (c) 2019-2021 Philip Rideout"
    "tinyobj_loader_c.h|Copyright (c) 2016 - 2019 Syoyo Fujita"
    "vox_loader.h|Copyright (c) 2021 Johann Nadalutti"
    "m3d.h|Copyright (C) 2020 bzt"
    "glad.h|Copyright (c) 2008-2018 The Khronos Group Inc.")
# In the public domain, under a licence that asks nothing of a binary, or
# with a choice of one. win32_clipboard.h is raylib's own and names no other
# author.
set(free miniaudio.h dr_wav.h dr_mp3.h dr_flac.h stb_vorbis.c jar_xm.h
    jar_mod.h sinfl.h sdefl.h rprand.h stb_rect_pack.h stb_truetype.h
    stb_image.h stb_image_write.h stb_image_resize2.h stb_perlin.h rltexgpu.h
    win32_clipboard.h)
# Behind a condition that no build of the tree sets. The last three belong to
# the platform file of RGFW, and the tree builds the one of GLFW.
set(unused dirent.h rlsw.h glad_gles2.h
    fix_win32_compatibility.h RGFW/RGFW.h RGFW/deps/minigamepad.h)

file(READ "${RUNTIME}/licenses/raylib.txt" text)
set(known ${free} ${unused})
foreach(entry IN LISTS notices)
    string(FIND "${entry}" "|" bar)
    string(SUBSTRING "${entry}" 0 ${bar} file)
    math(EXPR bar "${bar} + 1")
    string(SUBSTRING "${entry}" ${bar} -1 line)
    list(APPEND known "${file}")
    file(READ "${RAYLIB}/src/external/${file}" source)
    string(FIND "${source}" "${line}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "src/external/${file} of raylib holds no `${line}`")
    endif()
    string(FIND "${text}" "${file}: ${line}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "licenses/raylib.txt has no `${file}: ${line}`")
    endif()
endforeach()
foreach(sentence
        "The above copyright notice and this permission notice shall be"
        "obtaining a copy\nof this software"
        "distribute, sublicense, and/or sell copies of the Materials"
        "THE SOFTWARE IS PROVIDED \"AS IS\"")
    string(FIND "${text}" "${sentence}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "licenses/raylib.txt has no `${sentence}`")
    endif()
endforeach()

# Set `unnamed` to the files of external/ that the modules after `unnamed`
# include and no list names, and `<unnamed>_count` to the number of includes
# read. GLFW alone counts as a whole.
function(read_includes unnamed)
    set(found "")
    set(count 0)
    foreach(module IN LISTS ARGN)
        file(STRINGS "${module}" lines
             REGEX "#[ \t]*include[ \t]*[\"<]([^\">]*/)?external/")
        foreach(line IN LISTS lines)
            string(REGEX REPLACE
                   ".*#[ \t]*include[ \t]*[\"<]([^\">]*/)?external/([^\">]+)[\">].*"
                   "\\2" file "${line}")
            math(EXPR count "${count} + 1")
            if(NOT file IN_LIST known AND NOT file MATCHES "^glfw/")
                list(APPEND found "${file}")
            endif()
        endforeach()
    endforeach()
    set(${unnamed} "${found}" PARENT_SCOPE)
    set(${unnamed}_count ${count} PARENT_SCOPE)
endfunction()

file(MAKE_DIRECTORY "${WORK}")
file(WRITE "${WORK}/module.c" "#include \"external/one.h\"
    #include \"external/two/two.h\"    // A comment
#include \"external/qoa.h\"
#include \"external/glfw/src/init.c\"
#include \"external/glfw.h\"
")
file(WRITE "${WORK}/platform.c" "#   include \"../external/three.h\"
#include <external/four.h>
#include \"../external/win32_clipboard.h\"
")
read_includes(unnamed "${WORK}/module.c" "${WORK}/platform.c")
if(NOT unnamed STREQUAL "one.h;two/two.h;glfw.h;three.h;four.h" OR
   NOT unnamed_count EQUAL 8)
    message(FATAL_ERROR "of the includes written here the test found "
                        "`${unnamed}` in ${unnamed_count}")
endif()

file(GLOB modules "${RAYLIB}/src/*.[ch]" "${RAYLIB}/src/platforms/*.[ch]")
read_includes(unnamed ${modules})
if(NOT unnamed STREQUAL "")
    message(FATAL_ERROR "raylib includes ${unnamed} of src/external/, whose "
                        "licence this test does not name")
endif()
# Of these GLFW has 54.
if(unnamed_count LESS 90)
    message(FATAL_ERROR "found ${unnamed_count} includes of src/external/ "
                        "alone")
endif()
