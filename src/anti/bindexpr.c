/* The evaluator of the constant expressions of a binding. It gives the
   value of an object-like macro of a header and of a define of
   raylib_api.json. The file also writes a float as Anti writes it, and
   adds the constant of a value and of a struct literal to the model. */

#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bindexpr.h"
#include "../rt/utf.h"

/* DESIGN: the evaluator recurses once per prefix operator, cast and
   parenthesis. It recurses once more per macro a name leads it into,
   which the lookup of a reader evaluates with a bind_eval of its own. An expression nested deeper than this bound, every evaluation
   counted, fails as one the evaluator does not know does. One level takes
   about 3.5 KB of stack. The bound keeps under half of the 1 MB that
   Windows gives a main thread, and no header comes near it. */
#define EVAL_DEPTH 128

/* The levels of every evaluation in progress. It is global because a
   nested bind_eval starts in the lookup of a reader, which cannot hand
   the count on. anti bind runs on one thread. */
static int nesting;

struct eval {
    struct bind_module *b;
    const char *s;
    size_t pos;
    bind_lookup lookup;
    void *context;
    /* The typedefs a cast may name, or NULL for the keywords of C alone. */
    const struct bind_names *names;
    bool failed;
};

static void space(struct eval *e)
{
    while (e->s[e->pos] == ' ' || e->s[e->pos] == '\t') {
        e->pos++;
    }
}

static bool take(struct eval *e, const char *op)
{
    size_t n = strlen(op);

    space(e);
    if (strncmp(e->s + e->pos, op, n) != 0) {
        return false;
    }
    /* `<` is not the start of `<<`, and `&` not of `&&`. */
    if (n == 1 && (op[0] == '<' || op[0] == '>' || op[0] == '&' ||
                   op[0] == '|') &&
        e->s[e->pos + 1] == op[0]) {
        return false;
    }
    e->pos += n;
    return true;
}

static bool is_float_type(const char *type)
{
    return strcmp(type, "c.float") == 0 || strcmp(type, "c.double") == 0;
}

/* Whether the scalar Anti type is unsigned: u8 to u64, c.uchar to
   c.ulonglong and c.size_t. */
static bool is_unsigned_type(const char *type)
{
    return type[0] == 'u' || strncmp(type, "c.u", 3) == 0 ||
           strcmp(type, "c.size_t") == 0;
}

static void fail(struct eval *e)
{
    e->failed = true;
}

/* Enter one level of nesting, or fail at the bound. A true result is
   followed by one call of leave. */
static bool enter(struct eval *e)
{
    if (nesting >= EVAL_DEPTH) {
        fail(e);
        return false;
    }
    nesting++;
    return true;
}

static void leave(void)
{
    nesting--;
}

int64_t bind_signed(uint64_t x)
{
    if (x <= (uint64_t)INT64_MAX) {
        return (int64_t)x;
    }
    return -(int64_t)(UINT64_MAX - x) - 1;
}

/* The low bits of x as a signed number of that width. */
static int64_t sign_extended(uint64_t x, unsigned bits)
{
    uint64_t sign = UINT64_C(1) << (bits - 1);
    uint64_t low = x & ((sign << 1) - 1);

    return bind_signed((low ^ sign) - sign);
}

/* An integer wraps at the width of its type, as C computes it. c.long
   and the wider types keep 64 bits. */
static void narrow(struct bind_eval *v)
{
    uint64_t x = (uint64_t)v->i;

    if (v->kind != BIND_EVAL_INT) {
        return;
    }
    if (strcmp(v->type, "c.int") == 0 || strcmp(v->type, "i32") == 0) {
        v->i = sign_extended(x, 32);
    } else if (strcmp(v->type, "c.uint") == 0 || strcmp(v->type, "u32") == 0) {
        v->i = (int64_t)(uint32_t)x;
    } else if (strcmp(v->type, "c.short") == 0 || strcmp(v->type, "i16") == 0) {
        v->i = sign_extended(x, 16);
    } else if (strcmp(v->type, "c.ushort") == 0 ||
               strcmp(v->type, "u16") == 0) {
        v->i = (int64_t)(uint16_t)x;
    } else if (strcmp(v->type, "c.char") == 0 || strcmp(v->type, "i8") == 0) {
        v->i = sign_extended(x, 8);
    } else if (strcmp(v->type, "c.uchar") == 0 || strcmp(v->type, "u8") == 0) {
        v->i = (int64_t)(uint8_t)x;
    }
}

