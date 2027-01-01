#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define MEDIA_PATH 1024
bool ext0_read(FILE *f, char path[MEDIA_PATH]);
bool split_media_path(const char *path, char folder[MEDIA_PATH], const char **name);
bool ext0_write(FILE *f, const char *application, const char *media, const char *app_alias,
                const char *media_alias);

// Input contains 256 UTF-16 units, output has room for MEDIA_PATH bytes.
bool path_from_utf16(const uint16_t *src, char *out);

typedef struct {
    const char *root;
    const char *media;
    enum { OPEN_MEDIA, PLAY_LIST, OPEN_QUEUE, OPEN_LISTEN, OPEN_ALBUMS } action;
} StorageRequest;

// Resolve a drive before loading per-card settings or handling media.
bool storage_request(int argc, char **argv, StorageRequest *request);

bool playlist_shortcut(const char *player, const char *playlist, char result[48]);
