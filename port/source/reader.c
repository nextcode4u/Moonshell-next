#include "reader.h"
#include <stdlib.h>
#include <string.h>

Encoding encoding;
unsigned page;
long *pages;
unsigned page_capacity;

bool reader_reserve(unsigned count)
{
    if (!count || count > READER_MAX_PAGES)
        return false;
    if (count <= page_capacity)
        return true;
    unsigned capacity = page_capacity ? page_capacity : 64;
    while (capacity < count)
        capacity *= 2;
    long *next = realloc(pages, capacity * sizeof *pages);
    if (!next)
        return false;
    pages = next;
    page_capacity = capacity;
    return true;
}

bool more;
static FILE *file;
static unsigned char *glyphs, *widths;
// Each lookup walks at most 32 byte deltas, even for large CJK font banks.
static uint32_t block[65536 / 32], layout_hash;
static unsigned profile;
static long length, bom;
static Encoding detected;
static unsigned char *map;
static unsigned map_size;
#ifndef CODEPAGES
#define CODEPAGES "/moonshell-next/unicode"
#endif
static bool load_map(Encoding enc)
{
    static const unsigned codes[] = {1252, 437, 850, 932, 933, 936, 949, 950};
    if ((unsigned)enc >= ENCODINGS)
        return false;
    if (enc <= LATIN1) {
        free(map);
        map = NULL;
        map_size = 0;
        return true;
    }
    if (enc == encoding && map)
        return true;
    const char *roots[] = {CODEPAGES, "/moonshl2/unicode", "/fishell2/unicode"};
    for (unsigned i = 0; i < 3; i++) {
        char path[160];
        snprintf(path, sizeof path, "%s/cp%u.tbl", roots[i], codes[enc - CP1252]);
        FILE *in = fopen(path, "rb");
        if (!in)
            continue;
        long length = fseek(in, 0, SEEK_END) ? -1 : ftell(in);
        bool valid =
            enc < CP932 ? length == 512 : (length >= 130814 && length <= 131328 && !(length & 1));
        unsigned char *next = valid ? malloc(length) : NULL;
        rewind(in);
        bool ok = next && fread(next, 1, length, in) == (size_t)length;
        if (fclose(in))
            ok = false;
        // Some Stable packs duplicate the GBK table under the Big5 filename.
        // BA 7E must decode as U+6F22 in CP950.
        if (ok && enc == CP950) {
            unsigned at = 256 + 2 * 0xba7e;
            ok = next[at] == 0x22 && next[at + 1] == 0x6f;
        }
        if (ok) {
            free(map);
            map = next;
            map_size = length;
            return true;
        }
        free(next);
    }
    return false;
}

static int unit(FILE *f, Encoding enc)
{
    int a = fgetc(f);
    if (a == EOF)
        return EOF;
    int b = fgetc(f);
    if (b == EOF)
        return 0xfffd;
    return enc == UTF16LE ? a + b * 256 : b + a * 256;
}

int read_codepoint(FILE *f, Encoding enc)
{
    if (enc == UTF16LE || enc == UTF16BE) {
        int c = unit(f, enc);
        if (c < 0xd800 || c > 0xdfff)
            return c;
        if (c >= 0xdc00)
            return 0xfffd;
        long pos = ftell(f);
        int d = unit(f, enc);
        if (d >= 0xdc00 && d <= 0xdfff)
            return 0x10000 + (c - 0xd800) * 1024 + d - 0xdc00;
        if (pos >= 0)
            fseek(f, pos, SEEK_SET);
        return 0xfffd;
    }
    int c = fgetc(f);
    if (c >= 128 && enc >= CP1252) {
        if (!map || encoding != enc)
            return 0xfffd;
        unsigned at = enc >= CP932 ? 256 : 0;
        if (at && !map[c]) {
            int next = fgetc(f);
            if (next == EOF)
                return 0xfffd;
            if (next < 32) {
                ungetc(next, f);
                return 0xfffd;
            }
            c = c * 256 + next;
        }
        at += 2 * c;
        if (at + 2 > map_size)
            return 0xfffd;
        unsigned code = map[at] | (map[at + 1] << 8);
        return !code || code == 65535 || (code >= 0xd800 && code <= 0xdfff) ? 0xfffd : code;
    }
    if (c < 128 || enc == LATIN1)
        return c;
    if (c < 194 || c > 244)
        return 0xfffd;
    int n = c < 224 ? 1 : c < 240 ? 2 : 3;
    int min = n == 1 ? 128 : n == 2 ? 2048 : 65536;
    c &= 127 >> (n + 1);
    while (n--) {
        int b = fgetc(f);
        if ((b & 192) != 128) {
            if (b != EOF)
                ungetc(b, f);
            return 0xfffd;
        }
        c = c * 64 + (b & 63);
    }
    return c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff) ? 0xfffd : c;
}

