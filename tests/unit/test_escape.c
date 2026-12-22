/* The safety check `escaping-local` and the mark `keep`, by [M-11],
   [M-12], [M-14], [M-17] and [M-19] of docs/v2-spec.md: one short function
   for each use of a local reference that is refused, and one for each form
   that passes. */

#include "check.h"
#include "diagnostic.h"
#include "pipeline.h"
#include "text.h"

/* The declarations every case reads, on lines of their own before it. */
static const char prelude[] =
    "struct Node { value: int, next: ?*Node }\n"
    "struct Pair { a: *int, b: *int }\n"
    "struct Span { xs: []int }\n"
    "class Store<T> { pub one: ?*T = none, pub all: [4]T,\n"
    "  pub fn put(self, keep v: T) { self.all[0] = v; }\n"
    "  pub fn at(self) -> T { return self.all[0]; } }\n"
    "class Box { pub p: ?*int = none, pub q: ?*int = none, pub s: str = \"\",\n"
    "  pub fn hold(self, keep p: *int) { self.p = p; }\n"
    "  pub fn target(self) -> ?*int { return self.p; }\n"
    "  pub fn len(self) -> int { return 0; } }\n"
    "let seen: ?*int = none;\n"
    "fn read(p: *int) -> int { return *p; }\n"
    "fn total(xs: []int) -> int { return xs.len; }\n"
    "fn same(p: *int) -> *int { return p; }\n"
    "fn id<T>(v: T) -> T { return v; }\n"
    "fn walk(n: ?*Node) -> int { return 0; }\n"
    "fn pair(p: Pair) -> int { return *p.a; }\n"
    "fn keeps(keep p: *int) { seen = p; }\n";


enum { PRELUDE_LINES = 18 };

/* Expect body, which stands after the prelude, to give the messages
   expected, one per line. */
static void checks(const char *body, const char *expected)
{
    struct text source = {0};
    struct text want = {0};
    struct text got = {0};
    struct checked c;
    size_t i;

    text_append(&source, prelude);
    text_append(&source, body);
    checked_run(&c, text_cstr(&source));
    text_appendf(&want, "%s\n%s", body, expected);
    text_appendf(&got, "%s\n", body);
    for (i = 0; i < c.diags.count; i++) {
        text_appendf(&got, "%d:%d: %s\n",
                     c.diags.items[i].line - PRELUDE_LINES,
                     c.diags.items[i].column, c.diags.items[i].message);
    }
    CHECK_STR(text_cstr(&got), text_cstr(&want));
    checked_release(&c);
    text_free(&got);
    text_free(&want);
    text_free(&source);
}

/* Expect the one message at line:column of body. */
static void refuses(const char *body, int line, int column,
                    const char *message)
{
    struct text expected = {0};

    text_appendf(&expected, "%d:%d: %s\n", line, column, message);
    checks(body, text_cstr(&expected));
    text_free(&expected);
}

static void passes(const char *body)
{
    checks(body, "");
}

#define X_ENDS(line) \
    "`&x` refers to the local `x`, which ends at line " line
#define HOLDS(what, made) \
    "`" what "` holds the local reference `" made "`, pass it alone"
#define UNMARKED(name) \
    "`" name "` is not marked `keep` and cannot be stored"

