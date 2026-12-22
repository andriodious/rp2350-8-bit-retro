#pragma once
#include "spectrum.h"
#include <string.h>

// The Presto's little-endian display buffer holds two pixels per word.
// Four Spectrum pixels ABCD become AA BC CD in three consecutive words.
static inline void display_group(uint16_t *dst, unsigned bits, uint32_t ink, uint32_t paper) {
    uint32_t diff = ink ^ paper;
    uint32_t words[3] = {
        (bits & 8) ? ink : paper,
        paper ^ (diff & (((bits & 4) ? 0xffffu : 0u) | ((bits & 2) ? 0xffff0000u : 0u))),
        paper ^ (diff & (((bits & 2) ? 0xffffu : 0u) | ((bits & 1) ? 0xffff0000u : 0u)))
    };
    memcpy(dst, words, sizeof words);
}
static inline void display_solid(uint16_t *dst, unsigned count, uint32_t pair) {
    for (unsigned x=0; x<count; x+=2) memcpy(dst+x,&pair,4);
}
static inline void spectrum_display_line(const spectrum_line_t *line, unsigned y,
                                         const uint16_t *palette, uint16_t *dst) {
    uint32_t border = palette[line->border & 15] * 0x10001u;
    if (y < 32 || y >= 224) {
        display_solid(dst,480,border);
        return;
    }
    display_solid(dst,48,border);
    display_solid(dst+432,48,border);
    dst += 48;
    for (unsigned x=0; x<32; x++,dst+=12) {
        unsigned attr = line->attrs[x];
        unsigned bits = line->bits[x];
        if ((attr & 128) && line->blink) bits ^= 255;
        unsigned bright = (attr & 64) >> 3;
        uint32_t paper = palette[bright | ((attr >> 3) & 7)] * 0x10001u;
        if (!bits) {
            display_solid(dst,12,paper);
            continue;
        }
        uint32_t ink = palette[bright | (attr & 7)] * 0x10001u;
        display_group(dst,bits>>4,ink,paper);
        display_group(dst+6,bits&15,ink,paper);
    }
}
