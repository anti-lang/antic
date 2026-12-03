/* The TOML subset of src/anti/toml.c, and the inline tables that `anti.toml`
   writes a dependency and a version of an index with. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../binary_stdio.h"
#include "check.h"
#include "alloc.h"
#include "toml.h"

/* Whether the document holds key at all. */
static int has_key(const struct anti_toml *doc, const char *key)
{
    return toml_find(doc, (const unsigned char *)key,
                             (int64_t)strlen(key)) >= 0;
}

/* The value of key in the document. A key the document does not hold
   gives this text, which no check expects, so a missing key reports
   rather than ends the run. */
static const char *value_of(const struct anti_toml *doc, const char *key)
{
    int64_t at = toml_find(doc, (const unsigned char *)key,
                                   (int64_t)strlen(key));
    struct anti_text value;

    if (at < 0) {
        return "<no such key>";
    }
    value = toml_value(doc, at);
    return value.ptr == NULL ? "" : (const char *)value.ptr;
}

static struct anti_toml *read_toml(const char *text)
{
    return toml_read((const unsigned char *)text,
                             (int64_t)strlen(text));
}

/* An inline table writes one key per pair under the path of the table. */
static void inline_table(void)
{
    static const char text[] =
        "[dependencies]\n"
        "\"com.example.tree\" = { version = \"1.2.4\", repo = \"ff\" }\n"
        "\"com.example.matrix\" = { path = \"../libs\" }\n";
    struct anti_toml *doc = read_toml(text);

    CHECK(doc != NULL);
    if (doc == NULL) {
        return;
    }
    CHECK_STR(value_of(doc, "dependencies.com.example.tree.version"), "1.2.4");
    CHECK_STR(value_of(doc, "dependencies.com.example.tree.repo"), "ff");
    CHECK_STR(value_of(doc, "dependencies.com.example.matrix.path"),
              "../libs");
    CHECK(!has_key(doc, "dependencies.com.example.matrix.version"));
    toml_free(doc);
}

/* An array of inline tables numbers its elements, as an array does, so
   the modules of a version of an index stand at `.0.` upwards. */
static void inline_table_array(void)
{
    static const char text[] =
        "[[version]]\n"
        "version = \"1.2.4\"\n"
        "modules = [\n"
        "    { path = \"com.example.tree\", sha256 = \"aa\" },\n"
        "    { path = \"com.example.tree.balance\", sha256 = \"bb\" },\n"
        "]\n"
        "dependencies = [{ name = \"com.example.geometry\", "
        "version = \"2.0\", repo = \"https://example.com/repo\" }]\n";
    struct anti_toml *doc = read_toml(text);

    CHECK(doc != NULL);
    if (doc == NULL) {
        return;
    }
    CHECK_STR(value_of(doc, "version.0.version"), "1.2.4");
    CHECK_STR(value_of(doc, "version.0.modules.0.path"), "com.example.tree");
    CHECK_STR(value_of(doc, "version.0.modules.0.sha256"), "aa");
    CHECK_STR(value_of(doc, "version.0.modules.1.path"),
              "com.example.tree.balance");
    CHECK_STR(value_of(doc, "version.0.modules.1.sha256"), "bb");
    CHECK_STR(value_of(doc, "version.0.dependencies.0.name"),
              "com.example.geometry");
    CHECK_STR(value_of(doc, "version.0.dependencies.0.repo"),
              "https://example.com/repo");
    toml_free(doc);
}

/* An inline table nests, and a comment and a line break inside one are
   read as they are outside it. */
static void inline_table_nested(void)
{
    static const char text[] =
        "a = { b = { c = 1 }, d = [2, 3] }   # a note\n"
        "e = true\n";
    struct anti_toml *doc = read_toml(text);

    CHECK(doc != NULL);
    if (doc == NULL) {
        return;
    }
    CHECK_STR(value_of(doc, "a.b.c"), "1");
    CHECK_STR(value_of(doc, "a.d.0"), "2");
    CHECK_STR(value_of(doc, "a.d.1"), "3");
    CHECK_STR(value_of(doc, "e"), "true");
    toml_free(doc);
}

/* An inline table that no `}` closes is no document of the subset. */
static void inline_table_unclosed(void)
{
    struct anti_toml *doc = read_toml("a = { b = 1\n");

    CHECK(doc == NULL);
    toml_free(doc);
}

