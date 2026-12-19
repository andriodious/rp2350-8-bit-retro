// SPDX-License-Identifier: GPL-3.0-only
// Execute the generated instructions on a Cortex-M33, with no ROM or ADF.
#include <stdint.h>
#include <string.h>
#include "bus.h"
static inline u32 ror(u32 x,unsigned n){return (x>>(n&31))|(x<<((-n)&31));}
#include "indexed.inc"

static Bus bus;
static u32 seed=17;
static u32 random_word(void){return seed=1664525*seed+1013904223;}
static void host(int fn,const void *arg){
    register int r0 asm("r0")=fn;
    register const void *r1 asm("r1")=arg;
    asm volatile("bkpt 0xab":"+r"(r0):"r"(r1):"memory");
}
#define CHECK(x) do{if(!(x)){host(4,"FAIL " #x "\n");host(24,(void*)0x20023);}}while(0)
void start(void);
__attribute__((section(".vectors"))) const uintptr_t vectors[]={0x103ff000,(uintptr_t)start};
void start(void){
    Bus *b=&bus;
    b->ram=(volatile u32*)0x28000000;
    b->shift=15;
    for(unsigned i=0;i<64;i++){
        b->map[i]=i;b->texture_page[i]=i+1;b->direct_page[i]=b->ram+(i<<13);
    }
    volatile u32 *v=b->ram+0x80000/4;
    const u32 ops[]={0xe1a08c24,0xe1a09c25,0xe0888409,0xe79ca108,0xe00d8a24,
        0xe00d9a25,0xe0888209,0xe7da8008,0xe04442c6,0xe04552c7};
    for(unsigned i=0;i<65536;i++)b->ram[i]=0x100000+(random_word()&0x7ffff);
    for(unsigned i=0x100000/4;i<RAM_SIZE/4;i++)b->ram[i]=random_word();
    for(unsigned i=0;i<16;i++)for(unsigned j=0;j<10;j++)v[i*11+j]=ops[j];
    u32 r[16],ref[16];
    ThumbIndex run=(ThumbIndex)((uintptr_t)translated|1u);
    for(unsigned t=0;t<512;t++){
        for(unsigned i=0;i<16;i++){
            unsigned d=(t+i)&3,s=((t>>2)+i*7)&31;
            v[11*i+10]=s?0xe0800008|(d<<16)|(d<<12)|(s<<7):0xe1a00008|(d<<12);
            r[i]=random_word();
        }
        r[12]=0;r[13]=15;
        u32 initial[16];memcpy(initial,r,sizeof r);
        memcpy(ref,r,sizeof r);
        CHECK(indexed_decode(b,v) && b->translated_ok);
        // Exercise both instruction layouts at every slice boundary.
        if(t&1){CHECK(emit_index(b,true));streaming=true;}
        // Every start and end, including an incomplete final pixel.
        // The full block immediately afterwards checks patch restoration.
        if(t<8)for(unsigned start=0;start<16;start++){
            for(unsigned len=1;len<=176-11*start;len++){
                u32 slow[16],fast[16];
                memcpy(fast,r,sizeof fast);memcpy(slow,r,sizeof slow);
                for(unsigned j=0;j<len;j+=11){
                    unsigned n=len-j<11?len-j:11;
                    CHECK(indexed_edge(b,slow,start+j/11,0,n)==n);
                }
                CHECK(indexed_run(b,fast,b->code_first+44*start,len)==len);
                CHECK(!memcmp(slow,fast,sizeof fast));
            }
        }
        bool crossing=false;
        for(unsigned i=0;i<16;i++){
            CHECK(indexed_edge(b,ref,i,0,11)==11);
            crossing|=(ref[10]&32767)>0x7f00;
        }
        bool expected=streaming || !crossing;
        CHECK(run(r,(volatile u32 *)single_tile,b->direct_page,group_entry[0])==expected);
        CHECK(!memcmp(expected?ref:initial,r,sizeof r));
        unsigned before=b->thumb_steps;
        CHECK(indexed_run(b,initial,b->code_first,176)==176);
        CHECK(b->thumb_steps==before+(expected?176:0) && !memcmp(ref,initial,sizeof ref));
        code_write(b,b->code_end-4,4);
        CHECK(!b->code_end);
    }
    // Consecutive pixels share a tile. A later call must observe a
    // changed table entry even when the first index is unchanged.
    memset(r,0,sizeof r);r[13]=15;
    CHECK(indexed_decode(b,v) && b->translated_ok);
    for(unsigned i=0;i<2;i++){
        b->ram[0]=0x100000+256*i;
        b->ram[b->ram[0]/4]=0x20+i;
        memcpy(ref,r,sizeof r);
        for(unsigned j=0;j<16;j++)CHECK(indexed_edge(b,ref,j,0,11)==11);
        CHECK(run(r,(volatile u32 *)single_tile,b->direct_page,group_entry[0]) && !memcmp(ref,r,sizeof r));
        CHECK(r[8]==0x20+i);
    }
    // A stable stride must switch templates in either direction. A single
    // contrary span must not change the current code or packing layout.
    for(unsigned direction=0;direction<2;direction++){
        for(unsigned j=0;j<32;j++){
            memset(r,0,sizeof r);r[13]=15;r[6]=direction?0:0xe0000000;
            for(unsigned i=0;i<16;i++)b->ram[i]=0x100000;
            memcpy(ref,r,sizeof r);
            for(unsigned i=0;i<16;i++)CHECK(indexed_edge(b,ref,i,0,11)==11);
            CHECK(fast_index(r,b,0) && !memcmp(ref,r,sizeof r));
            CHECK(streaming==(direction^(j==31)));
        }
    }
    for(unsigned mode=0;mode<2;mode++){
        b->texture_page[0]=1;b->direct_page[0]=b->ram;
        b->texture_page[33]=34;b->direct_page[33]=b->ram+(33<<13);
        CHECK(emit_index(b,mode));streaming=mode;
        // One tile straddles two non-contiguous physical pages. Step one
        // byte at a time so the second half uses a different translation.
        memset(r,0,sizeof r);
        r[6]=0xfe000000;r[13]=15;
        b->ram[0]=0x107ff8;
        b->map[33]=45;b->texture_page[33]=46;b->direct_page[33]=b->ram+(45<<13);
        b->ram[0x168004/4]=0xaabbccdd;
        memcpy(ref,r,sizeof r);
        for(unsigned j=0;j<16;j++)CHECK(indexed_edge(b,ref,j,0,11)==11);
        u32 original[16];memcpy(original,r,sizeof r);
        b->texture_page[33]=0;b->direct_page[33]=NULL;
        CHECK(!run(r,(volatile u32 *)single_tile,b->direct_page,group_entry[0]) && !memcmp(r,original,sizeof r));
        b->texture_page[33]=46;b->direct_page[33]=b->ram+(45<<13);
        CHECK(run(r,(volatile u32 *)single_tile,b->direct_page,group_entry[0])==mode);
        if(!mode){
            CHECK(!memcmp(original,r,sizeof r));
            CHECK(indexed_run(b,r,b->code_first,176)==176);
        }
        CHECK(!memcmp(ref,r,sizeof r));
        CHECK(r[8]==0xaa && r[10]==0x107ff8);
        b->map[33]=33;b->texture_page[33]=34;b->direct_page[33]=b->ram+(33<<13);
        // Force misses on the final group. No register may be committed.
        memset(r,0,sizeof r);
        r[6]=0xe0000000;r[13]=15;
        for(unsigned i=0;i<16;i++)b->ram[i]=0x100000;
        memcpy(ref,r,sizeof r);
        CHECK(indexed_decode(b,v));
        CHECK(emit_index(b,mode));streaming=mode;
        // A late translation miss must leave both guest registers and
        // the next group's original instruction intact.
        b->ram[12]=0x02000000;
        uint16_t *stop=(uint16_t *)(group_entry[13]&~1u),saved=*stop;
        CHECK(!partial_run(r,b,0,13) && *stop==saved && !memcmp(ref,r,sizeof r));
        b->ram[12]=0x100000;
        b->ram[15]=0x02000000;
        CHECK(!run(r,(volatile u32 *)single_tile,b->direct_page,group_entry[0]) && !memcmp(ref,r,sizeof r));
        b->ram[15]=0x108000;b->texture_page[33]=0;b->direct_page[33]=NULL;
        CHECK(!run(r,(volatile u32 *)single_tile,b->direct_page,group_entry[0]) && !memcmp(ref,r,sizeof r));
        b->texture_page[0]=0;b->direct_page[0]=NULL;
        CHECK(!run(r,(volatile u32 *)single_tile,b->direct_page,group_entry[0]) && !memcmp(ref,r,sizeof r));
    }
    // Force positive and negative movement, a top-byte wrap, and a
    // tile change at the last pixel. Check every group entry.
    b->texture_page[0]=1;b->direct_page[0]=b->ram;
    b->texture_page[33]=34;b->direct_page[33]=b->ram+(33<<13);
    CHECK(emit_index(b,false));streaming=false;contrary=0;
    for(unsigned i=0;i<65536;i++)b->ram[i]=0x100000+256*(i&255);
    for(unsigned i=0;i<2;i++)for(unsigned j=0;j<4;j++){
        unsigned x=(u32[]){0x00fffff0,0x00fffff1,0x0000000f,0xfffffff1}[j];
        for(unsigned start=0;start<16;start++){
            memset(r,0,sizeof r);r[4]=x;r[6]=i?32:-32;r[13]=15;
            memcpy(ref,r,sizeof r);
            for(unsigned k=start;k<16;k++)CHECK(indexed_edge(b,ref,k,0,11)==11);
            CHECK(fast_index(r,b,start) && !memcmp(ref,r,sizeof r));
        }
    }
    // A readable but protected page may populate the read-only byte
    // translation cache. Never grant a writable direct mapping for it.
    b->map[0]=0;b->perms[0]=1;b->direct_page[0]=NULL;
    CHECK(texture_refill(b,0)==1 && !b->direct_page[0]);
    b->perms[0]=2;b->texture_page[0]=0;
    CHECK(!texture_refill(b,0) && !b->direct_page[0]);
    b->perms[0]=0;
    CHECK(texture_refill(b,0)==1 && b->direct_page[0]==b->ram);
    v[15*11+10]=0xe1a0f008;
    CHECK(indexed_decode(b,v) && !b->translated_ok);
    host(4,"Thumb-2 translation, register packing, invalidation and side exits passed\n");
    host(24,(void*)0x20026);
}
