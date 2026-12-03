/* A map workload, the C twin of map_work.anti. On each of 20 rounds a hash
   table of 64-bit keys and values takes 100000 keys, answers 400000
   lookups of which three quarters miss, loses every other key and answers
   100000 lookups again. The table follows EntryTable<E> of
   anti.collection.map: one zeroed block of the entries in the order they
   came, the marked hash of each and the buckets, each the hash and the
   position of an entry. It probes in a line and mixes a key with the
   finalizer of MurmurHash3 and a seed. A full room is rebuilt at its size
   when a quarter of it holds removed entries, and at twice its size
   otherwise. */

#include "../binary_stdio.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIVE 0x8000000000000000u
#define REMOVED 1u
#define FIRST_ROOM 8
#define FIRST_BUCKETS 16

struct entry {
    int64_t key;
    int64_t value;
};

struct table {
    unsigned char *block;
    struct entry *entries;
    uint64_t *hashes;
    uint64_t *buckets;
    int64_t used;
    int64_t count;
    int64_t room;
    int64_t bucket_count;
    uint64_t seed;
};

static uint64_t mix(uint64_t x)
{
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdu;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53u;
    x ^= x >> 33;
    return x;
}

static uint64_t marked(const struct table *t, int64_t key)
{
    return mix(mix((uint64_t)key) ^ mix(t->seed)) | LIVE;
}

/* Write the position at of the marked hash h into a free bucket. */
static void place(struct table *t, uint64_t h, int64_t at)
{
    int64_t mask = t->bucket_count - 1;
    int64_t i = (int64_t)(h & (uint64_t)mask);
    while (t->buckets[2 * i] > REMOVED) {
        i = (i + 1) & mask;
    }
    t->buckets[2 * i] = h;
    t->buckets[2 * i + 1] = (uint64_t)at;
}

/* The bucket of key, or -1. */
static int64_t bucket_of(const struct table *t, uint64_t h, int64_t key)
{
    if (t->buckets == NULL) {
        return -1;
    }
    int64_t mask = t->bucket_count - 1;
    int64_t i = (int64_t)(h & (uint64_t)mask);
    while (t->buckets[2 * i] != 0) {
        if (t->buckets[2 * i] == h &&
            t->entries[t->buckets[2 * i + 1]].key == key) {
            return i;
        }
        i = (i + 1) & mask;
    }
    return -1;
}

/* Move the entries into new room for n, without the removed ones. */
static void rebuild(struct table *t, int64_t n)
{
    unsigned char *old = t->block;
    struct entry *old_entries = t->entries;
    uint64_t *old_hashes = t->hashes;
    int64_t old_used = t->used;
    int64_t buckets = FIRST_BUCKETS;
    while (buckets < 2 * n) {
        buckets *= 2;
    }
    size_t at_hashes = (size_t)n * sizeof(struct entry);
    size_t at_buckets = at_hashes + (size_t)n * sizeof(uint64_t);
    size_t total = at_buckets + (size_t)buckets * 2 * sizeof(uint64_t);
    unsigned char *made = malloc(total);
    if (made == NULL) {
        exit(1);
    }
    memset(made, 0, total);
    t->block = made;
    t->entries = (struct entry *)(void *)made;
    t->hashes = (uint64_t *)(void *)(made + at_hashes);
    t->buckets = (uint64_t *)(void *)(made + at_buckets);
    t->room = n;
    t->bucket_count = buckets;
    t->used = 0;
    for (int64_t i = 0; i < old_used; i++) {
        uint64_t h = old_hashes[i];
        if (h != 0) {
            t->entries[t->used] = old_entries[i];
            t->hashes[t->used] = h;
            place(t, h, t->used);
            t->used += 1;
        }
    }
    free(old);
}

static void set(struct table *t, int64_t key, int64_t value)
{
    uint64_t h = marked(t, key);
    int64_t found = bucket_of(t, h, key);
    if (found >= 0) {
        t->entries[t->buckets[2 * found + 1]].value = value;
        return;
    }
    if (t->used == t->room) {
        if (t->room == 0) {
            rebuild(t, FIRST_ROOM);
        } else if ((t->used - t->count) * 4 >= t->room) {
            rebuild(t, t->room);
        } else {
            rebuild(t, t->room * 2);
        }
    }
    t->entries[t->used].key = key;
    t->entries[t->used].value = value;
    t->hashes[t->used] = h;
    place(t, h, t->used);
    t->used += 1;
    t->count += 1;
}

/* The value under key, or `otherwise` when the table does not hold it. */
static int64_t get(const struct table *t, int64_t key, int64_t otherwise)
{
    int64_t found = bucket_of(t, marked(t, key), key);
    return found < 0 ? otherwise
                     : t->entries[t->buckets[2 * found + 1]].value;
}

static void removekey(struct table *t, int64_t key)
{
    int64_t found = bucket_of(t, marked(t, key), key);
    if (found >= 0) {
        t->hashes[t->buckets[2 * found + 1]] = 0;
        t->buckets[2 * found] = REMOVED;
        t->count -= 1;
    }
}

static int64_t key_of(int64_t i, int64_t r)
{
    return (int64_t)((uint64_t)i * 2654435761u + (uint64_t)r);
}

int main(void)
{
    uint64_t total = 0;
    for (int64_t r = 0; r < 20; r++) {
        struct table m = {.seed = 0x9e3779b97f4a7c15u};
        for (int64_t i = 0; i < 100000; i++) {
            set(&m, key_of(i, r), i);
        }
        for (int64_t i = 0; i < 400000; i++) {
            total += (uint64_t)get(&m, key_of(i, r), 1);
        }
        for (int64_t i = 0; i < 100000; i += 2) {
            removekey(&m, key_of(i, r));
        }
        for (int64_t i = 0; i < 100000; i++) {
            total += (uint64_t)get(&m, key_of(i, r), 3);
        }
        total += (uint64_t)m.count;
        free(m.block);
    }
    printf("%lld\n", (long long)total);
    return 0;
}