/* The count of a `[[name]]` table follows the largest number under that
   name. A number at the limit of `int64_t` leaves no next count, so the
   document is refused. */
static void table_repeat_limit(void)
{
    struct anti_toml *doc = read_toml("[[t]]\nx = 1\n[[t]]\nx = 2\n");

    CHECK(doc != NULL);
    if (doc != NULL) {
        CHECK_STR(value_of(doc, "t.0.x"), "1");
        CHECK_STR(value_of(doc, "t.1.x"), "2");
    }
    toml_free(doc);

    doc = read_toml("[a]\n9223372036854775806 = 1\n[[a]]\nx = 2\n");
    CHECK(doc != NULL);
    if (doc != NULL) {
        CHECK_STR(value_of(doc, "a.9223372036854775807.x"), "2");
    }
    toml_free(doc);

    doc = read_toml("[a]\n9223372036854775807 = 1\n[[a]]\n");
    CHECK(doc == NULL);
    toml_free(doc);
    doc = read_toml("[a]\n99999999999999999999 = 1\n[[a]]\n");
    CHECK(doc == NULL);
    toml_free(doc);
}

/* The text of count tables, `[[a]]` each or `[[aN]]` with N their
   number when distinct, with one key each. The caller frees it. */
static char *many_tables(int count, int distinct)
{
    char *text = alloc_zeroed((size_t)count * 24 + 1, 1);
    size_t at = 0;
    int i;

    for (i = 0; i < count; i++) {
        int written;
        if (distinct) {
            written = snprintf(text + at, 25, "[[a%d]]\nk = 1\n", i);
        } else {
            written = snprintf(text + at, 25, "[[a]]\nk = 1\n");
        }
        at += (size_t)written;
    }
    text[at] = '\0';
    return text;
}

/* Read text and check that the read took under two seconds of the
   processor, and that the document holds key with the value 1. */
static void reads_quickly(const char *text, const char *key)
{
    clock_t start = clock();
    struct anti_toml *doc = read_toml(text);
    double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;

    CHECK(seconds < 2.0);
    CHECK(doc != NULL);
    if (doc != NULL) {
        CHECK_STR(value_of(doc, key), "1");
    }
    toml_free(doc);
}

/* A `[[name]]` header costs the same whatever was read before it. 100000
   tables of one name, about 1.2 MB, asked for 5 * 10^9 comparisons of
   keys, as did 100000 tables of distinct names. */
static void table_repeat_cost(void)
{
    char *same = many_tables(100000, 0);
    char *distinct = many_tables(100000, 1);

    reads_quickly(same, "a.99999.k");
    reads_quickly(distinct, "a99999.0.k");
    free(same);
    free(distinct);
}

/* A key is at most 319 bytes, the room of a path less its NUL. The
   bound holds bare or in quotes, and at the top level or inside an
   inline table. */
static void key_length(void)
{
    char text[1200];
    struct anti_toml *doc;
    size_t n;

    memset(text, 'k', 319);
    memcpy(text + 319, " = 1\n", 6);
    doc = read_toml(text);
    CHECK(doc != NULL && toml_count(doc) == 1);
    toml_free(doc);

    memset(text, 'k', 320);
    memcpy(text + 320, " = 1\n", 6);
    doc = read_toml(text);
    CHECK(doc == NULL);
    toml_free(doc);

    text[0] = '"';
    memset(text + 1, 'k', 1000);
    memcpy(text + 1001, "\" = 1\n", 7);
    doc = read_toml(text);
    CHECK(doc == NULL);
    toml_free(doc);

    memcpy(text, "a = { ", 6);
    memset(text + 6, 'k', 1000);
    n = 1006;
    memcpy(text + n, " = 1 }\n", 8);
    doc = read_toml(text);
    CHECK(doc == NULL);
    toml_free(doc);
}

/* A string stands in double or in single quotes on one line, and the
   reader decodes no escape, so a value holds the bytes between its
   quotes. A key may stand in either quote as well. */
static void string_forms(void)
{
    static const char text[] =
        "double = \"a b\"\n"
        "single = 'c d'\n"
        "escape = \"x\\ty\"\n"
        "'quoted.key' = 'v'\n";
    struct anti_toml *doc = read_toml(text);

    CHECK(doc != NULL);
    if (doc == NULL) {
        return;
    }
    CHECK_STR(value_of(doc, "double"), "a b");
    CHECK_STR(value_of(doc, "single"), "c d");
    CHECK_STR(value_of(doc, "escape"), "x\\ty");
    CHECK_STR(value_of(doc, "quoted.key"), "v");
    toml_free(doc);
    CHECK(read_toml("open = \"a\nb\"\n") == NULL);
    CHECK(read_toml("mixed = \"a'\n") == NULL);
}

