#pragma once
#include "mix.h"
enum { PLAYS = 48 };
typedef struct {
    char *path;
    uint32_t bytes, stamp, second, length, plays;
} Played;
typedef struct {
    Mix queue;
    unsigned index, second, bytes, stamp;
    Played recent[PLAYS];
    unsigned count;
    bool changed, forget_pending;
} Pocket;
void pocket_free(Pocket *p);
bool pocket_load(Pocket *p);
bool pocket_store(Pocket *p);
void pocket_forget(Pocket *p, unsigned row);
bool pocket_record(Pocket *p, const char *path, unsigned second, unsigned length, bool finished);
bool pocket_valid(const char *path, unsigned bytes, unsigned stamp);
bool pocket_mark(Pocket *p, unsigned index, unsigned second);
void pocket_move(Pocket *p, unsigned from, unsigned to);
void pocket_remove(Pocket *p, unsigned index);
bool pocket_append(Pocket *p, const char *cwd, const char *name, bool next);

// Attach a playing file to the queue and add a selection in one operation.
// A negative occurrence means playback began outside the persistent queue.
bool pocket_enqueue_live(Pocket *p, const char *folder, const char *playing, int occurrence,
                         const char *selection, bool next);
