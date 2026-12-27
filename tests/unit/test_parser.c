/* The tree the parser builds, its errors and its depth limit. */

#include "../binary_stdio.h"
#include "check.h"
#include "pipeline.h"
#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "lexer.h"
#include "parser.h"
#include "text.h"
#include "types.h"

#include <stdlib.h>

struct expected_error {
    int line;
    int column;
    const char *message;
};

static void errors(const char *source, const struct expected_error *expected,
                   size_t n)
{
    struct parsed p;
    size_t i;

    parsed_run(&p, source);
    CHECK(!p.ok);
    CHECK(p.diags.count == n);
    for (i = 0; i < p.diags.count; i++) {
        if (i >= n || p.diags.items[i].line != expected[i].line ||
            p.diags.items[i].column != expected[i].column ||
            strcmp(p.diags.items[i].message, expected[i].message) != 0) {
            check_failures++;
            fprintf(stderr, "diagnostic %zu: %d:%d: %s\n", i,
                    p.diags.items[i].line, p.diags.items[i].column,
                    p.diags.items[i].message);
        }
    }
    parsed_release(&p);
}

/* head, then open n times, then middle, then close n times, then tail. */
static char *nested(const char *head, const char *open, size_t n,
                    const char *middle, const char *close, const char *tail)
{
    struct text out = {0};
    size_t i;

    text_append(&out, head);
    for (i = 0; i < n; i++) {
        text_append(&out, open);
    }
    text_append(&out, middle);
    for (i = 0; i < n; i++) {
        text_append(&out, close);
    }
    text_append(&out, tail);
    return out.data;
}

/* The parser takes source when deep is false, and refuses it with the
   message of the depth limit first when deep is true. */
static void depth(char *source, bool deep)
{
    struct parsed p;

    parsed_run(&p, source);
    if (deep) {
        CHECK(!p.ok);
        CHECK(p.diags.count >= 1);
        if (p.diags.count >= 1) {
            CHECK_STR(p.diags.items[0].message,
                      "nesting deeper than 256 levels");
        }
    } else {
        CHECK(p.ok);
    }
    parsed_release(&p);
    free(source);
}

/* Each form that nests, once below the limit and once 200000 levels
   deep, which would overflow the stack without it. */
