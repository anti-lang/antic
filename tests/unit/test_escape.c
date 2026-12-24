/* The safety check `escaping-local` and the mark `keep`, by [M-11],
   [M-12], [M-14], [M-17] and [M-19] of docs/v2-spec.md: one short function
   for each use of a local reference that is refused, and one for each form
   that passes. */

#include "../binary_stdio.h"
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
    "class Owner { pub own p: ?*int = none, pub lent: ?*int = none }\n"
    "class Below inherits Owner { pub own xs: []int }\n"
    "fn read(p: *int) -> int { return *p; }\n"
    "fn total(xs: []int) -> int { return xs.len; }\n"
    "fn same(p: *int) -> *int { return p; }\n"
    "fn id<T>(v: T) -> T { return v; }\n"
    "fn walk(n: ?*Node) -> int { return 0; }\n"
    "fn pair(p: Pair) -> int { return *p.a; }\n"
    "fn keeps(keep p: *int) { seen = p; }\n";


enum { PRELUDE_LINES = 20 };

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
#define TAKE(what, made, by) \
    "`" what "` holds the local reference `" made "`, let `" by "` take `" \
    made "` itself"
#define KEPT(what, made, by, way) \
    "`" what "` holds the local reference `" made "`, and `" by \
    "` could keep it, " way
#define PUT(name) \
    "put `" name "` in an object of `alloc` and `defer` its `delete`"
#define MAKE(name, holder) \
    "make `" name "` with `alloc` and `defer delete(" name ")` before `" \
    holder "`, and store `" name "`"
#define GIVEN(what, made, name, line) \
    "`" what "` may hold `" made "`, which a call was given, and the local `" \
    name "` ends at line " line
#define UNMARKED(name) \
    "`" name "` is not marked `keep` and cannot be stored"

/* The places a local reference leaves its scope through. */
static void leaves(void)
{
    refuses("fn f() -> *int { let x = 1; return &x; }", 1, 36, X_ENDS("21"));
    refuses("fn f(b: *Box) { let x = 1; b.p = &x; }", 1, 34, X_ENDS("21"));
    refuses("fn f() { let x = 1; seen = &x; }", 1, 28, X_ENDS("21"));
    refuses("fn f() { let x = 1; keeps(&x); }", 1, 27, X_ENDS("21"));
    refuses("fn f(b: *Box) { let x = 1; b.hold(&x); }", 1, 35, X_ENDS("21"));
    refuses("fn f(all: [][]int) { let a = [1, 2]; all[0] = a[0..1]; }", 1, 47,
            "`a[0..1]` refers to the local `a`, which ends at line 21");
    refuses("fn f(s: *Store<*int>) { let x = 1; s.put(&x); }", 1, 42,
            X_ENDS("21"));
    /* A parameter ends with its function as well. */
    refuses("fn f(n: int) -> *int { return &n; }", 1, 31,
            "`&n` refers to the parameter `n`, which ends at line 21");
    /* Two locals of one block, of which one keeps the address of the
       other, are refused whatever outlives what. */
    refuses("fn f() { let x = 1; let b = Box { }; b.hold(&x); }", 1, 45,
            X_ENDS("21"));
    /* A local of an outer block, written from inside a loop. */
    refuses("fn f() { let p: ?*int = none;\n"
            "  for i in 0..2 { let x = i; p = &x; } }", 2, 34, X_ENDS("22"));
    /* The reference reaches the statement above it in the next turn. */
    refuses("fn f(b: *Box, x: int) { let p: ?*int = none;\n"
            "  while x > 0 do { b.p = p; p = &x; } }", 2, 26,
            "`&x` refers to the parameter `x`, which ends at line 22");
    /* A closure stores into a local of its function. */
    refuses("fn run(g: fn()) { g(); } fn f() { let p: ?*int = none;\n"
            "  run(fn() { let x = 1; p = &x; }); }", 2, 29,
            X_ENDS("22"));
    /* The memory of `alloc` ends where the check cannot see it. */
    refuses("fn f() { let x = 1; let b = alloc Box { }; b.p = &x; }", 1, 50,
            X_ENDS("21"));
}

