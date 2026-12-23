/* The file helpers of anti, the one reader and writer and the walk over
   a directory tree. A read that fails part of the way now fails. So do a
   write the disk refuses and a directory that cannot be read. A link
   back up the tree now ends the walk. */

#if !defined(_WIN32)
/* chmod, symlink, mkfifo and geteuid are POSIX, outside the C11
   library. */
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/anti/platform.h"
#include "../binary_stdio.h"
#include "check.h"
#include "files.h"
#include "text.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#define FILE_NAME "unit-files.bin"
#define TREE "unit-files-tree"

/* A name outside ASCII and outside every ANSI code page: u with
   diaeresis and the CJK ideograph for middle, in UTF-8 and in UTF-16. */
#define UTF8_TREE "unit-files-\xc3\xbc\xe4\xb8\xad"
#define UTF8_DIR UTF8_TREE "/src/\xc3\xbc"
#define UTF8_FILE UTF8_DIR "/\xe4\xb8\xad.anti"
#define WIDE_TREE L"unit-files-\u00fc\u4e2d"

/* A file larger than any buffer of the reader comes back whole. */
static void read_whole(void)
{
    struct text bytes = {0};
    struct text back = {0};
    size_t i;

    for (i = 0; i < 200000; i++) {
        char c = (char)('a' + (char)(i % 26));
        text_append_bytes(&bytes, &c, 1);
    }
    CHECK(files_replace_or_say(FILE_NAME, &bytes));
    CHECK(files_read(FILE_NAME, &back));
    CHECK(back.length == bytes.length);
    CHECK(back.length == bytes.length &&
          memcmp(back.data, bytes.data, bytes.length) == 0);
    remove(FILE_NAME);
    text_free(&bytes);
    text_free(&back);
}

/* M1 of the first audit. A directory opens for reading on POSIX systems and
   then fails its first read. The reader took that for the end of an empty
   file. It fails now and leaves the text as it was. */
static void read_error(void)
{
    struct text back = {0};

    files_remove_tree(TREE);
    CHECK(files_make_dirs(TREE));
    text_append(&back, "kept");
    CHECK(!files_read(TREE, &back));
    CHECK_STR(text_cstr(&back), "kept");
    fputs("anti test: the message below is expected\n", stderr);
    CHECK(!files_read_reported(TREE, &back));
    CHECK_STR(text_cstr(&back), "kept");
    remove("unit-files-absent.bin");
    CHECK(!files_read("unit-files-absent.bin", &back));
    files_remove_tree(TREE);
    text_free(&back);
}

/* Rule 26. The writer fails where fopen fails, and where the disk refuses
   the bytes when the buffer is flushed at fclose. /dev/full refuses
   every write, and only Linux has it. */
static void write_errors(void)
{
    struct text bytes = {0};

    text_append(&bytes, "anti");
    files_remove_tree(TREE);
    fputs("anti test: the message below is expected\n", stderr);
    CHECK(!files_replace_or_say(TREE "/absent/file.bin", &bytes));
#if defined(__linux__)
    fputs("anti test: the message below is expected\n", stderr);
    CHECK(!files_replace_or_say("/dev/full", &bytes));
#endif
    text_free(&bytes);
}

#if !defined(_WIN32)
static void touch(const char *path)
{
    struct text empty = {0};

    CHECK(files_replace_or_say(path, &empty));
}

/* M15 of the first audit. A directory without permission to read failed
   nothing and added nothing. A superuser reads it anyway, so the case is
   passed over. */
static void walk_unreadable(void)
{
    struct files_list found = {0};

    files_remove_tree(TREE);
    CHECK(files_make_dirs(TREE "/closed"));
    touch(TREE "/closed/a.anti");
    CHECK(chmod(TREE "/closed", 0) == 0);
    if (geteuid() != 0) {
        fputs("anti test: the message below is expected\n", stderr);
        CHECK(!files_list_tree(TREE, ".anti", &found));
    }
    CHECK(chmod(TREE "/closed", 0755) == 0);
    files_list_free(&found);
    /* A directory that does not exist adds nothing and is no error. */
    CHECK(files_list_tree(TREE "/absent", ".anti", &found));
    CHECK(found.count == 0);
    files_list_free(&found);
    files_remove_tree(TREE);
}