/* The double of v as a float of C. A value past the largest float has no
   float value, C11 6.3.1.5, and the expression fails, by M311. */
static void float_narrowed(struct eval *e, struct bind_eval *v)
{
    if (fabs(v->f) > FLT_MAX) {
        fail(e);
        v->f = 0.0;
    }
    v->f = (double)(float)v->f;
}

/* A numeric literal of C: a decimal, hexadecimal or octal integer with
   the suffixes u and l, or a decimal float with the suffix f. */
static struct bind_eval number(struct eval *e)
{
    struct bind_eval v;
    const char *start = e->s + e->pos;
    bool hex = start[0] == '0' && (start[1] == 'x' || start[1] == 'X');
    char *end;
    size_t n = 0;

    memset(&v, 0, sizeof v);
    while (!hex && start[n] >= '0' && start[n] <= '9') {
        n++;
    }
    if (!hex && (start[n] == '.' || start[n] == 'e' || start[n] == 'E')) {
        v.kind = BIND_EVAL_FLOAT;
        v.type = "c.double";
        errno = 0;
        v.f = strtod(start, &end);
        e->pos += (size_t)(end - start);
        /* A literal past the largest double is refused. One below the
           smallest reads as zero, or nearly so, as C reads it. */
        if (errno == ERANGE && v.f > DBL_MAX) {
            fail(e);
            v.f = 0.0;
        }
        if (e->s[e->pos] == 'f' || e->s[e->pos] == 'F') {
            v.type = "c.float";
            float_narrowed(e, &v);
            e->pos++;
        } else if (e->s[e->pos] == 'l' || e->s[e->pos] == 'L') {
            /* A long double has no Anti type. */
            fail(e);
        }
        return v;
    }
    {
        unsigned long long u;
        int longs = 0;
        bool is_unsigned = false;
        errno = 0;
        u = strtoull(start, &end, 0);
        e->pos += (size_t)(end - start);
        /* A literal past 2^64 - 1 is refused, not taken as the largest
           value strtoull saturates to. */
        if (errno == ERANGE) {
            fail(e);
            u = 0;
        }
        for (;;) {
            char c = e->s[e->pos];
            if (c == 'u' || c == 'U') {
                is_unsigned = true;
            } else if (c == 'l' || c == 'L') {
                longs++;
            } else {
                break;
            }
            e->pos++;
        }
        v.kind = BIND_EVAL_INT;
        v.i = bind_signed(u);
        if (u > (unsigned long long)INT64_MAX) {
            is_unsigned = true;
        }
        if (longs == 2 || u > 0xFFFFFFFFull ||
            (!is_unsigned && !hex && u > 0x7FFFFFFFull)) {
            v.type = is_unsigned ? "c.ulonglong" : "c.longlong";
        } else if (longs == 1) {
            v.type = is_unsigned ? "c.ulong" : "c.long";
        } else if (hex && u > 0x7FFFFFFFull) {
            /* A hexadecimal constant that int cannot hold is unsigned
               int in C. */
            v.type = "c.uint";
        } else {
            v.type = is_unsigned ? "c.uint" : "c.int";
        }
    }
    return v;
}

/* A string literal of C, with adjacent literals joined. */
static struct bind_eval string(struct eval *e)
{
    struct bind_eval v;
    struct text bytes = {0};

