/* The walks of src/antic/antic.h, which the commands of anti call in
   place of the lexer, the parser and the library reader, and the doc
   page of src/antic/docpage.c that `anti doc` renders. */

#include "../binary_stdio.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../src/antic/platform.h"
#include "antic.h"
#include "check.h"
#include "cpu.h"
#include "driver.h"
#include "target.h"
#include "types.h"

static void identifiers(void)
{
    CHECK(antic_is_identifier("count"));
    CHECK(antic_is_identifier("_x9"));
    CHECK(!antic_is_identifier("fn"));
    CHECK(!antic_is_identifier("int"));
    CHECK(!antic_is_identifier("interface"));
    CHECK(antic_is_identifier("worker"));
    CHECK(antic_is_identifier("Error"));
    CHECK(!antic_is_identifier("null"));
    CHECK(!antic_is_identifier("a b"));
    CHECK(!antic_is_identifier("9a"));
    CHECK(!antic_is_identifier(""));
}

/* The type names of `anti.lang` and the C types of `anti.c`, each found by
   its own list. */
static void type_names(void)
{
    CHECK(types_find_name("bool", 4) == TYPE_NAME_BOOL);
    CHECK(types_find_name("u64", 3) == TYPE_NAME_U64);
    CHECK(types_find_name("float", 5) == TYPE_NAME_NONE);
    CHECK(types_find_name("uint", 4) == TYPE_NAME_NONE);
    CHECK(types_find_name("size_t", 6) == TYPE_NAME_NONE);
    CHECK(types_find_name("Error", 5) == TYPE_NAME_NONE);
    CHECK(types_find_c_name("char", 4) == TYPE_NAME_C_CHAR);
    CHECK(types_find_c_name("wchar", 5) == TYPE_NAME_C_WCHAR);
    CHECK(types_find_c_name("i32", 3) == TYPE_NAME_NONE);
    CHECK_STR(types_name_text(TYPE_NAME_INT), "int");
    CHECK_STR(types_name_text(TYPE_NAME_C_SIZE_T), "c.size_t");
}

static const char outline_source[] =
    "import geometry;\n"
    "import anti.text;\n"
    "pub fn f(a: int) {}\n"
    "fn main() -> int { return 0; }\n"
    "tests {\n"
    "    fn adds() {}\n"
    "    fn subtracts() {}\n"
    "}\n";

static void outlines(void)
{
    struct arena arena = {0};
    struct antic_outline o;
    const char broken[] = "fn f( {";

    CHECK(antic_outline("m.anti", outline_source, sizeof outline_source - 1,
                        &arena, &o));
    CHECK(o.import_count == 2);
    if (o.import_count == 2) {
        CHECK_STR(o.imports[0], "geometry");
        CHECK_STR(o.imports[1], "anti.text");
    }
    CHECK(o.has_main);
    CHECK(o.test_count == 2);
    if (o.test_count == 2) {
        CHECK_STR(o.tests[0], "adds");
        CHECK_STR(o.tests[1], "subtracts");
    }
    arena_free(&arena);

    /* A source the parser refuses has no outline. */
    CHECK(!antic_outline("m.anti", broken, sizeof broken - 1, &arena, &o));
    arena_free(&arena);
}

/* Bytes that are no library file are refused with a message, whether
   empty, cut short or of another kind. */
static void library_headers(void)
{
    static const uint8_t junk[] = { 'A', 'N', 'T', 'L', 0xff, 0xff, 0xff };
    static const uint8_t none[] = { 0 };
    struct arena arena = {0};
    struct package package;
    const char *module = NULL;
    char error[200];

    error[0] = '\0';
    CHECK(!antic_library_header(none, 0, &arena, &package, &module, error,
                                sizeof error));
    CHECK(error[0] != '\0');
    error[0] = '\0';
    CHECK(!antic_library_header(junk, sizeof junk, &arena, &package, &module,
                                error, sizeof error));
    CHECK(error[0] != '\0');
    arena_free(&arena);
}

/* The page of a library file: the doc text of the module and of each
   public item, and no private item. */
static void doc_pages(void)
{
    static const char path[] = "doc_page.anti";
    static const char library[] = "doc_page.antl";
    static const char source[] = "//! The answers.\n"
                                 "/// The answer.\n"
                                 "pub fn answer() -> int { return 42; }\n"
                                 "fn hidden() -> int { return 1; }\n";
    struct options o;
    struct doc_page page = {0};
    FILE *f = platform_open(path, true);

    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    CHECK(fwrite(source, 1, sizeof source - 1, f) == sizeof source - 1);
    CHECK(fclose(f) == 0);
    memset(&o, 0, sizeof o);
    o.input = path;
    o.output = library;
    o.library = true;
    o.front_end = true;
    CHECK(target_host(&o.target));
    o.cpu = cpu_default(o.target);
    CHECK(driver_run(&o) == 0);
    o.input = library;
    CHECK(antic_doc_page(&o, &page));
    CHECK_STR(text_cstr(&page.module), "doc_page");
    CHECK_STR(text_cstr(&page.doc), "The answers.");
    CHECK(page.item_count == 1);
    if (page.item_count == 1) {
        CHECK_STR(text_cstr(&page.items[0].name), "answer");
        CHECK_STR(text_cstr(&page.items[0].doc), "The answer.");
    }
    antic_doc_page_free(&page);
    CHECK(page.item_count == 0);

    /* A file that is missing has no page. The message goes to the
       standard error, which unit_interface_messages compares. */
    o.input = "none";
    CHECK(!antic_doc_page(&o, &page));
    antic_doc_page_free(&page);
}

void test_interface(void)
{
    identifiers();
    type_names();
    outlines();
    library_headers();
    doc_pages();
}