/* M15 of the first audit. A link to a parent directory led the walk round
   until opendir ran out of descriptors. A link to a directory is not followed
   now, and a link to a file is listed as the file. */
static void walk_links(void)
{
    struct files_list found = {0};

    files_remove_tree(TREE);
    CHECK(files_make_dirs(TREE "/src"));
    touch(TREE "/src/a.anti");
    CHECK(symlink("..", TREE "/src/up") == 0);
    CHECK(symlink("a.anti", TREE "/src/b.anti") == 0);
    /* A link that leads nowhere names no file. */
    CHECK(symlink("absent.anti", TREE "/src/c.anti") == 0);
    CHECK(files_list_tree(TREE, ".anti", &found));
    CHECK(found.count == 2);
    if (found.count == 2) {
        CHECK_STR(text_cstr(&found.items[0]), TREE "/src/a.anti");
        CHECK_STR(text_cstr(&found.items[1]), TREE "/src/b.anti");
    }
    files_list_free(&found);
    files_remove_tree(TREE);
}
#endif

/* The number of files below TREE that a replacement fills and removes. */
static size_t new_files(void)
{
    struct files_list found = {0};
    size_t count;

    CHECK(files_list_tree(TREE, FILES_NEW_SUFFIX, &found));
    count = found.count;
    files_list_free(&found);
    return count;
}

/* T1343. A replacement and a copy leave a file with the same bytes alone,
   so a command that reads it meanwhile reads it whole. Each writes beside
   the file under a name of this process, so the file another process
   fills there stays as it is. */
