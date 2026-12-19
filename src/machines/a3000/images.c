// SPDX-License-Identifier: GPL-3.0-only
#include "images.h"
#include <string.h>
static bool read_at(Image*d,uint32_t pos,void*dst,unsigned len){
    UINT got=0;
    return f_lseek(&d->file,pos)==FR_OK && f_tell(&d->file)==pos &&
           f_read(&d->file,dst,len,&got)==FR_OK && got==len;
}
static uint32_t le32(const uint8_t*p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
// Probe a FileCore boot block at logical byte 0xC00. Restrict this
// prototype to small RISC OS 3 discs with a 32-bit size in the disc record.
static bool hard(Image*d,unsigned skip){
    uint8_t block[512];
    if(f_size(&d->file)<skip+0xe00 || !read_at(d,skip+0xc00,block,sizeof block))return false;
    unsigned sum=0;
    for(int i=510;i>=0;i--)sum=(sum&255)+(sum>>8)+block[i];
    if((sum&255)!=block[511])return false;
    const uint8_t*r=block+0x1c0;
    if(r[0]<8||r[0]>10||!r[1]||!r[2])return false;
    unsigned bytes=1u<<r[0];
    uint32_t n=le32(r+16);
    if(n<0xe00||n>f_size(&d->file)-skip||n%bytes)return false;
    d->offset=skip;d->sectors=n/bytes;d->bytes=bytes;d->heads=r[2];d->spt=r[1];
    return true;
}
void image_close(Image*d){
    if(d->file.obj.fs)f_close(&d->file);
    memset(d,0,sizeof *d);
}
bool image_open(Image*d,const char*path,bool floppy){
    memset(d,0,sizeof *d);
    if(f_open(&d->file,path,FA_READ)!=FR_OK)return false;
    if(floppy && f_size(&d->file)==819200){
        d->sectors=800;d->bytes=1024;d->heads=2;d->spt=5;
        return true;
    }
    if(!floppy && (hard(d,0)||hard(d,512)))return true;
    image_close(d);return false;
}
bool image_read(Image*d,uint32_t lba,void*dst,unsigned bytes){
    if(!dst||lba>=d->sectors||bytes!=d->bytes)return false;
    return read_at(d,d->offset+lba*bytes,dst,bytes);
}
