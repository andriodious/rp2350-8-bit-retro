// SPDX-License-Identifier: GPL-3.0-only
// Exercise the real interactive modal with deterministic input and clock.
// Compare pixels against the images exported by capture.c, including focus.
#define SD_DIALOG_TEST
#include "capture.c"
#include "controller.h"
#include "sd_request.h"

static enum sd_prompt_state pending,after_retry;
static unsigned retries,cancels,now,touches,tx,ty,joy,keys;
static bool held,captured,fire,enter;
bool menu_edge;
enum sd_prompt_state sd_request_state(void){return pending;}
bool sd_request_retry(void){
    assert(captured && osd_open && !held && pending!=SD_PROMPT_IDLE);
    retries++;
    pending=after_retry;
    return pending==SD_PROMPT_IDLE;
}
void sd_request_cancel(void){
    assert(captured && osd_open && !held && pending!=SD_PROMPT_IDLE);
    cancels++;
    held=true;
    pending=SD_PROMPT_IDLE;
}
bool sd_request_held(void){return held;}
bool sd_request_reopen(void){
    if(!held)return false;
    held=false;
    pending=SD_PROMPT_INSERT;
    return true;
}
void controller_menu_capture(bool on){captured=on;}
bool controller_menu_state(unsigned *directions,bool *pressed){
    *directions=joy;
    *pressed=fire;
    return joy||fire;
}
void controller_keyboard_menu_state(unsigned *directions,bool *pressed){
    *directions=keys;
    *pressed=enter;
}
unsigned board_touch(unsigned *x,unsigned *y){
    if(touches){*x=tx;*y=ty;}
    return touches;
}
unsigned time_us_32(void){return now;}
#if defined(__APPLE__)
// Mach-O section names require both segment and section.
#define section(name) section("__TEXT,__text")
#endif
#include "sd_dialog.inc"
#if defined(__APPLE__)
#undef section
#endif

static void screen_is(const char *name){
    assert(captured && osd_open && atomic_load(&overlay));
    menu_frame=nula_menu=true;
    assert(!memcmp(fb,guest,240*sizeof(SdRow)));
    FILE *expected=fopen(name,"rb");
    assert(expected);
    for(unsigned y=0;y<480;y++){
        uint32_t ref[240],actual[240];
        assert(fread(ref,1,sizeof ref,expected)==sizeof ref);
        assert(scan_row(nula_source_row(y),actual)==1);
        if(memcmp(ref,actual,sizeof ref)){
            fprintf(stderr,"Mismatch %s at row %u, time %u\n",name,y,now);
            assert(false);
        }
    }
    assert(fclose(expected)==0);
}
static void resumed(void){
    assert(!captured && !osd_open && !atomic_load(&overlay));
    assert(!menu_edge && pending==SD_PROMPT_IDLE);
    assert(!memcmp(fb,guest,sizeof guest));
    assert(!sd_prompt_frame());
}
static void step(unsigned dt){
    now+=dt;
    menu_edge=true; // The ordinary boot menu must not receive this acknowledgement.
    assert(sd_prompt_frame());
    assert(!menu_edge);
}
static void touch(unsigned count,unsigned x,unsigned y){
    touches=count;tx=x;ty=y;
    step(5000);
}
static void lift(void){touch(0,0,0);}
static void okay(void){
    touch(1,140,348);
    lift();
    screen_is("SD-Checking.rgb565");
}
static void wait_retry(enum sd_prompt_state result){
    unsigned before=retries;
    after_retry=result;
    step(24999);
    assert(retries==before);
    screen_is("SD-Checking.rgb565");
    step(1);
    assert(retries==before+1 && pending==result);
}
int main(void){
    prepare_fixture();
    now=500000;
    resumed();
    menu_edge=true;
    assert(!sd_prompt_frame() && menu_edge); // An idle prompt leaves normal menus alone.
    // Held touch on entry, drag between buttons and a second finger all
    // have to be released before either action can fire.
    pending=SD_PROMPT_INSERT;
    touch(1,140,348);
    touch(1,140,348);
    lift();
    screen_is("SD-Insert.rgb565");
    touch(1,140,348);
    screen_is("SD-Okay.rgb565");
    touch(1,340,348);
    lift();
    lift();
    touch(2,340,348);
    touch(1,340,348);
    lift();
    lift();
    touch(1,140,348);
    touch(2,140,348);
    lift();
    lift();
    touch(1,240,348);
    touch(1,340,348);
    lift();
    lift();
    screen_is("SD-Insert.rgb565");
    assert(!cancels && !retries);

    // No media, wrong media and a write error all stay modal.
    okay();
    // Accidental input during checking cannot cancel the write or leak
    // through to the retry screen while held.
    touches=1;tx=340;ty=348;
    wait_retry(SD_PROMPT_MISSING);
    touch(1,340,348);
    screen_is("SD-Missing.rgb565");
    lift();
    okay();
    wait_retry(SD_PROMPT_WRONG);
    screen_is("SD-Mismatch.rgb565");
    lift();
    okay();
    wait_retry(SD_PROMPT_ERROR);
    screen_is("SD-Error.rgb565");
    lift();
    okay();
    wait_retry(SD_PROMPT_IDLE);
    resumed();
    assert(retries==4 && !cancels && !held);

    // Cancel resumes with a held save. Reopen then exercise timer wrap.
    pending=SD_PROMPT_INSERT;
    lift();
    lift();
    touch(1,340,348);
    screen_is("SD-Cancel.rgb565");
    lift();
    resumed();
    assert(cancels==1 && held && retries==4);
    assert(sd_request_reopen());
    now=UINT32_MAX-30000;  // 4 ticks to Okay, then deadline straddles wrap.
    lift();
    lift();
    okay();
    wait_retry(SD_PROMPT_IDLE);
    resumed();
    assert(retries==5 && cancels==1 && !held && now<25000);

    // Ignore the controller button that was down when the save paused.
    pending=SD_PROMPT_INSERT;
    fire=true;step(5000);step(5000);
    fire=false;step(5000);
    joy=8;step(5000);
    joy=0;step(5000);
    screen_is("SD-Cancel.rgb565");
    fire=true;step(5000);
    fire=false;
    resumed();
    assert(cancels==2 && held && retries==5);

    // Keyboard left and Enter select Okay without any gamepad connected.
    assert(sd_request_reopen());
    lift();
    lift();
    keys=4;step(5000);
    keys=0;step(5000);
    screen_is("SD-Okay.rgb565");
    enter=true;step(5000);enter=false;
    screen_is("SD-Checking.rgb565");
    wait_retry(SD_PROMPT_IDLE);
    resumed();
    assert(retries==6 && cancels==2 && !held);
    puts("PASS interactive SD prompt, touch guards, retry, cancel, keyboard, controller, clock wrap and guest restore");
    return 0;
}