static void replace_whole(void)
{
    struct platform_identity before;
    struct platform_identity after;
    struct text one = {0};
    struct text two = {0};
    struct text back = {0};
    struct text mine = {0};

    files_remove_tree(TREE);
    CHECK(platform_make_dir(TREE));
    text_append(&one, "one");
    text_append(&two, "two");
    /* A directory takes the one name every process used. */
    CHECK(platform_make_dir(TREE "/a.bin" FILES_NEW_SUFFIX));
    CHECK(files_replace(TREE "/a.bin", &one));
    CHECK(platform_identity(TREE "/a.bin", &before));
    CHECK(files_replace(TREE "/a.bin", &one));
    CHECK(platform_identity(TREE "/a.bin", &after));
    CHECK(before.file == after.file);
    CHECK(files_replace(TREE "/a.bin", &two));
    CHECK(files_read(TREE "/a.bin", &back));
    CHECK_STR(text_cstr(&back), "two");

    CHECK(files_replace_or_say(TREE "/from.bin", &two));
    CHECK(platform_identity(TREE "/a.bin", &before));
    CHECK(files_copy_program(TREE "/from.bin", TREE "/a.bin"));
    CHECK(platform_identity(TREE "/a.bin", &after));
    CHECK(before.file == after.file);
    CHECK(files_replace_or_say(TREE "/from.bin", &one));
    CHECK(files_copy_program(TREE "/from.bin", TREE "/a.bin"));
    back.length = 0;
    CHECK(files_read(TREE "/a.bin", &back));
    CHECK_STR(text_cstr(&back), "one");
    CHECK(new_files() == 0);

    /* The file of a process that is gone is removed, and the one of a
       process that runs and a file of another name stay. No system gives a
       process the number 999999999. */
    files_new_name(TREE "/a.bin", &mine);
    CHECK(files_replace_or_say(TREE "/a.bin.999999999" FILES_NEW_SUFFIX, &one));
    CHECK(files_replace_or_say(TREE "/b.bin.999999999" FILES_NEW_SUFFIX, &one));
    CHECK(files_replace_or_say(TREE "/a.bin.1" FILES_NEW_SUFFIX, &one));
    CHECK(files_replace_or_say(TREE "/a.bin.x" FILES_NEW_SUFFIX, &one));
    CHECK(files_replace_or_say(TREE "/a.bin.0999999999" FILES_NEW_SUFFIX,
                               &one));
    CHECK(platform_make_dir(TREE "/a.bin.999999998" FILES_NEW_SUFFIX));
    CHECK(files_replace_or_say(TREE "/a.bin.999999999" FILES_NEW_SUFFIX ".ll",
                               &one));
    CHECK(files_replace_or_say(TREE "/a.bin.999999999" FILES_NEW_SUFFIX ".o",
                               &one));
    CHECK(files_replace_or_say(TREE "/a.bin.999999999" FILES_NEW_SUFFIX ".txt",
                               &one));
    CHECK(files_replace(TREE "/a.bin", &two));
    CHECK(files_exists(TREE "/a.bin.0999999999" FILES_NEW_SUFFIX));
    CHECK(files_exists(TREE "/a.bin.999999998" FILES_NEW_SUFFIX));
    CHECK(!files_exists(TREE "/a.bin.999999999" FILES_NEW_SUFFIX ".ll"));
    CHECK(!files_exists(TREE "/a.bin.999999999" FILES_NEW_SUFFIX ".o"));
    CHECK(files_exists(TREE "/a.bin.999999999" FILES_NEW_SUFFIX ".txt"));
    CHECK(!files_exists(text_cstr(&mine)));
    CHECK(!files_exists(TREE "/a.bin.999999999" FILES_NEW_SUFFIX));
    CHECK(files_exists(TREE "/b.bin.999999999" FILES_NEW_SUFFIX));
    CHECK(files_exists(TREE "/a.bin.1" FILES_NEW_SUFFIX));
    CHECK(files_exists(TREE "/a.bin.x" FILES_NEW_SUFFIX));

    /* files_keep_only leaves the named files, the directories and a file
       that another process fills. */
    {
        const char *const kept[] = {TREE "/keep/below/a"};
        CHECK(files_make_dirs(TREE "/keep/below"));
        CHECK(files_replace(TREE "/keep/below/a", &one));
        CHECK(files_replace(TREE "/keep/b", &one));
        CHECK(files_replace(TREE "/keep/c" FILES_NEW_SUFFIX, &one));
        CHECK(files_keep_only(TREE "/keep", NULL, 0));
        CHECK(files_exists(TREE "/keep/b"));
        CHECK(files_keep_only(TREE "/keep", kept, 1));
        CHECK(files_exists(TREE "/keep/below/a"));
        CHECK(!files_exists(TREE "/keep/b"));
        CHECK(files_exists(TREE "/keep/c" FILES_NEW_SUFFIX));
        CHECK(files_keep_only(TREE "/keep/below/a", kept, 1));
        CHECK(!files_exists(TREE "/keep/below/a"));
    }

    /* The new directories leave with files_remove_new_dirs alone. */
    CHECK(files_make_dirs(TREE "/a.bin.999999998" FILES_NEW_SUFFIX "/below"));
    CHECK(platform_make_dir(TREE "/a.bin.1" FILES_NEW_SUFFIX ".o"));
    files_remove_new_dirs(TREE "/a.bin");
    CHECK(!files_exists(TREE "/a.bin.999999998" FILES_NEW_SUFFIX));
    CHECK(files_exists(TREE "/a.bin.1" FILES_NEW_SUFFIX ".o"));

    CHECK(!files_replace(TREE "/absent/a.bin", &one));
    CHECK(!files_copy_program(TREE "/absent.bin", TREE "/a.bin"));
    CHECK(files_remove_tree(TREE));
    text_free(&one);
    text_free(&two);
    text_free(&back);
    text_free(&mine);
}

#if !defined(_WIN32)
/* A replacement never writes through a link: not at the path itself, nor
   at the name its new file gets, which another could guess and plant. */
