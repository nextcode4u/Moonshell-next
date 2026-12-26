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

static int line_start(const char *buf, int pos)
{
    while (pos > 0 && buf[pos - 1] != '\n')
        pos--;
    return pos;
}

static int line_end(const char *buf, int pos, int length)
{
    while (pos < length && buf[pos] != '\n')
        pos++;
    return pos;
}

static int move_line(const char *buf, int pos, int length, int step)
{
    int start = line_start(buf, pos), col = pos - start;
    if (step < 0) {
        if (!start)
            return 0;
        start = line_start(buf, start - 1);
    } else {
        start = line_end(buf, pos, length);
        if (start >= length)
            return length;
        start++;
    }
    int end = line_end(buf, start, length);
    return start + col < end ? start + col : end;
}

static void render(const char *buf, int length, int cursor, const char *message)
{
    consoleClear();
    printf(" %s %d/%d\n", ui(UI_SAVE_COPY), cursor, length);
    printf(" START %s  B %s\n\n", ui(UI_SAVE_COPY), ui(UI_BACK_OUT));
    int start = line_start(buf, cursor);
    // Keep the cursor on screen even for an unwrapped single-line document.
    if (cursor - start > 400)
        start = cursor - 400;
    else
        for (int i = 0; i < 6 && start > 0; i++) {
            int prev = line_start(buf, start - 1);
            if (cursor - prev > 240)
                break;
            start = prev;
        }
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

const char *edit_copy(const char *name, bool *saved_copy)
{
    FILE *f = fopen(name, "rb");
    if (!f)
        return ui(UI_BAD_TEXT);
    char *buf = malloc(LIMIT + 1);
    if (!buf) {
        fclose(f);
        return ui(UI_MEMORY);
    }
    int n = fread(buf, 1, LIMIT + 1, f);
    bool failed = ferror(f);
    fclose(f);
    if (failed || n > LIMIT) {
        free(buf);
        return failed ? ui(UI_BAD_TEXT) : "Editor limit is 128 KiB";
    }
    int len = 0;
    for (int i = 0; i < n; i++) {
        unsigned char c = buf[i];
        if (c == '\r') {
            if (i + 1 < n && buf[i + 1] == '\n')
                i++;
            c = '\n';
        }
        if ((c < 32 && c != '\n' && c != '\t') || c > 126) {
            free(buf);
            return "Editor requires ASCII text";
        }
        buf[len++] = c;
    }
    int pos = 0;
    const char *result = ui(UI_BACK_OUT), *message = NULL;
    bool changed = false, confirm = false;
    videoSetModeSub(MODE_0_2D);
    if (!keyboardDemoInit()) {
        free(buf);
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
            if (save_copy(buf, len)) {
                *saved_copy = true;
                result = saved;
                break;
            }
            message = ui(UI_FAILED);
        } else if ((k & KEY_LEFT) || key == DVK_LEFT) {
            if (pos)
                pos--;
        } else if ((k & KEY_RIGHT) || key == DVK_RIGHT) {
            if (pos < len)
                pos++;
        } else if ((k & KEY_UP) || key == DVK_UP)
            pos = move_line(buf, pos, len, -1);
        else if ((k & KEY_DOWN) || key == DVK_DOWN)
            pos = move_line(buf, pos, len, 1);
        else if (k & KEY_L)
            pos = 0;
        else if (k & KEY_R)
            pos = len;
        else if (key == DVK_BACKSPACE && pos) {
            memmove(buf + pos - 1, buf + pos, len - pos);
            pos--;
            len--;
            changed = true;
        } else if (key == '\n' || key == '\t' || (key >= 32 && key <= 126)) {
            if (len == LIMIT)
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
    free(buf);
    return result;
}