    memset(&v, 0, sizeof v);
    v.kind = BIND_EVAL_STRING;
    v.type = "str";
    while (e->s[e->pos] == '"') {
        e->pos++;
        while (e->s[e->pos] != '"') {
            char c = e->s[e->pos];
            if (c == '\0') {
                fail(e);
                text_free(&bytes);
                return v;
            }
            if (c == '\\') {
                char d = e->s[e->pos + 1];
                /* A backslash at the end of the text escapes nothing, and
                   pos stays inside the text, by S319. */
                if (d == '\0') {
                    fail(e);
                    text_free(&bytes);
                    return v;
                }
                e->pos += 2;
                switch (d) {
                case 'n': c = '\n'; break;
                case 't': c = '\t'; break;
                case 'r': c = '\r'; break;
                case '\\': c = '\\'; break;
                case '"': c = '"'; break;
                case '\'': c = '\''; break;
                default:
                    fail(e);
                    text_free(&bytes);
                    return v;
                }
                text_append_bytes(&bytes, &c, 1);
                continue;
            }
            text_append_bytes(&bytes, &c, 1);
            e->pos++;
        }
        e->pos++;
        space(e);
    }
    v.text = bind_strndup(e->b, text_cstr(&bytes), bytes.length);
    text_free(&bytes);
    return v;
}

/* The words of a cast that the evaluator knows, as `(float)` or
   `(unsigned int)`, with the type the value takes. */
static const char *cast_type(const struct eval *e, const char *words)
{
    static const struct {
        const char *c;
        const char *anti;
    } casts[] = {
        {"float", "c.float"},          {"double", "c.double"},
        {"int", "c.int"},              {"unsigned int", "c.uint"},
        {"unsigned", "c.uint"},        {"long", "c.long"},
        {"unsigned long", "c.ulong"},  {"long long", "c.longlong"},
        {"unsigned long long", "c.ulonglong"},
        {"short", "c.short"},          {"unsigned short", "c.ushort"},
        {"char", "c.char"},            {"unsigned char", "c.uchar"},
    };
    size_t i;

    const struct bind_type *t;

    for (i = 0; i < sizeof casts / sizeof casts[0]; i++) {
        if (strcmp(casts[i].c, words) == 0) {
            return casts[i].anti;
        }
    }
    /* A typedef of an arithmetic type, of the C library or of the input,
       is a cast to that type, by T273. */
    if (e->names == NULL) {
        return NULL;
    }
    t = bind_parse_type(e->b, words, e->names);
    return t != NULL && t->kind == BIND_SCALAR ? t->name : NULL;
}

static struct bind_eval conditional(struct eval *e);

/* v in the type, as a cast of C converts it. A float that no int64_t
   holds has no value in C, nor has a double past the largest float as a
   float, and the expression fails. */
static struct bind_eval converted(struct eval *e, struct bind_eval v,
                                  const char *type)
{
    if (is_float_type(type) && v.kind == BIND_EVAL_INT) {
        v.f = is_unsigned_type(v.type) ? (double)(uint64_t)v.i
                                            : (double)v.i;
    } else if (!is_float_type(type) && v.kind == BIND_EVAL_FLOAT) {
        if (!(v.f > -9223372036854775808.0 && v.f < 9223372036854775808.0)) {
            fail(e);
            v.f = 0.0;
        }
        v.i = (int64_t)v.f;
    }
    if (strcmp(type, "c.float") == 0) {
        float_narrowed(e, &v);
    }
    v.kind = is_float_type(type) ? BIND_EVAL_FLOAT : BIND_EVAL_INT;
    v.type = type;
    v.enum_type = NULL;
    narrow(&v);
    return v;
}

static struct bind_eval unary(struct eval *e);

static struct bind_eval primary(struct eval *e)
{
    struct bind_eval v;
    char c;

