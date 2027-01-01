#include "../source/launch.h"
#include <assert.h>
#include <string.h>
#include <stdint.h>
typedef uint16_t u16;
typedef uint32_t u32;
#include "../../source/arm9/source/extlink_filestruct.h"

static TExtLinkBody record = {.ID = ExtLinkBody_ID};
static char path[MEDIA_PATH], folder[MEDIA_PATH];
static bool parse(size_t bytes)
{
    FILE *f = tmpfile();
    assert(f && fwrite(&record, 1, bytes, f) == bytes);
    bool ok = ext0_read(f, path);
    fclose(f);
    return ok;
}
int main(void)
{
    StorageRequest req;
    char *args[] = {"fat:/app.nds", "--sd", "sd:/Music/A.mp3"};
    assert(storage_request(1, args, &req) && !req.root && !req.media);
    assert(storage_request(2, args, &req) && !strcmp(req.root, "sd:/") && !req.media);
    assert(storage_request(3, args, &req) && req.media == args[2]);
    args[1] = "--flashcart";
    assert(!storage_request(3, args, &req));
    args[2] = "/Music/A.mp3";
    assert(storage_request(3, args, &req) && !strcmp(req.root, "fat:/") && req.media == args[2]);
    args[1] = "SD:/";
    assert(storage_request(2, args, &req) && !strcmp(req.root, "sd:/") && !req.media);
    args[1] = "fat:/books/a.txt";
    assert(storage_request(2, args, &req) && !strcmp(req.root, "fat:/") && req.media == args[1]);
    args[1] = "sd:/fat:/foo";
    assert(!storage_request(2, args, &req));
    args[1] = "nand:/extlink.dat";
    assert(!storage_request(2, args, &req));
    args[1] = "Music/A.mp3";
    assert(storage_request(2, args, &req) && !req.root && req.media == args[1]);
    const char *name;
    assert(split_media_path("sd:/a b.mp3", folder, &name) && !strcmp(folder, "sd:/") &&
           !strcmp(name, "a b.mp3"));
    assert(split_media_path("fat:/Music/星.wav", folder, &name) && !strcmp(folder, "fat:/Music") &&
           !strcmp(name, "星.wav"));
    assert(split_media_path("/a.txt", folder, &name) && !strcmp(folder, "/"));
    assert(split_media_path("a.txt", folder, &name) && !*folder);
    assert(!split_media_path("sd:/", folder, &name));
    assert(!split_media_path("nand:/a.txt", folder, &name));
    assert(!split_media_path("sd:/a:/b.txt", folder, &name));
    memset(path, 'x', sizeof(path) - 1);
    assert(split_media_path(path, folder, &name));
    assert(!parse(sizeof(record) - 1) && !parse(sizeof(record)));
    strcpy(record.DataFullPathFilenameAlias, "/TEST.MP3");
    assert(parse(sizeof(record)) && !strcmp(path, "/TEST.MP3"));
    u16 unicode[] = {'/', 0x661f, ' ', 0xd83c, 0xdf19, '.', 'm', 'p', '3', 0};
    memcpy(record.DataFullPathFilenameUnicode, unicode, sizeof(unicode));
    assert(parse(sizeof(record)) && !strcmp(path, "/星 🌙.mp3"));
    record.DataFullPathFilenameUnicode[4] = 0;
    assert(!parse(sizeof(record)));
    memset(record.DataFullPathFilenameUnicode, 1, 512);
    assert(!parse(sizeof(record)));
    record.ID = 0;
    assert(!parse(sizeof(record)));
    puts("PASS direct paths, EXT0 aliases, UTF-16 and invalid records");
}
