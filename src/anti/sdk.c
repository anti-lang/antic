/* `anti sdk export` and `anti sdk import`: the stubs of Apple's SDK
   into a bundle, and out of one into the sysroots of macOS. */

#include "sdk.h"

#include <stdio.h>
#include <string.h>

#include "antic.h"
#include "applesdk.h"
#include "files.h"
#include "jsontree.h"
#include "platform.h"
#include "say.h"
#include "sha256.h"
#include "target.h"
#include "text.h"

/* The macOS sysroots that an import fills, by the names target_name
   gives them. */
static const enum target macos_targets[] = {TARGET_MACOS_ARM64,
                                            TARGET_MACOS_X86_64};

/* Write line and a line feed as the whole file at path. */
static bool write_line(const char *path, const char *line)
{
    struct text bytes = {0};
    bool ok;

    text_appendf(&bytes, "%s\n", line);
    ok = files_replace_or_say(path, &bytes);
    text_free(&bytes);
    return ok;
}

/* Append the value of "Version" of the top object of the
   SDKSettings.json of sdk to out. jsontree.c reads the file, so a member
   of the same name in a nested object answers nothing. */
static bool sdk_version(const char *sdk, struct text *out)
{
    struct text path = {0};
    struct text json = {0};
    struct json_tree tree;
    char error[256];
    const char *version;
    bool ok = false;

    text_appendf(&path, "%s/SDKSettings.json", sdk);
    if (files_read(text_cstr(&path), &json) &&
        json_read((const unsigned char *)json.data, json.length, &tree, error,
                  sizeof error)) {
        version = json_member_string(tree.root, "Version");
        if (version != NULL) {
            text_append(out, version);
            ok = out->length > 0;
        }
        json_free(&tree);
    }
    text_free(&path);
    text_free(&json);
    return ok;
}

/* Whether version is digits in parts joined by single dots, as 15.2 is.
   S45: the version names the directory that export empties and removes,
   and the bundle it writes. SDKSettings.json lies under a path the user
   names. */
static bool sdk_version_valid(const char *version)
{
    const char *p = version;

    for (;;) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        while (*p >= '0' && *p <= '9') {
            p++;
        }
        if (*p == '\0') {
            return true;
        }
        if (*p != '.') {
            return false;
        }
        p++;
    }
}

static bool is_stub(const char *name)
{
    return files_ends_with(name, ".tbd");
}

/* Copy the stubs below dir, whose path in the SDK is rel, to stage/rel.
   A linked stub becomes a copy, as the top-level stub of a framework is.
   A linked directory stays out, since lld reads no path through
   Versions/Current. */
static bool copy_stubs(const char *dir, const char *rel, const char *stage)
{
    struct files_list names = {0};
    bool ok = files_list_names(dir, &names);
    size_t i;

    for (i = 0; ok && i < names.count; i++) {
        const char *name = text_cstr(&names.items[i]);
        struct text from = {0};
        struct text inside = {0};
        enum platform_kind kind;

        text_appendf(&from, "%s/%s", dir, name);
        text_appendf(&inside, "%s/%s", rel, name);
        kind = platform_kind(text_cstr(&from), false);
        /* An entry whose kind the system refuses to give may be a
           directory of stubs or a stub, so the copy fails rather than
           leave it out of the bundle, T155 of
           docs/audit/tests-findings.md. */
        if (kind == PLATFORM_UNREADABLE) {
            ok = false;
        } else if (kind == PLATFORM_DIRECTORY) {
            ok = copy_stubs(text_cstr(&from), text_cstr(&inside), stage);
        } else if (is_stub(name) &&
                   (kind = platform_kind(text_cstr(&from), true)) ==
                       PLATFORM_UNREADABLE) {
            ok = false;
        } else if (is_stub(name) && kind == PLATFORM_FILE) {
            struct text to = {0};
            struct text parent = {0};
            text_appendf(&to, "%s/%s", stage, text_cstr(&inside));
            text_appendf(&parent, "%s/%s", stage, rel);
            ok = files_make_dirs_or_say(text_cstr(&parent)) &&
                 files_copy(text_cstr(&from), text_cstr(&to));
            text_free(&to);
            text_free(&parent);
        }
        text_free(&from);
        text_free(&inside);
    }
    files_list_free(&names);
    return ok;
}

