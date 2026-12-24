/* The capture, the modules and the symbols of a stack trace.

   DESIGN: a trace is taken in two steps. The capture walks the frames.
   Per frame it records the module that holds the address, the build id
   of that module and its load base. macOS and Windows read every build
   id from the image in memory, and so does Linux for the image of the
   runtime. Linux reads the id of any other module from the symbol table
   of its file, which `load` reads whole once and keeps until exit. A
   program linked against glibc has frames in libc.so.6, so its first
   trace reads that file. Symbolising reads the symbol table and the line
   table. It runs only when a program asks for the names, so an error
   that is handled costs the walk and, on Linux, the first read of the
   file of each other module. The walk and the module of an address are
   calls of the platform layer, and the format of the module chooses the
   reader of its tables here. */

#include "trace.h"

#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fail.h"
#include "fault.h"
#include "license.h"
#include "platform.h"
#include "std.h"
#include "symbols.h"

static struct anti_text text_of(const char *s)
{
    struct anti_text t;

    t.ptr = (const unsigned char *)(s != NULL ? s : "");
    t.len = s != NULL ? (int64_t)strlen(s) : 0;
    return t;
}

static struct anti_text text_part(const char *s, size_t n)
{
    struct anti_text t;

    t.ptr = (const unsigned char *)(s != NULL ? s : "");
    t.len = s != NULL ? (int64_t)n : 0;
    return t;
}

/* The texts a lookup makes, kept for the life of the program so a frame
   may point at them. Equal texts are kept once. The paths and the build
   ids of the modules stand in a list of their own, which every capture
   searches, and the names and files that symbolising makes in another.
   Both are guarded by ANTI_RT_LOCK_TRACE_TEXTS.

   DESIGN: no text of a frame points into the image of a module. A
   library may be unloaded while a trace that holds a frame of it lives
   on, since the trace and its error are objects of the host. */
struct kept {
    struct kept *next;
    size_t length;
    char bytes[];   /* length bytes and a NUL */
};

static struct kept *kept_names;
static struct kept *kept_paths;

static struct anti_text keep_in(struct kept **list, const char *s, size_t n)
{
    struct kept *k;

    anti_rt_lock_hold(ANTI_RT_LOCK_TRACE_TEXTS);
    for (k = *list; k != NULL; k = k->next) {
        if (k->length == n && memcmp(k->bytes, s, n) == 0) {
            break;
        }
    }
    if (k == NULL) {
        k = n < SIZE_MAX - sizeof *k
                ? ANTI_FAULT(ALLOC, NULL, malloc(sizeof *k + n + 1))
                : NULL;
        if (k == NULL) {
            anti_rt_lock_release(ANTI_RT_LOCK_TRACE_TEXTS);
            anti_rt_out_of_memory(n < SIZE_MAX - sizeof *k
                                      ? (int64_t)(sizeof *k + n + 1)
                                      : INT64_MAX);
        }
        memcpy(k->bytes, s, n);
        k->bytes[n] = 0;
        k->length = n;
        k->next = *list;
        *list = k;
    }
    anti_rt_lock_release(ANTI_RT_LOCK_TRACE_TEXTS);
    return text_part(k->bytes, k->length);
}

static struct anti_text keep(const char *s, size_t n)
{
    return keep_in(&kept_names, s, n);
}

/* The name of a function as a person reads it, from the n bytes of its
   symbol at s: `List<int>.push` of the symbol `List$3cint$3e.push`. A
   name without an escape stays where it is when stable says s outlives
   the frame, and is kept otherwise. */
static struct anti_text function_name(const char *s, size_t n, bool stable)
{
    char *readable;
    size_t length;
    struct anti_text t;

    if (s == NULL || memchr(s, '$', n) == NULL) {
        return stable ? text_part(s, n) : keep(s, n);
    }
    readable = ANTI_FAULT(ALLOC, NULL, malloc(n + 1));
    if (readable == NULL) {
        anti_rt_out_of_memory((int64_t)n + 1);
    }
    length = anti_rt_symbol_unescape(s, n, readable, n);
    t = length > 0 ? keep(readable, length)
        : stable   ? text_part(s, n)
                   : keep(s, n);
    free(readable);
    return t;
}

/* The file of found as a kept text, below its directory where the line table
   names one. */
