#include "ui_locale.h"
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>
#include "editor.h"
#include "edit_text.h"
#include "reader.h"

enum { LIMIT = 128 * 1024 };
static char saved[56];

static bool save_copy(const char *buf, int length)
{
    for (unsigned i = 1; i <= 9999; i++) {
        char path[24];
        struct stat st;
        snprintf(path, sizeof(path), "Edit%04u.txt", i);
        if (!stat(path, &st))
            continue;
        if (errno != ENOENT)
            return false;
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd < 0)
            return false;
        bool ok = write(fd, buf, length) == length;
        if (fsync(fd) && errno != ENOSYS)
            ok = false;
        if (close(fd))
            ok = false;
        if (!ok || stat(path, &st) || st.st_size != length) {
            remove(path);
            return false;
        }
        snprintf(saved, sizeof(saved), "%s %s", ui(UI_SAVED_OK), path);
        return true;
    }
    return false;
}

static uint16_t *canvas;
static void render(const char *buf, int length, int cursor, const char *message)
{
    consoleClear();
    dmaFillHalfWords(0x9ca2, canvas + 24 * 256, 144 * 256 * 2);
    printf(" %s %d/%d\n", ui(UI_SAVE_COPY), cursor, length);
    printf(" START %s  B %s\n\n", ui(UI_SAVE_COPY), ui(UI_BACK_OUT));
    int start = edit_line_start(buf, cursor);
    // Keep the cursor on screen even for an unwrapped single-line document.
    if (cursor - start > 400)
        start = cursor - 400;
    else
        for (int i = 0; i < 6 && start > 0; i++) {
            int prev = edit_line_start(buf, start - 1);
            if (cursor - prev > 240)
                break;
            start = prev;
        }
    while (start < cursor && ((unsigned char)buf[start] & 192) == 128)
        start++;
    int col = 0, line = 0;
    for (int i = start; i <= length && line < 18; i++) {
        if (i == cursor) {
            putchar('|');
            if (++col == 31) {
                putchar('\n');
                line++;
                col = 0;
            }
        }
        if (i == length)
            break;
        if (buf[i] == '\n') {
            putchar('\n');
            line++;
            col = 0;
            continue;
        }
        if ((unsigned char)buf[i] >= 128) {
            int next = edit_next(buf, i, length);
            char ch[5] = {0};
            memcpy(ch, buf + i, next - i);
            putchar(reader_cell(canvas, col * 8, (3 + line) * 8, ch) ? ' ' : '?');
            i = next - 1;
        } else
            putchar(buf[i] == '\t' ? ' ' : buf[i]);
        if (++col == 31) {
            putchar('\n');
            line++;
            col = 0;
        }
    }
    if (message)
        printf("\n %s", message);
}

const char *edit_copy(const char *name, bool *saved_copy, uint16_t *screen)
{
    canvas = screen;
    FILE *f = fopen(name, "rb");
    if (!f)
        return ui(UI_BAD_TEXT);
    char *buf = malloc(LIMIT + 1);
    if (!buf) {
        fclose(f);
        return ui(UI_MEMORY);
    }
    int n;
    if (encoding == UTF8) {
        n = fread(buf, 1, LIMIT + 1, f);
    } else {
        bool be = encoding == UTF16BE;
        if (encoding == UTF16LE || be) {
            unsigned char mark[2];
            if (fread(mark, 1, 2, f) != 2 || mark[be] != 0xff || mark[!be] != 0xfe) {
                if (ferror(f) || fseek(f, 0, SEEK_SET)) {
                    free(buf);
                    fclose(f);
                    return ui(UI_BAD_TEXT);
                }
            }
        }
        memcpy(buf, "\xef\xbb\xbf", 3);
        int bytes = encoding >= LATIN1 ? edit_legacy(f, buf + 3, LIMIT - 3)
                                      : edit_utf16(f, be, buf + 3, LIMIT - 3);
        n = bytes == -2 ? LIMIT + 1 : bytes < 0 ? -1 : bytes + 3;
    }
    bool failed = n < 0 || ferror(f);
    if (fclose(f))
        failed = true;
    if (failed || n > LIMIT) {
        free(buf);
        if (failed)
            return ui(UI_BAD_TEXT);
        snprintf(saved, sizeof saved, "%s (128 KiB)", ui(UI_LIMIT));
        return saved;
    }
    bool bom = n >= 3 && !memcmp(buf, "\xef\xbb\xbf", 3);
    char *allocation = buf;
    if (bom) {
        buf += 3;
        n -= 3;
    }
    int len = edit_normalize(buf, n);
    if (len < 0) {
        free(allocation);
        return ui(UI_BAD_TEXT);
    }
    int pos = 0;
    const char *result = ui(UI_BACK_OUT), *message = NULL;
    bool changed = false, confirm = false;
    videoSetModeSub(MODE_0_2D);
    if (!keyboardDemoInit()) {
        free(allocation);
        return ui(UI_BAD_TEXT);
    }
    keyboardShow();
    render(buf, len, pos, NULL);
    for (;;) {
        swiWaitForVBlank();
        scanKeys();
        int key = keyboardUpdate();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN));
        if (!k && key == -1)
            continue;
        if (k & KEY_B) {
            if (!changed || confirm)
                break;
            confirm = true;
            char prompt[42];
            snprintf(prompt, sizeof prompt, "B %s?", ui(UI_DISCARD));
            render(buf, len, pos, prompt);
            continue;
        }
        message = NULL;
        confirm = false;
        if (k & KEY_START) {
            if (save_copy(allocation, len + (bom ? 3 : 0))) {
                *saved_copy = true;
                result = saved;
                break;
            }
            message = ui(UI_FAILED);
        } else if ((k & KEY_LEFT) || key == DVK_LEFT) {
            if (pos)
                pos = edit_previous(buf, pos);
        } else if ((k & KEY_RIGHT) || key == DVK_RIGHT) {
            if (pos < len)
                pos = edit_next(buf, pos, len);
        } else if ((k & KEY_UP) || key == DVK_UP)
            pos = edit_move_line(buf, pos, len, -1);
        else if ((k & KEY_DOWN) || key == DVK_DOWN)
            pos = edit_move_line(buf, pos, len, 1);
        else if (k & KEY_L)
            pos = 0;
        else if (k & KEY_R)
            pos = len;
        else if (key == DVK_BACKSPACE && pos) {
            int prev = edit_previous(buf, pos);
            memmove(buf + prev, buf + pos, len - pos);
            len -= pos - prev;
            pos = prev;
            changed = true;
        } else if (key == '\n' || key == '\t' || (key >= 32 && key <= 126)) {
            if (len + (bom ? 3 : 0) >= LIMIT)
                message = ui(UI_LIMIT);
            else {
                memmove(buf + pos + 1, buf + pos, len - pos);
                buf[pos++] = key;
                len++;
                changed = true;
            }
        }
        render(buf, len, pos, message);
    }
    keyboardHide();
    keyboardExit();
    free(allocation);
    return result;
}
