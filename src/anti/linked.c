/* The link of a program of `anti build` or `anti test`: a directory of the
   process that the link writes into, and the move of its files to their
   places beside the program. */

#include "linked.h"

#include <stdlib.h>
#include <string.h>

#include "cache.h"
#include "fault.h"
#include "files.h"
#include "platform.h"
#include "say.h"
#include "sha256.h"
#include "units.h"

/* The directory of the objects below that of a link. */
#define OBJECTS_DIR "objects"

bool linked_open(struct linked *l, const char *place, enum target target,
                 struct inputs *in)
{
    memset(l, 0, sizeof *l);
    l->place = place;
    l->in = in;
    l->target = target;
    files_drop_links(place);
    files_remove_new_dirs(place);
    text_appendf(&l->object, "%s%s", place,
                 target_info(target)->object_suffix);
    files_remove_new_files(text_cstr(&l->object));
    files_new_name(place, &l->dir);
    text_appendf(&l->program, "%s/%s", text_cstr(&l->dir),
                 files_base_name(place));
    return files_make_dirs_or_say(text_cstr(&l->dir));
}

/* Remove the second names of the objects, which are no files of the
   program. */
static void drop_objects(struct linked *l)
{
    if (l->objects_dir.length > 0) {
        files_remove_tree(text_cstr(&l->objects_dir));
        l->objects_dir.length = 0;
    }
}

/* The name below the directory of the objects of the file at path: that
   directory and the absolute path without its drive. */
static bool object_name(struct linked *l, const char *path, struct text *out)
{
    struct text absolute = {0};
    struct text dir = {0};
    const char *root;
    bool ok;

    if (l->objects_dir.length == 0) {
        if (!platform_absolute_path(text_cstr(&l->dir), &l->objects_dir)) {
            say_anti("cannot read %s\n", text_cstr(&l->dir));
            return false;
        }
        text_append(&l->objects_dir, "/" OBJECTS_DIR);
    }
    ok = platform_absolute_path(path, &absolute);
    if (!ok) {
        say_anti("cannot read %s\n", path);
    } else {
        root = strchr(text_cstr(&absolute), '/');
        text_append(out, text_cstr(&l->objects_dir));
        text_append(out, root != NULL ? root : "/");
        text_append_bytes(&dir, out->data,
                          (size_t)(files_base_name(text_cstr(out)) -
                                   text_cstr(out)));
        /* Their number follows the place of the project. */
        ANTI_FAULT_HOLD(true);
        ok = files_make_dirs_or_say(text_cstr(&dir));
        ANTI_FAULT_HOLD(false);
    }
    text_free(&absolute);
    text_free(&dir);
    return ok;
}

bool linked_objects(struct linked *l, const struct options *o,
                    const struct linked_digest *digests)
{
    size_t i;

    l->objects = files_array(o->object_count + 1, sizeof *l->objects);
    l->object_paths = files_array(o->object_count + 1,
                                  sizeof *l->object_paths);
    for (i = 0; i < o->object_count; i++) {
        struct text *name = &l->objects[l->object_count++];
        char hex[65];
        bool read;
        if (!object_name(l, o->objects[i], name)) {
            return false;
        }
        if (platform_link(o->objects[i], text_cstr(name))) {
            read = sha256_file(text_cstr(name), hex);
        } else {
            name->length = 0;
            text_append(name, o->objects[i]);
            read = inputs_digest(l->in, INPUT_USER, o->objects[i], hex);
        }
        if (!read) {
            say_anti("cannot read %s\n", o->objects[i]);
            return false;
        }
        if (strcmp(hex, digests[i].hex) != 0) {
            inputs_say_changed(o->objects[i]);
            return false;
        }
        l->object_paths[i] = text_cstr(name);
    }
    return true;
}

/* Give the object of a dev link its place. object is its path, which the
   link reads after the call. */