static void replace_links(void)
{
    struct stat st;
    struct text one = {0};
    struct text two = {0};
    struct text back = {0};
    struct text mine = {0};

    files_remove_tree(TREE);
    CHECK(files_make_dirs(TREE "/project"));
    text_append(&one, "one");
    text_append(&two, "two");
    CHECK(files_replace_or_say(TREE "/mine", &one));
    CHECK(chmod(TREE "/mine", 04700) == 0);
    CHECK(symlink("../mine", TREE "/project/lock") == 0);
    CHECK(files_replace(TREE "/project/lock", &two));
    CHECK(stat(TREE "/project/lock", &st) == 0);
    CHECK((st.st_mode & 04100) == 0);
    CHECK(platform_kind(TREE "/project/lock", false) == PLATFORM_FILE);
    CHECK(files_read(TREE "/project/lock", &back));
    CHECK_STR(text_cstr(&back), "two");
    back.length = 0;

    files_new_name(TREE "/project/key", &mine);
    CHECK(symlink("../mine", text_cstr(&mine)) == 0);
    CHECK(files_replace(TREE "/project/key", &two));
    CHECK(platform_kind(TREE "/project/key", false) == PLATFORM_FILE);
    mine.length = 0;
    files_new_name(TREE "/project/program", &mine);
    CHECK(symlink("../mine", text_cstr(&mine)) == 0);
    CHECK(files_copy_program(TREE "/project/key", TREE "/project/program"));
    CHECK(platform_kind(TREE "/project/program", false) == PLATFORM_FILE);

    /* The opening itself takes neither a link nor a file that stands. */
    CHECK(symlink("absent", TREE "/project/planted") == 0);
    CHECK(platform_open_new(TREE "/project/planted") == NULL);
    CHECK(platform_open_new(TREE "/mine") == NULL);
    CHECK(!files_exists(TREE "/project/absent"));

    CHECK(files_read(TREE "/mine", &back));
    CHECK_STR(text_cstr(&back), "one");
    CHECK(files_remove_tree(TREE));
    text_free(&one);
    text_free(&two);
    text_free(&back);
    text_free(&mine);
}

/* A source behind two links takes the bytes itself, and both links stay. */
static void replace_source_behind_links(void)
{
    struct text one = {0};
    struct text back = {0};

    files_remove_tree(TREE);
    CHECK(files_make_dirs(TREE "/shared"));
    text_append(&one, "one");
    CHECK(symlink("shared/second", TREE "/first") == 0);
    CHECK(symlink("source", TREE "/shared/second") == 0);
    CHECK(files_replace_source(TREE "/first", &one));
    CHECK(platform_kind(TREE "/first", false) == PLATFORM_LINK);
    CHECK(platform_kind(TREE "/shared/second", false) == PLATFORM_LINK);
    CHECK(platform_kind(TREE "/shared/source", false) == PLATFORM_FILE);
    CHECK(files_read(TREE "/shared/source", &back));
    CHECK_STR(text_cstr(&back), "one");
    CHECK(files_remove_tree(TREE));
    text_free(&one);
    text_free(&back);
}
#endif

/* M31 of the second audit. Every helper takes a path as UTF-8, and on Windows
   the names on the disk are the UTF-16 of that text. The helpers called the
   ANSI entry points of Windows, which read the bytes in the code page of the
   machine and wrote a directory of another name. */
static void utf8_names(void)
{
    struct files_list found = {0};
    struct text bytes = {0};
    struct text back = {0};

    files_remove_tree(UTF8_TREE);
    CHECK(files_make_dirs(UTF8_DIR));
    CHECK(files_exists(UTF8_DIR));
#if defined(_WIN32)
    CHECK(GetFileAttributesW(WIDE_TREE L"\\src\\\u00fc") !=
          INVALID_FILE_ATTRIBUTES);
#endif
    text_append(&bytes, "anti");
    CHECK(files_replace_or_say(UTF8_FILE, &bytes));
    CHECK(files_copy_program(UTF8_FILE, UTF8_TREE "/src/copy.anti"));
    CHECK(files_list_tree(UTF8_TREE, ".anti", &found));
    CHECK(found.count == 2);
    if (found.count == 2) {
        CHECK_STR(text_cstr(&found.items[0]), UTF8_TREE "/src/copy.anti");
        CHECK_STR(text_cstr(&found.items[1]), UTF8_FILE);
        CHECK(files_read(text_cstr(&found.items[1]), &back));
        CHECK_STR(text_cstr(&back), "anti");
    }
    files_list_free(&found);
    CHECK(files_remove_tree(UTF8_TREE));
    CHECK(!files_exists(UTF8_TREE));
#if defined(_WIN32)
    CHECK(GetFileAttributesW(WIDE_TREE) == INVALID_FILE_ATTRIBUTES);
#endif
    text_free(&bytes);
    text_free(&back);
}