static void depth_limit(void)
{
    static const size_t levels[2] = {100, 200000};
    size_t i;

    for (i = 0; i < 2; i++) {
        bool deep = i == 1;
        size_t n = levels[i];
        depth(nested("fn f() -> int { return ", "(", n, "1", ")", "; }\n"),
              deep);
        depth(nested("fn f() -> int { return ", "- ", n, "1", "", "; }\n"),
              deep);
        depth(nested("fn f() { ", "{ ", n, "", "} ", "}\n"), deep);
        depth(nested("fn f(p: ", "*", n, "int", "", ") { }\n"), deep);
        depth(nested("fn f(p: ", "[]", n, "int", "", ") { }\n"), deep);
        depth(nested("fn f(p: ?*int) -> *int { return ", "p ?? ", n, "q",
                     "", "; }\n"),
              deep);
        /* `defer defer` is refused at the inner `defer`, before any
           statement inside it is read, so neither form nests. */
        {
            struct parsed d;
            char *source = nested("fn f() { ", "defer ", n, "g();", "",
                                  " }\n");
            parsed_run(&d, source);
            CHECK(!d.ok);
            CHECK(d.diags.count >= 1);
            if (d.diags.count >= 1) {
                CHECK_STR(d.diags.items[0].message,
                          "`defer` inside a `defer`");
            }
            parsed_release(&d);
            free(source);
        }
        depth(nested("fn f(s: ?int) { if let a = s { } ",
                     "else if let a = s { } ", n, "", "", "}\n"),
              deep);
        depth(nested("fn f() -> int { return f\"{", "(", n, "1", ")",
                     "}\"; }\n"),
              deep);
        /* A chain the parser builds in a loop is as deep as it is
           long, and every walk over the tree recurses along it. */
        depth(nested("fn f() -> int { return 1", " + 1", n, "", "",
                     "; }\n"),
              deep);
        depth(nested("fn f() -> bool { return 1", " < 1", n, "", "",
                     "; }\n"),
              deep);
        depth(nested("fn f() -> int { return a", ".b", n, "", "",
                     "; }\n"),
              deep);
        depth(nested("fn f() { g", "()", n, "", "", "; }\n"), deep);
        depth(nested("fn f() -> int { return a", "[0]", n, "", "",
                     "; }\n"),
              deep);
        depth(nested("fn f() -> int { return 1", " as int", n, "", "",
                     "; }\n"),
              deep);
        /* The scan of `<` for type arguments recurses once per `<`, `(`
           and prefix of a type. */
        depth(nested("fn f() -> bool { return ", "a < ", n, "a", "",
                     "; }\n"),
              deep);
        depth(nested("fn f() -> int { return a<", "*", n, "int>()", "",
                     "; }\n"),
              deep);
        if (deep) {
            depth(nested("fn f() { let x = a<", "(", n, "", "", "; }\n"),
                  deep);
        }
    }
    /* A chain inside a nesting counts from where it stands. */
    for (i = 0; i < 2; i++) {
        char *chain = nested("1", " + 1", i == 0 ? 100 : 200, "", "", "");
        depth(nested("fn f() -> int { return ", "(", 100, chain, ")",
                     "; }\n"),
              i == 1);
        free(chain);
    }
    /* The tree inside an `{expr}` counts toward the chain around the
       literal, by M308 of docs/audit/summary.md. */
    for (i = 0; i < 2; i++) {
        size_t n = i == 0 ? 100 : 200;
        char *inner = nested("1", " + 1", n, "", "", "");
        char *head = nested("fn f() -> int { return f\"{", "", 0, inner, "",
                            "}\"");
        depth(nested(head, " + 1", n, "", "", "; }\n"), i == 1);
        free(head);
        free(inner);
    }
    /* A block at the depth limit gives one message and the parser moves
       on, whatever word starts its statements and however many there
       are, by M307 of docs/audit/summary.md. */
    {
        static const char *const words[] = {
            "let x = 1; ", "const x: int = 1; ", "if true { } ", "while true { } ",
            "return; ", "break; ", "continue; ", "{ } ", "g(); ",
            "let x = 1; let y = 2; g(); ",
        };
        size_t w;
        size_t n;

        for (w = 0; w < sizeof words / sizeof words[0]; w++) {
            for (n = 256; n <= 260; n++) {
                struct parsed p;
                char *source = nested("fn f() { ", "{ ", n, words[w], "} ",
                                      "}\n");
                parsed_run(&p, source);
                CHECK(!p.ok);
                CHECK(p.diags.count == 1);
                if (p.diags.count >= 1) {
                    CHECK_STR(p.diags.items[0].message,
                              "nesting deeper than 256 levels");
                }
                parsed_release(&p);
                free(source);
            }
        }
    }
}

/* The expression of an `{expr}` may be an anonymous function, whose
   statements read the source of what they hold. */
static void placeholder_source(void)
{
    struct parsed p;
    const struct stmt *s;

    parsed_run(&p, "fn f(a: []int) {\n"
                     "    g(f\"{fn() { assert(a[0] == 1); }}\");\n"
                     "}\n");
    CHECK(p.ok);
    s = p.ok ? p.module->items[0]->body->stmts[0] : NULL;
    s = s != NULL ? s->as.expr->as.call.args[0]->as.format.parts[0]
                        .value->as.fn->body->stmts[0]
                  : NULL;
    CHECK(s != NULL && s->kind == STMT_ASSERT);
    if (s != NULL) {
        CHECK(s->as.assertion.text.length == 9 &&
              memcmp(s->as.assertion.text.bytes, "a[0] == 1", 9) == 0);
    }
    parsed_release(&p);
    parsed_run(&p, "fn f(a: []int) {\n"
                     "    g(f\"{fn() { for x in a { } }}\");\n"
                     "}\n");
    CHECK(p.ok);
    parsed_release(&p);
}

/* The parser adds the import of anti.regex to source when implied is true,
   and no import when it is false. */
static void regex_import(const char *source, bool implied)
{
    struct parsed p;
    size_t found = 0;
    size_t i;

    parsed_run(&p, source);
    CHECK(p.ok);
    if (p.ok) {
        for (i = 0; i < p.module->import_count; i++) {
            found += p.module->imports[i].implied ? 1 : 0;
        }
        CHECK(found == (implied ? 1 : 0));
    }
    parsed_release(&p);
}

/* A pattern literal, `Regex` and `Match` in a hole of a format literal need
   no import, and the text of one asks for none [R-3]. */