static struct anti_text file_of(const struct anti_found *found)
{
    size_t n = found->directory_length + 1 + found->file_length;
    struct anti_text t;
    char *path;

    if (found->directory_length == 0) {
        return text_part(found->file, found->file_length);
    }
    path = ANTI_FAULT(ALLOC, NULL, malloc(n));
    if (path == NULL) {
        anti_rt_out_of_memory((int64_t)n);
    }
    memcpy(path, found->directory, found->directory_length);
    path[found->directory_length] = '/';
    memcpy(path + found->directory_length + 1, found->file,
           found->file_length);
    t = keep(path, n);
    free(path);
    return t;
}

/* The build id of a notice, the digits of its line `build <id>` after
   the begin marker, or an empty text. No byte at or past room is read,
   and a notice of this program or of a table in memory passes
   SIZE_MAX. */
static struct anti_text notice_id(const char *notice, size_t room)
{
    static const char head[] = ANTI_NOTICE_BEGIN ANTI_NOTICE_BUILD;
    size_t at = sizeof head - 1;

    if (notice == NULL || room < at || strncmp(notice, head, at) != 0) {
        return text_of(NULL);
    }
    while (at < room && notice[at] != '\n' && notice[at] != 0) {
        at++;
    }
    if (at == room || notice[at] != '\n') {
        return text_of(NULL);
    }
    return text_part(notice + sizeof head - 1, at - (sizeof head - 1));
}

/* DESIGN: the files a symbol lookup reads stay in memory for the life of
   the program. They are the binaries of the modules on Linux and the
   objects of the debug map on macOS, where a dev build has one object
   per module. A second trace would read them again for nothing. The list
   has no bound, since a file past one would never be read and its frames
   would lose their lines. ANTI_RT_LOCK_TRACE_FILES guards it and the
   build ids of the Mach-O images below. */
struct loaded {
    struct loaded *next;
    char *path;
    uint8_t *bytes;
    size_t size;
};

static struct loaded *files;

/* The bytes of the file at path, read whole, or NULL. The relocations of
   a Mach-O object are resolved once, as it is read. */
static const struct loaded *load(const char *path, bool object)
{
    const struct loaded *found = NULL;
    struct loaded *l;

    anti_rt_lock_hold(ANTI_RT_LOCK_TRACE_FILES);
    for (l = files; l != NULL; l = l->next) {
        if (strcmp(l->path, path) == 0) {
            found = l->bytes != NULL ? l : NULL;
            anti_rt_lock_release(ANTI_RT_LOCK_TRACE_FILES);
            return found;
        }
    }
    l = ANTI_FAULT(ALLOC, NULL, malloc(sizeof *l));
    if (l != NULL) {
        int64_t size = 0;
        l->path = ANTI_FAULT(ALLOC, NULL, malloc(strlen(path) + 1));
        if (l->path == NULL) {
            free(l);
            l = NULL;
        } else {
            memcpy(l->path, path, strlen(path) + 1);
            /* A file that cannot be read whole leaves the entry without
               bytes, so it is not tried again. Memory that runs out for
               its bytes stops the program, as it does for the entry. */
            errno = 0;
            l->bytes = anti_rt_fs_read(path, &size);
            if (l->bytes == NULL && errno == ENOMEM) {
                anti_rt_lock_release(ANTI_RT_LOCK_TRACE_FILES);
                anti_rt_fail_memory("for the file %s of a trace", path);
            }
            l->size = l->bytes != NULL ? (size_t)size : 0;
            if (l->bytes != NULL && object) {
                anti_rt_macho_relocate(l->bytes, l->size);
            }
            l->next = files;
            files = l;
            found = l->bytes != NULL ? l : NULL;
        }
    }
    anti_rt_lock_release(ANTI_RT_LOCK_TRACE_FILES);
    if (l == NULL) {
        anti_rt_fail_memory("for the file %s of a trace", path);
    }
    return found;
}

/* The flag of a Mach-O header for an image in the cache of the system. */
#define MACHO_IN_CACHE 0x80000000u

/* The distance between where the image lies and where it was linked,
   which is its header against the address of its __TEXT segment. 0 where
   the header names no __TEXT. */
static intptr_t image_slide(const uint8_t *header)
{
    uint64_t vmaddr;

    if (!anti_rt_macho_text(header, SIZE_MAX, &vmaddr)) {
        return 0;
    }
    return (intptr_t)((uintptr_t)header - (uintptr_t)vmaddr);
}