static bool font(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    if (fseek(f, 0, SEEK_END)) {
        fclose(f);
        return false;
    }
    long size = ftell(f);
    rewind(f);
    bool ok = false;
    if (size >= 65560 && size <= 1024 * 1024) {
        glyphs = malloc(size);
        widths = malloc(65536);
        if (glyphs && widths && fread(glyphs, 1, size, f) == (size_t)size) {
            char name[80];
            snprintf(name, sizeof(name), "%s", path);
            name[strlen(name) - 1] = 'w';
            FILE *w = fopen(name, "rb");
            if (w) {
                ok = fread(widths, 1, 65536, w) == 65536;
                fclose(w);
            }
            // Skip incomplete width tables before reading any width bytes.
            glyphs[0] = 0;
            layout_hash = 2166136261u;
            unsigned pos = 65536;
            for (unsigned i = 0; ok && i < 65536; i++) {
                if (!(i & 31))
                    block[i >> 5] = pos;
                unsigned w = profile == 11 ? reader_advance(i, widths[i]) : widths[i];
                layout_hash = (layout_hash ^ w) * 16777619u;
                pos += glyphs[i];
                if (pos + 24 > (unsigned)size || widths[i] > 17 || (pos & 1))
                    ok = false;
            }
        }
    }
    fclose(f);
    if (!ok) {
        free(glyphs);
        free(widths);
        glyphs = widths = NULL;
    }
    return ok;
}

// The compact fallback shares its width and presence table. Classic GLF
// fonts keep a separate array of byte deltas.
static void release_font(void)
{
    if (widths != glyphs)
        free(widths);
    free(glyphs);
    widths = glyphs = NULL;
}

static bool compact_font(const char *path)
{
    FILE *in = fopen(path, "rb");
    if (!in)
        return false;
    char tag[8];
    long size = fseek(in, 0, SEEK_END) ? -1 : ftell(in);
    bool ok = size >= 65552 && size <= 65544 + 65536 * 8 && !fseek(in, 0, SEEK_SET) &&
              fread(tag, 1, 8, in) == 8 && !memcmp(tag, "MSFONT01", 8);
    unsigned char *data = ok ? malloc(size - 8) : NULL;
    ok = data && fread(data, 1, size - 8, in) == (size_t)(size - 8);
    if (fclose(in))
        ok = false;
    unsigned pos = 65536;
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; ok && i < 65536; i++) {
        if (!(i & 31))
            block[i >> 5] = pos;
        if (data[i]) {
            pos += 8;
            ok = data[i] <= 8;
        }
        unsigned w = profile == 11 ? reader_advance(i, data[i]) : data[i];
        hash = (hash ^ w) * 16777619u;
    }
    if (!ok || !data['?'] || pos != (unsigned)size - 8) {
        free(data);
        return false;
    }
    glyphs = widths = data;
    layout_hash = hash;
    return true;
}

static bool missing;
void reader_language(unsigned language)
{
    if (profile == language || file)
        return;
    release_font();
    missing = false;
    profile = language;
}
unsigned reader_advance(unsigned code, unsigned original)
{
    if (profile != 11)
        return original ? original : 8;
    // The fixed Japanese profile uses one half-cell for ASCII and halfwidth kana.
    return code < 128 || (code >= 0xff61 && code <= 0xff9f) ? 6 : 12;
}

