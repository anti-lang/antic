/* The rules of channels under "Locking and channels" in
   docs/anti-language-additions.md. `chan T` with `send`, `recv` and
   `close`, and `select` over the channels. */

#include "../binary_stdio.h"
#include "check.h"
#include "pipeline.h"
#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "lexer.h"
#include "parser.h"
#include "sema.h"
#include "types.h"

/* A source the parser refuses, with its first message. */
static void syntax_error(const char *source, int line, int column,
                         const char *message)
{
    struct parsed p;

    parsed_run(&p, source);
    expect_refused(p.ok, &p.diags, source, line, column, message);
    parsed_release(&p);
}

/* The type of the first `let` of the last function of source. */
static void let_type(const char *source, const char *expected)
{
    struct checked c;
    struct text out = {0};

    checked_run(&c, source);
    CHECK(c.ok);
    if (c.ok) {
        const struct item *f = c.module->items[c.module->item_count - 1];
        const struct stmt *s = f->body->stmts[0];
        CHECK(s->kind == STMT_LET && s->as.let.symbol != NULL);
        if (s->kind == STMT_LET && s->as.let.symbol != NULL) {
            types_name(&out, s->as.let.symbol->type);
            CHECK_STR(text_cstr(&out), expected);
        }
    }
    text_free(&out);
    checked_release(&c);
}