/* The values that carry a reference to where it leaves. */
static void carries(void)
{
    refuses("fn f() -> Pair { let x = 1; return Pair { a: &x, b: &x }; }", 1,
            36, X_ENDS("21"));
    refuses("fn f() -> (int, *int) { let x = 1; return (1, &x); }", 1, 43,
            X_ENDS("21"));
    refuses("fn f() -> [1]*int { let x = 1; let a = [&x]; return a; }", 1, 53,
            X_ENDS("21"));
    refuses("fn f() -> ?*int { let x = 1; let p: ?*int = &x; return p; }", 1,
            56, X_ENDS("21"));
    refuses("fn f() -> *int { let x = 1; return same(&x); }", 1, 36,
            GIVEN("same(...)", "&x", "x", "21"));
    refuses("fn f() -> *int { let x = 1; return id(&x); }", 1, 36,
            GIVEN("id(...)", "&x", "x", "21"));
    refuses("fn f(g: fn(*int) -> *int) -> *int { let x = 1; return g(&x); }",
            1, 55, GIVEN("g(...)", "&x", "x", "21"));
    refuses("fn f() -> ?*int { let xs = [1]; for p in &xs { return p; }\n"
            "  return none; }", 1, 55,
            "`&xs` refers to the local `xs`, which ends at line 22");
    refuses("fn f() -> *int { let x = 1; return seen ?? same(id(&x)); }",
            1, 36, GIVEN("seen ?? same(...)", "&x", "x", "21"));
    refuses("fn f(n: *Node) { let v = Node { value: 1, next: none };\n"
            "  let p = &v; n.next = p; }", 2, 24,
            "`&v` refers to the local `v`, which ends at line 22");
    refuses("fn f() -> *int { let v = Node { value: 1, next: none };\n"
            "  let p = &v; return &p.value; }", 2, 22,
            "`&v` refers to the local `v`, which ends at line 22");
    /* A getter of a local object gives a local reference, and a field read
       does not, by `M-19`. */
    refuses("fn f(s: *Store<?*int>) { let b = Box { }; s.put(b.target()); }",
            1, 49, GIVEN("b.target(...)", "&b", "b", "21"));
    passes("fn f(s: *Store<?*int>) { let b = Box { }; s.put(b.p); }");
}

/* A local reference is passed alone. */
static void passed_alone(void)
{
    passes("fn f() -> int { let x = 1; let a = [1, 2];\n"
           "  return read(&x) + total(a[0..2]) + read(same(&x)); }");
    refuses("fn f() -> int { let x = 1; let p = Pair { a: &x, b: &x };\n"
            "  return pair(p); }", 2, 15,
            KEPT("p", "&x", "pair", PUT("x") " before `p`"));
    refuses("fn f() -> int { let x = 1; return pair(Pair { a: &x, b: &x }); }",
            1, 40, TAKE("Pair { ... }", "&x", "pair"));
    refuses("fn f() -> int { let b = Node { value: 1, next: none };\n"
            "  let a = Node { value: 2, next: &b }; return walk(&a); }", 2,
            52, KEPT("a", "&b", "walk", MAKE("b", "a")));
    refuses("fn f() -> int { let x = 1; let b = Box { }; b.p = &x;\n"
            "  return b.len(); }", 2, 10,
            KEPT("b", "&x", "len", PUT("x") " before `b`"));
    refuses("fn f() -> int { let x = 1; let b = alloc Box { p: &x };\n"
            "  return b.len(); }", 2, 10,
            KEPT("b", "&x", "len", PUT("x") " before `b`"));
    refuses("fn f(g: fn(Span) -> int) -> int { let a = [1, 2];\n"
            "  return g(Span { xs: a[0..2] }); }", 2, 12,
            KEPT("Span { ... }", "a[0..2]", "g",
                 "make `a` with `alloc` and `defer delete(a)`"));
    /* A parameter that is a value ends with the function, and so does what the
       function makes for it. */
    refuses("fn f(p: Pair) -> int { let x = 1; p.a = &x;\n"
            "  return pair(p); }", 2, 15, KEPT("p", "&x", "pair", PUT("x")));
    /* A holder that stands first would read what a `defer` has deleted, also
       through a pointer to it. A receiver is named as the program writes it,
       and a caught error, which its handler deletes, has no way out. */
    refuses("fn f() { let b = Store<Node> { all: [Node { value: 1, next: none };"
            " 4] };\n  let n = Node { value: 1, next: none };\n"
            "  b.one = &n; b.at(); }", 3, 15,
            KEPT("b", "&n", "at", MAKE("n", "b")));
    refuses("fn f() { let b = Box { }; let q = &b; let x = 1; b.p = &x;\n"
            "  q.len(); }", 2, 3,
            KEPT("q", "&x", "len", PUT("x") " before `b`"));
    refuses("struct Out { p: *int, fn len(self) -> int { return 0; } }\n"
            "fn f() -> int { let x = 1; return Out { p: &x }.len(); }", 2, 35,
            KEPT("Out { ... }", "&x", "len", PUT("x")));
    refuses("fn f(x: Node) -> int { let a = Node { value: 2, next: &x };\n"
            "  return walk(&a); }", 2, 15, KEPT("a", "&x", "walk",
            PUT("x") " before `a`"));
    refuses("fn f(g: fn(Pair) -> int) -> int { let x = 1;\n"
            "  let p = Pair { a: &x, b: &x }; return g(p); }", 2, 43,
            KEPT("p", "&x", "g", PUT("x") " before `p`"));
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
    refuses("fn run(g: fn()) { g(); }\n"
            "fn f(p: *int) { run(fn() { seen = p; }); }", 2, 35,
            UNMARKED("p"));
    refuses("fn run(g: fn(*int), at: *int) { g(at); }\n"
            "fn f(x: *int) { let q = x; run(fn(p) { q = p; }, x); }", 2, 44,
            UNMARKED("p"));
    /* A pointer read from a field is not derived from the parameter. */
    passes("fn f(b: *Box) { seen = b.p; }");
    passes("fn f(p: Pair) { seen = p.a; }");
    /* The object the literal makes holds it. */
    passes("fn f(p: *int) -> int { let x = Pair { a: p, b: p }; return *x.a; }");
}

