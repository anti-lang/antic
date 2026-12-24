/* The C header antic writes for a library: the structs, unions,
   constants and functions it exports, the `?T` of an exported
   signature, the functions of a struct and the include
   guard. */

#include "../binary_stdio.h"
#include "check.h"
#include "pipeline.h"
#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "header.h"
#include "lexer.h"
#include "parser.h"
#include "sema.h"
#include "types.h"

/* Check source as module path, make its interface and write the header
   that antic writes for it into out. Returns false when the source does
   not check. */
static bool header_text(const char *path, const char *source,
                        struct text *out)
{
    struct checked c;
    struct interface iface;
    const struct interface *ifaces[1];
    bool ok;

    checked_run_as(&c, path, source);
    ok = c.ok;
    if (c.parsed && !c.ok) {
        check_failures++;
        fprintf(stderr, "header source does not check: %s\n",
                c.diags.count > 0 ? c.diags.items[0].message : "");
    } else if (ok) {
        sema_interface(c.module, path, &c.arena, &iface);
        ifaces[0] = &iface;
        header_write(out, "geo", ifaces, 1);
    }
    checked_release(&c);
    return ok;
}

/* Check source as module path, make its interface and compare the header
   that antic writes for it. */
static void header_of(const char *path, const char *source,
                      const char *expected)
{
    struct text out = {0};

    if (header_text(path, source, &out)) {
        CHECK_STR(text_cstr(&out), expected);
    }
    text_free(&out);
}

/* A `?T` of an exported signature is named by its T, an enum and a struct
   by their C names. */
static void element_names(void)
{
    struct text out = {0};

    if (header_text("com.example.geo",
                    "export enum Color { Red, Blue }\n"
                    "export struct Shape { side: i32 }\n"
                    "export fn pair(c: ?Color, s: ?Shape,"
                    " b: ?[2]*Shape) -> i64 { return 0; }\n",
                    &out)) {
        CHECK(strstr(text_cstr(&out),
                     "int64_t pair(struct anti_opt_5Color c, "
                     "struct anti_opt_5Shape s, "
                     "struct anti_opt_a2_ptr_5Shape b);\n") != NULL);
    }
    text_free(&out);
}

/* The name of a `?T` writes the length before a user type name, so `?slice_int` of a struct and `?[]int` have two
   names, by 4 of "Answers of 2026-11-20" in docs/decisions.md. A built-in
   name keeps its form. No header holds a `?[]int`, since C cannot
   represent a slice, so the struct alone shows the length. */
static void optional_lengths(void)
{
    struct text out = {0};

    if (header_text("com.example.geo",
                    "export struct slice_int { n: i64 }\n"
                    "export fn pick(a: ?slice_int, c: ?i32) -> i64"
                    " { return 0; }\n",
                    &out)) {
        CHECK(strstr(text_cstr(&out),
                     "int64_t pick(struct anti_opt_9slice_int a, "
                     "struct anti_opt_i32 c);\n") != NULL);
    }
    text_free(&out);
}

/* Every public function of a struct has its prototype, and a private one
   has none. A `?T` that a function of a body alone names is declared
   before it, and no class declares anything. */
static void body_functions(void)
{
    static const char optional[] = "struct anti_opt_int {\n";
    struct text out = {0};
    const char *declared;
    const char *used;

    if (header_text("com.example.geo",
                    "export struct Account { total: i64,"
                    " pub fn deposits(self, n: i64) { self.total += n; }"
                    " pub fn split(self, p: ?int) -> int {"
                    " return p ?? 0; }"
                    " fn hidden(self) { } }\n"
                    "pub class Box { pub n: i64,"
                    " pub fn shown(self) -> i64 { return self.n; } }\n",
                    &out)) {
        CHECK(strstr(text_cstr(&out),
                     "void Account_deposits(Account * /* non-null */ self, "
                     "int64_t n);\n") != NULL);
        declared = strstr(text_cstr(&out), optional);
        used = strstr(text_cstr(&out),
                      "int64_t Account_split(Account * /* non-null */ self, "
                      "struct anti_opt_int p);\n");
        CHECK(declared != NULL && used != NULL && declared < used);
        CHECK(strstr(text_cstr(&out), "hidden") == NULL);
        CHECK(strstr(text_cstr(&out), "Box") == NULL);
    }
    text_free(&out);
}