void test_sync(void)
{
    /* `chan`, `send`, `recv` and `select` are keywords. `thread` stays
       reserved, and `close` is a name. So are the words of the locks of
       v1, which `anti.thread` replaces. */
    {
        static const enum token_kind k[] = {
            TOKEN_CHAN,  TOKEN_SEND,  TOKEN_RECV,  TOKEN_SELECT,
            TOKEN_RESERVED, TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT,
            TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT, TOKEN_EOF};
        struct arena arena = {0};
        struct diagnostics diags = {0};
        struct token_list tokens = {0};
        const char *source = "chan send recv select thread close Mutex sync "
                             "synchronized concurrent guarded";
        size_t i;

        CHECK(lexer_lex(source, strlen(source), &arena, &diags, &tokens));
        CHECK(tokens.count == sizeof k / sizeof k[0]);
        for (i = 0; i < tokens.count && i < sizeof k / sizeof k[0]; i++) {
            CHECK(tokens.items[i].kind == k[i]);
        }
        lexer_token_list_free(&tokens);
        diagnostics_free(&diags);
        arena_free(&arena);
    }

    /* `chan T` is a type, `chan T(n)` makes one, and `send` and `recv`
       name their channel. */
    parses_to("fn f(c: chan int) { let d = chan int(16); send(d, 1); "
              "let v = recv(c); }\n",
              "function f\n"
              "  param c\n"
              "    type chan\n"
              "      type int\n"
              "  block\n"
              "    let_stmt d\n"
              "      chan\n"
              "        type int\n"
              "        int_lit 16\n"
              "    simple_stmt\n"
              "      send\n"
              "        ident d\n"
              "        int_lit 1\n"
              "    let_stmt v\n"
              "      recv\n"
              "        ident c\n");
    /* `select` names a channel in each arm and the name that takes what
       it receives. The name may be left out. */
    parses_to("fn f(a: chan int, b: chan int) { select { a x => g(x), "
              "b => { }, } }\n",
              "function f\n"
              "  param a\n"
              "    type chan\n"
              "      type int\n"
              "  param b\n"
              "    type chan\n"
              "      type int\n"
              "  block\n"
              "    select_stmt\n"
              "      arm\n"
              "        ident a\n"
              "        binds x\n"
              "        simple_stmt\n"
              "          call\n"
              "            ident g\n"
              "            ident x\n"
              "      arm\n"
              "        ident b\n"
              "        block\n");
    syntax_error("fn f(a: chan int) { select { a x => g(x), else => h() } }\n",
                 1, 43, "a `select` has no `else`");
    syntax_error("fn f() { select { } }\n", 1, 19,
                 "a `select` waits on one channel or more");

    /* A channel of values: made with its capacity, sent to, closed,
       received from until `recv` gives `none`, and deleted. A worker
       takes a channel as it takes a value. */
    accepts("struct Point { x: int, y: int }\n"
            "worker fn produce(chunk: []int, c: chan int) -> int {\n"
            "    for x in chunk { send(c, x); }\n"
            "    return 0;\n"
            "}\n"
            "fn main() -> int {\n"
            "    let c = chan int(16);\n"
            "    let data = [1, 2, 3];\n"
            "    let all = data[0..3];\n"
            "    let r = parallel all -> produce(c);\n"
            "    free(r.ptr);\n"
            "    close(c);\n"
            "    let total = 0;\n"
            "    while true do {\n"
            "        let v = recv(c) else { break; };\n"
            "        total += *v;\n"
            "    }\n"
            "    let points = chan Point(2);\n"
            "    send(points, Point { x: 1, y: 2 });\n"
            "    let p = recv(points) else { return 1; };\n"
            "    total += p.x;\n"
            "    delete(points);\n"
            "    delete(c);\n"
            "    return total;\n"
            "}\n");
    /* `select` binds what its arm's channel gives, `none` once that
       channel is closed and empty. */
    accepts("fn drain(a: chan int, b: chan f32) -> int {\n"
            "    let n = 0;\n"
            "    let a_open = true;\n"
            "    let b_open = true;\n"
            "    while a_open || b_open do {\n"
            "        select {\n"
            "            a x => {\n"
            "                let v = x else { a_open = false; continue; };\n"
            "                n += *v;\n"
            "            },\n"
            "            b y => { if y == none { b_open = false; } },\n"
            "        }\n"
            "    }\n"
            "    return n;\n"
            "}\n");
    /* A function named `close` wins over the built-in one. */
    accepts("fn close(n: int) -> int { return n; }\n"
            "fn main() -> int { return close(3); }\n");

    /* `recv` gives `?*T` of the element, and `chan T(n)` a `chan T`. */
    let_type("fn f(c: chan int) { let v = recv(c); }\n", "?*int");
    let_type("fn f() { let c = chan f32(4); }\n", "chan f32");

    rejects("fn main() -> int { let c = chan *int(4); return 0; }\n", 1, 33,
            "a channel carries values alone, and `*int` holds a pointer");
    rejects("fn main() -> int { let c = chan int(true); return 0; }\n", 1, 37,
            "expected `int`, found `bool`");
    rejects("fn f(c: chan int) { send(c, true); }\n", 1, 29,
            "expected `int`, found `bool`");
    rejects("fn f(n: int) { send(n, 1); }\n", 1, 21,
            "`send` takes a channel, found `int`");
    rejects("fn f(n: int) { let v = recv(n); }\n", 1, 29,
            "`recv` takes a channel, found `int`");
    rejects("fn f(n: int) { close(n); }\n", 1, 22,
            "`close` takes a channel, found `int`");
    rejects("fn f(c: chan int) { close(c, c); }\n", 1, 21,
            "`close` takes 1 argument, found 2");
    rejects("fn f(c: chan int) { let v: *int = recv(c); }\n", 1, 35,
            "the value may be `none`, check it or use `?*T`");
    rejects("fn f(n: int) { select { n x => { } } }\n", 1, 25,
            "an arm of a `select` names a channel, found `int`");
    rejects("fn f(c: chan int) { let d = dup(c); }\n", 1, 33,
            "`dup` needs a class pointer, found `chan int`");
    /* C has no form of a channel, so an export refuses one. */
    rejects("export fn f(c: chan int) { }\n", 1, 13,
            "the parameter `c` of export fn `f` has type `chan int`, which "
            "C cannot represent");
    rejects("worker fn w(chunk: []int, own c: chan int) -> int {\n"
            "    delete(c);\n"
            "    return 0;\n"
            "}\n",
            2, 5, "`w` is a `worker fn` and cannot `delete` an object "
            "another one may hold");
}