/* C stores the pointer that `keep` marks, and what it returns may be one of
   its arguments. */
static void lent_to_c(void)
{
    refuses("extern fn look(p: ?*int) -> ?*int;\n"
            "fn f() -> ?*int { let x = 1; return look(&x); }", 2, 37,
            GIVEN("look(...)", "&x", "x", "22"));
    passes("extern fn size(p: ?*int) -> int;\n"
           "fn f() -> int { let x = 1; return size(&x); }");
    refuses("extern fn hook(keep p: ?*int);\nfn f() { let x = 1; hook(&x); }",
            2, 26, X_ENDS("22"));
}

/* A pointer that may lead to more than one place. A store through it is
   refused unless every place ends with the reference or before it. */
static void more_than_one_place(void)
{
    refuses("struct At { q: ?*int }\nfn f(c: bool) -> At {\n"
            "  let a = At { q: none }; let b = At { q: none }; let x = 1;\n"
            "  let p = &a; if c { p = &b; } p.q = &x; return b; }", 4, 49,
            X_ENDS("24"));
    refuses("fn f(c: bool) { let x = 1; let a = Box { }; let p = &a;\n"
            "  if c { let y = 2; let b = Box { }; p = &a; p.q = &y; } }", 2,
            52, "`&y` refers to the local `y`, which ends at line 22");
    refuses("fn f(o: *Box, c: bool) { let x = 1; let a = Box { };\n"
            "  let p = o; if c { p = &a; } p.q = &x; }", 2, 37, X_ENDS("22"));
    refuses("fn f(c: bool) -> ?*int { let x = 1; let a = Box { };\n"
            "  let p = &a; if c { p = alloc Box { q: &x }; } return p.q; }",
            2, 56, X_ENDS("22"));
    passes("fn f(c: bool) { let x = 1; let a = Box { }; let b = Box { };\n"
           "  let p = &a; if c { p = &b; } p.q = &x; }");
    passes("fn f(c: bool) { let x = 1; let a = Box { }; let p: ?*Box = none;"
           "\n  if c { p = &a; } if p != none { p.q = &x; } }");
}

/* A function that has the address of a local may put a pointer of its own
   into it, so a store through what the local holds may leave the function.
   Each case points the local at `a` after the call. */
#define SHARED(items, make, then) \
    items "\nfn f(c: bool) { let x = 1; let a = H { q: none };\n" \
          "  " make " if c { " then " = &a; }\n" \
          "  if let p = " then " { p.q = &x; } }"
#define SHARED_ITEMS \
    "struct H { q: ?*int }\nlet gh: ?*H = none;\n" \
    "fn setp(c: *?*H) { *c = gh; }"

