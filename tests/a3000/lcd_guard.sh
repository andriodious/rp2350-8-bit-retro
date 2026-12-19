#!/bin/bash
# Compile the live scanline code with a host stub for the ARM pin reversal.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/test.c" <<'HEADER'
#include <stdint.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define RAM_SIZE 2097152
static uint32_t fb[480][61];
static uint16_t arc_logo[55][96];
HEADER
sed '/^\/\/ Core 1 owns/,$d; /#include "presto_nula_display.h"/d; /screen_store.run/d; s/__asm("rbit.*return w;/return w;/;s/__attribute__((noinline,section(".flashdata.prepare_palette")))//' src/machines/a3000/display.inc >> "$tmp/test.c"
cat >>"$tmp/test.c" <<'TEST'
int main(void){
 uint32_t buf[512];
 boot_frame=false;
  for(int y=0;y<256;y++){
   memset(buf,0xa5,sizeof buf);
   assert(scan_row(y,buf+1));
   for(int j=0;j<512;j++)if(!j||j>240)assert(buf[j]==0xa5a5a5a5);
   for(int i=1;i<=240;i++)assert(buf[i]==0);
  }
 puts("256 guarded scanlines passed");
}
TEST
cc -O2 "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
