// FileCore DiscOp. Validate the entire request before modifying the PSRAM
// image, including both copies of the E-format map in a scatter write.
unsigned drive_writes,commander_seq,jameson_file,jameson_reads;
static unsigned save_start;
static bool saving,record_written,catalogued;
void commander_begin(bool on){
    saving=on;save_start=drive_writes;record_written=catalogued=false;
#ifdef A3000_LIVE_LOG
    pl_live_window(on);
#endif
}
bool drive_writable(void){return writable!=NULL;}
bool drive_saving(void){return saving&&!catalogued;}
bool drive_commander_pending(void){return saving&&catalogued&&drive_writes!=save_start;}
void drive_committed(void){
    if(drive_commander_pending()){
        commander_seq++;
#ifdef A3000_LIVE_LOG
        pl_live_verified();
#endif
        commander_begin(false);
    }
}
static bool range_ok(Arm *c,u32 a,u32 n,bool writing_guest){
    if(a>=0x2000000 || n>0x2000000-a)return false;
    while(n){
        if(!bus_ptr(c,a,writing_guest))return false;
        unsigned chunk=4096-(a&4095);if(chunk>n)chunk=n;
        a+=chunk;n-=chunk;
    }
    return true;
}
static void from_guest(Arm *c,uint8_t *dst,u32 a,u32 n){
    while(n){
        volatile u32 *p=bus_ptr(c,a,false);
        if(!(a&3)&&n>=4){
            u32 x=*p;memcpy(dst,&x,4);dst+=4;a+=4;n-=4;
        }else{*dst++=(uint8_t)(*p>>(8*(a&3)));a++;n--;}
    }
}
static bool adf_io(Arm *c,bool write){
    u32 *r=c->r,at=r[2],n=r[4],addr=r[3];
    bool hard=hd_reader && (at>>29)==4;
    if(hard){
        at&=0x1fffffff;
        if((write&&!hd_writer)||at>hd_limit||n>hd_limit-at)return false;
    }else if(!disc||at>819200||n>819200-at||(write&&!writable))return false;
    if(!n)return true;
    // A scatter vector is an array of aligned logical address/length pairs.
    // Cache checked spans so a read cannot rewrite its own pending descriptors.
    typedef struct {u32 a,len;} DiscSpan;
#if BT_MOUSE_BLE
    // ADF payloads end below this scratch area, as does guest-visible RAM.
    _Static_assert(sizeof(DiscSpan)*256<=ARC_SPAN_BYTES,"scatter list storage");
    DiscSpan *spans=(DiscSpan *)(board_psram()+ARC_SPAN_OFFSET);
#elif defined(A3000_LIVE_LOG) && defined(__ARM_ARCH_8M_MAIN__)
    _Static_assert(256*sizeof(DiscSpan)<=4096,"scatter workspace");
    DiscSpan *const spans=(DiscSpan *)(APP_ARC_STAGE-4096u);
#else
    static DiscSpan spans[256];
#endif
    unsigned count=0;
    for(unsigned left=n;left;){
        if(count>=256)return false;
        u32 a=addr,len=left;
        if(r[1]&32){
            if((addr&3)||!range_ok(c,addr,8,false))return false;
            a=*bus_ptr(c,addr,false);len=*bus_ptr(c,addr+4,false);addr+=8;
            if(!len)return false;
            if(len>left)len=left;
        }
        if(!range_ok(c,a,len,!write))return false;
        spans[count].a=a;spans[count++].len=len;left-=len;
    }
    uint8_t *dst=write&&!hard?writable+at:NULL;
#ifdef A3000_LIVE_LOG
    if(write && !hard && shadow_active){
        dst=pl_shadow_write(at,n);
        if(!dst)return false;
    }
#endif
    for(unsigned i=0;i<count;i++){
        unsigned size=spans[i].len;
        if(hard && write){
            // All spans are validated. Do not touch the floppy or PilotLog shadow.
            for(unsigned done=0;done<size;){
                unsigned pos=at+done,chunk=512-(pos&511);
                if(chunk>size-done)chunk=size-done;
                from_guest(c,hd_buf,spans[i].a+done,chunk);
                if(!hd_writer(pos,hd_buf,chunk,i+1==count && done+chunk==size)){
                    hd_writer=NULL; // A failed transfer needs a fresh boot.
                    return false;
                }
                done+=chunk;
            }
        }else if(write){from_guest(c,dst,spans[i].a,size);dst+=size;}
        else if(!(hard?hd_read(c,spans[i].a,at,size):media_read(c,spans[i].a,at,size)))return false;
        at+=size;
    }
    if(hard){
        at|=0x80000000u;
        if(write)hd_writes++;else hd_reads++;
    }
    else if(!write){
        drive_reads++;
        if(jameson_file && r[2]==0x5bc00 && n>=284)jameson_reads++;
    }
#ifdef A3000_LIVE_LOG
    else if(!shadow_active)
#else
    else
#endif
    {
        drive_writes++;
        if(saving && r[2]==0x5bc00 && n==284)record_written=true;
        if(saving && record_written && r[2]==0x800 && n==2048)catalogued=true;
#ifdef A3000_LIVE_LOG
        pl_live_changed(r[2],n);
#endif
    }
    r[2]=at;r[3]=(r[1]&32)?addr:r[3]+n;r[4]=0;return true;
}