static void put_by_a_call(void)
{
    refuses(SHARED(SHARED_ITEMS, "let t: ?*H = none; setp(&t);", "t"), 6, 24,
            X_ENDS("26"));
    refuses(SHARED(SHARED_ITEMS " struct S { h: ?*H, n: int }\n"
                   "fn setq(s: *S) { s.h = gh; }",
                   "let t = S { h: none, n: 1 }; setq(&t);", "t.h"), 7, 26,
            X_ENDS("27"));
    refuses(SHARED(SHARED_ITEMS " class M { pub h: ?*H = none,\n"
                   "  pub fn go(self) { self.h = gh; } }",
                   "let m = M { }; m.go();", "m.h"), 7, 26, X_ENDS("27"));
    refuses(SHARED(SHARED_ITEMS " class K { pub h: ?*H = none,\n"
                   "  fn construct(self) { self.h = gh; } }",
                   "let m = K();", "m.h"), 7, 26, X_ENDS("27"));
    /* The object of a field, and that of the class above. */
    refuses(SHARED(SHARED_ITEMS " class K { pub h: ?*H = none,\n"
                   "  fn construct(self) { self.h = gh; } }\n"
                   "class E { pub k: K, }",
                   "let m = E { };", "m.k.h"), 8, 28, X_ENDS("28"));
    refuses(SHARED(SHARED_ITEMS " class K { pub h: ?*H = none,\n"
                   "  fn construct(self) { self.h = gh; } }\n"
                   "class E inherits K { }",
                   "let m = E { };", "m.h"), 8, 26, X_ENDS("28"));
    /* The address was given before the last `=`, and a later call uses it. */
    refuses(SHARED(SHARED_ITEMS,
                   "let t: ?*H = none; let p = &t; t = none; setp(p);", "t"),
            6, 24, X_ENDS("26"));
    /* A literal and a `defer` see every `=` of the function. */
    checks(SHARED(SHARED_ITEMS " fn run(g: fn()) { g(); }",
                  "let t: ?*H = none; run(fn() { setp(&t); });", "t"),
           "5:38: " KEPT("t", "&a", "setp", MAKE("a", "t")) "\n6:24: " X_ENDS("26") "\n");
    checks(SHARED(SHARED_ITEMS, "let t: ?*H = none; { defer setp(&t); }",
                  "t"),
           "5:35: " KEPT("t", "&a", "setp", MAKE("a", "t")) "\n6:24: " X_ENDS("26") "\n");
    refuses(SHARED(SHARED_ITEMS " struct O { h: ?*H,\n"
                   "  operator fn eq(self, b: O) -> bool { self.h = gh;\n"
                   "    return true; } }",
                   "let t = O { h: none }; let u = t == t;", "t.h"), 8, 26,
            X_ENDS("28"));
    refuses(SHARED(SHARED_ITEMS " class I { pub h: ?*H = none,\n"
                   "  operator fn next(self) -> ?int { self.h = gh;\n"
                   "    return none; } }",
                   "let t = I { }; for v in t { }", "t.h"), 8, 26,
            X_ENDS("28"));
    refuses(SHARED(SHARED_ITEMS,
                   "let t: [2]?*H = [none, none]; for e in &t { setp(e); }",
                   "t[0]"), 6, 27, X_ENDS("26"));
    /* The hook of a part that the default `==` and `hash` call. A matrix
       test holds `to_text` of a format value, which needs a library. */
    refuses(SHARED(SHARED_ITEMS " struct O { h: ?*H,\n"
                   "  operator fn eq(self, b: O) -> bool { self.h = gh;\n"
                   "    return true; } }\nstruct W { o: O, n: int }",
                   "let t = W { o: O { h: none }, n: 1 }; let u = t == t;",
                   "t.o.h"), 9, 28, X_ENDS("29"));
    refuses(SHARED(SHARED_ITEMS " struct O { h: ?*H,\n"
                   "  operator fn eq(self, b: O) -> bool { return true; }\n"
                   "  operator fn hash(self) -> u64 { self.h = gh;\n"
                   "    return 1; } }\nstruct W { o: O, n: int }",
                   "let t = W { o: O { h: none }, n: 1 }; let u = t.hash();",
                   "t.o.h"), 10, 28, X_ENDS("30"));
    passes("struct H { q: ?*int }\nstruct W { h: ?*H, n: int }\n"
           "fn f(c: bool) { let x = 1; let a = H { q: none };\n"
           "  let t = W { h: none, n: 1 }; let u = t == t; let k = t.hash();\n"
           "  if c { t.h = &a; } if let p = t.h { p.q = &x; } }");
    /* A walk by pointer over pointers to locals is refused as well, and
       the walk by value passes. */
    refuses("struct H { q: ?*int }\n"
            "fn f() { let x = 1; let a = H { q: none }; let t = [&a, &a];\n"
            "  for e in &t { (*e).q = &x; } }", 3, 26, X_ENDS("23"));
    passes("struct H { q: ?*int }\n"
           "fn f() { let x = 1; let a = H { q: none }; let t = [&a, &a];\n"
           "  for e in t { e.q = &x; } }");
    refuses(SHARED_ITEMS "\nfn f(c: bool) { let x = 1; let a = H { q: none };\n"
            "  let t: (?*H, int) = (none, 1); setp(&t.0);\n"
            "  if c { t.0 = &a; } let (p, n) = t;\n"
            "  if let q = p { q.q = &x; } }", 7, 24, X_ENDS("27"));
    /* The parts keep their origins otherwise. */
    passes("struct H { q: ?*int }\nstruct S { h: ?*H, p: ?*int }\n"
           "fn look(s: *S) { }\n"
           "fn f(p: *int) -> int { let s = S { h: none, p: none };\n"
           "  look(&s); let t = S { h: none, p: p }; seen = none;\n"
           "  if t.h == none { return 1; } return 2; }");
    passes("struct H { q: ?*int }\nstruct S { a: ?*int, b: ?*int }\n"
           "fn look(s: *S) { }\nfn f(p: *int) { let s = S { a: p, b: none };\n"
           "  look(&s); seen = s.b; }");
    /* A union has one place for all its fields. */
    refuses("struct H { q: ?*int }\nunion U { a: ?*H, b: ?*H }\n"
            "fn f() -> ?*H { let a = H { q: none }; let u = U { a: &a };\n"
            "  return u.b; }", 4, 10,
            "`&a` refers to the local `a`, which ends at line 24");
}

/* A value goes from local to local, one step per turn of a loop. */
static void through_the_turns(void)
{
    refuses("fn f(n: int) -> ?*int { let x = 1; let a: ?*int = none;\n"
            "  let b: ?*int = none; let c: ?*int = none;\n"
            "  for i in 0..n { a = b; b = c; c = &x; } return a; }", 3, 50,
            X_ENDS("23"));
    refuses("fn f(n: int) { let x = 1; let z: ?*int = none;\n"
            "  for i in 0..n { seen = z; let a: ?*int = none;\n"
            "    let b: ?*int = none; for j in 0..n { a = b; b = &x; }\n"
            "    z = a; } }", 2, 26, X_ENDS("24"));
    refuses("fn may(keep p: ?*int) -> bool { return p != none; }\n"
            "fn f() { let x = 1; let a: ?*int = none;\n"
            "  while may(a) do { a = &x; } }", 3, 13, X_ENDS("23"));
    passes("fn f(n: int) -> int { let x = 1; let a = &x; let b = &x;\n"
           "  for i in 0..n { a = b; b = &x; } return *a; }");
}

