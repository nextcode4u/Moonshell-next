#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

typedef struct IpkBody IpkBody;
IpkBody *ipk_open(FILE *f, unsigned at, unsigned limit);
// Optional borrowed tile pool, valid until ipk_close.
unsigned ipk_pool_size(void);
bool ipk_set_pool(IpkBody *page, void *pool, unsigned bytes);
void ipk_close(IpkBody *page);
int ipk_width(const IpkBody *page);
int ipk_height(const IpkBody *page);
bool ipk_draw(IpkBody *page, uint16_t *screen, unsigned zoom, unsigned left, unsigned top);
uint8_t *ipk_fit(IpkBody *page, int *width, int *height);
