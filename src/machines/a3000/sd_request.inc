// SPDX-License-Identifier: GPL-3.0-only
// Run between guest slices, never inside DiscOp or an interrupt. No FIL or
// FatFs write lock is held across the prompt. Only a verified checkpoint
// (or a verified already-completed rename) releases the commander.
static enum sd_prompt_state request;
static bool cancelled;
static unsigned held_writes;
#ifdef A3000_PILOTLOG
static bool pl_disjoint(void);
// On the preferred boot path both banks are still private. Hold them only
// while the setup prompt is open, before the guest or plugin is running.
static const uint8_t *setup_original,*setup_candidate;
static bool setup_retry;
bool sd_request_setup(void){return setup_original!=NULL;}
bool sd_setup_approved(void){return setup_retry;}
static void setup_finish(bool retry){
    setup_original=setup_candidate=NULL;
    setup_retry=retry;
    request=SD_PROMPT_IDLE;
}
#endif
enum sd_prompt_state sd_request_state(void){return request;}
bool sd_request_held(void){return cancelled && held_writes==drive_writes;}
// Keep the guest interactive after Cancel, but freeze the pilot until this
// native save has an acknowledgement. A further guest write may change the
// dirty generation without closing the commander's original save window.
bool sd_pilot_waiting(void){
    return (cancelled || request!=SD_PROMPT_IDLE) && drive_commander_pending();
}
static bool sd_pause(enum sd_prompt_state reason){
    reusable=false;cancelled=false;request=reason;
    return false;
}
void sd_request_cancel(void){
    if(request==SD_PROMPT_IDLE || busy)return;
#ifdef A3000_PILOTLOG
    if(sd_request_setup()){setup_finish(false);return;}
#endif
    held_writes=drive_writes;
    cancelled=true;request=SD_PROMPT_IDLE;
}
bool sd_request_reopen(void){
    if(!cancelled || busy || drive_saving())return false;
    sd_pause(SD_PROMPT_INSERT);
    return true;
}
static bool sd_can_write(void){
    if(request!=SD_PROMPT_IDLE)return false;
    if(cancelled)return sd_pause(SD_PROMPT_INSERT);
    uint8_t cid[16];
    if(!sd_read_identity(cid))return sd_pause(SD_PROMPT_INSERT);
    if(memcmp(cid,mounted_cid,sizeof cid))return sd_pause(SD_PROMPT_WRONG);
    return true;
}
static void sd_save_error(void){
    // A card can vanish after a successful preflight, including mid-rename.
    if(sd_can_write())sd_pause(SD_PROMPT_ERROR);
}
#ifdef A3000_PILOTLOG
static bool setup_verify(void){
    FILINFO info;
    const char *path="Elite.adf",*bak="Elite.adf.presto-bak";
    FRESULT r=f_stat(path,&info);
    if(r==FR_NO_FILE){
        if(!file_matches(bak,setup_original,0))return sd_pause(SD_PROMPT_WRONG);
        // boot_replace_adf will restore the verified backup.
    }else{
        if(r!=FR_OK || (info.fattrib&(AM_DIR|AM_RDO)))return sd_pause(SD_PROMPT_ERROR);
        if(!file_matches(path,setup_original,0) &&
           !(file_matches(path,setup_candidate,0) && file_matches(bak,setup_original,0)))
            return sd_pause(SD_PROMPT_WRONG);
    }
    setup_finish(true);
    return true;
}
#endif
bool sd_request_retry(void){
    if(request==SD_PROMPT_IDLE || busy || drive_saving())return false;
    uint8_t cid[16];
    if(!sd_remount() || !sd_read_identity(cid))return sd_pause(SD_PROMPT_MISSING);
    if(memcmp(cid,mounted_cid,sizeof cid))return sd_pause(SD_PROMPT_WRONG);
#ifdef A3000_PILOTLOG
    if(sd_request_setup())return setup_verify();
#endif
    if(!drive_writable() || !adf_name(mounted))return sd_pause(SD_PROMPT_ERROR);
    FILINFO info;
    char bak[96];
    snprintf(bak,sizeof bak,"%s.presto-bak",mounted);
    FRESULT r=f_stat(mounted,&info);
    // A missing primary can mean power or contact was lost after the
    // backup rename. Verify its exact old digest *before* any mutation.
    if(r==FR_NO_FILE){
        if(f_stat(bak,&info)!=FR_OK || (info.fattrib&(AM_DIR|AM_RDO)) ||
           !file_matches(bak,NULL,source_hash))return sd_pause(SD_PROMPT_WRONG);
        if(f_rename(bak,mounted)!=FR_OK)return sd_pause(SD_PROMPT_ERROR);
    }else if(r!=FR_OK || (info.fattrib&(AM_DIR|AM_RDO)))return sd_pause(SD_PROMPT_ERROR);
#ifdef A3000_PILOTLOG
    if(!strcasecmp(mounted,"Elite.adf") && !pl_disjoint())return sd_pause(SD_PROMPT_ERROR);
#endif
    if(!file_matches(mounted,NULL,source_hash)){
        // Last rename reached the card but its acknowledgement was lost.
        if(!file_matches(mounted,disc,0)||!file_matches(bak,NULL,source_hash))
            return sd_pause(SD_PROMPT_WRONG);
        source_hash=digest(2166136261u,disc,ADF_BYTES);
        request=SD_PROMPT_IDLE;failed=false;
        saved_writes=seen=drive_writes;retry_at=0;commits++;drive_committed();
        return true;
    }
    request=SD_PROMPT_IDLE;
    return sd_persist_sync();
}