/* The calls of the platform layer of anti that the helpers stand on. */
static void anti_layer(void)
{
    struct text bytes = {0};

    files_remove_tree(TREE);
    CHECK(platform_kind(TREE, false) == PLATFORM_MISSING);
    CHECK(platform_kind(TREE, true) == PLATFORM_MISSING);
    CHECK(platform_make_dir(TREE));
    CHECK(platform_make_dir(TREE));
    CHECK(platform_kind(TREE, false) == PLATFORM_DIRECTORY);
    text_append(&bytes, "anti");
    CHECK(files_replace_or_say(TREE "/a.bin", &bytes));
    CHECK(platform_kind(TREE "/a.bin", true) == PLATFORM_FILE);
    CHECK(platform_rename(TREE "/a.bin", TREE "/b.bin"));
    CHECK(platform_kind(TREE "/a.bin", true) == PLATFORM_MISSING);
    CHECK(platform_kind(TREE "/b.bin", true) == PLATFORM_FILE);
    CHECK(!platform_rename(TREE "/a.bin", TREE "/c.bin"));
    CHECK(platform_make_dir(TREE "/empty"));
    CHECK(platform_remove_entry(TREE "/empty"));
    CHECK(platform_kind(TREE "/empty", true) == PLATFORM_MISSING);
    CHECK(platform_remove_entry(TREE "/b.bin"));
    CHECK(!platform_remove_entry(TREE "/b.bin"));
#if !defined(_WIN32)
    CHECK(files_replace_or_say(TREE "/a.bin", &bytes));
    CHECK(chmod(TREE "/a.bin", 0750) == 0);
    CHECK(files_replace_or_say(TREE "/b.bin", &bytes));
    CHECK(platform_copy_permissions(TREE "/a.bin", TREE "/b.bin"));
    {
        struct stat st;
        CHECK(stat(TREE "/b.bin", &st) == 0 && (st.st_mode & 07777) == 0750);
    }
    /* A link to a directory is a link, and removing it leaves the
       directory. One that leads nowhere is missing once followed. */
    CHECK(platform_make_dir(TREE "/dir"));
    CHECK(symlink("dir", TREE "/to-dir") == 0);
    CHECK(symlink("absent", TREE "/to-nothing") == 0);
    CHECK(platform_kind(TREE "/to-dir", false) == PLATFORM_LINK);
    CHECK(platform_kind(TREE "/to-dir", true) == PLATFORM_DIRECTORY);
    CHECK(platform_kind(TREE "/to-nothing", false) == PLATFORM_LINK);
    CHECK(platform_kind(TREE "/to-nothing", true) == PLATFORM_MISSING);
    CHECK(platform_remove_entry(TREE "/to-dir"));
    CHECK(platform_kind(TREE "/dir", false) == PLATFORM_DIRECTORY);
#endif
    CHECK(files_remove_tree(TREE));
    CHECK(platform_kind(TREE, false) == PLATFORM_MISSING);
    text_free(&bytes);
}

/* M42 of the second audit: files_read_file reads a regular file, also through
   a link, and refuses a directory, a device and a FIFO, which it neither reads
   without end nor waits on. */
static void regular_files(void)
{
    struct text bytes = {0};
    struct text back = {0};

    files_remove_tree(TREE);
    CHECK(platform_make_dir(TREE));
    text_append(&bytes, "anti");
    CHECK(files_replace_or_say(TREE "/a.bin", &bytes));
    CHECK(files_read_file(TREE "/a.bin", &back));
    CHECK_STR(text_cstr(&back), "anti");
    CHECK(!files_read_file(TREE, &back));
    CHECK(!files_read_file(TREE "/absent", &back));
    CHECK_STR(text_cstr(&back), "anti");
#if defined(_WIN32)
    CHECK(!files_read_file("NUL", &back));
#else
    CHECK(symlink("a.bin", TREE "/link") == 0);
    CHECK(files_read_file(TREE "/link", &back));
    CHECK_STR(text_cstr(&back), "antianti");
    CHECK(!files_read_file("/dev/zero", &back));
    CHECK(!files_read_file("/dev/null", &back));
    CHECK(mkfifo(TREE "/fifo", 0600) == 0);
    CHECK(!files_read_file(TREE "/fifo", &back));
#endif
    CHECK(files_remove_tree(TREE));
    text_free(&bytes);
    text_free(&back);
}

