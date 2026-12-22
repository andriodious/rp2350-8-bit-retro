// SPDX-License-Identifier: GPL-3.0-only
// Narrow E-format FileCore support for a single verified Elite layout.
// No paths, allocation requests or mutable fields supplied by the plugin.
// All addresses below are conditional on matching BOTH allocation maps,
// native entries and immutable files. Only pl_prepare writes an image.
#include "pl_disc.h"
#include <string.h>

enum {
    ROOT = 0x800, NATIVE = 0x5bc00, LOGDIR = 0x6a800, LOG = 0x6b000,
    APPDIR = 0x6b800, MANIFEST = 0x6cc00, READER = 0x6d000,
    NICK = 2048, ENTRY = 26, SECTOR = 1024, DIR_TYPE = 0xffd
};
_Static_assert(READER+7*SECTOR <= PL_ADF_BYTES, "reader must fit");
_Static_assert(0x5b800+SECTOR == NATIVE && NATIVE+SECTOR == 0x5c000,
               "native commander sectors");
_Static_assert(LOGDIR+NICK == LOG && LOG+2*SECTOR == APPDIR,
               "Jameson and optional Gisburne log sectors");

// SHA-256 of fixed regions of the supported 800 KiB disc. Excludes both
// commander sectors, the changing disc ID, directory sequence and free space.
static const uint8_t map_header[32] = {
    0xe1,0xc3,0xb3,0x1f,0x0e,0xcb,0xe5,0xdd,0x44,0x2e,0xc8,0x93,0x50,0x68,0x86,0x61,
    0x9c,0x34,0xae,0x57,0x40,0xfc,0x9c,0x7a,0x48,0x95,0xf3,0x2b,0x64,0x3f,0xdb,0x66,
};
static const uint8_t map_fragments[32] = {
    0xcc,0x47,0x5c,0x28,0xff,0x11,0xfa,0xb3,0x5b,0x40,0xfb,0xfc,0x88,0x6b,0x2e,0x62,
    0x0c,0xdc,0x48,0x09,0x8c,0xef,0xa1,0x97,0xe7,0x1b,0xcf,0xcc,0xbb,0xe4,0xb6,0xe0,
};
static const uint8_t files_before[32] = {
    0x0e,0xbd,0x3b,0x40,0xd0,0x85,0x2b,0x1f,0x52,0x68,0x96,0x14,0xe5,0xb3,0x38,0xa5,
    0x77,0x75,0x1d,0x90,0x44,0x67,0xc8,0xb3,0xd5,0x61,0x2e,0xc4,0xc7,0x19,0xcc,0xaf,
};
static const uint8_t files_after[32] = {
    0x21,0x31,0x40,0x10,0xc7,0xd6,0x59,0x1d,0xed,0x68,0x02,0x8c,0x21,0x0a,0x8e,0x9a,
    0xbc,0x7a,0xbc,0xa2,0x0d,0x6e,0x22,0x71,0x44,0xae,0x7f,0xdb,0x5e,0x6e,0x8d,0x3f,
};
static const uint8_t root_first[32] = {
    0x9a,0x4b,0x80,0xaa,0x84,0x62,0x74,0xb6,0x8e,0xcb,0xe1,0x64,0xac,0x92,0x30,0xbc,
    0x30,0xf7,0x19,0x96,0xfa,0xe5,0x0f,0xa3,0x80,0x9e,0x3a,0xe8,0x19,0xb1,0x7f,0x55,
};
static const uint8_t root_last[32] = {
    0x56,0xd5,0xfe,0x59,0xc1,0xaa,0x2a,0x83,0x88,0x21,0xe6,0x3f,0x60,0x55,0x4a,0xf0,
    0x59,0x17,0x37,0xd4,0xef,0x33,0x02,0x12,0xa8,0x19,0x20,0x84,0xa0,0x48,0x4c,0x16,
};
static const uint8_t root_tail[32] = {
    0xa7,0xbe,0x07,0x4f,0xc9,0x52,0x07,0x86,0x18,0x35,0xaa,0x69,0x70,0xb2,0x8a,0x51,
    0xa1,0xe9,0xc3,0x0a,0x43,0x7d,0xc1,0xd3,0x8c,0xe6,0xb8,0x81,0xaf,0x25,0x01,0x99,
};
static const uint8_t stock_jameson[32] = {
    0xc1,0x23,0x4e,0x2a,0x16,0x0c,0x63,0x7c,0xe8,0x22,0xe3,0xd7,0xed,0x33,0x4c,0xc5,
    0xb9,0x3a,0x9a,0x7f,0xb8,0xab,0x4a,0xfe,0xec,0x14,0xa5,0x24,0xeb,0x99,0xb6,0x2c,
};

