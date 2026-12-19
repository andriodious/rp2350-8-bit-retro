// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ff.h"
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    FIL file;
    uint32_t offset,sectors;
    unsigned bytes,heads,spt;
} Image;
// A new or closed handle is required. No SD writes, including on close.
bool image_open(Image *d,const char *path,bool floppy);
bool image_read(Image *d,uint32_t lba,void *dst,unsigned bytes);
void image_close(Image *d);
