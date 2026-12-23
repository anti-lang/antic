/* The format of the library file and the top of its reader: the magic,
   the checks that tie the format to the enums of its tables, the helpers
   the files share, and antl_header and antl_read, which read the header
   and hand the type table, the items and the IR to antl_read.c and
   antl_read_ir.c. */

#include "antl.h"
#include "antl_io.h"
#include "ast.h"
#include "ir.h"
#include "../rt/hash.h"

#include <string.h>

/* DESIGN: the file is a flat sequence of little-endian integers of fixed
   width. A string is a u32 byte count and the bytes. A float is the u64
   of its IEEE 754 bits. No pointer, padding or host byte order reaches the
   file. It stores enum values of types.h, sema.h and ir.h. These checks
   fail when one of them changes, and the version changes with it. */
_Static_assert(TYPE_STRUCT == 23, "raise ANTL_VERSION, then update this");
_Static_assert(TYPE_INTERFACE == 29, "raise ANTL_VERSION, then update this");
_Static_assert(SYMBOL_GLOBAL == 7, "raise ANTL_VERSION, then update this");
_Static_assert(CONST_SYMBOLIC == 8, "raise ANTL_VERSION, then update this");
_Static_assert(SYMBOLIC_CAST == 4, "raise ANTL_VERSION, then update this");
_Static_assert(TOKEN_KIND_COUNT == 108, "raise ANTL_VERSION, then update this");
_Static_assert(IR_CWCHAR == 10, "raise ANTL_VERSION, then update this");
_Static_assert(IR_UNREACHABLE == 64, "raise ANTL_VERSION, then update this");
_Static_assert(IR_FAIL_CHECK == 2, "raise ANTL_VERSION, then update this");
_Static_assert(IR_SYM == 7, "raise ANTL_VERSION, then update this");
_Static_assert(IR_EFFECTS_WRITES_ARGS == 2,
               "raise ANTL_VERSION, then update this");
_Static_assert(IR_EXT_ZERO == 2, "raise ANTL_VERSION, then update this");
_Static_assert(IR_CONST_AGG == 6, "raise ANTL_VERSION, then update this");
_Static_assert(IR_AGG_ARRAY == 2, "raise ANTL_VERSION, then update this");
_Static_assert(IR_FORM_CLASS == 3, "raise ANTL_VERSION, then update this");
_Static_assert(IR_SYM_OP == 3, "raise ANTL_VERSION, then update this");

const uint8_t antl_magic[4] = {'A', 'N', 'T', 'L'};

bool antl_name_equals(const struct name *n, const char *s)
{
    return n->length == strlen(s) && memcmp(n->text, s, n->length) == 0;
}

const struct interface *antl_library(const struct reader *r,
                                     const struct name *module)
{
    size_t i;

    for (i = 0; i < r->library_count; i++) {
        if (antl_name_equals(module, r->libraries[i]->module)) {
            return r->libraries[i];
        }
    }
    return NULL;
}

struct type *antl_public_type(const struct interface *lib,
                              const struct name *name)
{
    size_t i;

    for (i = 0; i < lib->item_count; i++) {
        const struct symbol *sym = lib->items[i];
        if (sym->kind == SYMBOL_STRUCT && types_same_name(&sym->name, name)) {
            return sym->type;
        }
    }
    return NULL;
}

bool antl_starts(const uint8_t *data, size_t size)
{
    return size >= sizeof antl_magic &&
           memcmp(data, antl_magic, sizeof antl_magic) == 0;
}

/* The count bytes at at as a little-endian number, at most eight. */
static uint64_t word_at(const uint8_t *at, size_t count)
{
    uint64_t v = 0;
    size_t i;

    for (i = 0; i < count; i++) {
        v |= (uint64_t)at[i] << (8 * i);
    }
    return v;
}

/* DESIGN: the file carries its length and a checksum of all its bytes but
   the checksum itself, by answer 1 of "Answers of 2026-12-23" in
   docs/v2-decisions.md. The checksum is the mix of src/rt/hash.h over
   words of eight bytes, which is a bijection in the word and in what
   came before. Every change inside one word therefore gives another
   checksum, for sure, and any other change does but for one in 2^64.
   SHA-256 costs six times as much, a tenth of the build of a small
   program. The check guards against damage alone. Whoever changes a file on
   purpose can seal it again, so the reader and the verifier still hold
   every record to its rules. */
static uint64_t mix_words(uint64_t h, const uint8_t *data, size_t size)
{
    size_t i;

    for (i = 0; size - i >= 8; i += 8) {
        h = anti_rt_hash_mix(h ^ word_at(data + i, 8));
    }
    if (i < size) {
        h = anti_rt_hash_mix(h ^ word_at(data + i, size - i));
    }
    return h;
}

/* The length stands before the checksum, so it needs no word at the
   end. */
static uint64_t checksum(const uint8_t *data, size_t size)
{
    uint64_t h = mix_words(ANTI_HASH_START, data, ANTL_CHECKSUM_AT);

    return mix_words(h, data + ANTL_PREFIX_SIZE, size - ANTL_PREFIX_SIZE);
}

static void put_word(uint8_t *at, uint64_t v)
{
    size_t i;

    for (i = 0; i < 8; i++) {
        at[i] = (uint8_t)(v >> (8 * i));
    }
}