/* The places a local reference leaves its scope through. */
static void leaves(void)
{
    refuses("fn f() -> *int { let x = 1; return &x; }", 1, 36, X_ENDS("19"));
    refuses("fn f(b: *Box) { let x = 1; b.p = &x; }", 1, 34, X_ENDS("19"));
    refuses("fn f() { let x = 1; seen = &x; }", 1, 28, X_ENDS("19"));
    refuses("fn f() { let x = 1; keeps(&x); }", 1, 27, X_ENDS("19"));
    refuses("fn f(b: *Box) { let x = 1; b.hold(&x); }", 1, 35, X_ENDS("19"));
    refuses("fn f(all: [][]int) { let a = [1, 2]; all[0] = a[0..1]; }", 1, 47,
            "`a[0..1]` refers to the local `a`, which ends at line 19");
    refuses("fn f(s: *Store<*int>) { let x = 1; s.put(&x); }", 1, 42,
            X_ENDS("19"));
    /* A parameter ends with its function as well. */
    refuses("fn f(n: int) -> *int { return &n; }", 1, 31,
            "`&n` refers to the parameter `n`, which ends at line 19");
    /* Two locals of one block, of which one keeps the address of the
       other, are refused whatever outlives what. */
    refuses("fn f() { let x = 1; let b = Box { }; b.hold(&x); }", 1, 45,
            X_ENDS("19"));
    /* A local of an outer block, written from inside a loop. */
    refuses("fn f() { let p: ?*int = none;\n"
            "  for i in 0..2 { let x = i; p = &x; } }", 2, 34, X_ENDS("20"));
    /* The reference reaches the statement above it in the next turn. */
    refuses("fn f(b: *Box, x: int) { let p: ?*int = none;\n"
            "  while x > 0 do { b.p = p; p = &x; } }", 2, 26,
            "`&x` refers to the parameter `x`, which ends at line 20");
    /* A closure stores into a local of its function. */
    refuses("fn f() { let p: ?*int = none;\n"
            "  let g = fn() { let x = 1; p = &x; }; g(); }", 2, 33,
            X_ENDS("20"));
    /* The memory of `alloc` ends where the check cannot see it. */
    refuses("fn f() { let x = 1; let b = alloc Box { }; b.p = &x; }", 1, 50,
            X_ENDS("19"));
}

/* The values that carry a reference to where it leaves. */
static void carries(void)
{
    refuses("fn f() -> Pair { let x = 1; return Pair { a: &x, b: &x }; }", 1,
            36, X_ENDS("19"));
    refuses("fn f() -> (int, *int) { let x = 1; return (1, &x); }", 1, 43,
            X_ENDS("19"));
    refuses("fn f() -> [1]*int { let x = 1; let a = [&x]; return a; }", 1, 53,
            X_ENDS("19"));
    refuses("fn f() -> ?*int { let x = 1; let p: ?*int = &x; return p; }", 1,
            56, X_ENDS("19"));
    refuses("fn f() -> *int { let x = 1; return same(&x); }", 1, 36,
            X_ENDS("19"));
    refuses("fn f() -> *int { let x = 1; return id(&x); }", 1, 36,
            X_ENDS("19"));
    refuses("fn f(g: fn(*int) -> *int) -> *int { let x = 1; return g(&x); }",
            1, 55, X_ENDS("19"));
    refuses("fn f() -> ?*int { let xs = [1]; for p in &xs { return p; }\n"
            "  return none; }", 1, 55,
            "`&xs` refers to the local `xs`, which ends at line 20");
    refuses("fn f() -> *int { let x = 1; return seen ?? same(id(&x)); }",
            1, 36, X_ENDS("19"));
    refuses("fn f(n: *Node) { let v = Node { value: 1, next: none };\n"
            "  let p = &v; n.next = p; }", 2, 24,
            "`&v` refers to the local `v`, which ends at line 20");
    refuses("fn f() -> *int { let v = Node { value: 1, next: none };\n"
            "  let p = &v; return &p.value; }", 2, 22,
            "`&v` refers to the local `v`, which ends at line 20");
    /* A getter of a local object gives a local reference, and a field read
       does not, by `M-19`. */
    refuses("fn f(s: *Store<?*int>) { let b = Box { }; s.put(b.target()); }",
            1, 49,
            "`&b` refers to the local `b`, which ends at line 19");
    passes("fn f(s: *Store<?*int>) { let b = Box { }; s.put(b.p); }");
}