    /* A value that fails still has a type, which narrow reads. */
    memset(&v, 0, sizeof v);
    v.type = "c.int";
    space(e);
    c = e->s[e->pos];
    if (c == '(') {
        /* A cast, or an expression in parentheses. */
        const char *close = strchr(e->s + e->pos, ')');
        if (close != NULL) {
            char words[64];
            size_t n = (size_t)(close - (e->s + e->pos + 1));
            const char *type = NULL;
            if (n < sizeof words) {
                memcpy(words, e->s + e->pos + 1, n);
                words[n] = '\0';
                type = cast_type(e, words);
            }
            if (type != NULL) {
                e->pos += n + 2;
                if (!enter(e)) {
                    return v;
                }
                /* The operand of a cast is a cast or a unary expression,
                   as C reads `(int)-3`, by T120. */
                v = unary(e);
                leave();
                if (v.kind == BIND_EVAL_STRING) {
                    fail(e);
                }
                return converted(e, v, type);
            }
        }
        e->pos++;
        if (!enter(e)) {
            return v;
        }
        v = conditional(e);
        leave();
        if (!take(e, ")")) {
            fail(e);
        }
        return v;
    }
    if (c == '"') {
        return string(e);
    }
    if ((c >= '0' && c <= '9') || c == '.') {
        return number(e);
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
        size_t n = 0;
        char name[128];
        while ((e->s[e->pos + n] >= 'a' && e->s[e->pos + n] <= 'z') ||
               (e->s[e->pos + n] >= 'A' && e->s[e->pos + n] <= 'Z') ||
               (e->s[e->pos + n] >= '0' && e->s[e->pos + n] <= '9') ||
               e->s[e->pos + n] == '_') {
            n++;
        }
        if (n >= sizeof name) {
            fail(e);
            return v;
        }
        memcpy(name, e->s + e->pos, n);
        name[n] = '\0';
        e->pos += n;
        if (e->lookup == NULL || !e->lookup(e->context, name, &v)) {
            fail(e);
        }
        return v;
    }
    fail(e);
    return v;
}

/* The operand of a prefix operator, one level deeper. */
static struct bind_eval operand(struct eval *e)
{
    struct bind_eval v;

    if (!enter(e)) {
        memset(&v, 0, sizeof v);
        v.type = "c.int";
        return v;
    }
    v = unary(e);
    leave();
    return v;
}

static struct bind_eval unary(struct eval *e)
{
    struct bind_eval v;

    if (take(e, "-")) {
        v = operand(e);
        if (v.kind == BIND_EVAL_FLOAT) {
            v.f = -v.f;
        } else if (v.kind == BIND_EVAL_INT) {
            v.i = bind_signed(0 - (uint64_t)v.i);
            narrow(&v);
        } else {
            fail(e);
        }
        v.enum_type = NULL;
        return v;
    }
    if (take(e, "+")) {
        v = operand(e);
        v.enum_type = NULL;
        return v;
    }
    if (take(e, "~")) {
        v = operand(e);
        if (v.kind != BIND_EVAL_INT) {
            fail(e);
        }
        v.i = ~v.i;
        narrow(&v);
        v.enum_type = NULL;
        return v;
    }
    return primary(e);
}

/* The type of C whose rank a fixed type of Anti has in the conversions of
   C11 6.3.1.8. A type narrower than int promotes to int, and the types
   of 64 bits rank as long long. */
static const char *rank_type(const char *type)
{
    static const struct {
        const char *fixed;
        const char *c;
    } ranks[] = {
        {"i32", "c.int"},        {"u32", "c.uint"},
        {"i64", "c.longlong"},   {"u64", "c.ulonglong"},
        {"c.size_t", "c.ulong"},
    };
    size_t i;

    for (i = 0; i < sizeof ranks / sizeof ranks[0]; i++) {
        if (strcmp(ranks[i].fixed, type) == 0) {
            return ranks[i].c;
        }
    }
    return type;
}

/* The type of a binary operation of C, from the usual arithmetic
   conversions: a float wins, and a wider or unsigned integer wins. */
static const char *common(const struct bind_eval *a, const struct bind_eval *b)
{
    static const char *const ranks[] = {
        "c.int", "c.uint", "c.long", "c.ulong", "c.longlong", "c.ulonglong",
    };
    const char *ta = rank_type(a->type);
    const char *tb = rank_type(b->type);
    size_t i;
    size_t ra = 0;
    size_t rb = 0;

    if (a->kind == BIND_EVAL_FLOAT || b->kind == BIND_EVAL_FLOAT) {
        return strcmp(a->type, "c.double") == 0 ||
                       strcmp(b->type, "c.double") == 0
                   ? "c.double"
                   : "c.float";
    }
    for (i = 0; i < sizeof ranks / sizeof ranks[0]; i++) {
        if (strcmp(ranks[i], ta) == 0) {
            ra = i;
        }
        if (strcmp(ranks[i], tb) == 0) {
            rb = i;
        }
    }
    return ranks[ra > rb ? ra : rb];
}

