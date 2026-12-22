// SPDX-License-Identifier: GPL-3.0-only
// Called once while the preferred boot disc is still private and busy=true.
// Keep both native save detection and the mounted checkpoint path out of this.
#include "pl_disc.h"
#include "app.h"

static enum pl_result pl_status;
static bool pl_fresh;
static const char *pl_status_name(void){
    static const char *const names[]={
        "off","unsupported","current","installed","updated","io_error",
        "read_only","bad_package","downgrade","check_fat"
    };
    return names[pl_status];
}
bool pilotlog_boot_fresh(void){
    return pl_fresh && !busy && !drive_writes && drive_writable() && jameson_file;
}

// FatFs rename may first write a new directory entry before retiring
// the old one. After a power cut either name might be only an 8.3 alias.
// Never unlink an alias of the live ADF or a saved backup. This recognises
// interrupted renames, not arbitrary pre-existing FAT chain corruption.
static __attribute__((noinline)) bool pl_disjoint(void){
    static const char *const files[]={
        "ELITE.ADF","ELITE.ADF.presto-tmp","ELITE.ADF.presto-bak",
        "ELITE.ADF.presto-rotate","ELITE.ADF.presto-before-pl3","ELITE.ADF.presto-before-pl4"
    };
    enum { NUM=sizeof files/sizeof files[0] };
    DWORD cluster[NUM]={0};
    FIL f;
    for(unsigned i=0;i<NUM;i++){
        FRESULT r=f_open(&f,files[i],FA_READ);
        if(r==FR_NO_FILE && i)continue;
        if(r!=FR_OK)return false;
        cluster[i]=f.obj.sclust;
        if(f_close(&f)!=FR_OK)return false;
        if(!cluster[i])continue;
        for(unsigned j=0;j<i;j++)if(cluster[j]==cluster[i])return false;
    }
    // A surviving orphan SFN is visible to readdir but not by its old LFN.
    DIR dir;
    FILINFO entry;
    if(f_opendir(&dir,"/")!=FR_OK)return false;
    unsigned seen_bits=0;
    bool ok=true;
    while(ok){
        ok=f_readdir(&dir,&entry)==FR_OK;
        if(!ok || !entry.fname[0])break;
        if((entry.fattrib&AM_DIR) || entry.fsize!=ADF_BYTES)continue;
        if(f_open(&f,entry.fname,FA_READ)!=FR_OK){ok=false;break;}
        for(unsigned j=0;j<NUM;j++)if(cluster[j] && f.obj.sclust==cluster[j]){
            if(seen_bits&(1u<<j))ok=false;
            seen_bits|=1u<<j;
        }
        if(f_close(&f)!=FR_OK)ok=false;
        adf_beat();
    }
    return f_closedir(&dir)==FR_OK && ok && (seen_bits&1);
}

// The native checkpoint path owns these reserved sibling names. On a cold
// boot its scratch is never reusable. A pre-existing backup is retained
// under a separate name instead of being unlinked. Never replace a collision.
static __attribute__((noinline)) bool pl_store(const char *path,const uint8_t *original,const uint8_t *candidate,
                     unsigned rev){
    const char *tmp="ELITE.ADF.presto-tmp",*bak="ELITE.ADF.presto-bak";
    const char *prev=rev==3 ? "ELITE.ADF.presto-before-pl3" : "ELITE.ADF.presto-before-pl4";
    FILINFO info;
    FRESULT status=f_stat(bak,&info);
    bool rotate=status==FR_OK;
    if(rotate){
        if(info.fsize!=ADF_BYTES || (info.fattrib&(AM_DIR|AM_RDO)) ||
           f_stat(prev,&info)!=FR_NO_FILE)return false;
    }else if(status!=FR_NO_FILE)return false;
    if(f_stat(path,&info)!=FR_OK || (info.fattrib&(AM_RDO|AM_DIR)) ||
       !file_matches(path,original,0))return false;
    status=f_stat(tmp,&info);
    if(status==FR_OK){
        if((info.fattrib&(AM_DIR|AM_RDO)) || info.fsize>ADF_BYTES || f_unlink(tmp)!=FR_OK)return false;
    }else if(status!=FR_NO_FILE)return false;
    FIL file;
    if(f_open(&file,tmp,FA_CREATE_NEW|FA_WRITE)!=FR_OK)return false;
    bool ok=true;
    for(unsigned off=0;ok && off<ADF_BYTES;off+=sizeof block){
        UINT put=0;
        memcpy(block,candidate+off,sizeof block);
        ok=f_write(&file,block,sizeof block,&put)==FR_OK && put==sizeof block;
        adf_beat();
    }
    if(ok)ok=f_sync(&file)==FR_OK;
    if(f_close(&file)!=FR_OK)ok=false;
    if(!ok || !file_matches(tmp,candidate,0) || !file_matches(path,original,0))return false;

    if(rotate && f_rename(bak,prev)!=FR_OK)return false;
    if(f_rename(path,bak)!=FR_OK){
        if(rotate)f_rename(prev,bak);
        return false;
    }
    // From this point recover_adf can recover the original even without
    // the plugin. A completed second rename publishes the verified candidate.
    if(f_rename(tmp,path)!=FR_OK){
        if(f_rename(bak,path)==FR_OK && rotate)f_rename(prev,bak);
        return false;
    }
    return file_matches(path,candidate,0);
}

static bool pl_boot(const char *path,uint8_t *original,uint8_t *candidate,bool writable){
    size_t bytes=0;
    const uint8_t *child=app_pilotlog_child(&bytes);
    if(!child)return true;
    if(!writable){pl_status=PL_READ_ONLY;return true;}
    struct pl_package pkg;
    if(!pl_unpack(child,bytes,&pkg)){
        if(bytes>=16 && !memcmp(child+bytes-16,"PLRF",4))pl_status=PL_BAD_PACKAGE;
        return true;
    }
    bool fresh=false;
    pl_status=pl_prepare(original,candidate,ADF_BYTES,&pkg,&fresh);
    if(pl_status==PL_INSTALL || pl_status==PL_UPGRADE){
#ifdef A3000_SD_PROMPT
        bool stored=sd_can_write() && pl_store(path,original,candidate,pkg.revision);
        if(!stored && request==SD_PROMPT_IDLE)sd_can_write();
        if(request!=SD_PROMPT_IDLE){
            pl_status=PL_IO_ERROR;
            setup_original=original;
            setup_candidate=candidate;
            return false;
        }
#else
        bool stored=pl_store(path,original,candidate,pkg.revision);
#endif
        if(!stored){
            pl_status=PL_IO_ERROR;
            // Never attach a stale bank after an external edit, card loss
            // or failed rollback. A later boot can recover from the backup.
            return file_matches(path,original,0);
        }
        memcpy(original,candidate,ADF_BYTES);
    }
    pl_fresh=fresh;
    return true;
}