#ifndef FONT_ROOT
#define FONT_ROOT "/moonshell-next"
#endif
static bool reader_font(void)
{
    if (glyphs)
        return true;
    if (missing)
        return false;
    if (font(FONT_ROOT "/font12.glf"))
        return true;
    const char *family = profile == 13                    ? "tfontkor"
                         : profile == 12 || profile == 14 ? "tfontchn"
                         : profile == 10 || profile == 11 ? "tfontjpn"
                                                          : "tfonteng";
    const char *roots[] = {"/moonshl2", "/fishell2"};
    for (unsigned i = 0; i < 2; i++) {
        char path[80];
        snprintf(path, sizeof path, "%s/%s/font12.glf", roots[i], family);
        if (font(path))
            return true;
    }
    if (strcmp(family, "tfontjpn") && !font("/moonshl2/tfontjpn/font12.glf"))
        font("/fishell2/tfontjpn/font12.glf");
    if (!glyphs)
        compact_font(FONT_ROOT "/reader.fnt");
    missing = !glyphs;
    return glyphs != NULL;
}

static const uint16_t *glyph(unsigned ch)
{
    unsigned offset = block[ch >> 5];
    if (glyphs == widths) {
        static uint16_t rows[12];
        for (unsigned i = ch & ~31u; i < ch; i++)
            if (widths[i])
                offset += 8;
        for (unsigned row = 0; row < 8; row++)
            rows[row + 2] = glyphs[offset + row];
        return rows;
    }
    for (unsigned i = ch & ~31u; i <= ch; i++)
        offset += glyphs[i];
    return (const uint16_t *)(glyphs + offset);
}

unsigned label_char(const char **text)
{
    const unsigned char *s = (const unsigned char *)*text;
    unsigned c = *s++;
    if (!c)
        return 0;
    *text = (const char *)s;
    if (c < 128)
        return c < 32 || c == 127 ? '?' : c;
    if (c < 194 || c > 244)
        return '?';
    unsigned n = c < 224 ? 1 : c < 240 ? 2 : 3;
    unsigned min = n == 1 ? 128 : n == 2 ? 2048 : 65536;
    c &= 127 >> (n + 1);
    while (n--) {
        if ((*s & 192) != 128)
            return '?';
        c = c * 64 + (*s++ & 63);
        *text = (const char *)s;
    }
    if (c < min || c > 65535 || (c >= 0xd800 && c <= 0xdfff))
        return '?';
    return c;
}

// Paint names only when the console font cannot display them. Avoid loading
// optional fonts on cards whose paths use plain ASCII.
bool label_bitmap(uint16_t *screen, unsigned x, unsigned y, unsigned height, unsigned lines,
                  uint16_t color, const char *text)
{
    const unsigned char *s = (const unsigned char *)text;
    while (*s && *s < 128)
        s++;
    if (!*s || !lines || !height || height > 12 || x > 239 || y > 192 ||
        lines > (192 - y) / height || !reader_font())
        return false;
    unsigned start = x;
    while (*text) {
        unsigned ch = label_char(&text);
        if (!glyphs[ch] || !widths[ch])
            ch = '?';
        if (x > 239) {
            if (!--lines)
                break;
            x = start;
            y += height;
        }
        const uint16_t *g = glyph(ch);
        for (unsigned row = 0; row < height; row++)
            for (unsigned col = 0; col < 16; col++)
                if (g[glyphs == widths && height == 8 ? row + 2 : row * 12 / height] & (1u << col))
                    screen[(y + row) * 256 + x + col] = color;
        x += reader_advance(ch, widths[ch]);
    }
    return true;
}