int sdk_export(const char *sdk, const char *out)
{
    struct text path = {0};
    struct text version = {0};
    struct text stage = {0};
    struct text bundle = {0};
    struct text file = {0};
    int status = 1;
    static const char *const dirs[] = {"usr/lib", "System/Library/Frameworks"};
    size_t i;
    enum target host;

    if (!target_host(&host) || target_info(host)->os != OS_MACOS) {
        say_anti("sdk export runs on a Mac, which holds Apple's SDK. Run it "
                 "on a Mac you own and anti sdk import here.\n");
        goto done;
    }
    if (sdk != NULL) {
        text_append(&path, sdk);
        if (!sdk_version(sdk, &version)) {
            say_anti("%s holds no SDKSettings.json with a Version, "
                     "so it is no MacOSX.sdk\n", sdk);
            goto done;
        }
    } else if (!apple_clt_sdk(&path, &version)) {
        say_anti(APPLE_CLT_SDKS " holds no SDK. Run xcode-select "
                 "--install, or name one with --sdk\n");
        goto done;
    }
    if (!sdk_version_valid(text_cstr(&version))) {
        say_anti("%s names the Version %s, which is no version\n",
                 text_cstr(&path), text_cstr(&version));
        goto done;
    }
    text_appendf(&stage, "%s/.apple-sdk-%s", out, text_cstr(&version));
    text_appendf(&bundle, "%s/apple-sdk-%s.tar.xz", out, text_cstr(&version));
    files_remove_tree(text_cstr(&stage));
    if (!files_make_dirs(text_cstr(&stage))) {
        say_anti("cannot make %s\n", text_cstr(&stage));
        goto done;
    }
    for (i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        struct text dir = {0};
        bool ok;
        text_appendf(&dir, "%s/%s", text_cstr(&path), dirs[i]);
        ok = copy_stubs(text_cstr(&dir), dirs[i], text_cstr(&stage));
        text_free(&dir);
        if (!ok) {
            say_anti("cannot copy the stubs of %s/%s\n",
                     text_cstr(&path), dirs[i]);
            goto done;
        }
    }
    text_appendf(&file, "%s/%s", text_cstr(&stage), SYSROOT_SDK_VERSION);
    if (!write_line(text_cstr(&file), text_cstr(&version))) {
        goto done;
    }
    files_remove_tree(text_cstr(&bundle));
    {
        const char *argv[] = {"tar", "-cJf", text_cstr(&bundle), "-C",
                              text_cstr(&stage), ".", NULL};
        if (platform_run(argv) != 0) {
            say_anti("tar could not write %s\n", text_cstr(&bundle));
            goto done;
        }
    }
    printf("anti: %s holds the stubs of the SDK %s. Apple's licence governs "
           "where it may be used.\n", text_cstr(&bundle), text_cstr(&version));
    status = 0;
done:
    if (stage.length > 0) {
        files_remove_tree(text_cstr(&stage));
    }
    text_free(&path);
    text_free(&version);
    text_free(&stage);
    text_free(&bundle);
    text_free(&file);
    return status;
}

/* Unpack the bundle into <dir>/sdk through <dir>/sdk.part, so that a file
   that is no bundle leaves the SDK before it in place. */
static bool unpack(const char *bundle, const char *dir, const char *digest)
{
    struct text part = {0};
    struct text final = {0};
    struct text marker = {0};
    bool ok = false;

    text_appendf(&part, "%s/%s.part", dir, SYSROOT_APPLE_SDK_DIR);
    text_appendf(&final, "%s/%s", dir, SYSROOT_APPLE_SDK_DIR);
    text_appendf(&marker, "%s/%s", text_cstr(&part), SYSROOT_SDK_VERSION);
    files_remove_tree(text_cstr(&part));
    if (!files_make_dirs(text_cstr(&part))) {
        say_anti("cannot make %s\n", text_cstr(&part));
        goto done;
    }
    {
        const char *argv[] = {"tar", "-xJf", bundle, "-C", text_cstr(&part), NULL};
        if (platform_run(argv) != 0) {
            say_anti("tar could not unpack %s\n", bundle);
            goto done;
        }
    }
    if (!files_exists(text_cstr(&marker))) {
        say_anti("%s holds no %s, so anti sdk export did not "
                 "write it\n", bundle, SYSROOT_SDK_VERSION);
        goto done;
    }
    if (!files_remove_tree(text_cstr(&final)) ||
        !platform_rename(text_cstr(&part), text_cstr(&final))) {
        say_anti("cannot replace %s\n", text_cstr(&final));
        goto done;
    }
    marker.length = 0;
    text_appendf(&marker, "%s/digest", text_cstr(&final));
    ok = write_line(text_cstr(&marker), digest);
done:
    files_remove_tree(text_cstr(&part));
    text_free(&part);
    text_free(&final);
    text_free(&marker);
    return ok;
}

int sdk_import(const char *bundle, const char *sysroot)
{
    char digest[65];
    struct text version = {0};
    struct text path = {0};
    size_t i;

    if (!sha256_file(bundle, digest)) {
        say_anti("cannot read %s\n", bundle);
        return 1;
    }
    for (i = 0; i < sizeof macos_targets / sizeof macos_targets[0]; i++) {
        struct text dir = {0};
        bool ok;
        text_appendf(&dir, "%s/%s", sysroot, target_name(macos_targets[i]));
        ok = files_make_dirs_or_say(text_cstr(&dir)) &&
             unpack(bundle, text_cstr(&dir), digest);
        text_free(&dir);
        if (!ok) {
            return 1;
        }
    }
    text_appendf(&path, "%s/%s/%s/%s", sysroot, target_name(macos_targets[0]),
                 SYSROOT_APPLE_SDK_DIR, SYSROOT_SDK_VERSION);
    files_read(text_cstr(&path), &version);
    while (version.length > 0 && (version.data[version.length - 1] == '\n' ||
                                   version.data[version.length - 1] == '\r')) {
        version.data[--version.length] = '\0';
    }
    printf("anti: the stubs of the SDK %s in %s, digest %s\n", text_cstr(&version),
           sysroot, digest);
    text_free(&version);
    text_free(&path);
    return 0;
}