static uint32_t get32(const uint8_t *p){
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static void put32(uint8_t *p, uint32_t x){
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(8*i));
}

// E format has one zone and a duplicate map. Four interleaved carry chains.
static uint8_t map_check(const uint8_t *map){
    unsigned c[4]={0};
    for(int i=SECTOR-4;i>=0;i-=4){
        for(int k=0;k<4;k++){
            int j=(k+3)&3;
            c[k]+=(i+k ? map[i+k] : 0)+(c[j]>>8);
            c[j]&=255;
        }
    }
    return (uint8_t)(c[0]^c[1]^c[2]^c[3]);
}
// The stock tail describes one free run. IDs 39..43 each consume two
// 1 KiB sectors. Fragment 44 consumes six (reader 3) or seven (reader 4).
static uint8_t map_byte(unsigned pos, unsigned rev){
    if(pos==0x35f)return 0x80;
    if(!rev)return 0;
    if(pos>=0x1ea && pos<=0x1f4)
        return (pos&1) ? 0x80 : (uint8_t)(39+(pos-0x1ea)/2);
    return pos==(rev==3 ? 0x1f9u : 0x1fau) ? 0x80 : 0;
}
static bool map_valid(const uint8_t *p,unsigned rev){
    if(memcmp(p,p+SECTOR,SECTOR) || p[0]!=map_check(p) ||
       p[1]!=(rev==4?0xd0:rev==3?0xc8:0x48) ||
       !pl_hash_matches(p+2,22,map_header) || !pl_hash_matches(p+26,0x1ea-26,map_fragments))return false;
    for(unsigned i=0x1ea;i<SECTOR;i++)if(p[i]!=map_byte(i,rev))return false;
    return true;
}
bool pl_check_map(const uint8_t *p){return p && map_valid(p,4);}
static void allocate(uint8_t *p,unsigned rev){
    p[1]=rev==3 ? 0xc8 : 0xd0;
    for(unsigned i=0x1ea;i<=0x1fa;i++)p[i]=map_byte(i,rev);
    if(!++p[24])++p[25];
    p[0]=map_check(p);
    memcpy(p+SECTOR,p,SECTOR);
}

