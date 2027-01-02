#pragma once
#include "issue.h"
extern MediaIssue reader_issue;
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

typedef enum {
    UTF8,
    UTF16LE,
    UTF16BE,
    LATIN1,
    CP1252,
    CP437,
    CP850,
    CP932,
    CP933,
    CP936,
    CP949,
    CP950,
    ENCODINGS
} Encoding;
extern Encoding encoding;
extern unsigned page;
enum { READER_MAX_PAGES = 16384 };
extern long *pages;
extern unsigned page_capacity;
bool reader_reserve(unsigned count);
extern bool more;
bool reader_open(const char *name);
void reader_close(void);
typedef enum { READER_OK, READER_ERROR, READER_FULL } ReaderResult;
bool reader_preview(uint16_t *screen, uint16_t ink, long start, Encoding enc);
ReaderResult reader_render(uint16_t *screen, uint16_t ink);
unsigned reader_percent(void);
bool reader_select(Encoding enc);
const char *encoding_name(Encoding enc);
const char *reader_encoding(void);
int read_codepoint(FILE *file, Encoding enc);
uint32_t reader_layout(void);

unsigned label_char(const char **text);
bool label_bitmap(uint16_t *screen, unsigned x, unsigned y, unsigned height, unsigned lines,
                  uint16_t color, const char *text);
bool reader_cell(uint16_t *screen, unsigned x, unsigned y, const char *text);
void reader_language(unsigned language);
unsigned reader_advance(unsigned code, unsigned original);

// Borrowed bitmap, valid until the next glyph request.
const uint16_t *reader_browser_glyph(unsigned code, unsigned *width);
bool reader_locate(long offset);
