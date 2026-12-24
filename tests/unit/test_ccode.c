/* The reader of the dep file of a C compiler in src/anti/ccode.c: the rules,
   the breaks of a line, the escapes of a name and a text that is no dep
   file. */

#include <string.h>

#include "../binary_stdio.h"
#include "ccode.h"
#include "check.h"
#include "files.h"

/* The files that text names stand in wanted, each after a `|`. */
static void files_are(const char *text, const char *wanted)
{
    struct files_list files = {0};
    struct text joined = {0};
    size_t i;

    CHECK(ccode_dependencies(text, &files) == (wanted[0] != '\0'));
    for (i = 0; i < files.count; i++) {
        text_appendf(&joined, "|%s", text_cstr(&files.items[i]));
    }
    CHECK_STR(text_cstr(&joined), wanted);
    text_free(&joined);
    files_list_free(&files);
}

void test_ccode(void)
{
    files_are("a.o: c/a.c c/a.h\n", "|c/a.c|c/a.h");
    files_are("a.o: c/a.c", "|c/a.c");
    files_are("a.o: c/a.c \\\n  c/a.h \\\n  c/b.h\n", "|c/a.c|c/a.h|c/b.h");
    files_are("a.o: c/a.c \\\r\n  c/a.h\r\n", "|c/a.c|c/a.h");
    files_are("a.o: c/a.c\\\n c/a.h\n", "|c/a.c|c/a.h");
    files_are("a.o : c/a.c\n", "|c/a.c");
    /* -MP among the flags adds an empty rule for each header. */
    files_are("a.o: c/a.c c/a.h\n\nc/a.h:\n", "|c/a.c|c/a.h");
    files_are("my\\ dir/a.o: c/my\\ file.c c/n\\#1.h c/a$$b.h\n",
              "|c/my file.c|c/n#1.h|c/a$b.h");
    files_are("C:\\w\\a.o: C:\\w\\a.c \\\n  c\\a.h\n", "|C:\\w\\a.c|c\\a.h");
    files_are("", "");
    files_are("a.o:\n", "");
    files_are("no rule here\n", "");
}
