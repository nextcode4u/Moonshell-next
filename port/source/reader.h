#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

typedef enum { UTF8, UTF16LE, UTF16BE, LATIN1 } Encoding;
extern Encoding encoding;
extern unsigned page;
extern long pages[512];
extern bool more;
bool reader_open(const char *name);
void reader_close(void);
void reader_render(uint16_t *screen);
void reader_cycle(void);
const char *reader_encoding(void);
int read_codepoint(FILE *file, Encoding enc);
uint32_t reader_layout(void);

unsigned label_char(const char **text);
bool label_bitmap(uint16_t *screen, unsigned x, unsigned y, unsigned height, unsigned lines,
                  uint16_t color, const char *text);