static bool object_stays(void *context, struct text *object)
{
    struct linked *l = context;
    struct text name = {0};
    struct text beside = {0};
    char hex[65];
    bool ok = false;

    if (!cache_file_line(text_cstr(object), files_base_name(text_cstr(object)),
                         &l->files)) {
        goto done;
    }
    if (!object_name(l, text_cstr(&l->object), &name)) {
        goto done;
    }
    files_new_name(text_cstr(&l->object), &beside);
    if (platform_link(text_cstr(object), text_cstr(&beside))) {
        ok = platform_replace(text_cstr(&beside), text_cstr(&l->object)) &&
             platform_replace(text_cstr(object), text_cstr(&name));
    } else {
        ok = platform_replace(text_cstr(object), text_cstr(&l->object)) &&
             inputs_digest(l->in, INPUT_USER, text_cstr(&l->object), hex);
        name.length = 0;
        text_append(&name, text_cstr(&l->object));
    }
    if (!ok) {
        say_anti("cannot write %s\n", text_cstr(&l->object));
        platform_remove(text_cstr(&beside));
        goto done;
    }
    object->length = 0;
    text_append(object, text_cstr(&name));
done:
    text_free(&name);
    text_free(&beside);
    return ok;
}

int linked_run(struct linked *l, const struct options *o, bool stays)
{
    struct options own = *o;
    int status;

    own.output = text_cstr(&l->program);
    if (l->object_paths != NULL) {
        own.objects = l->object_paths;
    }
    if (stays) {
        /* The first object of the link gives the directory its path. */
        struct text unused = {0};
        if (!object_name(l, l->place, &unused)) {
            text_free(&unused);
            return 1;
        }
        text_free(&unused);
        own.objects_root = text_cstr(&l->objects_dir);
        own.object_ready = object_stays;
        own.object_context = l;
    }
    status = unit_run(&own);
    if (stays) {
        drop_objects(l);
    }
    return status;
}

/* The path below the directory of l of a file in it. */
static const char *below(const struct linked *l, const struct text *file)
{
    return text_cstr(file) + l->dir.length + 1;
}

/* Put the file at from at its place to, whose directory may be missing. */
static bool put(const char *from, const char *to, bool program)
{
    struct text dir = {0};
    bool ok;

    text_append_bytes(&dir, to, (size_t)(files_base_name(to) - to));
    ok = files_make_dirs(text_cstr(&dir)) &&
         (program ? platform_replace_program(from, to)
                  : platform_replace(from, to));
    if (!ok) {
        say_anti("cannot write %s\n", to);
    }
    text_free(&dir);
    return ok;
}

bool linked_install(struct linked *l)
{
    struct files_list files = {0};
    size_t start = (size_t)(files_base_name(l->place) - l->place);
    size_t i;
    bool ok;

    drop_objects(l);
    ok = files_list_tree(text_cstr(&l->dir), "", &files);
    for (i = 0; ok && i < files.count; i++) {
        const char *from = text_cstr(&files.items[i]);
        struct text to = {0};
        text_append_bytes(&to, l->place, start);
        text_append(&to, below(l, &files.items[i]));
        ok = put(from, text_cstr(&to), strcmp(text_cstr(&to), l->place) == 0);
        text_free(&to);
    }
    files_list_free(&files);
    return ok;
}

bool linked_store(struct linked *l, const struct text *key)
{
    struct files_list files = {0};
    struct text whole = {0};
    size_t i;
    bool ok;

    drop_objects(l);
    ok = inputs_unchanged(l->in) &&
         files_list_tree(text_cstr(&l->dir), "", &files);
    for (i = 0; ok && i < files.count; i++) {
        ok = cache_file_line(text_cstr(&files.items[i]),
                             below(l, &files.items[i]), &l->files);
    }
    files_list_free(&files);
    text_append_bytes(&whole, key->data, key->length);
    text_append(&whole, text_cstr(&l->files));
    ok = ok && linked_install(l) && cache_store(l->place, &whole);
    text_free(&whole);
    return ok;
}

void linked_close(struct linked *l)
{
    size_t i;

    if (l->dir.length > 0) {
        files_remove_tree(text_cstr(&l->dir));
    }
    for (i = 0; i < l->object_count; i++) {
        text_free(&l->objects[i]);
    }
    free(l->objects);
    free((void *)l->object_paths);
    text_free(&l->objects_dir);
    text_free(&l->dir);
    text_free(&l->program);
    text_free(&l->object);
    text_free(&l->files);
}