/* The build ids the capture found, by the header of each image, so the
   symbol table of an image is read once. Each id is a kept copy, which
   outlives the image. The list has no bound, as the list of files. */
struct known_id {
    struct known_id *next;
    const uint8_t *header;
    struct anti_text id;
};

static struct known_id *known;

/* The build id of the Mach-O image at header, read by the symbol
   `anti_licenses`, which only an Anti binary has. An image of the system
   cache has none, and its table is not read. It points into the image. */
static struct anti_text macho_notice(const uint8_t *header)
{
    struct anti_macho_table t;
    uint32_t flags;
    uint64_t vaddr;
    intptr_t slide = image_slide(header);

    memcpy(&flags, header + 24, 4);
    if ((flags & MACHO_IN_CACHE) == 0 &&
        anti_rt_macho_table(header, SIZE_MAX, true, slide, &t) &&
        anti_rt_macho_symbol(&t, "anti_licenses", &vaddr)) {
        return notice_id((const char *)(uintptr_t)(vaddr + (uint64_t)slide),
                         SIZE_MAX);
    }
    return text_of(NULL);
}

/* The same id as a kept copy, read once per image. */
static struct anti_text macho_id(const uint8_t *header)
{
    struct anti_text id;
    struct known_id *k;

    anti_rt_lock_hold(ANTI_RT_LOCK_TRACE_FILES);
    for (k = known; k != NULL; k = k->next) {
        if (k->header == header) {
            id = k->id;
            anti_rt_lock_release(ANTI_RT_LOCK_TRACE_FILES);
            return id;
        }
    }
    id = macho_notice(header);
    if (id.len > 0) {
        id = keep_in(&kept_paths, (const char *)id.ptr, (size_t)id.len);
    }
    k = ANTI_FAULT(ALLOC, NULL, malloc(sizeof *k));
    if (k == NULL) {
        anti_rt_lock_release(ANTI_RT_LOCK_TRACE_FILES);
        anti_rt_out_of_memory((int64_t)sizeof *k);
    }
    k->header = header;
    k->id = id;
    k->next = known;
    known = k;
    anti_rt_lock_release(ANTI_RT_LOCK_TRACE_FILES);
    return id;
}

/* The build id of an ELF module, read by the symbol `anti_licenses` of
   its file, whose size bytes stand at file. Only an Anti binary has it. The
   file on disk may no longer be the one mapped, so the notice is read only
   inside a loaded segment of the module, which the id points into. */
static struct anti_text elf_notice(const struct anti_rt_module *m,
                                   const uint8_t *file, size_t size)
{
    uint64_t vaddr;
    uint64_t room;

    if (!anti_rt_elf_symbol(file, size, "anti_licenses", &vaddr)) {
        return text_of(NULL);
    }
    room = anti_rt_elf_loaded_room((const uint8_t *)m->headers,
                                   m->header_count, vaddr);
    if (room == 0) {
        return text_of(NULL);
    }
    return notice_id((const char *)(uintptr_t)(m->base + vaddr),
                     room < SIZE_MAX ? (size_t)room : SIZE_MAX);
}

/* The same id from the file that `load` keeps. */
static struct anti_text elf_id(const struct anti_rt_module *m)
{
    const struct loaded *l = load(m->path, false);

    return l != NULL ? elf_notice(m, l->bytes, l->size) : text_of(NULL);
}

/* The build id of the module, from the notice the platform layer found
   or from the reader of its format. It may point into the image. */
static struct anti_text module_id(const struct anti_rt_module *m)
{
    if (m->notice_read) {
        return notice_id(m->notice, SIZE_MAX);
    }
    switch (m->format) {
    case ANTI_RT_IMAGE_MACHO:
        return macho_id((const uint8_t *)(uintptr_t)m->base);
    case ANTI_RT_IMAGE_ELF:
        return elf_id(m);
    case ANTI_RT_IMAGE_PE:
        break;
    }
    return text_of(NULL);
}