static void regex_in_a_hole(void)
{
    regex_import("fn f() { g(f#\"{re\"a\"}\"#); }\n", true);
    regex_import("fn f() { g(rf#\"{re\"a\"}\"#); }\n", true);
    regex_import("fn f() { g(f\"{1} {Regex.n}\"); }\n", true);
    regex_import("fn f() { g(f\"{Match.n}\"); }\n", true);
    regex_import("fn f() { g(f\"{lang.Regex.n}\"); }\n", true);
    regex_import("fn f() { g(f##\"{f#\"{re\"a\"}\"#}\"##); }\n", true);
    regex_import("fn f() { g(f#\"{f\"{Match.n}\"}\"#); }\n", true);

    /* The text of the literal, and the braces that stand for themselves. */
    regex_import("fn f() { g(f#\"re\"a\" Regex Match {1}\"#); }\n", false);
    regex_import("fn f() { g(f#\"{{re\"a\"}} {{Regex}}\"#); }\n", false);
    regex_import("fn f() { g(f#\"{\"Regex\"}\"#); }\n", false);
    /* A member, a declaration of the module and an import of its own. */
    regex_import("fn f() { g(f\"{x.Regex}\"); }\n", false);
    regex_import("fn f() { g(f\"{x./** d */Regex}\"); }\n", false);
    regex_import("class Regex { n: int }\nfn f() { g(f\"{Regex.n}\"); }\n",
                 false);
    regex_import("import anti.regex;\nfn f() { g(f#\"{re\"a\"}\"#); }\n",
                 false);
}

/* The module of source holds the bits spelled of enum types_spelling. */
static void spelling(const char *source, unsigned spelled)
{
    struct parsed p;

    parsed_run(&p, source);
    CHECK(p.ok);
    if (p.ok) {
        CHECK(p.module->spelled == spelled);
    }
    parsed_release(&p);
}

/* A name of a type in a hole of a format literal counts as the spelling of
   the file, and one in the text of a literal does not. */
static void spelling_in_a_hole(void)
{
    spelling("fn f() { g(f\"{1 as i64}\"); }\n", TYPES_SPELL_I64);
    spelling("fn f() { g(f\"{1} {1 as u8}\"); }\n", TYPES_SPELL_U8);
    spelling("fn f() { g(f#\"{f\"{1 as i64}\"}\"#, 1 as u8); }\n",
             TYPES_SPELL_I64 | TYPES_SPELL_U8);
    spelling("fn f() { g(f\"i64 {1 as int} {{u8}}\"); }\n", 0);
}

/* Sources cut off where a lookahead or the scan of `<` reads past the
   end, in the file and in an `{expr}`, which ends at its own TOKEN_EOF. */
static void truncated(void)
{
    static const char *const sources[] = {
        "fn f() -> bool { return a<",
        "fn f() -> bool { return a<b<(",
        "fn f() -> bool { return a<b.",
        "fn f() -> int { return a<fn(",
        "fn f() -> bool { return a<[n",
        "fn f() -> str { return f\"{a<}\"; }",
        "fn f() -> str { return f\"{a<b.c<}\"; }",
        "fn f() -> str { return f\"{fn() { assert() }}\"; }",
        "fn f() -> str { return f\"{fn() { for x in }}\"; }",
        "class A { class B { ",
        "fn f() { for (a, b",
    };
    size_t i;

    for (i = 0; i < sizeof sources / sizeof sources[0]; i++) {
        struct parsed p;
        parsed_run(&p, sources[i]);
        CHECK(!p.ok);
        CHECK(p.diags.count >= 1);
        parsed_release(&p);
    }
}