// Nick directory checksum. Ignore the unused space between the last
// entry and trailer. The sequence appears twice and is packed BCD.
static uint32_t fold(uint32_t s,uint32_t value){
    return ((s>>13)|(s<<19))^value;
}
static uint8_t dir_check(const uint8_t *d,unsigned count){
    unsigned n=5+count*ENTRY,i=0;
    uint32_t s=0;
    for(;i+4<=n;i+=4)s=fold(s,get32(d+i));
    for(;i<n;i++)s=fold(s,d[i]);
    for(i=2008;i<2044;i+=4)s=fold(s,get32(d+i));
    return (uint8_t)(s^(s>>8)^(s>>16)^(s>>24));
}
static bool directory(const uint8_t *d,unsigned count){
    return (d[0]&15)<10 && d[0]<0xa0 && d[0]==d[2042] &&
        !memcmp(d+1,"Nick",4) && !memcmp(d+2043,"Nick",4) &&
        !d[5+ENTRY*count] && d[2047]==dir_check(d,count);
}
static void finish_dir(uint8_t *d,unsigned count){
    unsigned next=d[0]+((d[0]&15)==9?7:1);
    d[0]=d[2042]=(next>=0xa0 ? 0 : next);
    d[5+count*ENTRY]=0;
    d[2047]=dir_check(d,count);
}
static void new_dir(uint8_t *d,const char *name,unsigned parent,unsigned count){
    memset(d,0,NICK);
    d[0]=(uint8_t)(count-1);
    memcpy(d+1,"Nick",4);
    memcpy(d+2043,"Nick",4);
    put32(d+2010,parent);
    size_t n=strlen(name);
    memcpy(d+2013,name,n);
    d[2013+n]=13;
    memcpy(d+2032,d+2013,10);
}
static bool child_dir(const uint8_t *d,const char *name,unsigned parent,unsigned count){
    size_t n=strlen(name);
    return directory(d,count) && (get32(d+2010)&0xffffff)==parent &&
        !memcmp(d+2013,name,n) && d[2013+n]==13 && !memcmp(d+2032,d+2013,10);
}

struct entry {
    const char *name;
    unsigned address,type,bytes,attr;
};
static const struct entry folder={"PilotLog",0x2700,DIR_TYPE,NICK,8};
static const struct entry app={"!PilotLog",0x2900,DIR_TYPE,NICK,8};
static const struct entry jameson={"Jameson",0x2801,0xb6d,SECTOR,3};
static const struct entry gisburne={"Gisburne",0x2802,0xb6d,SECTOR,3};
static const struct entry native_j={"Jameson",0x1b02,0xc87,284,3};
static const struct entry native_g={"Gisburne",0x1b01,0xc87,284,3};
static const struct entry assets[]={
    {"!Boot",0x2a01,0xfeb,135,3}, {"!Run",0x2a02,0xfeb,85,3},
    {"!Sprites",0x2b01,0xff9,612,3}, {"Manifest",0x2b02,0xffd,PL_MANIFEST_BYTES,3},
    {"Reader",0x2c00,0xff8,0,3}
};
static unsigned file_size(const struct entry *e,unsigned rev){
    return e->bytes ? e->bytes : rev==3 ? 6116 : 6636;
}
static bool matches(const uint8_t *p,const struct entry *e,unsigned rev){
    size_t n=strlen(e->name);
    return !memcmp(p,e->name,n) && p[n]==13 &&
        (get32(p+10)>>8)==(0xfff000|e->type) &&
        get32(p+18)==file_size(e,rev) && get32(p+22)==(e->address|(e->attr<<24));
}
static void entry_write(uint8_t *p,const struct entry *e,unsigned rev,const uint8_t *stamp){
    size_t n=strlen(e->name);
    memset(p,0,ENTRY);
    memcpy(p,e->name,n);
    p[n]=13;
    // Reuse the native disc timestamp when the RTC is not yet available.
    put32(p+10,0xfff00000|(e->type<<8)|stamp[10]);
    memcpy(p+14,stamp+14,4);
    put32(p+18,file_size(e,rev));
    put32(p+22,e->address|(e->attr<<24));
}
static bool root_valid(const uint8_t *p,bool installed){
    return directory(p+ROOT,installed?8:7) &&
        pl_hash_matches(p+0x805,3*ENTRY,root_first) &&
        matches(p+0x853,&native_g,0) && matches(p+0x86d,&native_j,0) &&
        pl_hash_matches(p+0x887,2*ENTRY,root_last) &&
        pl_hash_matches(p+0xfd8,34,root_tail) &&
        (!installed || matches(p+0x8bb,&folder,0));
}
bool pl_check_folder(const uint8_t *d){
    if(!d)return false;
    bool two=d[5+2*ENTRY]!=0;
    return child_dir(d,"PilotLog",0x203,two?3:2) && matches(d+5,&app,0) &&
        (!two || matches(d+5+ENTRY,&gisburne,0)) &&
        matches(d+5+(two?2:1)*ENTRY,&jameson,0);
}
static const unsigned parts[4]={0x6c000,0x6c400,0x6c800,READER};
static bool app_valid(const uint8_t *p,unsigned rev){
    const uint8_t *d=p+APPDIR,*m=p+MANIFEST;
    if(!child_dir(d,"!PilotLog",0x2700,5) || !pl_manifest_known(m) || get32(m+8)!=rev)return false;
    for(unsigned i=0;i<5;i++)if(!matches(d+5+i*ENTRY,&assets[i],rev))return false;
    for(unsigned i=0;i<4;i++){
        unsigned n=get32(m+24+44*i);
        if(n!=file_size(&assets[i==3?4:i],rev) ||
           !pl_hash_matches(p+parts[i],n,m+28+44*i))return false;
    }
    return true;
}
static bool recognised(const uint8_t *p,unsigned rev){
    return map_valid(p,rev) && root_valid(p,rev!=0) &&
        pl_hash_matches(p+0x1000,0x5b800-0x1000,files_before) &&
        pl_hash_matches(p+0x5c000,LOGDIR-0x5c000,files_after) &&
        (!rev || (pl_check_folder(p+LOGDIR) && app_valid(p,rev)));
}
// The approved map and directory entries fix every extent, including the
// optional sibling. files_before includes the entire Elite CRC32 fingerprint
// range at 0x1000..0x48bff. Only the native saves and log contents may change
// independently of the layout. Recheck the image even if it has not remounted.
static bool outside_image(const uint8_t *p, const uint32_t *out){
    uintptr_t a=(uintptr_t)p, b=(uintptr_t)out;
    return b<a ? a-b>=sizeof *out : b-a>=PL_ADF_BYTES;
}
bool pl_resolve(const uint8_t *image, size_t size,
                uint32_t *native_offset, uint32_t *log_offset){
    if(!image || size!=PL_ADF_BYTES || !native_offset || !log_offset ||
       native_offset==log_offset || !outside_image(image,native_offset) ||
       !outside_image(image,log_offset) || !recognised(image,4))return false;
    *native_offset=NATIVE;
    *log_offset=LOG;
    return true;
}