/* The header of source holds text, and holds before in front of it. */
static void header_orders(const char *source, const char *before,
                          const char *text)
{
    struct text out = {0};
    const char *first;
    const char *second;

    if (header_text("com.example.geo", source, &out)) {
        first = strstr(text_cstr(&out), before);
        second = strstr(text_cstr(&out), text);
        CHECK(first != NULL && second != NULL && first < second);
    }
    text_free(&out);
}

/* The functions of the body of an exported enum, by T710. */
static void enum_functions(void)
{
    header_orders("export enum Mode: u8 { Read, Write,"
                  " pub fn next(self, p: ?int) -> int { return p ?? 0; } }\n",
                  "struct anti_opt_int {\n",
                  "int64_t Mode_next(uint8_t * /* non-null */ self, "
                  "struct anti_opt_int p);\n");
}

/* A name that the header writes before the definition of its struct has a
   declaration there, by T711. */
static void named_before(void)
{
    header_orders("export struct A { p: ?*B }\n"
                  "export struct B { q: ?*A }\n",
                  "typedef struct B B;\n", "    B *p;\n");
    header_orders("export struct A { b: B }\n"
                  "export struct B { q: ?*A }\n",
                  "typedef struct A A;\n", "    A *q;\n");
    header_orders("export struct A { cb: fn(*U) -> ?*B }\n"
                  "export union U { n: int }\n"
                  "export struct B { n: int }\n",
                  "typedef union U U;\n", "typedef struct A {\n");
    header_orders("export struct A { p: ?*?[2]?*B }\n"
                  "export struct B { n: int }\n",
                  "typedef struct B B;\n", "struct anti_opt_a2_optr_1B {\n");
    header_orders("export struct A { p: ?*?B, n: int }\n"
                  "export struct B { a: A }\n",
                  "} B;\n", "struct anti_opt_1B {\n");
    header_orders("export struct A { p: ?*?B, n: int }\n"
                  "export struct B { a: A }\n",
                  "struct anti_opt_1B;\n", "typedef struct A {\n");
}

/* The include guard of a header is its name in capitals, with its digits
   and capitals as they are and `_` for any other byte. The name of a
   header comes from `-o`, so `-o libGeo-3.a` names the header `Geo-3`. */
static void guard_names(void)
{
    struct checked c;
    struct interface iface;
    const struct interface *ifaces[1];
    struct text out = {0};

    checked_run_as(&c, "com.example.geo",
                   "export fn one() -> int { return 1; }\n");
    CHECK(c.ok);
    if (c.ok) {
        sema_interface(c.module, "com.example.geo", &c.arena, &iface);
        ifaces[0] = &iface;
        header_write(&out, "Geo-3", ifaces, 1);
        CHECK(strstr(text_cstr(&out), "#ifndef GEO_3_H\n#define GEO_3_H\n") !=
              NULL);
    }
    checked_release(&c);
    text_free(&out);
}

/* The words that C23 and C++20 added are reserved as the older ones are.
   The lists are 6.4.1 of C23 and [lex.key] of C++20. A name that C++ gives a
   meaning in one place alone, as final, is none. [P-11] */
static void later_words(void)
{
    static const char *const added[] = {
        "typeof", "typeof_unqual", "_BitInt", "_Decimal32", "_Decimal64",
        "_Decimal128", "char8_t", "concept", "consteval", "constinit",
        "co_await", "co_return", "co_yield", "requires"};
    static const char *const others[] = {"final", "override", "module"};
    struct name name;
    size_t i;

    for (i = 0; i < sizeof added / sizeof *added; i++) {
        name.text = added[i];
        name.length = strlen(added[i]);
        if (!header_is_keyword(&name)) {
            fprintf(stderr, "%s is no keyword\n", added[i]);
        }
        CHECK(header_is_keyword(&name));
    }
    for (i = 0; i < sizeof others / sizeof *others; i++) {
        name.text = others[i];
        name.length = strlen(others[i]);
        CHECK(!header_is_keyword(&name));
    }
}

