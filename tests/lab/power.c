#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "system.h"
#include "usb_lab.h"
enum {R_APP,R_DISC,R_FETCH,F_BUSY=1,F_READY};
typedef struct conn {int route; struct conn *next;} conn_t;
static conn_t *conns;
static bool restart_after_reply,upload_busy,failed,pending,settings_error;
static struct {bool pending;} disc_in;
static struct {int state;} fetch;
static unsigned changes,restarts;
static char choice[16];
static const char *current="master";
bool system_launched(void){return true;}
const char *machine_name(void){return current;}
bool system_choose(const char *s){if(settings_error)return false;strcpy(choice,s);changes++;return true;}
bool lab_input(const char *s){assert(!strcmp(s,"release"));return true;}
void net_restart(bool after){assert(after);restarts++;}
bool sd_persist_sync(void){return !failed;}
bool presto_preferences_flush(void){return !settings_error;}
bool lab_sd_pending(void){return pending;}
bool sd_persist_pending(void){return pending;}
typedef struct {bool busy,pending,commit_failed;} drive_flash_view_t;
static drive_flash_view_t flash;
drive_flash_view_t drive0_flash_view(void){return flash;}
#if MACHINE_A3000
#include "sd_request.h"
enum sd_prompt_state sd_request_state(void){return SD_PROMPT_IDLE;}
#endif
#include "lab_power.inc"
int main(void){
    assert(!lab_power("machine app")&&!lab_power("machine c64 extra")&&!lab_power("reset now"));
    assert(lab_power("machine master")&&!changes&&!restarts);
    failed=true;assert(!lab_power("reset"));failed=false;
    settings_error=true;assert(!lab_power("machine beeb"));settings_error=false;
    conn_t transfer={R_APP,NULL};conns=&transfer;assert(!lab_power("reset"));conns=NULL;
#if MACHINE_MASTER || MACHINE_BEEB
    flash.pending=true;assert(!lab_power("machine spectrum"));flash.pending=false;
    flash.busy=true;assert(!lab_power("reset"));flash.busy=false;
#endif
#if MACHINE_A3000 || MACHINE_MASTER || MACHINE_BEEB
    pending=true;assert(!lab_power("machine beeb"));pending=false;
#endif
    assert(!changes&&!restarts);
    assert(lab_power("reset")&&!strcmp(choice,current));
    const char *targets[]={"beeb","c64","spectrum","a3000","master"};
    for(int i=0;i<5;i++){
        char cmd[32];snprintf(cmd,sizeof cmd,"machine %s",targets[i]);
        assert(lab_power(cmd)&&!strcmp(choice,targets[i]));
        current=targets[i];
    }
    assert(restarts==6&&changes==6);
    puts("Power guards and five-machine cycle passed");
}