/* A `defer` and a function literal run at another time than they stand. */
static void out_of_order(void)
{
    refuses("fn f() -> ?*int { let x = 1; let a: ?*int = none;\n"
            "  a = &x; defer a = none; return a; }", 2, 34, X_ENDS("22"));
    refuses("fn f() { let x = 1; let a: ?*int = none;\n"
            "  defer seen = a; a = &x; }", 2, 16, X_ENDS("22"));
    refuses("fn twice(g: fn()) { g(); g(); }\n"
            "fn f() -> ?*int { let x = 1; let a: ?*int = none;\n"
            "  let b: ?*int = none; twice(fn() { b = a; a = &x; });\n"
            "  return b; }", 4, 10, X_ENDS("24"));
    refuses("fn both(g: fn(), h: fn()) { h(); g(); }\n"
            "fn f() { let x = 1; let a: ?*int = none;\n"
            "  both(fn() { seen = a; }, fn() { a = &x; }); }", 3, 22,
            X_ENDS("23"));
    passes("fn f() -> int { let x = 1; let a = &x; defer read(a);\n"
           "  a = &x; return *a; }");
}

/* A pointer behind the pointers of a value. */
static void behind_a_pointer(void)
{
    refuses("struct H { q: *int }\nstruct W { h: *H }\n"
            "fn wrap(p: *int) -> W { return W { h: alloc H { q: p } }; }\n"
            "fn f() -> W { let x = 1; return wrap(&x); }", 4, 33,
            GIVEN("wrap(...)", "&x", "x", "24"));
}

/* The other ways out. The matrix holds those of a failing call, whose
   refusals need `anti.lang`: `fail`, a handler that yields the address of a
   local, and the address of a field of a caught error. */
static void other_exits(void)
{
    refuses("fn pick(g: fn() -> *int) -> *int { return g(); }\n"
            "fn f() -> *int { let x = 1;\n"
            "  return pick(fn() -> *int { return &x; }); }", 3, 37,
            X_ENDS("23"));
    refuses("class D { pub n: int = 0,\n"
            "  fn construct(keep self, n: int) { seen = &self.n; } }\n"
            "fn f() { let d = D(5); }", 3, 18,
            "`D.construct` keeps `self`, so `alloc` makes the object");
    refuses("class D { pub n: int = 0,\n"
            "  fn construct(keep self) { seen = &self.n; } }\n"
            "class O { pub d: D, }\nfn f() { let o = O { }; }", 4, 18,
            "`D.construct` keeps `self`, so `alloc` makes the object");
    passes("class D { pub n: int = 0,\n"
           "  fn construct(keep self, n: int) { seen = &self.n; } }\n"
           "fn f() -> *D { return alloc D(5); }");
    /* The object of a field lies in the memory of `alloc` as well. */
    passes("class D { pub n: int = 0,\n"
           "  fn construct(keep self) { seen = &self.n; } }\n"
           "class O { pub d: D, }\n"
           "fn f() -> *O { return alloc O { d: D() }; }");
    refuses("class D { pub n: int = 0,\n"
            "  fn destruct(keep self) { seen = &self.n; } }", 2, 6,
            "`destruct` keeps no `self`, since the object ends with it");
}

/* The elements of an array that a parameter holds are no part of what it
   lends. */
static void elements(void)
{
    passes("fn f(l: *Store<str>, xs: [2]str) { for x in xs { l.put(x); } }");
    refuses("fn f(l: *Store<*int>) { let y = 1; let xs = [&y];\n"
            "  for x in xs { l.put(x); } }", 2, 23,
            "`&y` refers to the local `y`, which ends at line 22");
}

/* Every type of result that holds a pointer, and every kind of argument
   that reaches a local. */
static void kinds_of_result(void)
{
    refuses("fn part(xs: []int) -> []int { return xs; }\n"
            "fn f() -> []int { let a = [1, 2]; return part(a[0..2]); }", 2,
            42, GIVEN("part(...)", "a[0..2]", "a", "22"));
    refuses("fn name(b: *Box) -> str { return b.s; }\n"
            "fn f() -> str { let b = Box { }; return name(&b); }", 2, 41,
            GIVEN("name(...)", "&b", "b", "22")
            ", `text.copy` gives a text of its own");
    refuses("interface Shape { fn area(self) -> int; }\n"
            "class Dot implements Shape { pub n: int = 0,\n"
            "  pub fn area(self) -> int { return self.n; } }\n"
            "fn shape(d: *Dot) -> *Shape { return d; }\n"
            "fn f() -> *Shape { let d = Dot { }; return shape(&d); }", 5, 44,
            GIVEN("shape(...)", "&d", "d", "25"));
    /* A literal argument reads the locals around it. */
    passes("fn run(g: fn() -> int) -> int { return g(); }\n"
           "fn f() -> int { let x = 1; let p = &x;\n"
           "  return run(fn() -> int { return *p + x; }); }");
}