/* The shape of the value at a path: a string, another plain value, an
   array or a table, empty or not, and none for a path the document does
   not name. */
static int64_t shape_of(const struct anti_toml *doc, const char *path)
{
    return toml_shape(doc, (const unsigned char *)path,
                              (int64_t)strlen(path));
}

static void value_shapes(void)
{
    static const char text[] =
        "text = \"a\"\n"
        "number = 3\n"
        "flag = true\n"
        "list = [1, 2]\n"
        "empty_list = []\n"
        "inline = { a = 1 }\n"
        "empty_inline = {}\n"
        "[header]\n"
        "b = 2\n"
        "[empty_header]\n"
        "[[entries]]\n"
        "c = 3\n"
        "[last]\n";
    struct anti_toml *doc = read_toml(text);

    CHECK(doc != NULL);
    if (doc == NULL) {
        return;
    }
    CHECK(shape_of(doc, "text") == ANTI_TOML_STRING);
    CHECK(shape_of(doc, "number") == ANTI_TOML_VALUE);
    CHECK(shape_of(doc, "flag") == ANTI_TOML_VALUE);
    CHECK(shape_of(doc, "list") == ANTI_TOML_ARRAY);
    CHECK(shape_of(doc, "empty_list") == ANTI_TOML_ARRAY);
    CHECK(shape_of(doc, "inline") == ANTI_TOML_TABLE);
    CHECK(shape_of(doc, "empty_inline") == ANTI_TOML_TABLE);
    CHECK(shape_of(doc, "header") == ANTI_TOML_TABLE);
    CHECK(shape_of(doc, "empty_header") == ANTI_TOML_TABLE);
    CHECK(shape_of(doc, "entries") == ANTI_TOML_ARRAY);
    CHECK(shape_of(doc, "last") == ANTI_TOML_TABLE);
    CHECK(shape_of(doc, "missing") == ANTI_TOML_NONE);
    CHECK(shape_of(doc, "tex") == ANTI_TOML_NONE);
    /* An empty array or table adds no key, so a walk of the keys finds
       the document as it did before. */
    CHECK(!has_key(doc, "empty_list"));
    CHECK(!has_key(doc, "empty_inline"));
    CHECK(!has_key(doc, "empty_header"));
    CHECK(toml_count(doc) == 8);
    toml_free(doc);
}

/* T308 of docs/audit/tests-findings.md: a table of an array that holds no
   key, or empty arrays and tables alone, is an element of its own, so the
   table after it takes the next number. */
static void table_repeat_empty(void)
{
    struct anti_toml *doc = read_toml("[[t]]\n[[t]]\nx = 2\n");

    CHECK(doc != NULL);
    if (doc != NULL) {
        CHECK_STR(value_of(doc, "t.1.x"), "2");
        CHECK(!has_key(doc, "t.0.x"));
        CHECK(shape_of(doc, "t") == ANTI_TOML_ARRAY);
    }
    toml_free(doc);
    doc = read_toml("[[t]]\nx = []\ny = {}\n[[t]]\nz = 3\n[[u]]\n[[t]]\nw = 4\n");
    CHECK(doc != NULL);
    if (doc != NULL) {
        CHECK_STR(value_of(doc, "t.1.z"), "3");
        CHECK_STR(value_of(doc, "t.2.w"), "4");
        CHECK(shape_of(doc, "t.0.x") == ANTI_TOML_ARRAY);
        CHECK(shape_of(doc, "t.0.y") == ANTI_TOML_TABLE);
        CHECK(!has_key(doc, "t.0.z"));
    }
    toml_free(doc);
}

/* A text that ends inside a key or a value, without its line break, and
   a quoted key that starts with a dot before a header of an array. */
static void ends_of_input(void)
{
    struct anti_toml *doc = read_toml("a = 1");

    CHECK(doc != NULL);
    if (doc != NULL) {
        CHECK_STR(value_of(doc, "a"), "1");
    }
    toml_free(doc);
    doc = read_toml("a");
    CHECK(doc == NULL);
    toml_free(doc);
    doc = read_toml("'.a' = 1\n[[t]]\nx = 2\n");
    CHECK(doc != NULL);
    if (doc != NULL) {
        CHECK_STR(value_of(doc, ".a"), "1");
        CHECK_STR(value_of(doc, "t.0.x"), "2");
    }
    toml_free(doc);
}