void antl_seal(uint8_t *data, size_t size)
{
    put_word(data + ANTL_LENGTH_AT, size);
    put_word(data + ANTL_CHECKSUM_AT, checksum(data, size));
}

size_t antl_length(const uint8_t *data, size_t size)
{
    uint64_t length;

    if (size < ANTL_PREFIX_SIZE) {
        return size;
    }
    length = word_at(data + ANTL_LENGTH_AT, 8);
    return length < size ? (size_t)length : size;
}

/* Whether the file is as long as it says and gives the checksum it
   holds. */
static bool is_whole(const struct reader *r)
{
    return r->size >= ANTL_PREFIX_SIZE &&
           word_at(r->data + ANTL_LENGTH_AT, 8) == r->size &&
           word_at(r->data + ANTL_CHECKSUM_AT, 8) ==
               checksum(r->data, r->size);
}

/* Read what stands before the package header. The version comes first, so
   a file of another version gets the message that names it. */
static bool read_prefix(struct reader *r)
{
    uint32_t version;

    if (!antl_starts(r->data, r->size)) {
        antl_fail(r, "is not a library file");
        return false;
    }
    r->pos = sizeof antl_magic;
    version = antl_get_u32(r);
    if (!r->failed && version != ANTL_VERSION) {
        antl_fail(r, "was written by another version of antic");
    } else if (!r->failed && !is_whole(r)) {
        antl_fail(r, "is damaged, its checksum does not match its bytes");
    }
    r->pos = ANTL_PREFIX_SIZE;
    return !r->failed;
}

static void read_header(struct reader *r, struct interface *out)
{
    struct package *p = &out->package;
    struct package_dependency *deps;
    const char **lines;
    uint32_t i;

    memset(out, 0, sizeof *out);
    if (!read_prefix(r)) {
        return;
    }
    p->name = antl_get_cstr(r);
    p->version = antl_get_cstr(r);
    p->dependency_count = antl_get_count(r, 12);
    deps = antl_allocate(r, p->dependency_count, sizeof *deps);
    for (i = 0; i < p->dependency_count && !r->failed; i++) {
        deps[i].name = antl_get_cstr(r);
        deps[i].constraint = antl_get_cstr(r);
        deps[i].url = antl_get_cstr(r);
    }
    p->dependencies = deps;
    p->license = antl_get_cstr(r);
    p->license_text = antl_get_cstr(r);
    p->attribution_count = antl_get_count(r, 4);
    lines = antl_allocate(r, p->attribution_count, sizeof *lines);
    for (i = 0; i < p->attribution_count && !r->failed; i++) {
        lines[i] = antl_get_cstr(r);
    }
    p->attribution = lines;
    out->module = antl_get_cstr(r);
    out->import_count = antl_get_count(r, 4);
    out->imports = antl_allocate(r, out->import_count, sizeof *out->imports);
    for (i = 0; i < out->import_count && !r->failed; i++) {
        out->imports[i] = antl_get_cstr(r);
    }
    out->framework_count = antl_get_count(r, 4);
    out->frameworks = antl_allocate(r, out->framework_count,
                                    sizeof *out->frameworks);
    for (i = 0; i < out->framework_count && !r->failed; i++) {
        out->frameworks[i] = antl_get_cstr(r);
    }
    out->doc = antl_get_cstr(r);
}

bool antl_header(const uint8_t *data, size_t size, struct arena *arena,
                 struct interface *out, char *error, size_t error_size)
{
    struct reader r;

    memset(&r, 0, sizeof r);
    r.data = data;
    r.size = size;
    r.error = error;
    r.error_size = error_size;
    r.arena = arena;
    read_header(&r, out);
    return !r.failed;
}

struct interface *antl_read(const uint8_t *data, size_t size,
                            const struct antl_context *in, char *error,
                            size_t error_size)
{
    struct reader r;
    size_t i;

    memset(&r, 0, sizeof r);
    r.data = data;
    r.size = size;
    r.error = error;
    r.error_size = error_size;
    r.arena = in->arena;
    r.types = in->types;
    r.libraries = in->libraries;
    r.library_count = in->library_count;
    r.iface = arena_alloc(in->arena, sizeof *r.iface);
    read_header(&r, r.iface);
    for (i = 0; i < r.iface->import_count && !r.failed; i++) {
        struct name imported;
        imported.text = r.iface->imports[i];
        imported.length = strlen(imported.text);
        if (antl_library(&r, &imported) == NULL) {
            antl_fail(&r, "needs module `%s`", imported.text);
        }
    }
    if (!r.failed) {
        antl_read_generic_copies(&r);
    }
    if (!r.failed) {
        antl_read_types(&r);
    }
    if (!r.failed) {
        antl_read_items(&r);
    }
    antl_read_fn_defaults(&r);
    if (!r.failed) {
        antl_read_generics(&r);
    }
    if (!r.failed) {
        antl_read_ir(&r, in->program);
    }
    antl_later_version(&r);
    for (i = 0; !r.failed && i < r.iface->generic_count; i++) {
        const struct item *it = r.iface->generics[i];
        ir_generic_add(in->program, r.iface->module, it->name.text,
                       it->name.length, it->digest);
    }
    if (!r.failed && r.pos != r.size) {
        antl_damaged(&r);
    }
    return r.failed ? NULL : r.iface;
}