void test_header(void)
{
    header_of("com.example.geo",
              "import anti.c;\n"
              "/// A point on the plane.\n"
              "export struct Vec2 {\n"
              "    /// Across.\n"
              "    x: c.int,\n"
              "    y: c.int,\n"
              "}\n"
              "export packed struct Tight { tag: u8, value: i32 }\n"
              "export struct Wide align(16) { a: i8, flags: u32 : 3 }\n"
              "export union Num { i: i64, d: f64 }\n"
              "export struct Holder { tags: [4]u8, cb: fn(c.long, ?*byte) -> bool,"
              " next: ?*Holder, prev: *Holder, n: Num }\n"
              "/// The largest count.\n"
              "export const LIMIT: int = 10;\n"
              "export const HALF: f64 = 0.5;\n"
              "export const ON: bool = true;\n"
              "export const NAME: str = \"g\\\"eo\";\n"
              "/// Dot product. The caller frees nothing.\n"
              "export fn dot(a: Vec2, b: *Vec2) -> c.int { return a.x * b.x; }\n"
              "export fn fill(p: *byte, n: c.size_t, w: c.wchar, u: u64) {}\n"
              "export struct Keys { register: c.int, NULL: c.int }\n"
              "export struct Breaks { a: u8, _: u32 : 0, b: u8 : 3 }\n"
              "export fn pick(default: c.int, new: c.int, k: Keys) -> c.int {\n"
              "    return default;\n"
              "}\n"
              "pub fn hidden() -> int { return 1; }\n",
              "/* geo.h, the C interface of com.example.geo, written by antic.\n"
              "   Do not edit. A failure that Anti cannot report calls abort(). */\n"
              "#ifndef GEO_H\n"
              "#define GEO_H\n"
              "\n"
              "#include <stdbool.h>\n"
              "#include <stddef.h>\n"
              "#include <stdint.h>\n"
              "\n"
              "#ifdef __cplusplus\n"
              "#define ANTI_ALIGNAS(n) alignas(n)\n"
              "extern \"C\" {\n"
              "#else\n"
              "#define ANTI_ALIGNAS(n) _Alignas(n)\n"
              "#endif\n"
              "\n"
              "/** A point on the plane. */\n"
              "typedef struct Vec2 {\n"
              "    /** Across. */\n"
              "    int32_t x;\n"
              "    int32_t y;\n"
              "} Vec2;\n"
              "\n"
              "#pragma pack(push, 1)\n"
              "typedef struct Tight {\n"
              "    uint8_t tag;\n"
              "    int32_t value;\n"
              "} Tight;\n"
              "#pragma pack(pop)\n"
              "\n"
              "typedef struct Wide {\n"
              "    ANTI_ALIGNAS(16) int8_t a;\n"
              "    uint32_t flags : 3;\n"
              "} Wide;\n"
              "\n"
              "typedef union Num {\n"
              "    int64_t i;\n"
              "    double d;\n"
              "} Num;\n"
              "\n"
              "typedef struct Holder {\n"
              "    uint8_t tags[4];\n"
              "    bool (*cb)(long, uint8_t *);\n"
              "    struct Holder *next;\n"
              "    struct Holder * /* non-null */ prev;\n"
              "    Num n;\n"
              "} Holder;\n"
              "\n"
              "typedef struct Keys {\n"
              "    int32_t register_;\n"
              "    int32_t NULL_;\n"
              "} Keys;\n"
              "\n"
              "typedef struct Breaks {\n"
              "    uint8_t a;\n"
              "    uint32_t : 0;\n"
              "    uint8_t b : 3;\n"
              "} Breaks;\n"
              "\n"
              "/** The largest count. */\n"
              "#define LIMIT ((int64_t)10)\n"
              "#define HALF 0.5\n"
              "#define ON true\n"
              "static const char NAME[] = \"g\\\"eo\";\n"
              "\n"
              "/** Dot product. The caller frees nothing. */\n"
              "int32_t dot(Vec2 a, Vec2 * /* non-null */ b);\n"
              "void fill(uint8_t * /* non-null */ p, uint64_t n, "
              "wchar_t w, "
              "uint64_t u);\n"
              "int32_t pick(int32_t default_, int32_t new_, Keys k);\n"
              "\n"
              "#ifdef __cplusplus\n"
              "}\n"
              "#endif\n"
              "\n"
              "#endif\n");
    element_names();
    optional_lengths();
    body_functions();
    enum_functions();
    named_before();
    guard_names();
    later_words();
}