static struct bind_eval apply(struct eval *e, struct bind_eval a,
                              struct bind_eval b, const char *op)
{
    const char *type;
    bool shift = op[0] == '<' || op[0] == '>';

    if (a.kind == BIND_EVAL_STRING || b.kind == BIND_EVAL_STRING ||
        e->failed) {
        fail(e);
        return a;
    }
    /* A shift takes the type of its left operand after the promotions,
       C11 6.5.7, and the count keeps its own, by T272. A float shifts
       not at all. */
    if (shift && (a.kind == BIND_EVAL_FLOAT || b.kind == BIND_EVAL_FLOAT)) {
        fail(e);
        return a;
    }
    type = shift ? common(&a, &a) : common(&a, &b);
    a = converted(e, a, type);
    if (!shift) {
        b = converted(e, b, type);
    }
    if (a.kind == BIND_EVAL_FLOAT) {
        switch (op[0]) {
        case '*': a.f *= b.f; break;
        case '/': a.f /= b.f; break;
        case '+': a.f += b.f; break;
        case '-': a.f -= b.f; break;
        default: fail(e); break;
        }
        if (!isfinite(a.f)) {
            fail(e);
        }
        if (strcmp(type, "c.float") == 0) {
            float_narrowed(e, &a);
        }
        return a;
    }
    {
        uint64_t x = (uint64_t)a.i;
        uint64_t y = (uint64_t)b.i;
        bool is_unsigned = is_unsigned_type(type);
        switch (op[0]) {
        case '*': x *= y; break;
        case '/':
        case '%':
            if (y == 0 || (!is_unsigned && a.i == INT64_MIN && b.i == -1)) {
                fail(e);
                return a;
            }
            if (is_unsigned) {
                x = op[0] == '/' ? x / y : x % y;
            } else {
                x = (uint64_t)(op[0] == '/' ? a.i / b.i : a.i % b.i);
            }
            break;
        case '+': x += y; break;
        case '-': x -= y; break;
        case '<':
            if (y >= 64) {
                fail(e);
                return a;
            }
            x <<= y;
            break;
        case '>':
            if (y >= 64) {
                fail(e);
                return a;
            }
            /* A negative value shifts as the complement of the
               complement, which C11 defines, where >> of a negative
               int64_t is the implementation's. */
            x = is_unsigned || a.i >= 0 ? x >> y : ~(~x >> y);
            break;
        case '&': x &= y; break;
        case '|': x |= y; break;
        case '^': x ^= y; break;
        default: fail(e); break;
        }
        a.i = bind_signed(x);
        narrow(&a);
        return a;
    }
}

/* One level of the binary operators of C, from the tightest. */
static struct bind_eval binary(struct eval *e, int level)
{
    static const char *const levels[][3] = {
        {"*", "/", "%"}, {"+", "-", NULL}, {"<<", ">>", NULL},
        {"&", NULL, NULL}, {"^", NULL, NULL}, {"|", NULL, NULL},
    };
    struct bind_eval v;

    if (level < 0) {
        return unary(e);
    }
    v = binary(e, level - 1);
    for (;;) {
        const char *op = NULL;
        int k;
        for (k = 0; k < 3 && levels[level][k] != NULL; k++) {
            if (take(e, levels[level][k])) {
                op = levels[level][k];
                break;
            }
        }
        if (op == NULL) {
            return v;
        }
        v = apply(e, v, binary(e, level - 1), op);
        v.enum_type = NULL;
    }
}

static struct bind_eval conditional(struct eval *e)
{
    return binary(e, 5);
}

bool bind_eval(struct bind_module *b, const char *expr, bind_lookup lookup,
               void *context, const struct bind_names *names,
               struct bind_eval *out)
{
    struct eval e;