#if defined(_WIN32)
/* Map the file at wide as a reader that closed its handle and kept the
   section, which Windows' Application Identity service does with a
   program that just ran, as data or with image set as an image. Returns
   the view, and the section in section. */
static const void *map_file(const wchar_t *wide, bool image, HANDLE *section)
{
    DWORD protect = image ? PAGE_READONLY | SEC_IMAGE : PAGE_READONLY;
    HANDLE file = CreateFileW(wide, GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE |
                                  FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, 0, NULL);
    const void *view = NULL;

    *section = NULL;
    if (file == INVALID_HANDLE_VALUE) {
        return NULL;
    }
    *section = CreateFileMappingW(file, NULL, protect, 0, 0, NULL);
    if (*section != NULL) {
        view = MapViewOfFile(*section, FILE_MAP_READ, 0, 0, 0);
    }
    CloseHandle(file);
    return view;
}

/* A program in dist/ that just ran is mapped by the Application Identity
   service of Windows for up to 1.6 s. Windows refuses to truncate such a
   file with ERROR_USER_MAPPED_FILE, and `anti build` could not copy the
   program again. The copy replaces the mapped file at once, and the
   reader keeps the old bytes until it lets go. */
static void copy_over_mapped(void)
{
    struct text old = {0};
    struct text fresh = {0};
    struct text back = {0};
    HANDLE section;
    const void *view;

    files_remove_tree(TREE);
    CHECK(platform_make_dir(TREE));
    text_append(&old, "old program");
    text_append(&fresh, "new program");
    CHECK(files_replace_or_say(TREE "/app.exe", &old));
    CHECK(files_replace_or_say(TREE "/build.exe", &fresh));
    view = map_file(L"" TREE L"\\app.exe", false, &section);
    CHECK(view != NULL);
    CHECK(files_copy_program(TREE "/build.exe", TREE "/app.exe"));
    CHECK(files_read(TREE "/app.exe", &back));
    CHECK_STR(text_cstr(&back), "new program");
    CHECK(view != NULL && memcmp(view, "old program", 11) == 0);
    CHECK(new_files() == 0);
    if (view != NULL) {
        UnmapViewOfFile(view);
    }
    if (section != NULL) {
        CloseHandle(section);
    }
    CHECK(files_remove_tree(TREE));
    text_free(&old);
    text_free(&fresh);
    text_free(&back);
}

/* The Application Identity service also holds a program as an image for
   a moment, and Windows then refuses to rename another file over it with
   ERROR_ACCESS_DENIED. It still lets the program be renamed, so the copy
   moves it aside first. The old program stays under its name with
   PLATFORM_OLD_SUFFIX while it is mapped, and the next copy removes it.
   The program here is the unit test itself, since an image section
   needs a real executable. */
static void copy_over_image(void)
{
    wchar_t self[MAX_PATH];
    struct text fresh = {0};
    struct text back = {0};
    HANDLE section;
    const void *view;
    DWORD length = GetModuleFileNameW(NULL, self, MAX_PATH);

    CHECK(length > 0 && length < MAX_PATH);
    files_remove_tree(TREE);
    CHECK(platform_make_dir(TREE));
    CHECK(CopyFileW(self, L"" TREE L"\\app.exe", FALSE));
    text_append(&fresh, "new program");
    CHECK(files_replace_or_say(TREE "/build.exe", &fresh));
    view = map_file(L"" TREE L"\\app.exe", true, &section);
    CHECK(view != NULL);
    CHECK(files_copy_program(TREE "/build.exe", TREE "/app.exe"));
    CHECK(files_read(TREE "/app.exe", &back));
    CHECK_STR(text_cstr(&back), "new program");
    CHECK(new_files() == 0);
    if (view != NULL) {
        UnmapViewOfFile(view);
    }
    if (section != NULL) {
        CloseHandle(section);
    }
    CHECK(files_copy_program(TREE "/build.exe", TREE "/app.exe"));
    CHECK(!files_exists(TREE "/app.exe" PLATFORM_OLD_SUFFIX));
    CHECK(files_remove_tree(TREE));
    text_free(&fresh);
    text_free(&back);
}

