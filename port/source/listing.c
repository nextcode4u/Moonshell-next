#include "listing.h"
#include <stdlib.h>
#include <string.h>

struct NameBlock {
    NameBlock *next;
    unsigned used;
    char storage[4096];
};
void names_clear(Names *pool)
{
    while (pool->head) {
        NameBlock *old = pool->head;
        pool->head = old->next;
        free(old);
    }
    *pool = (Names){0};
}
char *names_add(Names *pool, const char *text)
{
    size_t bytes = strlen(text) + 1;
    NameBlock *block = pool->head;
    if (bytes > sizeof block->storage)
        return NULL;
    if (!block || bytes > sizeof block->storage - block->used) {
        block = malloc(sizeof *block);
        if (!block)
            return NULL;
        block->next = pool->head;
        block->used = 0;
        pool->head = block;
        pool->blocks++;
    }
    char *dest = block->storage + block->used;
    block->used += bytes;
    pool->bytes += bytes;
    return memcpy(dest, text, bytes);
}
static int digit(unsigned char c) { return c >= '0' && c <= '9'; }
static int fold(unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
// Compare digit runs without converting a possibly unbounded number.
int file_order(const char *a, const char *b)
{
    const char *left = a, *right = b;
    while (*a && *b) {
        if (digit(*a) && digit(*b)) {
            const char *aa = a, *bb = b;
            while (*a == '0')
                a++;
            while (*b == '0')
                b++;
            const char *x = a, *y = b;
            while (digit(*a))
                a++;
            while (digit(*b))
                b++;
            if (a - x != b - y)
                return a - x < b - y ? -1 : 1;
            int order = memcmp(x, y, a - x);
            if (order)
                return order;
            if (a - aa != b - bb)
                return a - aa < b - bb ? -1 : 1;
        } else {
            int diff = fold(*a++) - fold(*b++);
            if (diff)
                return diff;
        }
    }
    return *a ? 1 : *b ? -1 : strcmp(left, right);
}
// Signed pixels per tick in eighths. Preserve fractional movement between draws.
int flick_step(Flick *motion, int height)
{
    if (height <= 0 || abs(motion->speed) < 8) {
        *motion = (Flick){0};
        return 0;
    }
    motion->carry += motion->speed;
    int steps = motion->carry / (height * 8);
    motion->carry -= steps * height * 8;
    motion->speed = motion->speed * 7 / 8;
    return steps;
}

// A console cell consumes up to four UTF-8 bytes. Cache only the visible
// suffix at scan time so moving the cursor never asks FAT for the path.
void folder_tail(char out[121], const char *path)
{
    const char *end = path + strlen(path), *start = end;
    for (unsigned cells = 0; cells < 30 && start > path; cells++) {
        const char *p = start - 1;
        while (p > path && (*p & 0xc0) == 0x80)
            p--;
        if (end - p > 120)
            break;
        start = p;
    }
    memcpy(out, start, end - start + 1);
}

// Insert during discovery so the final sort can yield after any removal.
void music_heap_add(Entry *list, unsigned length)
{
    if (length < 2)
        return;
    unsigned at = length - 1;
    Entry item = list[at];
    while (at) {
        unsigned parent = (at - 1) / 2;
        if (file_order(list[parent].name, item.name) >= 0)
            break;
        list[at] = list[parent];
        at = parent;
    }
    list[at] = item;
}

void music_heap_finish(Entry *list, unsigned length)
{
    if (length < 2)
        return;
    Entry item = list[--length];
    list[length] = list[0];
    unsigned at = 0;
    while (2 * at + 1 < length) {
        unsigned child = 2 * at + 1;
        if (child + 1 < length && file_order(list[child].name, list[child + 1].name) < 0)
            child++;
        if (file_order(list[child].name, item.name) <= 0)
            break;
        list[at] = list[child];
        at = child;
    }
    list[at] = item;
}
