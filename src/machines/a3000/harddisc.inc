// SPDX-License-Identifier: GPL-3.0-only
// RISC OS 3.11 FileCore, drive 4. Only raw 512-byte-sector images.
static HDReader hd_reader;
static HDWriter hd_writer;
unsigned hd_reads,hd_writes,hd_errors,hd_recoveries;
bool hd_writable(void){return hd_writer!=NULL;}
void hd_set_writer(HDWriter writer){hd_writer=hd_reader?writer:NULL;}
static u32 hd_limit;
static uint8_t hd_buf[512] __attribute__((aligned(4)));
static uint8_t hd_checksum(void){
    unsigned sum=0;
    for(int i=510;i>=0;i--)sum=(sum&255)+(sum>>8)+hd_buf[i];
    return (sum&255)+(sum>>8);
}
bool hd_attach(HDReader read_at,u32 bytes){
    hd_reader=NULL;hd_writer=NULL;hd_limit=0;
    if(!read_at || bytes<4096 || bytes>0x20000000 || (bytes&511) ||
       !read_at(3072,hd_buf,512))return false;
    uint8_t *dr=hd_buf+448;
    u32 size;memcpy(&size,dr+16,4);
    if(hd_checksum()!=hd_buf[511] || dr[0]!=9 || !dr[1] ||
       !dr[2] || !dr[9] || size<4096 || size>bytes || (size&511))return false;
    hd_limit=size;hd_reader=read_at;return true;
}
static bool hd_read(Arm*c,u32 dest,u32 offset,u32 len){
    if(!hd_reader || offset>hd_limit || len>hd_limit-offset)return false;
    while(len){
        unsigned n=len>512?512:len;
        if(!hd_reader(offset,hd_buf,n))return false;
        if(!put(c,dest,hd_buf,n))return false;
        offset+=n;dest+=n;len-=n;
    }
    return true;
}

uint32_t hd_capacity(void){return hd_limit;}
