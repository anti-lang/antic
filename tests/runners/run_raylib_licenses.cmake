# raylib holds single-file libraries of other authors in src/external/, and a
# program that links raylib links some of them. The licence text of raylib in
# the runtime tree carries the notice of each one whose licence asks for it.
# The lists below name every file of src/external/ that a module of raylib
# includes, apart from GLFW, whose zlib licence asks nothing of a binary. A
# release that brings another file fails here until someone read its licence.
#
#   cmake -DRAYLIB=<raylib release> -DRUNTIME=<runtime tree>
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
# with a choice of one.
set(free miniaudio.h dr_wav.h dr_mp3.h dr_flac.h stb_vorbis.c jar_xm.h
    jar_mod.h sinfl.h sdefl.h rprand.h stb_rect_pack.h stb_truetype.h
    stb_image.h stb_image_write.h stb_image_resize2.h stb_perlin.h rltexgpu.h)
# Behind a condition that no build of the tree sets.
set(unused dirent.h rlsw.h glad_gles2.h)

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

file(GLOB modules "${RAYLIB}/src/*.c" "${RAYLIB}/src/*.h")
set(count 0)
foreach(module IN LISTS modules)
    file(STRINGS "${module}" lines REGEX "#[ \t]*include \"external/[^/\"]+\"")
    foreach(line IN LISTS lines)
        string(REGEX REPLACE ".*\"external/([^\"]+)\".*" "\\1" file "${line}")
        math(EXPR count "${count} + 1")
        if(NOT file IN_LIST known)
            message(FATAL_ERROR "${module} includes external/${file}, whose "
                                "licence this test does not name")
        endif()
    endforeach()
endforeach()
if(count LESS 25)
    message(FATAL_ERROR "found ${count} files of src/external/ alone")
endif()