/* The document that holds `[ttt]` of table bytes, a line break and then
   `kkk` of key bytes with rest after it, or NULL where the reader refuses
   it. */
static struct anti_toml *read_lengths(size_t table, size_t key,
                                      const char *rest)
{
    char text[600];
    size_t n = 0;

    text[n++] = '[';
    memset(text + n, 't', table);
    n += table;
    text[n++] = ']';
    text[n++] = '\n';
    memset(text + n, 'k', key);
    n += key;
    snprintf(text + n, sizeof text - n, "%s\n", rest);
    return read_toml(text);
}

/* The room of a table and of a path: the longest that the reader takes
   and the first that it refuses, for a plain value, for the first element
   of an array and for a pair of an inline table. */
static void path_room(void)
{
    static const struct {
        size_t table;
        size_t key;
        const char *rest;
        int taken;
    } cases[] = {
        {231, 1, " = 1", 1},
        {232, 1, " = 1", 0},
        {180, 138, " = 1", 1},
        {180, 139, " = 1", 0},
        {180, 136, " = [1]", 1},
        {180, 137, " = [1]", 0},
        {180, 136, " = { b = 1 }", 1},
        {180, 136, " = { bb = 1 }", 0},
    };
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct anti_toml *doc =
            read_lengths(cases[i].table, cases[i].key, cases[i].rest);
        CHECK((doc != NULL) == cases[i].taken);
        CHECK(doc == NULL || toml_count(doc) == 1);
        toml_free(doc);
    }
}

/* The texts outside the subset: a name without its end, a pair without a
   name, a sign or a value, and an array or an inline table that is cut
   short, nested or without its commas. An inline table inside another
   stands in the subset. */
static void outside_the_subset(void)
{
    static const char *const texts[] = {
        "name\n",
        "[limits\n",
        "= 1\n",
        "a = { b = 1,",
        "a = [",
        "a = [[1]]\n",
        "a = [\"x\" \"y\"]\n",
        "a = [1, , 2]\n",
        "a = { = 1 }\n",
        "a = { b 1 }\n",
        "a = { b = { c = } }\n",
        "a = [{ c = }]\n",
    };
    struct anti_toml *doc;
    size_t i;

    for (i = 0; i < sizeof texts / sizeof texts[0]; i++) {
        doc = read_toml(texts[i]);
        if (doc != NULL) {
            printf("the reader took: %s\n", texts[i]);
        }
        CHECK(doc == NULL);
        toml_free(doc);
    }
    doc = read_toml("a = { b = { c = 1 } }\n");
    CHECK(doc != NULL && toml_count(doc) == 1);
    CHECK(doc != NULL && has_key(doc, "a.b.c"));
    toml_free(doc);
}

/* The blanks the reader passes: tabs before a key, around `=` and after a
   bare value, a comment, an array over lines with a comma after its last
   element, and the line breaks CR LF. The keys stand in the order of the
   text. */
static void blanks(void)
{
    static const char *const keys[] = {"Name", "Flag", "hosts.0", "hosts.1",
                                       "Table.Count"};
    static const char *const values[] = {"7", "true", "one", "two", "3"};
    struct anti_toml *doc = read_toml(
        "# a comment\n\tName\t=\t7\t# seven\r\nFlag = true\r\n"
        "hosts = [\n\t'one', # the first\n\t'two',\n]\n"
        "[Table]\r\nCount = 3\r\n");
    int64_t i;

    CHECK(doc != NULL);
    if (doc == NULL) {
        return;
    }
    CHECK(toml_count(doc) == 5);
    for (i = 0; i < 5 && i < toml_count(doc); i++) {
        CHECK_STR((const char *)toml_key(doc, i).ptr, keys[i]);
        CHECK_STR((const char *)toml_value(doc, i).ptr, values[i]);
    }
    toml_free(doc);
}

void test_toml(void)
{
    path_room();
    outside_the_subset();
    blanks();
    inline_table();
    inline_table_array();
    inline_table_nested();
    inline_table_unclosed();
    table_repeat_limit();
    table_repeat_empty();
    ends_of_input();
    table_repeat_cost();
    key_length();
    string_forms();
    value_shapes();
}