void anti_rt_trace_frame(uint64_t address, struct anti_raw_frame *out)
{
    struct anti_rt_module m;
    struct anti_text id;

    memset(out, 0, sizeof *out);
    out->address = address;
    out->module = text_of(NULL);
    out->build_id = text_of(NULL);
    /* A return address follows the call, so the module is the one of the
       byte before it, which is the call. */
    if (address == 0 || !anti_rt_module_at(address - 1, &m)) {
        return;
    }
    out->module = keep_in(&kept_paths, m.path, strlen(m.path));
    out->base = m.base;
    id = module_id(&m);
    out->build_id =
        keep_in(&kept_paths, (const char *)id.ptr, (size_t)id.len);
}

/* The function and the line of address in the Mach-O image at header,
   from its symbol table in memory and the objects of its debug map. */
static void symbolize_macho(const uint8_t *header, uint64_t address,
                            struct anti_frame *out)
{
    struct anti_macho_table t;
    struct anti_found found;
    const char *object;
    const char *symbol;
    uint64_t start;
    uint64_t vaddr;
    intptr_t slide = image_slide(header);

    memset(&found, 0, sizeof found);
    if (!anti_rt_macho_table(header, SIZE_MAX, true, slide, &t)) {
        return;
    }
    vaddr = address - (uint64_t)slide;
    /* The name lies in __LINKEDIT of the image, which an unload takes
       away, so it is kept. */
    if (anti_rt_macho_function(&t, vaddr, &found)) {
        out->function = function_name(found.function, found.function_length,
                                       false);
    }
    if (anti_rt_macho_debug_map(&t, vaddr, &object, &symbol, &start)) {
        const struct loaded *l = load(object, true);
        if (l != NULL && anti_rt_macho_object_line(l->bytes, l->size, symbol,
                                                   vaddr - start, &found) &&
            found.file != NULL) {
            out->file = file_of(&found);
            out->line = found.line;
        }
    }
}

/* The function and the line of address in the ELF module, from the
   tables of its file. */
static void symbolize_elf(const struct anti_rt_module *m, uint64_t address,
                          struct anti_frame *out)
{
    struct anti_found found;
    const struct loaded *l = load(m->path, false);
    uint64_t vaddr = address - m->base;

    memset(&found, 0, sizeof found);
    if (l == NULL) {
        return;
    }
    if (anti_rt_elf_function(l->bytes, l->size, vaddr, &found)) {
        out->function = function_name(found.function, found.function_length,
                                       true);
    }
    if (anti_rt_elf_line(l->bytes, l->size, vaddr, &found) &&
        found.file != NULL) {
        out->file = file_of(&found);
        out->line = found.line;
    }
}

/* The function and the line of address from the debugger library of the
   system, which reads the PDB. The COFF name of an Anti function becomes
   its name in Anti through anti_rt_coff_demangle. */
static void symbolize_pe(const struct anti_rt_module *m, uint64_t address,
                         struct anti_frame *out)
{
    struct anti_rt_debug_answer answer;
    char name[ANTI_RT_SYMBOL_ROOM];

    anti_rt_debug_lookup(address, m->base, &answer);
    if (answer.function[0] != '\0') {
        size_t n = strlen(answer.function);
        size_t named =
            anti_rt_coff_demangle(answer.function, n, name, sizeof name);
        out->function = named > 0 ? function_name(name, named, false)
                                  : function_name(answer.function, n, false);
    }
    if (answer.file[0] != '\0') {
        out->file = keep(answer.file, strlen(answer.file));
        out->line = answer.line;
    }
}

void anti_rt_trace_symbolize(const struct anti_raw_frame *frame,
                             struct anti_frame *out)
{
    struct anti_rt_module m;
    uint64_t address = frame->address - 1;

    memset(out, 0, sizeof *out);
    out->address = frame->address;
    out->function = text_of(NULL);
    out->file = text_of(NULL);
    /* A return address follows the call, so the lookup takes the byte
       before it, which is the call and names its line. */
    if (frame->address == 0 || !anti_rt_module_at(address, &m)) {
        return;
    }
    switch (m.format) {
    case ANTI_RT_IMAGE_MACHO:
        symbolize_macho((const uint8_t *)(uintptr_t)m.base, address, out);
        break;
    case ANTI_RT_IMAGE_ELF:
        symbolize_elf(&m, address, out);
        break;
    case ANTI_RT_IMAGE_PE:
        symbolize_pe(&m, address, out);
        break;
    }
}

