#pragma once
#include <stddef.h>
typedef struct NameBlock NameBlock;
typedef struct {
    NameBlock *head;
    size_t bytes, blocks;
} Names;
void names_clear(Names *pool);
char *names_add(Names *pool, const char *text);
int file_order(const char *a, const char *b);
typedef struct {
    int speed, carry;
} Flick;
int flick_step(Flick *motion, int height);
void folder_tail(char out[121], const char *path);
