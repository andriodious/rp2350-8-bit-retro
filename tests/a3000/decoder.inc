// Compare the complete CPU, including saved register banks and exceptions.
// Synthetic ROM is installed before the user-supplied image is loaded.
static void decoder_case(unsigned n){
    Arm ref=cpu,fast=cpu;
    Bus before=bus;
    execute_v3(&ref,n);
    unsigned reads=bus.romreads,logical=bus.logical,rreads=bus.ramreads;
    bus=before;
    execute(&fast,n);
    assert(!memcmp(&fast,&ref,sizeof ref));
    assert(bus.romreads==reads && bus.logical==logical && bus.ramreads==rreads);
}
static void decoder_test(void){
    static const u32 ops[]={
        0xe1a0e00f,0x21a0a00f,0xe33ff003,0xe33ff3c2,0xe33ef000,
        0xe3def201,0x339ef201,0xe35f0000,0xef020026,0x0f000000,
        0xe1844116,0xe1844136,0xe13b020c,0xe13b0f8c,
        0xe89a9400,0xe8bd8003,0xe8fd8003,0xe8b0000e
    };
    static const unsigned shifts[]={0,1,31,32,33,63,255,256};
    for(unsigned i=0;i<sizeof ops/sizeof *ops;i++)rom[i]=ops[i];
    rom[256]=0x01234567;rom[257]=0xfedcba98;rom[258]=0xb8020081;
    rom[32]=0xe4912004;rom[33]=0xe4d12001;rom[34]=0xe5d12003;
    rom[35]=0xeafffffb; // Loop to word 32.
    rom[36]=0x1afffffe; // Conditional branch to self.
    static const u32 records[]={0xe25aa02c,0x249be02c,0x2131000e,0x8afffffb};
    static const u32 links[]={0xe15c0002,0x0a000008,0xe79c4001,0xe08cc004,0xe15c000a,0xbafffff9};
    static const u32 bytes[]={0xe4d10001,0xe350007f,0x1150000e,0x82833001,0x8afffffa};
    memcpy(rom+0xc2620/4,records,sizeof records);
    memcpy(rom+0x8018/4,links,sizeof links);
    memcpy(rom+0x29aac/4,bytes,sizeof bytes);
    rom[64]=0xe92d4000;rom[65]=0xe8bd4000;rom[66]=0xe8bd8000;
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=bus.desktop_idle=1;bus.overlay=0;bus.shift=15;bus.map[0]=0;
    bus.vid[56]=0xe000007a;
    for(unsigned i=0;i<sizeof ops/sizeof *ops;i++){
        for(unsigned m=0;m<4;m++)for(unsigned f=0;f<16;f++){
            cpu.psr=(f<<28)|m|(f&1?IRQMASK:0)|(f&2?FIQMASK:0);
            for(unsigned j=0;j<15;j++)cpu.r[j]=(j+1)*0x9e3779b9u+f;
            cpu.r[15]=HIGH+4*i;cpu.r[14]=0xd0008800u+(f&3);
            cpu.r[6]=shifts[f&7];
            cpu.r[0]=cpu.r[10]=cpu.r[13]=HIGH+1024+(f&3);
            decoder_case(1);
        }
    }
    // IRQ/FIQ are initially masked. TEQP changes the masks and must
    // take the exception before executing the following instruction.
    for(unsigned k=0;k<2;k++){
        cpu.r[15]=HIGH+8;cpu.psr=IRQMASK|FIQMASK|3;
        cpu.pending=k?IRQMASK:FIQMASK;
        decoder_case(2);
    }
    cpu.pending=0;
    cpu.r[15]=HIGH+14*4;
    cpu.r[10]=HIGH+4092;decoder_case(1);
    cpu.r[10]=HIGH+ROM_SIZE-4;decoder_case(1);
    cpu.r[10]=0x038e663c;bus.virtual_floppy=1;decoder_case(1);
    bus.direct_page[0]=ram;
    for(unsigned j=0;j<8;j++)ram[32+j]=0x76543210u+j*0x01010101u;
    for(unsigned j=0;j<4;j++)for(unsigned n=1;n<=12;n++){
        cpu.r[1]=128+j;cpu.r[15]=HIGH+128;cpu.psr=3;
        decoder_case(n);
    }
    for(unsigned j=0;j<2;j++){
        cpu.r[15]=HIGH+144;cpu.psr=3|(j?0x40000000u:0);
        decoder_case(j?1:5);
    }
    memset(ram+32,0,8*sizeof *ram);
    bus.search_ok=1;
    for(unsigned k=0;k<4;k++){
        cpu.psr=3;cpu.r[13]=516+k;cpu.r[14]=0x12345678;cpu.r[15]=HIGH+256;
        ram[128]=0;
        execute(&cpu,1);
        assert(ram[128]==0x12345678 && cpu.r[13]==512+k);
        decoder_case(1);cpu.r[15]+=4;decoder_case(1);
        ram[128]=0;
        for(unsigned n=1;n<=12;n++){
            cpu.psr=3;cpu.r[15]=HIGH+0xc2620;
            cpu.r[10]=k==0?43:88;cpu.r[11]=512+k;cpu.r[1]=k==1?0:1;
            decoder_case(n);
            cpu.r[15]=HIGH+0x8018;cpu.r[1]=0;cpu.r[12]=512;
            cpu.r[2]=k==0?512:1024;cpu.r[10]=k==1?516:520;
            ram[128]=4;ram[129]=4;decoder_case(n);
            cpu.r[15]=HIGH+0x29aac;cpu.r[1]=512;cpu.r[14]=31;cpu.r[3]=~0u;
            ram[128]=k==0?127:k==1?31:k==2?0x7f41:0x4241;
            decoder_case(n);ram[128]=ram[129]=0;
        }
    }
    memset(rom,0,sizeof rom);
    puts("ARM2 decode, status banks, pending exceptions and vector loads passed");
}