/* A program that a reader holds without sharing it for deletion cannot
   be replaced. The copy then fails, the old program stays whole and no
   file of the copy is left beside it. */
static void copy_over_held(void)
{
    struct text old = {0};
    struct text fresh = {0};
    struct text back = {0};
    HANDLE held;

    files_remove_tree(TREE);
    CHECK(platform_make_dir(TREE));
    text_append(&old, "old program");
    text_append(&fresh, "new program");
    CHECK(files_replace_or_say(TREE "/app.exe", &old));
    CHECK(files_replace_or_say(TREE "/build.exe", &fresh));
    held = CreateFileW(L"" TREE L"\\app.exe", GENERIC_READ, FILE_SHARE_READ,
                       NULL, OPEN_EXISTING, 0, NULL);
    CHECK(held != INVALID_HANDLE_VALUE);
    CHECK(!files_copy_program(TREE "/build.exe", TREE "/app.exe"));
    if (held != INVALID_HANDLE_VALUE) {
        CloseHandle(held);
    }
    CHECK(files_read(TREE "/app.exe", &back));
    CHECK_STR(text_cstr(&back), "old program");
    CHECK(new_files() == 0);
    CHECK(files_remove_tree(TREE));
    text_free(&old);
    text_free(&fresh);
    text_free(&back);
}
#endif

/* files_grow keeps the elements, zeroes the new room and doubles it. */
static void grow_array(void)
{
    size_t room = 0;
    size_t *items = NULL;
    size_t *zeroed = files_array(3, sizeof *zeroed);
    size_t i;
    bool kept = true;
    bool clear = true;

    CHECK(zeroed[0] == 0 && zeroed[2] == 0);
    free(zeroed);
    for (i = 0; i < 40; i++) {
        if (i == room) {
            items = files_grow(items, &room, sizeof *items);
        }
        items[i] = i + 1;
    }
    CHECK(room == 64);
    for (i = 0; i < 40; i++) {
        kept = kept && items[i] == i + 1;
    }
    for (i = 40; i < room; i++) {
        clear = clear && items[i] == 0;
    }
    CHECK(kept);
    CHECK(clear);
    free(items);
}

/* Both separators end a directory on every host. */
static void base_names(void)
{
    CHECK_STR(files_base_name("a/b/c.anti"), "c.anti");
    CHECK_STR(files_base_name("a\\b\\c.anti"), "c.anti");
    CHECK_STR(files_base_name("a\\b/c.anti"), "c.anti");
    CHECK_STR(files_base_name("a/b\\c.anti"), "c.anti");
    CHECK_STR(files_base_name("c.anti"), "c.anti");
    CHECK_STR(files_base_name("a/"), "");
}

/* files_cut_suffix takes the suffix off a text that ends with it alone,
   and an empty suffix takes nothing off. */
static void cut_suffixes(void)
{
    struct text t = {0};

    text_append(&t, "app.bin");
    files_cut_suffix(&t, ".bin");
    CHECK_STR(text_cstr(&t), "app");
    files_cut_suffix(&t, ".bin");
    CHECK_STR(text_cstr(&t), "app");
    files_cut_suffix(&t, "");
    CHECK_STR(text_cstr(&t), "app");
    files_cut_suffix(&t, "longer than app");
    CHECK_STR(text_cstr(&t), "app");
    text_free(&t);
}

/* A request for elements of no bytes is never one for no memory, so the
   helpers give memory and do not take the NULL that calloc and realloc
   may answer for it as a failure. */
static void no_bytes(void)
{
    void *items = files_array(4, 0);

    CHECK(items != NULL);
    items = files_resize(items, 8, 0);
    CHECK(items != NULL);
    free(items);
}

void test_files(void)
{
    grow_array();
    no_bytes();
    base_names();
    cut_suffixes();
    read_whole();
    read_error();
    write_errors();
    replace_whole();
    utf8_names();
    anti_layer();
    regular_files();
#if defined(_WIN32)
    copy_over_mapped();
    copy_over_image();
    copy_over_held();
#else
    walk_unreadable();
    walk_links();
    replace_links();
    replace_source_behind_links();
#endif
}
