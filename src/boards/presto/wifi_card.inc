// SPDX-License-Identifier: GPL-3.0-only
// One root file, at boot only. Never log the contents or retain a second copy.
#include "ff.h"
#define WIFI_CARD_FILE "/WIFI.TXT"
extern bool presto_wifi_mount(void);

static void wifi_wipe(void *p,size_t n){
    volatile unsigned char *v=p;
    while(n--)*v++=0;
}

static bool wifi_parse(char *text,unsigned n,cred_t *out){
    if(!n || memchr(text,0,n))return false;
    text[n]=0;
    if(n>=3 && !memcmp(text,"\xef\xbb\xbf",3))text+=3;
    if(strncmp(text,"SSID=",5))return false;
    char *name=text+5,*end=strchr(name,'\n');
    if(!end)return false;
    char *line=end+1;
    if(end>name && end[-1]=='\r')--end;
    *end=0;
    if(strncmp(line,"PASSWORD=",9))return false;
    char *pass=line+9;
    end=strchr(pass,'\n');
    if(end){
        if(end[1])return false;
        if(end>pass && end[-1]=='\r')--end;
        *end=0;
    }
    size_t a=strlen(name),b=strlen(pass);
    if(!a || a>32 || b>64 || (b && b<8))return false;
    for(size_t i=0;i<a;i++)
        if((unsigned char)name[i]<32 || name[i]==127)return false;
    for(size_t i=0;i<b;i++){
        unsigned char ch=pass[i];
        if(ch<32 || ch>126 || (b==64 && !isxdigit(ch)))return false;
    }
    strcpy(out->ssid,name);
    strcpy(out->pass,pass);
    return true;
}

static bool wifi_matches(const cred_t *a,const cred_t *b){
    return a && !strcmp(a->ssid,b->ssid) && !strcmp(a->pass,b->pass);
}

static void wifi_card_import(void){
    if(!presto_wifi_mount())return;
    FIL file;
    if(f_open(&file,WIFI_CARD_FILE,FA_READ)!=FR_OK)return;
    char buf[128];
    UINT got=0;
    FSIZE_t length=f_size(&file);
    bool ok=length>0 && length<sizeof buf &&
        f_read(&file,buf,length,&got)==FR_OK && got==length;
    if(f_close(&file)!=FR_OK)ok=false;
    cred_t next={.magic=CRED_MAGIC},old={0};
    if(!ok || !wifi_parse(buf,got,&next)){
        puts("NET WIFI.TXT unreadable or invalid, retained");
    }else{
        const cred_t *current=saved_cred();
        if(current)old=*current;
        if(!wifi_matches(current,&next)){
            ok=net_wifi_save(next.ssid,next.pass);
            if(!ok || !wifi_matches(saved_cred(),&next)){
                // The existing Wi-Fi sector is single-copy. Attempt recovery
                // if an erase/program failed after modifying the old record.
                if(old.ssid[0] && !wifi_matches(saved_cred(),&old))
                    net_wifi_save(old.ssid,old.pass);
                ok=false;
            }
        }
        if(!ok)puts("NET WiFi flash verification failed, WIFI.TXT retained");
        else if(f_unlink(WIFI_CARD_FILE)!=FR_OK)puts("NET WiFi verified, remove WIFI.TXT manually");
        else puts("NET WiFi verified, WIFI.TXT deleted");
    }
    wifi_wipe(&old,sizeof old);
    wifi_wipe(&next,sizeof next);
    wifi_wipe(buf,sizeof buf);
}