void test_parser(void)
{
    depth_limit();
    placeholder_source();
    regex_in_a_hole();
    spelling_in_a_hole();
    truncated();
    parses_to("fn scale(x: int) -> int {\n"
              "    let k = 2 + 4;\n"
              "    return x * k;\n"
              "}\n",
              "function scale\n"
              "  param x\n"
              "    type int\n"
              "  result\n"
              "    type int\n"
              "  block\n"
              "    let_stmt k\n"
              "      additive +\n"
              "        int_lit 2\n"
              "        int_lit 4\n"
              "    return_stmt\n"
              "      multiplicative *\n"
              "        ident x\n"
              "        ident k\n");

    parses_to("worker fn sum(chunk: []int, k: int) -> int {\n"
              "    return 0;\n"
              "}\n",
              "worker function sum\n"
              "  param chunk\n"
              "    type []\n"
              "      type int\n"
              "  param k\n"
              "    type int\n"
              "  result\n"
              "    type int\n"
              "  block\n"
              "    return_stmt\n"
              "      int_lit 0\n");

    parses_to("fn f() { x = a + b * c - d; }",
              "function f\n"
              "  block\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      additive -\n"
              "        additive +\n"
              "          ident a\n"
              "          multiplicative *\n"
              "            ident b\n"
              "            ident c\n"
              "        ident d\n");

    parses_to("fn f() { y = -x as u8 * 2; }",
              "function f\n"
              "  block\n"
              "    simple_stmt =\n"
              "      ident y\n"
              "      multiplicative *\n"
              "        cast\n"
              "          unary -\n"
              "            ident x\n"
              "          type u8\n"
              "        int_lit 2\n");

    /* [S-1]: one operator of each level, loosest first. Each stands on the
       right of the one before it, so it binds tighter. The next source holds
       the other operators of each level, which group from the left. `??`
       from the right is read further below, and `-x as u8` above. */
    parses_to("fn f() {\n"
              "    x = a || b && c | d ^ e & f == g < h ?? i << j + k * -l as int;\n"
              "}\n",
              "function f\n"
              "  block\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      or_expr ||\n"
              "        ident a\n"
              "        and_expr &&\n"
              "          ident b\n"
              "          bit_or |\n"
              "            ident c\n"
              "            bit_xor ^\n"
              "              ident d\n"
              "              bit_and &\n"
              "                ident e\n"
              "                equality ==\n"
              "                  ident f\n"
              "                  relation <\n"
              "                    ident g\n"
              "                    coalesce ??\n"
              "                      ident h\n"
              "                      shift <<\n"
              "                        ident i\n"
              "                        additive +\n"
              "                          ident j\n"
              "                          multiplicative *\n"
              "                            ident k\n"
              "                            cast\n"
              "                              unary -\n"
              "                                ident l\n"
              "                              type int\n");
    parses_to("fn f() {\n"
              "    x = a + b - c +% d -% e;\n"
              "    x = a * b / c % d *% e;\n"
              "    x = a << b >> c;\n"
              "    x = a == b != c;\n"
              "    x = a < b <= c > d >= e;\n"
              "    x = p as? *C ?? ~a * !b;\n"
              "    x = &c - *d;\n"
              "}\n",
              "function f\n"
              "  block\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      additive -%\n"
              "        additive +%\n"
              "          additive -\n"
              "            additive +\n"
              "              ident a\n"
              "              ident b\n"
              "            ident c\n"
              "          ident d\n"
              "        ident e\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      multiplicative *%\n"
              "        multiplicative %\n"
              "          multiplicative /\n"
              "            multiplicative *\n"
              "              ident a\n"
              "              ident b\n"
              "            ident c\n"
              "          ident d\n"
              "        ident e\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      shift >>\n"
              "        shift <<\n"
              "          ident a\n"
              "          ident b\n"
              "        ident c\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      equality !=\n"
              "        equality ==\n"
              "          ident a\n"
              "          ident b\n"
              "        ident c\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      relation >=\n"
              "        relation >\n"
              "          relation <=\n"
              "            relation <\n"
              "              ident a\n"
              "              ident b\n"
              "            ident c\n"
              "          ident d\n"
              "        ident e\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      coalesce ??\n"
              "        checked_cast\n"
              "          ident p\n"
              "          type *\n"
              "            type C\n"
              "        multiplicative *\n"
              "          unary ~\n"
              "            ident a\n"
              "          unary !\n"
              "            ident b\n"
              "    simple_stmt =\n"
              "      ident x\n"
              "      additive -\n"
              "        unary &\n"
              "          ident c\n"
              "        unary *\n"
              "          ident d\n");
    parses_to("fn f() { ok = x & 1 == 0 || p && !q; }",
              "function f\n"
              "  block\n"
              "    simple_stmt =\n"
              "      ident ok\n"
              "      or_expr ||\n"
              "        bit_and &\n"
              "          ident x\n"
              "          equality ==\n"
              "            int_lit 1\n"
              "            int_lit 0\n"
              "        and_expr &&\n"
              "          ident p\n"
              "          unary !\n"
              "            ident q\n");

    parses_to("fn f() { v.scale(2.0)[i].x += s[1..n]; }",
              "function f\n"
              "  block\n"
              "    simple_stmt +=\n"
              "      field x\n"
              "        index\n"
              "          call\n"
              "            field scale\n"
              "              ident v\n"
              "            float_lit 2.0\n"
              "          ident i\n"
              "      slice\n"
              "        ident s\n"
              "        int_lit 1\n"
              "        ident n\n");

    parses_to("fn f() {\n"
              "    let p: Vec2 = Vec2 { x: 1.0, y: 2.0, };\n"
              "    let q = g.Vec2 { x: 0.0, y: 0.0 };\n"
              "    let s = []byte { ptr: b, len: 3 };\n"
              "    let a = [1, 2, 3];\n"
              "    let z = [0; 16];\n"
              "    let m = alloc [4]Vec2;\n"
              "    delete(m);\n"
              "    let n = size_of(*Vec2);\n"
              "    let c = 'a';\n"
              "    let t = \"hi\";\n"
              "    let nothing: *byte = none;\n"
              "    let yes = true;\n"
              "}\n",
              "function f\n"
              "  block\n"
              "    let_stmt p\n"
              "      type Vec2\n"
              "      struct_lit Vec2\n"
              "        field_init x\n"
              "          float_lit 1.0\n"
              "        field_init y\n"
              "          float_lit 2.0\n"
              "    let_stmt q\n"
              "      struct_lit g.Vec2\n"
              "        field_init x\n"
              "          float_lit 0.0\n"
              "        field_init y\n"
              "          float_lit 0.0\n"
              "    let_stmt s\n"
              "      slice_lit\n"
              "        type []\n"
              "          type byte\n"
              "        field_init ptr\n"
              "          ident b\n"
              "        field_init len\n"
              "          int_lit 3\n"
              "    let_stmt a\n"
              "      array_lit\n"
              "        int_lit 1\n"
              "        int_lit 2\n"
              "        int_lit 3\n"
              "    let_stmt z\n"
              "      array_lit ;\n"
              "        int_lit 0\n"
              "        int_lit 16\n"
              "    let_stmt m\n"
              "      alloc\n"
              "        type Vec2\n"
              "        int_lit 4\n"
              "    simple_stmt\n"
              "      delete\n"
              "        ident m\n"
              "    let_stmt n\n"
              "      size_of\n"
              "        type *\n"
              "          type Vec2\n"
              "    let_stmt c\n"
              "      char_lit 'a'\n"
              "    let_stmt t\n"
              "      string_lit \"hi\"\n"
              "    let_stmt nothing\n"
              "      type *\n"
              "        type byte\n"
              "      none\n"
              "    let_stmt yes\n"
              "      true\n");

    parses_to("fn f(n: int) -> int {\n"
              "    if n < 0 { return -1; } else if (Vec2 { x: n }).x == 0 {\n"
              "        const Z: int = 0;\n"
              "    } else { { } }\n"
              "    while i < n do { i += 1; if i > 5 { break; } continue; }\n"
              "    return;\n"
              "}\n",
              "function f\n"
              "  param n\n"
              "    type int\n"
              "  result\n"
              "    type int\n"
              "  block\n"
              "    if_stmt\n"
              "      branch\n"
              "        relation <\n"
              "          ident n\n"
              "          int_lit 0\n"
              "        block\n"
              "          return_stmt\n"
              "            unary -\n"
              "              int_lit 1\n"
              "      branch\n"
              "        equality ==\n"
              "          field x\n"
              "            struct_lit Vec2\n"
              "              field_init x\n"
              "                ident n\n"
              "          int_lit 0\n"
              "        block\n"
              "          const_decl Z\n"
              "            type int\n"
              "            int_lit 0\n"
              "      else\n"
              "        block\n"
              "          block\n"
              "    while_stmt\n"
              "      relation <\n"
              "        ident i\n"
              "        ident n\n"
              "      block\n"
              "        simple_stmt +=\n"
              "          ident i\n"
              "          int_lit 1\n"
              "        if_stmt\n"
              "          branch\n"
              "            relation >\n"
              "              ident i\n"
              "              int_lit 5\n"
              "            block\n"
              "              break\n"
              "        continue\n"
              "    return_stmt\n");

    /* Doc comments attach to the item or field that follows them, and
       module docs to the module. `//#` and `//#!` are ordinary comments,
       which no node holds. Text of two comments of one marker joins
       with a blank line. A comment before anything else is dropped. */
    parses_to("//! Guide.\n"
              "//#! Notes.\n"
              "import geometry;\n"
              "/// Adds.\n"
              "//# Fast \"path\".\n"
              "pub fn f() {}\n"
              "/// A point.\n"
              "///\n"
              "///     Two fields.\n"
              "struct P {\n"
              "    /// Across.\n"
              "    x: int,\n"
              "}\n"
              "/// First.\n"
              "\n"
              "/// Second.\n"
              "const K: int = 1;\n",
              "module_doc \"Guide.\"\n"
              "import geometry\n"
              "pub function f\n"
              "  doc \"Adds.\"\n"
              "  block\n"
              "struct_decl P\n"
              "  doc \"A point.\\n\\n    Two fields.\"\n"
              "  field x\n"
              "    doc \"Across.\"\n"
              "    type int\n"
              "const_decl K\n"
              "  doc \"First.\\n\\nSecond.\"\n"
              "  type int\n"
              "  int_lit 1\n");
    /* packed and align are words only in their positions, and ordinary
       names everywhere else. */
    parses_to("packed struct P {\n    a: u8,\n    align: i32,\n}\n"
              "union U align(16) {\n    packed: u8,\n}\n"
              "fn align(packed: int) -> int {\n    return packed;\n}\n",
              "struct_decl P\n"
              "  packed\n"
              "  field a\n"
              "    type u8\n"
              "  field align\n"
              "    type i32\n"
              "union_decl U\n"
              "  align\n"
              "    int_lit 16\n"
              "  field packed\n"
              "    type u8\n"
              "function align\n"
              "  param packed\n"
              "    type int\n"
              "  result\n"
              "    type int\n"
              "  block\n"
              "    return_stmt\n"
              "      ident packed\n");
    parses_to("struct Flags {\n    visible: u32 : 1,\n    layer: u32 : 2 + 2,\n}\n",
              "struct_decl Flags\n"
              "  field visible\n"
              "    type u32\n"
              "    bits\n"
              "      int_lit 1\n"
              "  field layer\n"
              "    type u32\n"
              "    bits\n"
              "      additive +\n"
              "        int_lit 2\n"
              "        int_lit 2\n");
    parses_to("export fn dot(a: int) -> int { return a; }\n"
              "export union U { a: i32 }\n"
              "export const K: int = 3;\n",
              "export function dot\n"
              "  param a\n"
              "    type int\n"
              "  result\n"
              "    type int\n"
              "  block\n"
              "    return_stmt\n"
              "      ident a\n"
              "export union_decl U\n"
              "  field a\n"
              "    type i32\n"
              "export const_decl K\n"
              "  type int\n"
              "  int_lit 3\n");
    parses_to("union Value {\n    i: i64,\n    f: f64,\n}\n",
              "union_decl Value\n"
              "  field i\n"
              "    type i64\n"
              "  field f\n"
              "    type f64\n");
    parses_to("fn f() {\n    /// Stray.\n    return;\n}\n/// Trailing.\n",
              "function f\n"
              "  block\n"
              "    return_stmt\n");

    parses_to("import com.niese.geo as g;\nimport anti.text;\n",
              "import com.niese.geo as g\n"
              "import anti.text\n");
    parses_to("import anti.collection.map.{Map, MapWalk};\n"
              "import anti.regex.{Regex};\n",
              "import anti.collection.map.{Map, MapWalk}\n"
              "import anti.regex.{Regex}\n");
    parses_to("import geometry;\n"
              "import geometry as g;\n"
              "pub struct Shape {\n"
              "    area: fn(*Shape) -> f64,\n"
              "    corners: [4]g.Vec2,\n"
              "    names: []str,\n"
              "}\n"
              "extern fn printf(fmt: *byte, ...) -> i32;\n"
              "pub const LIMIT: u32 = 1 << 4;\n"
              "fn apply(cb: fn(i32, i32,), x: i32) { cb(x, x,); }\n",
              "import geometry\n"
              "import geometry as g\n"
              "pub struct_decl Shape\n"
              "  field area\n"
              "    type fn\n"
              "      type *\n"
              "        type Shape\n"
              "      result\n"
              "        type f64\n"
              "  field corners\n"
              "    type [N]\n"
              "      int_lit 4\n"
              "      type g.Vec2\n"
              "  field names\n"
              "    type []\n"
              "      type str\n"
              "extern_fn printf\n"
              "  param fmt\n"
              "    type *\n"
              "      type byte\n"
              "  variadic\n"
              "  result\n"
              "    type i32\n"
              "pub const_decl LIMIT\n"
              "  type u32\n"
              "  shift <<\n"
              "    int_lit 1\n"
              "    int_lit 4\n"
              "function apply\n"
              "  param cb\n"
              "    type fn\n"
              "      type i32\n"
              "      type i32\n"
              "  param x\n"
              "    type i32\n"
              "  block\n"
              "    simple_stmt\n"
              "      call\n"
              "        ident cb\n"
              "        ident x\n"
              "        ident x\n");

    /* Tuples: the type, the value, the element and the two forms that
       destructure one. */
    parses_to("fn f(p: (int, str)) -> (int, int)\n"
              "{\n"
              "    let t = (1, p.0);\n"
              "    let (a, b) = t;\n"
              "    for i, x in items {\n"
              "        b = i + x;\n"
              "    }\n"
              "    return (a, b);\n"
              "}\n",
              "function f\n"
              "  param p\n"
              "    type tuple\n"
              "      type int\n"
              "      type str\n"
              "  result\n"
              "    type tuple\n"
              "      type int\n"
              "      type int\n"
              "  block\n"
              "    let_stmt t\n"
              "      tuple\n"
              "        int_lit 1\n"
              "        field _0\n"
              "          ident p\n"
              "    let_stmt\n"
              "      name a\n"
              "      name b\n"
              "      ident t\n"
              "    for_stmt x\n"
              "      name i\n"
              "      over\n"
              "        ident items\n"
              "      block\n"
              "        simple_stmt =\n"
              "          ident b\n"
              "          additive +\n"
              "            ident i\n"
              "            ident x\n"
              "    return_stmt\n"
              "      tuple\n"
              "        ident a\n"
              "        ident b\n");
    /* `(a)` groups and names no tuple, and a tuple of one element is a
       value that has a name already. */
    {
        static const struct expected_error e[] = {
            {1, 15, "a tuple has two or more elements"}};
        errors("fn f() -> (int) { return 1; }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 16, "a destructuring names two elements or more"}};
        errors("fn f() { let (a) = t; }\n", e, 1);
    }
    /* An `import` on the line of a body the parser refused gets its own
       message, since the message of the body stands at another column,
       by T452 of docs/audit/tests-findings.md. The canonical form of
       `anti fmt` puts the two on two lines, so the case stands here. */
    {
        static const struct expected_error e[] = {
            {1, 19, "expected `}`"}, {1, 23, "expected an item"}};
        errors("struct S { x: int ) } import anti.text;\n", e, 2);
    }
    /* `??` binds tighter than the comparisons and groups from the
       right. */
    parses_to("fn f() -> bool\n"
              "{\n"
              "    return a ?? b ?? c == d && p.next.go(1) != none;\n"
              "}\n",
              "function f\n"
              "  result\n"
              "    type bool\n"
              "  block\n"
              "    return_stmt\n"
              "      and_expr &&\n"
              "        equality ==\n"
              "          coalesce ??\n"
              "            ident a\n"
              "            coalesce ??\n"
              "              ident b\n"
              "              ident c\n"
              "          ident d\n"
              "        equality !=\n"
              "          call\n"
              "            field go\n"
              "              field next\n"
              "                ident p\n"
              "            int_lit 1\n"
              "          none\n");
    {
        static const struct expected_error e[] = {{3, 1, "expected `;`"}};
        errors("fn main() -> int {\n    return 42\n}\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {2, 13, "expected an expression"}, {4, 5, "expected `;`"}};
        errors("fn f() {\n    let a = ;\n    let b = 1\n    return;\n}\n", e,
               2);
    }
    {
        static const struct expected_error e[] = {{1, 13, "expected `)`"}};
        errors("fn f(x: int -> int {}\nfn g() {}\n", e, 1);
    }
    {
        static const struct expected_error e[] = {{2, 21, "expected `;`"}};
        errors("fn f() {\n    if v == Vec2 { x: 1 } { }\n}\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 14, "expected identifier"}};
        errors("fn f() { let class = 1; }", e, 1);
    }
    {
        /* A module variable names its type, by `P-5`. */
        static const struct expected_error e[] = {{1, 7, "expected `:`"}};
        errors("let x = 1;\nfn g() {}\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 1, "`packed` stands on a `struct` or a `union`"}};
        errors("packed fn g() {}\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 13, "expected identifier"}};
        errors("import anti.fn.x;\nfn main() -> int { return 0; }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {{2, 1, "expected `;`"}};
        errors("import geometry\nfn main() -> int { return 0; }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 19, "a direct import lists at least one name"}};
        errors("import anti.text.{};\nfn main() -> int { return 0; }\n", e,
               1);
    }
    {
        static const struct expected_error e[] = {
            {1, 26, "expected `;`"}};
        errors("import anti.text.{equal} as t;\n"
               "fn main() -> int { return 0; }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 25, "expected identifier"}};
        errors("import anti.text.{equal,};\nfn main() -> int { return 0; }\n",
               e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 8, "an `extern fn` cannot be exported"}};
        errors("export extern fn f() -> int;\nfn g() {}\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 28, "expected a type"}};
        errors("fn f() { let x: int = 1 as 5; }", e, 1);
    }

    /* A class names its base in its header. The body opens with the
       fields with their visibility and defaults, then the constants and
       the functions. */
    parses_to("class Circle inherits Shape\n"
              "{\n"
              "    r: f32 = 1.0,\n"
              "    pub label: str,\n"
              "    n: int,\n"
              "\n"
              "    const MAX: f32 = 9.0;\n"
              "\n"
              "    abstract fn area(self) -> f32;\n"
              "\n"
              "    pub fn grow(self, by: f32)\n"
              "    {\n"
              "        return;\n"
              "    }\n"
              "\n"
              "    fn hide(self) {}\n"
              "\n"
              "    operator fn add(self, o: Circle) -> Circle {}\n"
              "\n"
              "    concrete fn destruct(self) {}\n"
              "}\n",
              "class_decl Circle\n"
              "  inherits Shape\n"
              "  field r\n"
              "    type f32\n"
              "    default\n"
              "      float_lit 1.0\n"
              "  field label\n"
              "    type str\n"
              "    pub\n"
              "  field n\n"
              "    type int\n"
              "  const_decl MAX\n"
              "    type f32\n"
              "    float_lit 9.0\n"
              "  pub function area\n"
              "    abstract\n"
              "    self\n"
              "    result\n"
              "      type f32\n"
              "  pub function grow\n"
              "    self\n"
              "    param by\n"
              "      type f32\n"
              "    block\n"
              "      return_stmt\n"
              "  function hide\n"
              "    self\n"
              "    block\n"
              "  pub function add\n"
              "    operator\n"
              "    self\n"
              "    param o\n"
              "      type Circle\n"
              "    result\n"
              "      type Circle\n"
              "    block\n"
              "  pub function destruct\n"
              "    concrete\n"
              "    self\n"
              "    block\n");
    /* A module variable, public or private, by `P-5`. */
    parses_to("pub let calls: int = 0;\n"
              "let best: ?*int = none;\n",
              "pub var_decl calls\n"
              "  type int\n"
              "  int_lit 0\n"
              "var_decl best\n"
              "  type ?*\n"
              "    type int\n"
              "  none\n");
    /* The base follows the name after every modifier, and a base of
       another module is qualified by it. */
    parses_to("abstract class Shape inherits Base {}\n"
              "class Circle inherits shapes.Shape {}\n"
              "pub class Square inherits Shape {}\n"
              "class Wide inherits Base { x: u8 }\n",
              "class_decl Shape\n"
              "  abstract\n"
              "  inherits Base\n"
              "class_decl Circle\n"
              "  inherits shapes.Shape\n"
              "pub class_decl Square\n"
              "  inherits Shape\n"
              "class_decl Wide\n"
              "  inherits Base\n"
              "  field x\n"
              "    type u8\n");
    /* The base is no member of the body. Its old place there is
       refused wherever it stands, and the message gives the header. */
    {
        static const struct expected_error e[] = {
            {1, 16, "inherits belongs in the class header: class Circle "
                    "inherits Shape"}};
        errors("class Circle { inherits Shape, r: int }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {3, 5, "inherits belongs in the class header: class Circle "
                   "inherits shapes.Shape"}};
        errors("class Circle\n{\n    inherits shapes.Shape,\n}\n",
               e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 30, "inherits belongs in the class header: class Circle "
                    "inherits Shape"}};
        errors("class Circle { fn f(self) {} inherits Shape }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 28, "a class has one base"}};
        errors("class Circle inherits Shape, Round {}\n", e, 1);
    }
    /* An enum names its underlying type and may give explicit values. */
    parses_to("enum Mode: u8 { A = 1, B }\n",
              "enum_decl Mode\n"
              "  base\n"
              "    type u8\n"
              "  value A\n"
              "    default\n"
              "      int_lit 1\n"
              "  value B\n");

    /* A struct body declares its fields with their defaults, then its
       functions and its constants. A member before every field and a
       word of a class body name the rule. */
    {
        static const struct expected_error e[] = {
            {3, 5, "a struct body opens with at least one field, before its "
                   "functions and constants"}};
        errors("struct P\n{\n    pub fn f(self) {}\n}\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 12, "a base belongs to a class"}};
        errors("struct P { inherits b: Q, x: int }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 12, "a struct body opens with at least one field, before "
                    "its functions and constants"}};
        errors("struct P { const N: int = 1; }\n", e, 1);
    }
    {
        static const struct expected_error e[] = {
            {1, 18, "a field of a union has no default, since its literal "
                    "names one field"}};
        errors("union P { x: int = 0 }\n", e, 1);
    }

    /* `?*T` is a pointer that may hold `none`, and it nests like `*T`. */
    parses_to("fn f(p: ?*int) -> ?*byte {\n"
              "    let q: ?**int = none;\n"
              "    return none;\n"
              "}\n",
              "function f\n"
              "  param p\n"
              "    type ?*\n"
              "      type int\n"
              "  result\n"
              "    type ?*\n"
              "      type byte\n"
              "  block\n"
              "    let_stmt q\n"
              "      type ?*\n"
              "        type *\n"
              "          type int\n"
              "      none\n"
              "    return_stmt\n"
              "      none\n");
}
