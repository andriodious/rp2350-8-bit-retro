// SPDX-License-Identifier: GPL-3.0-only
// Execute at a normal frame boundary, from either transport.
#include "machine_if.h"
#include "system.h"
#if MACHINE_A3000
#include "sd_request.h"
#endif
bool lab_power(const char *cmd){
    bool reset=!strcmp(cmd,"reset");
    if(!reset && strncmp(cmd,"machine ",8))return false;
    const char *target=reset?machine_name():cmd+8;
    if(!system_launched() || system_slot(target)<0 || restart_after_reply)return false;
    for(conn_t *c=conns;c;c=c->next)
        if(c->route==R_APP || c->route==R_DISC || c->route==R_FETCH)return false;
#if MACHINE_A3000
    if(sd_request_state()!=SD_PROMPT_IDLE || sd_persist_pending())return false;
#else
    if(upload_busy || disc_in.pending || fetch.state==F_BUSY || fetch.state==F_READY)return false;
#endif
#if MACHINE_MASTER || MACHINE_BEEB
    drive_flash_view_t flash=drive0_flash_view();
    if(flash.busy || flash.pending || flash.commit_failed || lab_sd_pending())return false;
#endif
    if(!sd_persist_sync() || !presto_preferences_flush())return false;
    if(!reset && !strcmp(target,machine_name()))return true;
    if(!system_choose(target))return false;
    lab_input("release");
    net_restart(true);
    return true;
}
