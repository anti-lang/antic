#ifndef ANTI_MANIFEST_H
#define ANTI_MANIFEST_H

/* The interface of manifest.c: the names of the manifest and the lock
   file, the grammar of a name, a version and a digest, a key of a TOML
   document, and the reader of `anti.toml` with its package, layout,
   targets, repositories and dependencies. */

#include <stdbool.h>
#include <stddef.h>

#include "files.h"
#include "target.h"
#include "text.h"

/* The manifest of a project, in its root, which is where a build runs. */
#define MANIFEST_FILE "anti.toml"

/* The lock file, beside the manifest. `anti build` writes it. */
#define LOCK_FILE "anti.lock"

/* The build and the dist directory of the default layout of
   docs/tooling.md, which `[layout]` replaces. The work directories of
   `anti check`, `anti doc` and `anti test` and the pages of `anti doc`
   stand in the build directory of the layout, by Q7 of "Answers of
   2026-10-24" in docs/decisions.md. */
#define MANIFEST_BUILD_DIR "build"
#define MANIFEST_DIST_DIR "dist"

/* Whether name is a module path: lowercase ASCII identifiers joined by
   single dots. A package name and the module path of a library file both
   take this form, and a string that does not stands in no path. */
bool manifest_name_valid(const char *name);

/* The most decimal digits a part of a version holds. */
enum { MANIFEST_VERSION_DIGITS = 9 };

/* Whether version is one to three parts of decimal digits joined by dots,
   each part at most MANIFEST_VERSION_DIGITS digits long. A version of an
   index, a lock file, a manifest or a library header that is not stands
   nowhere in a path or in the comparison. */
bool manifest_version_valid(const char *version);

/* Whether name is the file name of a program on every target: letters,
   digits, `.`, `_` and `-`, neither first a `.` nor a `-`, nor last a
   `.`, and no name of a device of Windows before its first `.`, compared
   without case. A directory name of the project and `program` of
   [package] name a program only in this form. */
bool manifest_file_name_valid(const char *name);

/* Whether digest is a SHA-256 digest in 64 lowercase hex digits. */
bool manifest_digest_valid(const char *digest);

struct anti_toml;

/* The value of the key path of a TOML document, as toml.c gives
   it, or NULL when the document has no such key. An empty value is an
   empty string. The text belongs to the document. Every reader of
   `anti.toml`, `anti.lock` and a repository index looks a key up here. */
const char *manifest_value(const struct anti_toml *doc, const char *key);

/* The source, test and build directories of a project, which `[layout]`
   of the manifest may name, and the package name of `[package]`. The
   defaults of docs/tooling.md stand where the file does not, and a
   missing file gives the defaults and no package name. Every compile of
   `anti check`, `anti build`, `anti test` and `anti doc` carries the
   package name. */
bool manifest_layout_read(const char *path, struct text *src,
                          struct text *test, struct text *build,
                          struct text *package);

/* One entry of `[repositories]`, an alias and the URL prefix it names. */
struct manifest_repository {
    struct text alias;
    struct text url;
};

/* One entry of `[dependencies]`. A dependency names a repository by alias
   in repo, or a directory in path, and never both. version holds the
   constraint, which may stand beside a path. */
struct manifest_dependency {
    struct text name;
    struct text version;
    struct text repo;
    struct text path;
};

/* The keys of `[c]`, and of a `[c.<target>]`, which may differ for one
   target. A list that the file does not name has its given false, since an
   empty list of `[c.<target>]` replaces the one of `[c]`. */
struct manifest_c_keys {
    struct text compiler;       /* a name on PATH or a path, or empty */
    struct text *flags;
    size_t flag_count;
    bool flags_given;
    struct text *objects;
    size_t object_count;
    bool objects_given;
};

/* Append to out what a C compiler reads as flags in count flags: a flag that
   another one hands on stands alone, and `-Wp,` gives one for each part. So
   `-Xclang -MMD` gives `-MMD`. The word after `-Xlinker` is left out. */
void manifest_c_words(const struct text *flags, size_t count,
                      struct files_list *out);

/* The table `[c]`, the C code of the project, by `TOOL-17` of
   docs/v2-spec.md. given says that the file has the table, in whatever
   form. */
struct manifest_c {
    bool given;
    struct text *sources;
    size_t source_count;
    struct manifest_c_keys keys;
    struct manifest_c_keys targets[TARGET_COUNT];
};

/* Everything `anti build` reads from `anti.toml`. A field the file does
   not name is empty, and the four directories carry the defaults of
   docs/tooling.md. */
struct manifest {
    /* [package] name, the root module path, and empty without
       [package], which a project with no dependency may leave out */
    struct text name;
    /* [package] program, the file name of the program, and empty
       without it */
    struct text program;
    struct text version;
    struct text antic;          /* the minimum compiler version */
    struct text license;
    struct text license_text;
    struct text *attribution;
    size_t attribution_count;
    struct text src;
    struct text test;
    struct text build;
    struct text dist;
    struct text *default_targets;
    size_t default_target_count;
    struct text *all_targets;
    size_t all_target_count;
    struct manifest_repository *repositories;
    size_t repository_count;
    struct manifest_dependency *dependencies;
    size_t dependency_count;
    struct manifest_c c;
};

/* Read the whole manifest at path. Returns false when the file is
   missing, is no TOML the reader takes, or holds an entry that no rule of
   docs/tooling.md allows. The message names the file and the entry. On
   failure out holds no allocation, so the caller frees nothing. The
   caller frees a manifest read with manifest_free. */
bool manifest_read(const char *path, struct manifest *out);

/* Free every text, list and table of m, and leave m zeroed. A failed
   manifest_read leaves out zeroed, so freeing it does nothing. */
void manifest_free(struct manifest *m);

/* The URL prefix that alias names, or NULL when the manifest has no such
   repository. */
const char *manifest_repository_url(const struct manifest *m,
                                    const char *alias);

#endif