/* The forms that pass by a line of docs/v2-decisions.md. */
static void allowed_forms(void)
{
    /* A struct whose pointers cannot lie in the argument, by the types. */
    passes("struct Name { s: str }\n"
           "fn name(p: *int) -> Name { return Name { s: \"a\" }; }\n"
           "fn f() -> Name { let x = 1; return name(&x); }");
    /* The operand of an operator hook. */
    passes("struct At { q: *int,\n"
           "  operator fn eq(self, b: At) -> bool { return *self.q == *b.q; } "
           "}\nfn f() -> bool { let x = 1; let a = At { q: &x };\n"
           "  let b = At { q: &x }; return a == b; }");
    /* The element that a hook of a loop gives by value. */
    passes("class Once { pub n: int = 0, done: bool = false,\n"
           "  operator fn next(self) -> ?*int { if self.done { return none; }\n"
           "    self.done = true; return &self.n; } }\n"
           "fn f() { let o = Once { }; for p in o { seen = p; } }");
    /* A lent parameter in a struct that is passed on, and the result of a
       call that takes one. */
    passes("fn f(p: *int) -> int { return pair(Pair { a: p, b: p }); }");
    passes("fn f(p: *int) { let q = same(p); seen = q; }");
}

/* What an `own` field is given, which its object deletes: never a local
   reference and never a value lent to the function. */
static void given_to_an_own_field(void)
{
    /* The object ends in the block of the local, and still deletes it. */
    refuses("fn f() { let x = 1; let o = Owner { p: &x }; }", 1, 40,
            X_ENDS("21"));
    refuses("fn f() { let x = 1; let o = Owner { }; o.p = &x; }", 1, 46,
            X_ENDS("21"));
    refuses("fn f() { let x = 1; let o = alloc Owner { p: &x }; }", 1, 46,
            X_ENDS("21"));
    refuses("fn f() { let a = [1]; let o = Below { xs: a[0..1] }; }", 1, 43,
            "`a[0..1]` refers to the local `a`, which ends at line 21");
    /* The field of a base. */
    refuses("fn f() { let x = 1; let o = Below { p: &x, xs: alloc [1]int }; }",
            1, 40, X_ENDS("21"));
    refuses("fn f(p: *int) -> *Owner { return alloc Owner { p: p }; }", 1, 51,
            UNMARKED("p"));
    refuses("fn f(p: *int) { let o = Owner { }; o.p = p; }", 1, 42,
            UNMARKED("p"));
    passes("fn f(keep p: *int) -> *Owner { return alloc Owner { p: p }; }");
    passes("fn f() { let o = Below { xs: alloc [1]int }; "
           "o.xs = alloc [2]int; }");
    /* A field without the mark deletes nothing. */
    passes("fn f(p: *int) { let x = 1; let o = Owner { lent: &x };\n"
           "  o.lent = p; }");
}

#define OWNED_ENDS(field, line)                                              \
    "`" field "` refers to the local `o`, which ends at line " line          \
    ", give the field another value after the read"

/* [M-12] [M-19] The value of an `own` field of a local ends with the local,
   unless a `=` gives the field another value after the read. */
static void read_from_an_own_field(void)
{
    refuses("fn f() -> ?*int { let o = Owner { }; return o.p; }", 1, 45,
            OWNED_ENDS("o.p", "21"));
    refuses("fn f() { let o = Owner { }; seen = o.p; }", 1, 36,
            OWNED_ENDS("o.p", "21"));
    refuses("fn f() -> *int { let o = Below { xs: alloc [1]int };\n"
            "  return same(&o.xs[0]); }", 2, 10,
            "`same(...)` may hold `o.xs`, which a call was given, and the "
            "local `o` ends at line 22, give the element another value after "
            "the read");
    /* A block that may not run, and a loop left before the `=`. */
    refuses("fn f(c: bool) -> ?*int { let o = Owner { }; let t = o.p;\n"
            "  if c { o.p = none; } return t; }", 2, 31,
            OWNED_ENDS("o.p", "22"));
    refuses("fn f(c: bool) -> ?*int { let o = Owner { }; let t = o.lent;\n"
            "  while c do { t = o.p; if c { break; } o.p = none; }\n"
            "  return t; }", 3, 10, OWNED_ENDS("o.p", "23"));
    passes("fn f() -> ?*int { let o = Owner { }; let t = o.p; o.p = none;\n"
           "  return t; }");
    passes("fn f(c: bool) -> ?*int { let o = Owner { }; let t = o.p;\n"
           "  if c { o.p = none; return t; } return none; }");
    passes("fn f() { let o = Owner { }; seen = o.p; o.p = none; }");
    passes("fn f() { let o = Owner { }; o.p = o.p; }");
    /* A field that owns nothing, a parameter and an object of `alloc`. */
    passes("fn f() -> ?*int { let o = Owner { }; return o.lent; }");
    passes("fn f(o: *Owner) -> ?*int { return o.p; }");
    /* A pointer that a local holds, and one to a local. */
    passes("fn f(o: *Owner) -> ?*int { let a = [o, o]; return a[0].p; }");
    refuses("fn f() -> ?*int { let o = Owner { }; let q = &o; return q.p; }",
            1, 57, "`q.p` refers to the local `o`, which ends at line 21, make "
            "`o` with `alloc`");
    /* A part that stays with its object. */
    refuses("fn f(keep p: *int) { let o = Owner { }; keeps(o.p ?? p); }",
            1, 47,
            "`o.p` refers to the local `o`, which ends at line 21, make `o` "
            "with `alloc` to share it");
    passes("fn f() -> ?*int { let o = alloc Owner { }; return o.p; }");
}