int64_t anti_rt_trace_module(const struct anti_raw_frame *frames, int64_t i)
{
    int64_t seen = 0;
    int64_t j;
    int64_t k;

    if (frames[i].base == 0) {
        return -1;
    }
    for (j = 0; j <= i; j++) {
        if (frames[j].base == 0) {
            continue;
        }
        for (k = 0; k < j && frames[k].base != frames[j].base; k++) {
        }
        if (k < j) {
            continue;
        }
        if (frames[j].base == frames[i].base) {
            return seen;
        }
        seen++;
    }
    return -1;
}

/* The room of one line of a trap, and of the numbers in it. */
enum { LINE_ROOM = 1024, NUMBERS_ROOM = 64 };

/* One line of a trap. A line that has no room for its rest leaves in parts.

   DESIGN: a line is one write, as in write_line of assert.c. Another thread
   may abort between two writes, and the program would end inside a line. */
struct trap_line {
    size_t used;
    char bytes[LINE_ROOM];
};

static void line_add(struct trap_line *l, const char *bytes, size_t n)
{
    if (n > sizeof l->bytes - l->used) {
        fwrite(l->bytes, 1, l->used, stderr);
        l->used = 0;
    }
    if (n > sizeof l->bytes) {
        fwrite(bytes, 1, n, stderr);
        return;
    }
    memcpy(l->bytes + l->used, bytes, n);
    l->used += n;
}

/* Add numbers in a form that fits NUMBERS_ROOM. */
ANTI_RT_PRINTF(2, 3) static void line_add_numbers(struct trap_line *l,
                                                  const char *format, ...)
{
    char numbers[NUMBERS_ROOM];
    va_list rest;

    va_start(rest, format);
    vsnprintf(numbers, sizeof numbers, format, rest);
    va_end(rest);
    line_add(l, numbers, strlen(numbers));
}

static void line_end(struct trap_line *l)
{
    line_add(l, "\n", 1);
    fwrite(l->bytes, 1, l->used, stderr);
    l->used = 0;
}

/* The build id of the module m for the line of a trap, from memory or from
   pages of the system. */
static struct anti_text trap_id(const struct anti_rt_module *m)
{
    struct anti_rt_pages file;
    struct anti_text id = text_of(NULL);

    if (m->notice_read) {
        return notice_id(m->notice, SIZE_MAX);
    }
    if (ANTI_RT_IMAGE_SYSTEM == ANTI_RT_IMAGE_MACHO) {
        return macho_notice((const uint8_t *)(uintptr_t)m->base);
    }
    if (ANTI_RT_IMAGE_SYSTEM == ANTI_RT_IMAGE_ELF &&
        anti_rt_pages_read(m->path, true, &file)) {
        id = elf_notice(m, file.bytes, file.size);
        anti_rt_pages_free(&file);
    }
    return id;
}

/* The bytes of stack that the names of a frame may take. The readers take
   less than a tenth of it. A trap on a stack with less left writes its raw
   frames, which take less than 8 KB. */
enum { NAME_STACK = 64 * 1024 };

/* The file whose line table gave the last line. Frames of one module follow
   each other, so it is read once for them. key is an address that tells it
   from any other: its path in the debug map, or the base of its module. */
struct name_file {
    uint64_t key;
    struct anti_rt_pages pages;
    bool trap;
};

static void name_file_close(struct name_file *file)
{
    if (file->pages.bytes != NULL) {
        anti_rt_pages_free(&file->pages);
    }
    file->key = 0;
}

/* Hold the file at path in file, and give whether it could be read. */
static bool name_file_open(struct name_file *file, uint64_t key,
                           const char *path, bool object)
{
    if (file->key != key) {
        name_file_close(file);
        file->key = key;
        if (anti_rt_pages_read(path, file->trap, &file->pages) && object) {
            anti_rt_macho_relocate(file->pages.bytes, file->pages.size);
        }
    }
    return file->pages.bytes != NULL;
}

/* The name of a frame as it is written: function bytes of the function and
   its blank, and used bytes with the place. */
struct name_room {
    char *bytes;
    size_t size;
    size_t function;
    size_t used;
};

/* Write the function of found. The linker puts `_mh_execute_header` at the
   start of a program, and a program without its other symbols has it before
   every address, so it names no function. */
