// FileCore DiscOp. Validate the entire request before modifying the PSRAM
// image, including both copies of the E-format map in a scatter write.
static uint8_t *writable;
unsigned drive_writes,commander_seq,jameson_file,jameson_reads;
static unsigned save_start;
static bool saving,record_written,catalogued;
void commander_begin(bool on){
    saving=on;save_start=drive_writes;record_written=catalogued=false;
}
bool drive_writable(void){return writable!=NULL;}
bool drive_saving(void){return saving&&!catalogued;}
void drive_committed(void){
    if(saving&&catalogued&&drive_writes!=save_start){commander_seq++;commander_begin(false);}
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
    if(!disc||at>819200||n>819200-at||(write&&!writable))return false;
    if(!n)return true;
    // A scatter vector is an array of aligned logical address/length pairs.
    // Cache checked spans so a read cannot rewrite its own pending descriptors.
    static struct {u32 a,len;} spans[256];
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
    for(unsigned i=0;i<count;i++){
        unsigned size=spans[i].len;
        if(write)from_guest(c,writable+at,spans[i].a,size);
        else if(!put(c,spans[i].a,disc+at,size))return false;
        at+=size;
    }
    if(write){
        drive_writes++;
        if(saving && r[2]==0x5bc00 && n==284)record_written=true;
        if(saving && record_written && r[2]==0x800 && n==2048)catalogued=true;
    }else{
        drive_reads++;
        if(jameson_file && r[2]==0x5bc00 && n>=284)jameson_reads++;
    }
    r[2]=at;r[3]=(r[1]&32)?addr:r[3]+n;r[4]=0;return true;
}
