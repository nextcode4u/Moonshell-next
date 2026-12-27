#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

typedef struct IpkBody IpkBody;
IpkBody *ipk_open(FILE *f, unsigned at, unsigned limit);
void ipk_close(IpkBody *page);
int ipk_width(const IpkBody *page);
int ipk_height(const IpkBody *page);
bool ipk_draw(IpkBody *page, uint16_t *screen, unsigned zoom, unsigned left, unsigned top);