static void name_function(struct name_room *r, const struct anti_found *found)
{
    static const char header[] = "_mh_";
    size_t n = found->function_length;

    if (n == 0 || r->size == 0 ||
        (n >= sizeof header - 1 &&
         memcmp(found->function, header, sizeof header - 1) == 0)) {
        return;
    }
    n = anti_rt_symbol_unescape(found->function, n, r->bytes + 1,
                                r->size - 1);
    if (n == 0) {
        n = found->function_length;
        if (n > r->size - 1) {
            return;
        }
        memcpy(r->bytes + 1, found->function, n);
    }
    r->bytes[0] = ' ';
    r->function = n + 1;
    r->used = n + 1;
}

/* Write the place of found after the function, where the whole of it has
   room. */
static void name_place(struct name_room *r, const struct anti_found *found)
{
    size_t room = r->size - r->used;
    int n;

    if (r->used == 0 || found->file == NULL) {
        return;
    }
    n = snprintf(r->bytes + r->used, room, " %.*s%s%.*s:%" PRId64,
                 anti_rt_print_width((int64_t)found->directory_length),
                 found->directory_length > 0 ? found->directory : "",
                 found->directory_length > 0 ? "/" : "",
                 anti_rt_print_width((int64_t)found->file_length),
                 found->file, found->line);
    if (n > 0 && (size_t)n < room) {
        r->used += (size_t)n;
    }
}

/* Whether file holds the object that the image of the module m was linked
   with. object is its path in the debug map of t.

   DESIGN: a wrong line is worse than none, and `anti build` writes an object
   again while an old program runs. An object of antic holds a digest of its
   code and its lines in a symbol, which the debug map names, so the two are
   compared. An object of a C compiler has none, and the times decide. They do
   not see a copy of an old program that is newer than the object. */
static bool same_object(const struct anti_macho_table *t, const char *object,
                        const struct name_file *file,
                        const struct anti_rt_module *m)
{
    const char *id = anti_rt_macho_object_id(t, object);

    return id != NULL ? anti_rt_macho_object_has(file->pages.bytes,
                                                 file->pages.size, id)
                      : anti_rt_older_than_program(file->pages.changed,
                                                   m->path);
}

/* Whether file holds the bytes that the ELF module m was loaded from. A
   build replaces a library while a program that loaded it runs. The program
   headers differ there, and so does the build id of the module that holds the
   runtime. */
static bool same_module(const struct name_file *file,
                        const struct anti_rt_module *m)
{
    const uint8_t *notice;
    struct anti_text id;
    size_t room;

    if (!anti_rt_elf_same_headers(file->pages.bytes, file->pages.size,
                                  (const uint8_t *)m->headers,
                                  m->header_count)) {
        return false;
    }
    if (!m->notice_read || m->notice == NULL) {
        return true;
    }
    id = notice_id(m->notice, SIZE_MAX);
    notice = anti_rt_elf_file_bytes(
        file->pages.bytes, file->pages.size, (const uint8_t *)m->headers,
        m->header_count, (uint64_t)(uintptr_t)id.ptr - m->base, &room);
    return id.len > 0 && notice != NULL && room >= (size_t)id.len &&
           memcmp(notice, id.ptr, (size_t)id.len) == 0;
}

/* Write the function and the place of address, which lies in the module m.

   DESIGN: the symbols of a Mach-O image stand in memory and those of an ELF
   module in its file. DbgHelp of Windows takes the heap and stands behind a
   lock, so a frame of a PE module has no name here. */