MediaIssue reader_issue;
bool reader_open(const char *name)
{
    reader_issue = ISSUE_TEXT;
    file = fopen(name, "rb");
    if (!file)
        return false;
    reader_issue = ISSUE_READ;
    if (fseek(file, 0, SEEK_END) || (length = ftell(file)) < 0 || fseek(file, 0, SEEK_SET)) {
        reader_close();
        return false;
    }
    if (!reader_reserve(1)) {
        reader_issue = ISSUE_MEMORY;
        reader_close();
        return false;
    }
    int a = fgetc(file), b = fgetc(file), c = fgetc(file);
    if (ferror(file)) {
        reader_close();
        return false;
    }
    reader_issue = ISSUE_NONE;
    detected = UTF8;
    bom = 0;
    if (a == 255 && b == 254) {
        detected = UTF16LE;
        bom = 2;
    } else if (a == 254 && b == 255) {
        detected = UTF16BE;
        bom = 2;
    } else if (a == 239 && b == 187 && c == 191)
        bom = 3;
    encoding = detected;
    page = 0;
    pages[0] = bom;
    reader_font();
    return true;
}

void reader_close(void)
{
    if (file)
        fclose(file);
    file = NULL;
    free(pages);
    pages = NULL;
    page_capacity = 0;
    release_font();
    free(map);
    map = NULL;
    map_size = 0;
}

bool reader_select(Encoding enc)
{
    if (!reader_reserve(1) || !load_map(enc))
        return false;
    encoding = enc;
    page = 0;
    pages[0] = encoding == detected ? bom : 0;
    return true;
}
const char *encoding_name(Encoding enc)
{
    static const char *names[ENCODINGS] = {"UTF-8",        "UTF-16 LE", "UTF-16 BE", "Latin-1",
                                           "Windows 1252", "DOS 437",   "DOS 850",   "CP932",
                                           "CP933",        "CP936",     "CP949",     "CP950"};
    return (unsigned)enc < ENCODINGS ? names[enc] : "?";
}
const char *reader_encoding(void) { return encoding_name(encoding); }

static ReaderResult render_at(uint16_t *screen, uint16_t ink, long start, bool preview)
{
    if (!file || start < 0 || start > length || fseek(file, start, SEEK_SET))
        return READER_ERROR;
    int x = 0, y = 0;
    bool wrapped = false;
    while (y < (glyphs ? 13 : 20)) {
        int ch = read_codepoint(file, encoding);
        if (ch == EOF)
            break;
        if (ch == '\r') {
            long pos = ftell(file);
            if (pos < 0 || (read_codepoint(file, encoding) != '\n' &&
                            (ferror(file) || fseek(file, pos, SEEK_SET))))
                return READER_ERROR;
            ch = '\n';
        }
        // A hard break immediately after an exact fit belongs to that row.
        bool just_wrapped = wrapped;
        wrapped = false;
        if (ch == '\n') {
            if (just_wrapped)
                continue;
            if (screen && !glyphs)
                putchar('\n');
            x = 0;
            y++;
            continue;
        }
        if (ch < 32)
            ch = ' ';
        if (!glyphs) {
            if (screen)
                putchar(ch < 127 ? ch : '?');
            if (++x == 31) {
                if (screen)
                    putchar('\n');
                wrapped = true;
                x = 0;
                y++;
            }
        } else {
            if (ch > 65535 || !glyphs[ch] || !widths[ch])
                ch = '?';
            int w = reader_advance(ch, widths[ch]);
            const uint16_t *g = screen ? glyph(ch) : NULL;
            for (int row = 0; g && row < 12; row++)
                for (int col = 0; col < 16; col++)
                    if (g[row] & (1u << col))
                        screen[(19 + y * 13 + row) * 256 + 4 + x + col] = ink;
            x += w;
            if (x >= 232) {
                wrapped = true;
                x = 0;
                y++;
            }
        }
    }
    long pos = ftell(file);
    // Consume the same optional break across a page boundary. A non-break
    // is read again by the next page's initial seek, including multibyte text.
    if (wrapped && pos >= 0 && pos < length) {
        int next = read_codepoint(file, encoding);
        if (next == '\n' || next == '\r') {
            pos = ftell(file);
            if (next == '\r' && read_codepoint(file, encoding) == '\n')
                pos = ftell(file);
        }
    }
    if (pos < 0 || ferror(file) || (feof(file) && pos < length && !wrapped))
        return READER_ERROR;
    if (!preview && pos > start && pos < length) {
        if (!reader_reserve(page + 2))
            return READER_FULL;
        pages[page + 1] = pos;
        more = true;
    }
    return READER_OK;
}