    memset(&e, 0, sizeof e);
    e.b = b;
    e.s = expr;
    e.lookup = lookup;
    e.context = context;
    e.names = names;
    space(&e);
    if (e.s[e.pos] == '\0' || !enter(&e)) {
        return false;
    }
    *out = conditional(&e);
    leave();
    space(&e);
    return !e.failed && e.s[e.pos] == '\0';
}

/* DESIGN: a float is written with the digits that give back the same
   value. printf's %g needs 9 of them for a c.float and 17 for a
   c.double. Anti reads a literal with a `.` or an exponent as a float, so one
   without either gains `.0`. */
void bind_float_text(double f, const char *type, struct text *out)
{
    struct text number = {0};
    const char *digits;
    const char *e;

    text_appendf(&number, strcmp(type, "c.float") == 0 ? "%.9g" : "%.17g",
                 f);
    digits = text_cstr(&number);
    e = strchr(digits, 'e');
    /* A float literal of Anti has a `.` before its exponent, which
       printf leaves out of a large value as `1e+20`, by T119. */
    if (strchr(digits, '.') != NULL) {
        text_append(out, digits);
    } else if (e != NULL) {
        text_appendf(out, "%.*s.0%s", (int)(e - digits), digits, e);
    } else {
        text_appendf(out, "%s.0", digits);
    }
    text_free(&number);
}

/* Whether the bytes of s are UTF-8, which a `str` of Anti holds alone. */
static bool utf8_text(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    size_t n = strlen(s);
    size_t length;

    while (n > 0) {
        anti_rt_utf8_decode(p, n, &length);
        if (length == 0) {
            return false;
        }
        p += length;
        n -= length;
    }
    return true;
}

static void string_text(const char *s, struct text *out)
{
    const unsigned char *p = (const unsigned char *)s;

    text_append(out, "\"");
    for (; *p != '\0'; p++) {
        switch (*p) {
        case '"': text_append(out, "\\\""); break;
        case '\\': text_append(out, "\\\\"); break;
        case '\n': text_append(out, "\\n"); break;
        case '\r': text_append(out, "\\r"); break;
        case '\t': text_append(out, "\\t"); break;
        default:
            if (*p < 0x20 || *p == 0x7F) {
                text_appendf(out, "\\x%02X", (unsigned)*p);
            } else {
                text_append_bytes(out, p, 1);
            }
            break;
        }
    }
    text_append(out, "\"");
}

bool bind_eval_const(struct bind_module *b, const char *name,
                     const struct bind_eval *v, const char *doc)
{
    struct bind_const *c;
    struct text value = {0};

    c = arena_alloc(&b->arena, sizeof *c);
    c->name = bind_strdup(b, name);
    c->doc = doc;
    c->source = b->source;
    {
        /* The names of an enum may point into the input of a reader, which
           goes before the module is written, so the constant keeps copies. */
        struct bind_eval *kept = arena_alloc(&b->arena, sizeof *kept);
        *kept = *v;
        if (v->enum_type != NULL) {
            kept->enum_type = bind_strdup(b, v->enum_type);
            kept->enum_value = bind_strdup(b, v->enum_value);
        }
        c->eval = kept;
        v = kept;
    }
    switch (v->kind) {
    case BIND_EVAL_INT:
        if (v->enum_type != NULL) {
            bind_module_name(v->enum_type, &value);
            c->type = bind_strdup(b, text_cstr(&value));
            text_append(&value, ".");
            bind_anti_name(v->enum_value, &value);
        } else {
            c->type = v->type;
            if (is_unsigned_type(v->type)) {
                text_appendf(&value, "%llu", (unsigned long long)v->i);
            } else {
                text_appendf(&value, "%lld", (long long)v->i);
            }
        }
        break;
    case BIND_EVAL_FLOAT:
        c->type = v->type;
        bind_float_text(v->f, v->type, &value);
        break;
    case BIND_EVAL_STRING:
        /* A string of bytes that are no UTF-8 is no constant of Anti,
           and the caller skips the macro with a warning, by T340 of
           docs/audit/tests-findings.md. */
        if (!utf8_text(v->text)) {
            text_free(&value);
            return false;
        }
        c->type = "str";
        string_text(v->text, &value);
        break;
    default:
        text_free(&value);
        return false;
    }
    c->value = bind_strdup(b, text_cstr(&value));
    text_free(&value);
    bind_list_add(&b->consts, c);
    return true;
}