static void name_frame(struct name_room *r, const struct anti_rt_module *m,
                       uint64_t address, struct name_file *file)
{
    struct anti_found found;

    memset(&found, 0, sizeof found);
    if (ANTI_RT_IMAGE_SYSTEM == ANTI_RT_IMAGE_MACHO) {
        const uint8_t *header = (const uint8_t *)(uintptr_t)m->base;
        intptr_t slide = image_slide(header);
        uint64_t vaddr = address - (uint64_t)slide;
        struct anti_macho_table t;
        const char *object;
        const char *symbol;
        uint64_t start;
        struct anti_macho_starts starts;
        uint32_t flags;
        if (!anti_rt_macho_table(header, SIZE_MAX, true, slide, &t)) {
            return;
        }
        /* The images of the system lie in one cache, which names most of
           their functions. */
        memcpy(&flags, header + 24, 4);
        anti_rt_macho_starts(header, slide, &starts);
        if (anti_rt_macho_function(&t, vaddr, &found) &&
            ((flags & MACHO_IN_CACHE) != 0 ||
             !anti_rt_macho_function_between(&starts, found.start, vaddr))) {
            name_function(r, &found);
        }
        if (anti_rt_macho_debug_map(&t, vaddr, &object, &symbol, &start) &&
            name_file_open(file, (uint64_t)(uintptr_t)object, object, true) &&
            same_object(&t, object, file, m) &&
            anti_rt_macho_object_line(file->pages.bytes, file->pages.size,
                                      symbol, vaddr - start, &found)) {
            name_place(r, &found);
        }
    } else if (ANTI_RT_IMAGE_SYSTEM == ANTI_RT_IMAGE_ELF &&
               name_file_open(file, m->base, m->path, false) &&
               same_module(file, m)) {
        const uint8_t *bytes = file->pages.bytes;
        uint64_t vaddr = address - m->base;
        if (anti_rt_elf_function(bytes, file->pages.size, vaddr, &found)) {
            name_function(r, &found);
        }
        if (anti_rt_elf_line(bytes, file->pages.size, vaddr, &found)) {
            name_place(r, &found);
        }
    }
}

/* Whether the module of the runtime has the symbol of anti_rt_trace_named.
   A program that was stripped keeps the symbols it exports, and each would
   name every function up to the next. */
static bool symbols_kept(bool trap)
{
    static const char own[] = "anti_rt_trace_named";
    struct anti_rt_module m;
    struct anti_rt_pages file;
    uint64_t vaddr;
    bool kept = false;

    if (!anti_rt_module_at((uint64_t)(uintptr_t)anti_rt_trace_named, &m)) {
        return false;
    }
    if (ANTI_RT_IMAGE_SYSTEM == ANTI_RT_IMAGE_MACHO) {
        const uint8_t *header = (const uint8_t *)(uintptr_t)m.base;
        struct anti_macho_table t;
        return anti_rt_macho_table(header, SIZE_MAX, true,
                                   image_slide(header), &t) &&
               anti_rt_macho_symbol(&t, own, &vaddr);
    }
    if (anti_rt_pages_read(m.path, trap, &file)) {
        kept = anti_rt_elf_symbol(file.bytes, file.size, own, &vaddr);
        anti_rt_pages_free(&file);
    }
    return kept;
}

/* Whether the frames get names, for a trap or for a printed error. */
static bool frames_named(bool trap)
{
    return ANTI_RT_IMAGE_SYSTEM != ANTI_RT_IMAGE_PE &&
           anti_rt_backtrace_default.on != 0 &&
           anti_rt_stack_left() >= NAME_STACK && symbols_kept(trap);
}

bool anti_rt_trace_named(void)
{
    return frames_named(false);
}

int64_t anti_rt_trace_name(uint64_t address, unsigned char *room,
                           int64_t size)
{
    struct name_file file = {0, {NULL, 0, 0}, false};
    struct name_room r = {(char *)room, (size_t)size, 0, 0};
    struct anti_rt_module m;

    /* DESIGN: the default stands here as well as in anti_rt_trace_named, so
       the link of a release program drops the readers. Windows reads it in
       neither. The link of a PE program takes this file whole for a capture
       alone, and antic writes no default into such a program. The byte
       before a return address is the call. */
    if (ANTI_RT_IMAGE_SYSTEM != ANTI_RT_IMAGE_PE &&
        anti_rt_backtrace_default.on != 0 && address != 0 &&
        anti_rt_module_at(address - 1, &m)) {
        name_frame(&r, &m, address - 1, &file);
        name_file_close(&file);
    }
    return (int64_t)r.used;
}

/* The count of the frames at the top of a trap that belong to the runtime.

   DESIGN: they are told by their names and not by a count, since the C
   compiler may put one function of the runtime into another. The functions
   that antic and the library call begin with `anti_rt_`, and those that they
   call in one file do not. So the frames up to the last `anti_rt_` go, among
   those before the first function of Anti, whose name alone holds a `.`. A
   frame without a name ends the search, and so does one with a line, which
   no function of the runtime has. */