uint32_t pl_crc32(const uint8_t *data, size_t size){
    uint32_t crc=UINT32_MAX;
    while(size--){
        crc^=*data++;
        for(unsigned i=0;i<8;i++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);
    }
    return ~crc;
}

bool pl_record_blank(const uint8_t *p){
    if(!p || memcmp(p,"NEW1Jameson",11))return false;
    for(unsigned i=11;i<SECTOR;i++)if(p[i])return false;
    return true;
}

bool pl_record_valid(const uint8_t *p){
    // Byte offsets match Reader 4. Never overlay a host struct on wire bytes.
    enum { RECENT=288, COUNT=842, GAP=843, SYSTEM=848, PREFS=852, ROLE=853,
           FAST=854, TUNE=855, VOLUME=856, BOOST=857, QUICK=858,
           GALAXY=859, CHARTS=860, CRC=1020 };
    static const char leaf[12]="Jameson";
    if(!p || memcmp(p,"PLG",3) || (p[3]!='1' && p[3]!='2') ||
       memcmp(p+4,leaf,sizeof leaf) || p[COUNT]>20 || p[GAP]>8 ||
       get32(p+SYSTEM)>256 || p[PREFS]!=1 || p[ROLE]>3 || p[FAST]>1 ||
       p[TUNE]>2 || p[VOLUME]>100 || p[BOOST]>1 || p[QUICK]>1)return false;
    // PLG1 implies galaxy 1. Unused history and spare bytes are opaque.
    bool galaxy_aware=p[3]=='2';
    if(galaxy_aware && (!p[GALAXY] || p[GALAXY]>8))return false;
    for(unsigned i=0;i<p[COUNT];i++){
        unsigned system=p[RECENT+2*i]+256u*p[RECENT+2*i+1];
        if(!system || system>256 ||
           (galaxy_aware && (!p[CHARTS+i] || p[CHARTS+i]>8)))return false;
    }
    return pl_crc32(p,CRC)==get32(p+CRC);
}
enum pl_result pl_prepare(const uint8_t *src,uint8_t *dst,size_t bytes,
                          const struct pl_package *pkg,bool *fresh){
    if(!fresh)return PL_SKIP;
    *fresh=false;
    if(!src || !dst || !pkg || bytes!=PL_ADF_BYTES ||
       ((uintptr_t)src<(uintptr_t)dst ? (uintptr_t)dst-(uintptr_t)src :
                                         (uintptr_t)src-(uintptr_t)dst)<bytes)return PL_SKIP;
    unsigned rev=pkg->revision;
    if((rev!=3 && rev!=4) || !pl_manifest_known(pkg->manifest) ||
       get32(pkg->manifest+8)!=rev)return PL_BAD_PACKAGE;
    for(unsigned i=0;i<4;i++)
        if(!pkg->part[i] || pkg->length[i]!=file_size(&assets[i==3?4:i],rev))return PL_BAD_PACKAGE;

    unsigned old=src[0x8bb]?get32(src+MANIFEST+8):0;
    if((src[0x8bb] && old!=3 && old!=4) || !recognised(src,old))return PL_SKIP;
    if(old>rev)return PL_DOWNGRADE;
    bool initial=pl_hash_matches(src+NATIVE,284,stock_jameson) && (!old||pl_record_blank(src+LOG));
    if(old==rev){
        if(memcmp(src+MANIFEST,pkg->manifest,PL_MANIFEST_BYTES))return PL_SKIP;
        *fresh=initial;
        return PL_CURRENT;
    }
    memcpy(dst,src,bytes);
    allocate(dst,rev);
    const uint8_t *stamp=src+0x86d;
    if(!old){
        entry_write(dst+0x8bb,&folder,rev,stamp);
        finish_dir(dst+ROOT,8);
        new_dir(dst+LOGDIR,"PilotLog",0x203,2);
        entry_write(dst+LOGDIR+5,&app,rev,stamp);
        entry_write(dst+LOGDIR+5+ENTRY,&jameson,rev,stamp);
        finish_dir(dst+LOGDIR,2);
        memset(dst+LOG,0,SECTOR);
        memcpy(dst+LOG,"NEW1Jameson",11);
    }
    if(!old)new_dir(dst+APPDIR,"!PilotLog",0x2700,5);
    for(unsigned i=0;i<5;i++)entry_write(dst+APPDIR+5+i*ENTRY,&assets[i],rev,stamp);
    finish_dir(dst+APPDIR,5);
    for(unsigned i=0;i<4;i++)memcpy(dst+parts[i],pkg->part[i],pkg->length[i]);
    memcpy(dst+MANIFEST,pkg->manifest,PL_MANIFEST_BYTES);

    // Re-parse the candidate and explicitly protect all native files,
    // including both commanders, plus every existing log and sibling entry.
    if(!recognised(dst,rev) || memcmp(dst+0x805,src+0x805,7*ENTRY) ||
       memcmp(dst+0x1000,src+0x1000,LOGDIR-0x1000) ||
       (old && memcmp(dst+ROOT,src+ROOT,APPDIR-ROOT)) ||
       memcmp(dst+READER+pkg->length[3],src+READER+pkg->length[3],
              PL_ADF_BYTES-READER-pkg->length[3]))return PL_SKIP;
    *fresh=initial;
    return old?PL_UPGRADE:PL_INSTALL;
}
