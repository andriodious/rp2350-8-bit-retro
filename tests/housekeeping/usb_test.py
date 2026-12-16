"""Run the USB screenshot path with both kinds of LCD rows and a failed allocation."""
from pathlib import Path
import subprocess
import tempfile

src = (Path(__file__).resolve().parents[2] / 'src/common/frontend.c').read_text()
shot = src[src.index('static void shot('):src.index('static bool is(')]
test = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define BOARD_DISPLAY_WIDTH 480
#define BOARD_DISPLAY_HEIGHT 480
static int active, fail, y, delay, kicks;
static void *allocate(size_t n) {
    assert(!active && n == 960);
    if (fail) return NULL;
    active = 1;
    return malloc(n);
}
static void release(void *p) { assert(active); active = 0; free(p); }
static const uint16_t *board_display_row_rgb565(int index, uint16_t *buf) {
    static uint16_t direct[480];
    uint16_t *row = index & 1 ? direct : buf;
    assert(active && index == y);
    for (int i=0; i<480; ++i) row[i] = i + index*131;
    return row;
}
static void binary_out(const uint8_t *data, unsigned n) {
    assert(active && n == 960);
    for (int i=0; i<480; ++i)
        assert(256*data[2*i]+data[2*i+1] == (i + y*131));
    ++y;
}
static void sleep_ms(int n) { assert(!active); delay += n; }
static void watchdog_update(void) { ++kicks; }
#define malloc allocate
#define free release
#define binary_out(buf,n) binary_out((const uint8_t *)(buf),n)
''' + shot + r'''
int main(void) {
    fail=1; shot("1000"); assert(!y && !delay && !active);
    fail=0; shot("12345"); assert(y==480 && delay==10000 && kicks==100 && !active);
    y=0; shot(""); assert(y==480 && delay==10000 && !active);
}
'''
with tempfile.TemporaryDirectory() as temp:
    exe = Path(temp) / 'test'
    subprocess.run(['cc', '-x', 'c', '-std=c11', '-fsanitize=address,undefined',
                    '-o', str(exe), '-'], input=test, text=True, check=True)
    assert subprocess.check_output([exe], text=True).splitlines() == [
        'ERROR insufficient memory for screenshot', 'SHOT 480 480', 'SHOT 480 480']
print('PASS USB screenshot allocation, failure, pixel order, release and hold')