// Percentage through the end of the visible page. Avoid indexing unread pages.
unsigned reader_percent(void)
{
    if (!file || page >= page_capacity)
        return 0;
    if (!more || !length)
        return 100;
    if (page + 1 >= page_capacity)
        return 0;
    return (uint64_t)pages[page + 1] * 100 / length;
}

ReaderResult reader_render(uint16_t *screen, uint16_t ink)
{
    more = false;
    if (page >= page_capacity)
        return READER_ERROR;
    return render_at(screen, ink, pages[page], false);
}

// Borrow the current document without replacing its index or active character map.
// Rendering always seeks to an absolute offset, including after a preview.
bool reader_preview(uint16_t *screen, uint16_t ink, long start, Encoding enc)
{
    Encoding previous = encoding;
    unsigned char *saved_map = map;
    unsigned saved_size = map_size;
    bool change = enc != previous;
    if (change) {
        map = NULL;
        map_size = 0;
    }
    bool ready = !change || load_map(enc);
    encoding = enc;
    bool ok = ready && render_at(screen, ink, start, true) == READER_OK;
    if (change) {
        free(map);
        map = saved_map;
        map_size = saved_size;
        encoding = previous;
    }
    return ok;
}

uint32_t reader_layout(void)
{
    return widths ? layout_hash : 0;
}

bool reader_cell(uint16_t *screen, unsigned x, unsigned y, const char *text)
{
    unsigned code = label_char(&text);
    if (x > 248 || y > 184 || code > 65535 || code == '?' || !reader_font() || !glyphs[code] ||
        !widths[code])
        return false;
    const uint16_t *rows = glyph(code);
    if (glyphs == widths) {
        for (unsigned j = 0; j < 8; j++)
            for (unsigned i = 0; i < 8; i++)
                if (rows[j + 2] & (1u << i))
                    screen[(y + j) * 256 + x + i] = 0xffff;
        return true;
    }
    unsigned width = widths[code] > 16 ? 16 : widths[code];
    for (unsigned j = 0; j < 12; j++)
        for (unsigned i = 0; i < width; i++)
            if (rows[j] & (1u << i))
                screen[(y + j * 8 / 12) * 256 + x + i * 8 / width] = 0xffff;
    return true;
}

const uint16_t *reader_browser_glyph(unsigned code, unsigned *width)
{
    if (code > 65535 || !reader_font() || !glyphs[code] || !widths[code] ||
        (glyphs == widths && code < 128))
        return NULL;
    *width = reader_advance(code, widths[code]);
    return glyph(code);
}

// Stock bookmarks store a byte position. Rebuild the preceding page index
// with this reader's font and wrapping so going back remains possible.
bool reader_locate(long at)
{
    if (!file || at < 0 || at >= length || !pages || at < pages[0])
        return false;
    if ((encoding == UTF16LE || encoding == UTF16BE) && (at & 1))
        return false;
    if (encoding == UTF8 && (fseek(file, at, SEEK_SET) || (fgetc(file) & 0xc0) == 0x80))
        return false;
    long *previous = pages;
    unsigned old_page = page, capacity = page_capacity;
    bool was_more = more;
    pages = NULL;
    page_capacity = page = 0;
    if (reader_reserve(1)) {
        pages[0] = previous[0];
        for (;;) {
            more = false;
            if (render_at(NULL, 0, pages[page], false) != READER_OK)
                break;
            if (!more || pages[page + 1] > at) {
                // Keep the marked line at the top without losing page one.
                if (at > pages[page]) {
                    if (!reader_reserve(page + 2))
                        break;
                    pages[++page] = at;
                }
                free(previous);
                more = false;
                return true;
            }
            page++;
        }
    }
    free(pages);
    pages = previous;
    page_capacity = capacity;
    page = old_page;
    more = was_more;
    return false;
}
