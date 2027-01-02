#include "../source/report.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    Report r = {
        .dsi = true,
        .files = 32768,
        .folder_ms = 45,
        .playback = {
            .pictures = 18000, .presented = 12345, .late = 1, .opus_us = 123, .packet_us = 45, .update_us = 1000}};
    char name[16], text[384] = {0};
    assert(report_save(&r,name) && !strcmp(name,"report001.txt"));
    r.files = 0;
    assert(report_save(&r,name) && !strcmp(name,"report002.txt"));
    FILE *f = fopen("reports/report001.txt","r");
    assert(f && fread(text,1,sizeof text-1,f) && !ferror(f));
    fclose(f);
    assert(strstr(text,"mode=DSi\n") && strstr(text,"entries=32768\n") &&
           strstr(text,"presented=12345\n") && strstr(text,"frames=18000\n") && strstr(text,"late=1\n"));
    assert(strstr(text, "max_opus_decode_us=123\n") && strstr(text, "max_opus_packet_us=45\n") &&
           strstr(text, "max_stream_update_us=1000\n"));
    puts("PASS playback report counters and existing report preservation");
}