bool bind_struct_const(struct bind_module *b, const char *name,
                       const struct bind_record *r, const char *elements,
                       bind_lookup lookup, void *context,
                       const struct bind_names *names, const char *doc)
{
    const char *s = elements;
    const char *close;
    struct text type = {0};
    struct text literal = {0};
    struct bind_const *c;
    size_t field = 0;
    bool ok = false;

    bind_module_name(r->name, &type);
    text_appendf(&literal, "%s { ", text_cstr(&type));
    for (;;) {
        const char *end = s;
        char element[128];
        struct bind_eval v;
        const struct bind_field *f;
        int depth = 0;
        while (*end != '\0' && (depth > 0 || (*end != ',' && *end != '}'))) {
            depth += *end == '(' ? 1 : *end == ')' ? -1 : 0;
            end++;
        }
        if (*end == '\0' || field >= r->field_count ||
            (size_t)(end - s) >= sizeof element) {
            goto done;
        }
        memcpy(element, s, (size_t)(end - s));
        element[end - s] = '\0';
        f = &r->fields[field];
        /* A field of a type Anti has no form for leaves the struct out,
           and the constant goes with it, with a warning that says so. */
        if (f->name == NULL || f->bits >= 0 ||
            (f->type->kind != BIND_SCALAR &&
             f->type->kind != BIND_UNSUPPORTED) ||
            !bind_eval(b, element, lookup, context, names, &v) ||
            v.kind == BIND_EVAL_STRING) {
            goto done;
        }
        text_append(&literal, field > 0 ? ", " : "");
        bind_anti_name(f->name, &literal);
        text_append(&literal, ": ");
        if (f->type->kind == BIND_SCALAR && is_float_type(f->type->name)) {
            bind_float_text(v.kind == BIND_EVAL_FLOAT ? v.f : (double)v.i,
                            f->type->name, &literal);
        } else if (v.kind == BIND_EVAL_INT) {
            /* DESIGN: an element converts to the type of its field, as
               the initializer of C does, C11 6.7.9, and so wraps at its
               width, as the value of a cast does. `(Color){ 300, 0, 0,
               255 }` gives the unsigned char 44, which Anti then takes,
               by T275 of docs/audit/tests-findings.md. */
            /* An integer past a long long leaves the literal out, before
               it converts, as the define did, by M339. */
            if (is_unsigned_type(v.type) && v.i < 0) {
                goto done;
            }
            if (f->type->kind == BIND_SCALAR) {
                v.type = f->type->name;
                narrow(&v);
            }
            text_appendf(&literal, "%lld", (long long)v.i);
        } else {
            goto done;
        }
        field++;
        if (*end == '}') {
            close = end;
            break;
        }
        s = end + 1;
        while (*s == ' ' || *s == '\t') {
            s++;
        }
        if (*s == '}') {
            close = s;
            break;
        }
    }
    /* T313: the literal ends at its `}`. A member or another expression
       after it gives a value of another type, so the macro is left out. */
    for (s = close + 1; *s == ' ' || *s == '\t'; s++) {
    }
    if (field != r->field_count || *s != '\0') {
        goto done;
    }
    text_append(&literal, " }");
    c = arena_alloc(&b->arena, sizeof *c);
    c->name = bind_strdup(b, name);
    c->type = bind_strdup(b, text_cstr(&type));
    c->value = bind_strdup(b, text_cstr(&literal));
    c->record = r;
    c->doc = doc;
    c->source = b->source;
    bind_list_add(&b->consts, c);
    ok = true;
done:
    text_free(&type);
    text_free(&literal);
    return ok;
}