/* A local reference is passed alone. */
static void passed_alone(void)
{
    passes("fn f() -> int { let x = 1; let a = [1, 2];\n"
           "  return read(&x) + total(a[0..2]) + read(same(&x)); }");
    refuses("fn f() -> int { let x = 1; let p = Pair { a: &x, b: &x };\n"
            "  return pair(p); }", 2, 15, HOLDS("p", "&x"));
    refuses("fn f() -> int { let x = 1; return pair(Pair { a: &x, b: &x }); }",
            1, 40, HOLDS("Pair { ... }", "&x"));
    refuses("fn f() -> int { let b = Node { value: 1, next: none };\n"
            "  let a = Node { value: 2, next: &b }; return walk(&a); }", 2,
            52, HOLDS("a", "&b"));
    refuses("fn f() -> int { let x = 1; let b = Box { }; b.p = &x;\n"
            "  return b.len(); }", 2, 10, HOLDS("b", "&x"));
    refuses("fn f() -> int { let x = 1; let b = alloc Box { p: &x };\n"
            "  return b.len(); }", 2, 10, HOLDS("b", "&x"));
    refuses("fn f(g: fn(Span) -> int) -> int { let a = [1, 2];\n"
            "  return g(Span { xs: a[0..2] }); }", 2, 12,
            HOLDS("Span { ... }", "a[0..2]"));
    /* The parts of the value pass. */
    passes("fn f() -> int { let x = 1; let p = Pair { a: &x, b: &x };\n"
           "  return read(p.a) + *p.b; }");
    /* A value of a type parameter is passed on as it is. */
    passes("fn f<T>(v: T) -> T { let w = v; return id(id(w)); }");
}

/* A parameter without `keep` is read, written through, passed on and
   returned, and stored nowhere. */
static void lent_parameters(void)
{
    passes("fn f(p: *int) -> *int { *p = 2; read(p); let q = p; return q; }");
    passes("fn f(p: *int) -> int { let b = Box { }; b.p = p;\n"
           "  return *(b.p ?? p); }");
    refuses("fn f(b: *Box, p: *int) { b.p = p; }", 1, 32, UNMARKED("p"));
    refuses("fn f(b: *Box, s: str) { b.s = s; }", 1, 31, UNMARKED("s"));
    refuses("fn f(p: *int) { let q = p; seen = q; }", 1, 35, UNMARKED("p"));
    refuses("fn f(p: ?*int) { if p != none { seen = p; } }", 1, 40,
            UNMARKED("p"));
    refuses("fn f(n: *Node) { seen = &n.value; }", 1, 25, UNMARKED("n"));
    refuses("fn f(p: *int) -> *Pair { let q = Pair { a: p, b: p };\n"
            "  let h = alloc Pair { a: q.b, b: q.b }; h.a = q.a; return h; }",
            2, 48, UNMARKED("p"));
    refuses("fn f<T>(s: *Store<T>, v: T) { s.all[1] = v; }", 1, 42,
            UNMARKED("v"));
    refuses("fn f(p: *int) { keeps(p); }", 1, 23,
            "`p` is not marked `keep`, so `keeps` cannot store it");
    refuses("class L { pub up: ?*L = none,\n"
            "  fn join(self, other: *L) { other.up = self; } }", 2, 41,
            UNMARKED("self"));
    passes("class L { pub up: ?*L = none,\n"
           "  fn join(keep self, other: *L) { other.up = self; } }");
    /* A closure stores the parameter of its function, or its own, into a
       captured local that outlives the closure. */
    refuses("fn f(p: *int) { let g = fn() { seen = p; }; g(); }", 1, 39,
            UNMARKED("p"));
    refuses("fn f(x: *int) { let q = x; let g = fn(p: *int) { q = p; };\n"
            "  g(x); }", 1, 54, UNMARKED("p"));
    /* A pointer read from a field is not derived from the parameter. */
    passes("fn f(b: *Box) { seen = b.p; }");
    passes("fn f(p: Pair) { seen = p.a; }");
    /* The object the literal makes holds it. */
    passes("fn f(p: *int) -> int { let x = Pair { a: p, b: p }; return *x.a; }");
}

/* C reads the memory of a parameter during the call alone, and stores the
   pointer that `keep` marks. */
static void lent_to_c(void)
{
    passes("extern fn look(p: ?*int) -> ?*int;\n"
           "fn f() -> ?*int { let x = 1; return look(&x); }");
    refuses("extern fn hook(keep p: ?*int);\nfn f() { let x = 1; hook(&x); }",
            2, 26, X_ENDS("20"));
}

void test_escape(void)
{
    leaves();
    carries();
    passed_alone();
    lent_parameters();
    lent_to_c();
}
