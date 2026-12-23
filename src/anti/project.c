/* `anti new`, which writes a project of the default layout, and the
   sources of a project that a command reads without a file. */

#include "project.h"

#include <stdio.h>

#include "files.h"
#include "manifest.h"
#include "modpath.h"
#include "say.h"
#include "text.h"
#include "units.h"

/* The starter module of `anti new`: a `main` that prints and returns, and
   a `tests` block, by `TOOL-1` of docs/v2-spec.md. */
static void starter_module(const char *name, struct text *out)
{
    text_appendf(out, "//! The program of the package `%s`.\n\n", name);
    text_append(out, "import anti.io;\n\n");
    text_append(out, "fn greeting() -> str\n{\n\treturn \"hello\";\n}\n\n");
    text_append(out, "fn main() -> int\n{\n");
    text_append(out, "\tio.println(greeting());\n");
    text_append(out, "\treturn 0;\n}\n\n");
    text_append(out, "tests\n{\n\tfn greets()\n\t{\n");
    text_append(out, "\t\tlet word = greeting();\n");
    text_append(out, "\t\tassert(word.len == 5);\n\t}\n}\n");
}

bool project_sources(const char *src, const char *test,
                     struct files_list *out)
{
    size_t before = out->count;

    if (!files_list_tree(src, SOURCE_SUFFIX, out) ||
        (test != NULL && !files_list_tree(test, SOURCE_SUFFIX, out))) {
        return false;
    }
    if (out->count > before) {
        return true;
    }
    if (test != NULL) {
        say_anti("no %s file under %s or %s\n", SOURCE_SUFFIX,
                 src, test);
    } else {
        say_anti("no %s file under %s\n", SOURCE_SUFFIX, src);
    }
    return false;
}

int project_new(const char *name)
{
    struct text manifest = {0};
    struct text source = {0};
    struct text path = {0};
    struct text file = {0};
    struct text directory = {0};
    const char *last = modpath_last(name);
    const char *keyword;
    size_t keyword_length;
    int status = 1;

    if (modpath_segments(name) < 2) {
        say_anti("`%s` is one segment, and a package name is a "
                 "module path of at least two, as com.example.%s\n",
                 name, name);
        goto done;
    }
    /* The name is the module path of the starter and the directory of the
       project, so it takes the form an index and the manifest take, and a
       path inside it writes nowhere. Defect 7 of the anti-tool audit. */
    if (!manifest_name_valid(name)) {
        say_anti("`%s` is no package name, which is lowercase "
                 "segments of letters, digits and `_` joined by dots, "
                 "as com.example.app\n",
                 name);
        goto done;
    }
    /* A keyword and the module paths of the language's own libraries
       stand in no module path of a project either. T467 of
       docs/audit/tests-findings.md. */
    keyword = modpath_keyword(name, &keyword_length);
    if (keyword != NULL) {
        say_anti("`%s` is no package name, since `%.*s` is a keyword\n", name,
                 (int)keyword_length, keyword);
        goto done;
    }
    if (modpath_reserved(name)) {
        say_anti("`%s` is no package name, since its module path is "
                 "reserved for the language's own libraries\n",
                 name);
        goto done;
    }
    text_append(&directory, last);
    if (files_exists(text_cstr(&directory))) {
        say_anti("%s is there already\n", text_cstr(&directory));
        goto done;
    }
    text_appendf(&manifest, "[package]\nname = \"%s\"\nversion = \"0.1.0\"\n",
                 name);
    starter_module(name, &source);
    /* The manifest and `src/` with the one module whose path is the
       package name. */
    text_appendf(&path, "%s/src", text_cstr(&directory));
    text_appendf(&file, "%s/%s", text_cstr(&directory), MANIFEST_FILE);
    if (!files_make_dirs_or_say(text_cstr(&directory)) ||
        !files_replace_or_say(text_cstr(&file), &manifest)) {
        goto done;
    }
    file.length = 0;
    if (!unit_file(text_cstr(&path), name, SOURCE_SUFFIX, &file) ||
        !files_replace_or_say(text_cstr(&file), &source)) {
        goto done;
    }
    printf("anti: %s holds the project %s\n", text_cstr(&directory), name);
    status = 0;
done:
    text_free(&manifest);
    text_free(&source);
    text_free(&path);
    text_free(&file);
    text_free(&directory);
    return status;
}