static int64_t runtime_frames(const uint64_t *addresses, int64_t count,
                              struct name_file *file)
{
    static const char prefix[] = " anti_rt_";
    char bytes[LINE_ROOM - NUMBERS_ROOM];
    struct anti_rt_module m;
    int64_t last = 0;
    int64_t i;

    for (i = 0; i < count; i++) {
        struct name_room r = {bytes, sizeof bytes, 0, 0};
        if (addresses[i] == 0 || !anti_rt_module_at(addresses[i] - 1, &m)) {
            break;
        }
        name_frame(&r, &m, addresses[i] - 1, file);
        if (r.used == 0 || r.used > r.function ||
            memchr(bytes, '.', r.function) != NULL) {
            break;
        }
        if (r.function >= sizeof prefix - 1 &&
            memcmp(bytes, prefix, sizeof prefix - 1) == 0) {
            last = i + 1;
        }
    }
    return last < count ? last : 0;
}

/* DESIGN: the text of a trace names every module once, in the order the
   frames reach them, as `module <n> <build id> <base> <path>`. Each frame
   follows as its address and `<n>+<offset>` into its module, or `-`
   outside every module. That is the raw form a resolver matches to the
   symbols of a build by the id. The runtime writes it for a trap alone,
   and put_frames of src/std/anti/lang.anti writes the same lines for an
   error and for StackTrace.text.

   DESIGN: a trap may come from a handler of a signal, on a thread that
   holds a lock of the runtime or of the heap, and after the program
   damaged its heap. So this takes no memory of the heap, no lock of the
   runtime and no text that a capture kept. It asks the loader for each
   module again, reads a file into pages of the system and writes each line
   as it goes. The one lock is that of the stream, which a thread may take
   again, by the DESIGN of write_line in assert.c. It keeps the frames of
   two threads apart.

   DESIGN: a dev build names its own frames after the raw form, since the
   one who runs it stands beside the build. The raw form stays, so a
   resolver reads the line as before. */
void anti_rt_trace_write(const uint64_t *addresses, int64_t count)
{
    struct anti_raw_frame frames[ANTI_RT_TRACE_FRAMES];
    struct anti_rt_module m;
    struct trap_line line;
    struct name_file file = {0, {NULL, 0, 0}, true};
    bool named = frames_named(true);
    int64_t modules = 0;
    int64_t i;

    if (count > ANTI_RT_TRACE_FRAMES) {
        count = ANTI_RT_TRACE_FRAMES;
    }
    if (named) {
        int64_t top = runtime_frames(addresses, count, &file);
        addresses += top;
        count -= top;
    }
    line.used = 0;
    anti_rt_stream_hold(stderr);
    /* A return address follows the call, so the module is the one of the
       byte before it, as in anti_rt_trace_frame. */
    for (i = 0; i < count; i++) {
        struct anti_text id;
        memset(&frames[i], 0, sizeof frames[i]);
        frames[i].address = addresses[i];
        if (addresses[i] == 0 || !anti_rt_module_at(addresses[i] - 1, &m)) {
            continue;
        }
        frames[i].base = m.base;
        if (anti_rt_trace_module(frames, i) != modules) {
            continue;
        }
        id = trap_id(&m);
        line_add_numbers(&line, "module %" PRId64 " ", modules++);
        line_add(&line, id.len > 0 ? (const char *)id.ptr : "-",
                 id.len > 0 ? (size_t)id.len : 1);
        line_add_numbers(&line, " 0x%016" PRIx64 " ", m.base);
        line_add(&line, m.path, strlen(m.path));
        line_end(&line);
    }
    for (i = 0; i < count; i++) {
        const struct anti_raw_frame *f = &frames[i];
        int64_t number = anti_rt_trace_module(frames, i);
        if (number < 0) {
            line_add_numbers(&line, "0x%016" PRIx64 " -", f->address);
        } else {
            line_add_numbers(&line, "0x%016" PRIx64 " %" PRId64 "+0x%" PRIx64,
                             f->address, number, f->address - f->base);
        }
        if (named && number >= 0 && anti_rt_module_at(f->address - 1, &m)) {
            struct name_room r = {line.bytes + line.used,
                                  sizeof line.bytes - line.used - 1, 0, 0};
            name_frame(&r, &m, f->address - 1, &file);
            line.used += r.used;
        }
        line_end(&line);
    }
    name_file_close(&file);
    fflush(stderr);
    anti_rt_stream_release(stderr);
}
