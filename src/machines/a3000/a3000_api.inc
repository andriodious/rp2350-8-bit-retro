// Same transport, command dispatch and settings sector as the other machines.
#include "hardware/clocks.h"
#include "system.h"
#include "platform.h"
#include "controls.h"
#include "clock.h"
#include "drive.h"
static void status_arc(api_req_t *r){
    char sys[160],title[160],persist[224];
    sd_persist_json(persist,sizeof persist);
    system_status_json(sys,sizeof sys);
    api_json_str(title,sizeof title,mounted);
    api_reply(r,200,"{\"machine\":\"a3000\",\"board\":\"presto\",\"mhz\":%u,\"speed\":%u,"
        "\"sound\":{\"vol\":%u,\"on\":%s},\"disc\":%s,\"ntp\":%s,\"live\":%s%s%s",
        (unsigned)(clock_get_hz(clk_sys)/1000000u),speed_pct,volume,muted?"false":"true",title,clock_synced()?"true":"false",
        live?"true":"false",sys,persist);
    if(!r->json||!r->out)return;
    size_t n=strlen(r->out);
    presto_bluetooth_json(r->out+n,r->size-n);
    n=strlen(r->out);
    net_status_json(r->out+n,r->size-n);
    n=strlen(r->out);
    if(n+2>r->size){api_error(r,500,"Status too large");return;}
    if(r->size-n<600){api_error(r,500,"Plugin status too large");return;}
    strcpy(r->out+n,",\"app\":");
    n+=7;
    app_json(r->out+n,r->size-n-1,false);
    strcat(r->out,"}");
}
static void machine_arc(api_req_t *r){
    if(!*r->args){status_arc(r);return;}
    if(!system_launched()||system_slot(r->args)<0){api_error(r,400,"Unknown machine");return;}
    if(!sd_persist_sync()){api_error(r,500,"ADF save failed. Switch cancelled.");return;}
    if(!system_choose(r->args)){api_error(r,500,"Settings write failed");return;}
    net_restart(true);
}
static void sd_arc(api_req_t *r){
    if(!sd_persist_sync()){api_error(r,500,"ADF save failed. Disc retained.");return;}
    if(!live||!insert_sd(r->args))api_error(r,400,"Cannot mount this ADF. Check for an 800 KiB E-format image.");
}
static void keys_arc(api_req_t *r){
    const char *p=r->args;
    if(!strcmp(p,"release")){release_web();return;}
    while(*p){
        char action=*p++,*end;
        unsigned long k=strtoul(p,&end,16);
        if((action!='d'&&action!='u')||p==end||k>103||(*end && *end!=' ')||
           !web_key(k,action=='d')){
            release_web();api_error(r,400,"Invalid key or queue full");return;
        }
        p=end;while(*p==' ')p++;
    }
}
static void pointer_arc(api_req_t *r){
    unsigned x,y,b;
    if(sscanf(r->args,"%u %u %u",&x,&y,&b)!=3||!web_pointer(x,y,b))api_error(r,400,"Invalid position");
}
static void sound_arc(api_req_t *r){
    unsigned v;
    if((sscanf(r->args,"vol=%u",&v)==1 || sscanf(r->args,"vol %u",&v)==1) && v<=100)volume=v;
    else if(!strcmp(r->args,"on"))muted=false;
    else if(!strcmp(r->args,"off"))muted=true;
    else if(sscanf(r->args,"on=%u",&v)==1 && v<=1)muted=!v;
    else {api_error(r,400,"Invalid sound setting");return;}
    presto_preferences_changed();
    status_arc(r);
}
static void ambient_arc(api_req_t *r){
    board_leds_command(r->args);
}
static void bt_arc(api_req_t *r){
    int code=presto_bluetooth_command(r->args);
    api_reply(r,code,"{\"ok\":%s}",code==200?"true":"false");
}
static void discovery_arc(api_req_t *r){keyboard_discovery_json(r->out,r->size);}
static void sync_arc(api_req_t *r){
    if(!sd_persist_sync()){api_error(r,500,"ADF save failed. Pending data retained.");return;}
    status_arc(r);
}
static void reset_arc(api_req_t *r){
    if(!sd_persist_sync()){api_error(r,500,"ADF save failed. Restart cancelled.");return;}
    net_restart(true);
}
void arc_profile(api_req_t *);
static const api_cmd_t s_cmds[]={
    {"app", NULL, false, cmd_app},
    {"app on", "/api/app/on", true, cmd_app_on},
    {"app remove", "/api/app/remove", true, cmd_app_remove},
    {"program", NULL, false, cmd_program},
    {"command", NULL, true, cmd_command},
    {"sd/sync",NULL,true,sync_arc},
    {"profile",NULL,false,arc_profile},
    {"status",NULL,false,status_arc},{"stats",NULL,false,status_arc},
    {"machine",NULL,true,machine_arc},{"discs",NULL,false,sd_arc},
    {"sd",NULL,true,sd_arc},{"keys",NULL,true,keys_arc},
    {"pointer",NULL,true,pointer_arc},{"sound",NULL,true,sound_arc},{"ambient",NULL,true,ambient_arc},
    {"keyboard/discovery",NULL,false,discovery_arc},
#if PRESTO_MOUSE_ROUTER
    {"mouse",NULL,true,cmd_mouse},
#endif
    {"bluetooth",NULL,true,bt_arc},{"boot",NULL,true,reset_arc}
};