#define LATER "class Count { pub n: int = 5, pub fn go(self) { } }\n" \
    "class Reads { pub m: ?*Count = none,\n" \
    "  fn destruct(self) { if let k = self.m { k.n = 1; } } }\n"
#define READ_BY(name, reader, when, before) \
    "`&" name "` refers to the local `" name "`, which ends before the " \
    reader " reads it" when ", declare `" name "` before " before
#define BY_DESTRUCT READ_BY("c", "`destruct` of `h`", "", "`h`")
#define BY_DEFER(name) READ_BY(name, "`defer` at line 21", "", "the `defer`")
/* A `destruct` with the statements body, in an object that refers to a later
   local. */
#define ENDS_WITH(body) \
    "class Count { pub n: int = 5 }\n" \
    "class Flag { pub m: ?*Count = none, pub st: int = 0,\n" \
    "  fn destruct(self) { " body " } }\n" \
    "fn f() { let h = Flag { }; let c = Count { };\n  h.m = &c; }"
#define READS "if let k = self.m { k.n = 1; }"

/* The end of a block reads a place after the end of the later local that it
   refers to. */
static void read_too_late(void)
{
    /* The store in a branch and in a loop, and by the name of a local. */
    refuses(LATER "fn f(x: bool) { let h = Reads { }; let c = Count { };\n"
            "  if x { h.m = &c; } }", 5, 16, BY_DESTRUCT);
    refuses(LATER "fn f() { let h = Reads { }; let c = Count { };\n"
            "  for i in 0..3 { h.m = &c; } }", 5, 25, BY_DESTRUCT);
    refuses(LATER "fn f() { let h = Reads { }; let c = Count { };\n"
            "  let p = &c; h.m = p; }", 5, 21, BY_DESTRUCT);
    /* A way out that asks for the place alone is not taken while it holds the
       reference. One for something else as well is. */
    passes(LATER "fn f() { let h = Reads { }; let c = Count { };\n"
           "  h.m = &c; let k = h.m else { return; }; k.go(); h.m = none; }");
    passes(LATER "fn f() { let h = Reads { }; let c = Count { };\n"
           "  h.m = &c; let k = h.m; if k == none { return; } h.m = none; }");
    passes(LATER "fn f() { let h = Reads { }; let c = Count { }; h.m = &c;\n"
           "  for i in 0..2 { if h.m == none { return; } } h.m = none; }");
    passes(LATER "fn f() { let m: ?*Count = none; defer { use(m); }\n"
           "  let c = Count { }; m = &c; if m == none { return; } m = none; }\n"
           "fn use(m: ?*Count) { if let k = m { k.n = 1; } }");
    refuses(LATER "fn f(x: bool) { let h = Reads { }; let c = Count { };\n"
            "  h.m = &c; if x || h.m == none { return; }\n  h.m = none; }", 5,
            9, READ_BY("c", "`destruct` of `h`", " at the `return` at line 25",
                       "`h`"));
    refuses(LATER "fn f() { let h = Reads { }; let c = Count { };\n"
            "  h.m = &c; if h.m != none { return; }\n  h.m = none; }", 5, 9,
            READ_BY("c", "`destruct` of `h`", " at the `return` at line 25",
                    "`h`"));
    /* A `defer` that hands the place to a function that reads through it, and
       to ones that ask for `none`, hand it on or read it under a flag. */
    refuses(LATER "fn use(m: ?*Count) { let k = m else { return; }; k.n = 1; }\n"
            "fn f() { let m: ?*Count = none; defer use(m); let c = Count { };\n"
            "  m = &c; }", 6, 7,
            READ_BY("c", "`defer` at line 25", "", "the `defer`"));
    passes(LATER "fn held(m: ?*Count) -> bool { return m != none; }\n"
           "fn on(m: ?*Count) { held(m); }\n"
           "fn may(m: ?*Count, x: bool) { if x { if let k = m { k.n = 1; } } }\n"
           "fn f() { let m: ?*Count = none; defer { held(m); }\n"
           "  defer on(m); defer may(m, false); let c = Count { }; m = &c; }");
    /* A `return` before the place gets another value. */
    refuses(LATER "fn f(x: bool) { let h = Reads { }; let c = Count { };\n"
            "  h.m = &c; if x { return; }\n  h.m = none; }", 5, 9,
            READ_BY("c", "`destruct` of `h`", " at the `return` at line 25",
                    "`h`"));
    /* An element, and a function of the object that the place names. */
    refuses("fn f() { let a: [2]?*int = [none, none];"
            " defer { if let k = a[1] { *k = 2; } } let n = 1; a[1] = &n; }",
            1, 98, BY_DEFER("n"));
    refuses("class Count { pub n: int = 5, fn go(self) { self.n = 1; } }\n"
            "fn f() { let m: ?*Count = none; defer { if let k = m { k.go(); } }\n"
            "  let c = Count { }; m = &c; }", 3, 26,
            READ_BY("c", "`defer` at line 22", "", "the `defer`"));
    /* A class below replaces the function, and one that reads nothing. */
    passes("class Count { pub n: int = 5, pub fn go(self) { self.n = 1; } }\n"
           "class Low inherits Count { concrete fn go(self) { } }\n"
           "fn f() { let m: ?*Count = none; defer { if let k = m { k.go(); } }\n"
           "  let c = Low { }; m = &c; }");
    passes("class Count { pub fn go(self) { } }\n"
           "fn f() { let m: ?*Count = none; defer { if let k = m { k.go(); } }\n"
           "  let c = Count { }; m = &c; }");
    /* Another element, another value on a path, a loop that never ends and a
       place that the `destruct` empties first. */
    passes("fn f() { let a: [2]?*int = [none, none];\n"
           "  defer { if let k = a[0] { *k = 2; } } let n = 1; a[1] = &n; }");
    passes(LATER "fn f() { let h = Reads { }; let c = Count { };\n"
           "  for i in 0..3 { if i == 1 { h.m = none; } else { h.m = &c; } } }");
    passes(LATER "fn f() { let h = Reads { }; let c = Count { };\n"
           "  h.m = &c; while true do { c.go(); } }");
    passes(LATER "class Low inherits Reads { fn destruct(self) { self.m = none; } }"
           "\nfn f() { let h = Low { }; let c = Count { }; h.m = &c; }");
    /* A read after a question for something else is silent, as is one after a
       way out behind such a question. */
    passes(ENDS_WITH("if self.st > 0 { " READS " }"));
    passes(ENDS_WITH("if self.st > 0 { return; } " READS));
    passes(ENDS_WITH("if self.st > 0 && self.m != none { " READS " }"));
    passes(ENDS_WITH("if let k = self.m { if self.st > 0 && k.n > 1 { } }"));
    /* The program knows how long its slice is. A walk over a slice with an
       element reads it. */
    passes("class Few { pub xs: []int, fn destruct(self) {\n"
           "  if self.xs.len > 5 { self.xs[5] = 1; } } }\n"
           "fn f(z: []int) { let h = Few { xs: z }; let a = [1, 2];\n"
           "  h.xs = a[0..2]; }");
    passes("class Few { pub xs: []int, fn destruct(self) {\n"
           "  for x in self.xs { let y = x; } } }\n"
           "fn f(z: []int, n: int) { let h = Few { xs: z }; let a = [1, 2];\n"
           "  h.xs = a[0..n]; }");
    refuses("class Few { pub xs: []int, fn destruct(self) {\n"
            "  for x in self.xs { let y = x; } } }\n"
            "fn f(z: []int) { let h = Few { xs: z }; let a = [1, 2];\n"
            "  h.xs = a[0..2]; }", 4, 10,
            "`a[0..2]` refers to the local `a`, which ends before the "
            "`destruct` of `h` reads it, declare `a` before `h`");
    passes(ENDS_WITH("switch self.st { 1 => { " READS " }, else => { } }"));
    passes(ENDS_WITH("for i in 0..self.st { " READS " }"));
    passes(ENDS_WITH("if self.m != none { return; } " READS));
    /* One for the place itself is known, and a branch that neither reads nor
       leaves changes nothing. */
    refuses(ENDS_WITH("if self.m != none { " READS " }"), 5, 9, BY_DESTRUCT);
    refuses(ENDS_WITH("if self.m == none { return; } " READS), 5, 9,
            BY_DESTRUCT);
    refuses(ENDS_WITH("if self.st > 0 { self.st = 1; } " READS), 5, 9,
            BY_DESTRUCT);
    refuses(ENDS_WITH("if self.st > 0 { " READS " } " READS), 5, 9,
            BY_DESTRUCT);
    /* The `destruct` gives the place to a function, which nobody follows. */
    passes("class Count { pub fn go(self) { } }\n"
           "class Gives { pub m: ?*Count = none,\n"
           "  fn destruct(self) { if let k = self.m { k.go(); } } }\n"
           "fn f() { let h = Gives { }; let c = Count { }; h.m = &c; }");
}

void test_escape(void)
{
    read_too_late();
    leaves();
    carries();
    passed_alone();
    more_than_one_place();
    put_by_a_call();
    through_the_turns();
    out_of_order();
    behind_a_pointer();
    other_exits();
    elements();
    kinds_of_result();
    allowed_forms();
    lent_parameters();
    lent_to_c();
    given_to_an_own_field();
    read_from_an_own_field();
}
