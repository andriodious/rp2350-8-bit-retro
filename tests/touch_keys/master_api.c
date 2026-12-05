/* Native-only adapter around the current kc-beeb core and production API queue. */
#include "../../../elite-agent-solid-test-20261203/sim/libbeeb.c"
#include <assert.h>
#include <stdbool.h>
#include "api.h"
static beeb_t *current;
void machine_key(int code,bool down){assert(current);beeb_key(current,code,down);}
void machine_break(void){assert(current);machine_reset(&current->m);}
void api_reply(api_req_t*r,int code,const char*fmt,...){r->code=code;}
#include "queue_under_test.inc"
void touch_frames(beeb_t*b,int n){current=b;while(n--){api_frame();beeb_frames(b,1);}}
void touch_command(beeb_t*b,const char*s){current=b;api_touch_keys(s);}
void touch_basic(beeb_t*b){current=b;machine_reset(&b->m);touch_frames(b,200);}
