// Local smoke test. No input, guest memory writes or ADF dependencies.
#include "a3000_plugin.h"
static bool seen;
static bool start(const struct app_api *api){
    if(api->version!=APP_API_VERSION || api->io->model!=MACHINE_MODEL_A3000 ||
       api->io->version!=MACHINE_HOOK_VERSION)return false;
    api->log("A3000 probe ready");
    return true;
}
static void frame(const struct machine_hook_io *io){seen=io->frame!=0;}
static bool command(const char *s,char *reply,uint32_t n){
    if(s[0]!='p'||s[1]!='i'||s[2]!='n'||s[3]!='g'||s[4]||n<5)return false;
    reply[0]='p';reply[1]='o';reply[2]='n';reply[3]='g';reply[4]=0;
    return true;
}
static const char *panel(void){
    return seen?"{\"title\":\"A3000 probe\",\"fields\":[[\"Frame\",\"OK\"]],\"actions\":[{\"label\":\"Ping\",\"cmd\":\"ping\"}]}":"{}";
}
APP_HEADER(.machine=MACHINE_MODEL_A3000,.name="A3000 probe",.version="0.1",
           .stack_size=256,.init=start,.frame=frame,.command=command,.program_json=panel);
#ifdef PROBE_HOST
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void log_line(const char *s){puts(s);}
int main(void){
    struct a3000_io io={.base={.version=MACHINE_HOOK_VERSION,.model=MACHINE_MODEL_MASTER_128}};
    struct app_api api={.version=APP_API_VERSION,.io=&io.base,.log=log_line};
    assert(!app_header.init(&api));
    io.base.model=MACHINE_MODEL_A3000;
    assert(app_header.init(&api));
    io.base.frame=1;
    app_header.frame(&io.base);
    char answer[5];
    assert(app_header.command("ping",answer,sizeof answer)&&!strcmp(answer,"pong"));
    puts(app_header.program_json());
}
#endif
