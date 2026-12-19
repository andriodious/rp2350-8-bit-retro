// Compare all service-slice lengths against the single-step ARM2 reference.
// The fixture uses the user's ROM, with all data writes in replay_run's
// saved range. Reset the bus before booting the real desktop.
static void desktop_slices(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    if(!bus.line_ok || !bus.search_ok)return;
    bus.live=bus.desktop_idle=1;bus.overlay=0;bus.shift=15;bus.map[0]=0;
    bus.vid[56]=0xe000007a;bus.reg[0]=0x2000;bus.reg[3]=0x5000;
    // Check all timer poll prefixes against the ARM2 interpreter including
    // the write-only boundary, final decrement and the partial next latch.
    for(unsigned j=0;j<8;j++)for(unsigned n=1;n<=64;n++){
        Arm start={0};start.psr=0xb0000003u;start.r[2]=0x03200000;
        start.r[0]=j&1?1:6;start.r[1]=j&2?0x56:0x55;
        start.r[15]=HIGH+0x234a4;
        if((j&3)==1 && n>7)continue;
        bus.timer[0]=0x3456;bus.touches=j&4?11:20;bus.io=0x12345678;
        bus.ioc[64]=bus.ioc[68]=0;bus.ioread=bus.iowrite=0;
        Arm fast=start,slow=start;
        Bus before=bus;
        execute_v3(&slow,n);
        unsigned io=bus.io,rd=bus.ioread,wr=bus.iowrite,nt=bus.touches;
        unsigned a=bus.lastaddr,v=bus.lastval,lo=bus.ioc[64],hi=bus.ioc[68];
        bus=before;
        execute(&fast,n);
        assert(!memcmp(slow.r,fast.r,sizeof slow.r)&&slow.psr==fast.psr);
        assert(io==bus.io&&rd==bus.ioread&&wr==bus.iowrite&&nt==bus.touches);
        assert(a==bus.lastaddr&&v==bus.lastval&&lo==bus.ioc[64]&&hi==bus.ioc[68]);
        bus=before;
    }
    // Both ROM relocation directions, overlapping physical aliases,
    // user and supervisor, unaligned base, page split and screen fallback.
    bus.map[1]=0;
    for(unsigned back=0;back<2;back++)for(unsigned j=0;j<8;j++){
        cpu.psr=0xf0000000u|((j&1)?3u:0u);
        cpu.r[15]=HIGH+(back?0x1a3d7c:0x1a3e68);
        unsigned src=j==4?0xff8:0x1400;
        unsigned dst=j==0?0x1600:j==1?0x2000:j==2?0x8000+src+4:
            j==3?src-4:j==5?0x17fc:j==6?0x17fe:0x1600;
        cpu.r[back?1:0]=src+(back?320:0);
        cpu.r[back?8:5]=dst+(back?320:0);
        cpu.r[back?7:6]=src+(back?0:320);
        for(unsigned k=0;k<80;k++)ram[src/4+k]=0x80004000u+k;
        for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
        cpu.r[back?7:6]=src+(back?304:16);
        replay_run(cpu,4);
    }
    assert(bus.batched);
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=bus.desktop_idle=1;bus.overlay=0;bus.shift=15;bus.map[0]=0;
    bus.vid[56]=0xe000007a;bus.reg[0]=0x2000;bus.reg[3]=0x5000;
    cpu.psr=3;
    for(unsigned j=0;j<8;j++){
        cpu.r[0]=400;cpu.r[1]=0x1540;cpu.r[2]=j&1?-38u:202;
        cpu.r[3]=j&1?0:405;cpu.r[4]=j&1?75:0;
        cpu.r[5]=j&2?4:-4u;cpu.r[6]=-320u;cpu.r[7]=0x2800;
        cpu.r[8]=j&2?0xf0000000:15;cpu.r[9]=3;cpu.r[12]=0x1000;
        ram[0x10bc/4]=HIGH+0x17660;
        ram[0x11c8/4]=0xabaabb90;ram[0x11cc/4]=0x88b000ff;ram[0x154c/4]=8;
        cpu.r[15]=HIGH+0x19b94;
        for(unsigned n=1;n<=64;n++){
            ram[0x1540/4]=j&4?0:5;ram[0x1544/4]=0x22222222;ram[0x1548/4]=0xaaaaaaaa;
            replay_run(cpu,n);
        }
    }
    // Exercise carry out of both halves, preservation of incoming flags
    // at LDM and an unmapped refill after a successful pair load.
    for(unsigned j=0;j<4;j++){
        cpu.psr=0xf0000003u;
        cpu.r[12]=j&1?0x7c00:0x1000;
        ram[(cpu.r[12]+456)/4]=0x80000000;
        ram[(cpu.r[12]+460)/4]=0;
        for(unsigned n=1;n<=10;n++){
            ram[0x1540/4]=j&2?0x80000000u:0;
            ram[0x1544/4]=0x80000001;ram[0x1548/4]=0;
            replay_run(cpu,n);
        }
    }
    cpu.psr=3;cpu.r[12]=0x1000;
    assert(bus.batched);
    // Restart inside a dotted outline after a partial service slice.
    cpu.r[15]=HIGH+0x19c10;
    for(unsigned j=0;j<4;j++){
        cpu.r[5]=j&1?-4u:4;cpu.r[8]=j&2?0xf0000000:15;
        for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    }
    // Split before the pixel, decrement, error check or row update.
    static const unsigned starts[]={0x19bc0,0x19be4,0x19bec,0x19bf4};
    for(unsigned i=0;i<4;i++)for(unsigned k=0;k<4;k++){
        cpu.r[15]=HIGH+starts[i];cpu.r[0]=k?40:1;
        cpu.r[2]=k&1?-38u:202;cpu.r[6]=k&2?-320u:320;
        for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    }
    cpu.r[15]=HIGH+0x71a64;cpu.r[5]=0x100;cpu.r[6]=128;cpu.r[7]=0x300;
    cpu.r[0]=100;
    for(int j=0;j<8;j++)ram[64+j]=j&1?0x80000000u:0x400;
    ram[0x400/4]=0x100000;ram[0x4fc/4]=101;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    assert(bus.scansteps);
    // Exercise the decoded ALU and writeback cases with every NZCV input.
    for(unsigned j=0;j<16;j++){
        cpu.psr=(j<<28)|3;
        cpu.r[0]=j&1?0x80000000u:0xffffffffu;cpu.r[3]=0x80000000u;
        cpu.r[15]=HIGH+0x71b24;replay_run(cpu,1); // TST r3,r0
        cpu.r[15]=HIGH+0x30a6c;replay_run(cpu,1); // RSBCS with flags
        cpu.r[8]=(j&4?HIGH:0)+0x100+(j&3);
        cpu.r[15]=HIGH+0xfa158;replay_run(cpu,1); // LDR r6,[r8,#4]!
        cpu.r[9]=HIGH+0x100+(j&3);
        cpu.r[15]=HIGH+0xa6f4;replay_run(cpu,1); // LDR r11,[r9,#12]
    }
    cpu.psr=3;cpu.r[15]=HIGH+0x71a64;
    // Clip a rectangle with the mode disabled, accepted or rejected.
    // Check the conditional stack return and preserved NZCV at each cut.
    {
        Arm saved=cpu;
        for(unsigned j=0;j<8;j++){
            cpu.psr=(j&4)?0:3;
            cpu.r[12]=0x400;cpu.r[13]=0x1800;cpu.r[14]=HIGH+0x71a64;
            ram[0xca8/4]=(j&3)?2:1;
            for(unsigned i=0;i<4;i++)ram[0x42c/4+i]=i<2?2:100;
            cpu.r[6]=(j&3)==1?120:-10u;cpu.r[7]=(j&3)==2?101:0;
            cpu.r[8]=106;cpu.r[9]=98;cpu.r[15]=HIGH+0x6d884;
            for(unsigned n=1;n<=17;n++)replay_run(cpu,n);
        }
        cpu.psr=3;cpu.r[13]=0x1800;
        for(unsigned j=0;j<4;j++){
            cpu.r[1]=0x200;cpu.r[2]=0x208;cpu.r[12]=0x400;
            ram[0x200/4]=0x100;ram[0x500/4]=0x600;ram[0x60c/4]=0x80000700;
            ram[0x700/4]=j&1;cpu.r[0]=(j&2)?~0u:0;
            cpu.r[15]=HIGH+0x71b10;
            for(unsigned n=1;n<=10;n++)replay_run(cpu,n);
            cpu.r[15]=HIGH+0x30be8;cpu.r[1]=j;
            ram[0x450/4+j]=j?0:HIGH+0x30b14;
            for(unsigned n=1;n<=6;n++)replay_run(cpu,n);
            cpu.r[15]=HIGH+0xe5a4;cpu.r[0]=0x200;cpu.r[1]=0x500;
            for(unsigned n=1;n<=4;n++)replay_run(cpu,n);
            cpu.r[15]=HIGH+0x71a80;cpu.r[6]=1+j;
            for(unsigned n=1;n<=3;n++)replay_run(cpu,n);
        }
        cpu=saved;
    }
    // Empty slots including task-table wrap and the last decrement.
    for(unsigned j=0;j<16;j++)ram[64+j]=0x80000000u+j;
    cpu.r[12]=0x100-0x1480u;cpu.r[7]=0x140;
    for(unsigned j=0;j<2;j++){
        cpu.r[5]=j?0x140:0x100;cpu.r[6]=j?1:32;
        for(unsigned n=1;n<=(j?10:64);n++)replay_run(cpu,n);
    }
    // Relative list, null terminator, unsigned cutoff, unaligned fallback.
    cpu.r[15]=HIGH+0x7fd4;
    unsigned earlier=bus.batched;
    for(unsigned j=0;j<4;j++){
        cpu.r[1]=0x100+(j==3);cpu.r[11]=0;cpu.r[2]=j==2?3:32;
        for(unsigned k=0;k<8;k++)ram[64+k]=j==1?0:4;
        for(unsigned n=1;n<=(j?8:64);n++)replay_run(cpu,n);
    }
    assert(bus.batched>earlier);
    // Exercise both sides of a decode-line boundary, null and cutoff.
    cpu.r[15]=HIGH+0x7c78;cpu.r[2]=0x100;cpu.r[3]=10;
    for(unsigned j=0;j<3;j++){
        for(unsigned k=0;k<12;k++){
            ram[64+2*k]=j==1?0:8;
            ram[65+2*k]=j==2?10:9;
        }
        for(unsigned n=1;n<=(j?7:64);n++)replay_run(cpu,n);
    }
    // Ordered overlap, DEL, control characters, and a page boundary.
    cpu.r[15]=HIGH+0x29ae0;cpu.r[4]=31;
    for(unsigned j=0;j<5;j++){
        cpu.r[1]=j==1?0x101:j==4?0xffe:0x208;
        cpu.r[2]=0x100;
        memset(ram+64,65,32);
        if(j==2 || j==3)((uint8_t*)ram)[0x102]=j==2?127:31;
        unsigned before=bus.batched;
        for(unsigned n=1;n<=((j==2 || j==3)?18:64);n++)replay_run(cpu,n);
        if(!j)assert(bus.batched>before);
    }
    puts("Split outline, relative record and ordered copy slices passed");
    memset(ram,65,3072*4);
    const unsigned pc[]={0xb1b4,0x34018,0x67e34,0x67e60,0x29a84,0x34300};
    for(unsigned i=0;i<6;i++){
        cpu.r[15]=HIGH+pc[i];cpu.r[0]=0x100;cpu.r[1]=i==5?HIGH+0x400:0x100;
        cpu.r[2]=0x200;cpu.r[3]=i==5?40:0x100;
        cpu.r[4]=31;cpu.r[8]=65;cpu.r[9]=0x700;cpu.r[10]=0x300;
        cpu.r[11]=0;cpu.r[14]=0x600;
        for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    }
    if(bus.draw_ok){
        unsigned before=bus.batched;
        cpu.r[15]=HIGH+0x1721c4;
        cpu.r[1]=0xf0000000;cpu.r[3]=511;cpu.r[4]=0x03972553;
        for(unsigned j=0;j<32;j++){
            cpu.r[2]=(j%8)*4;cpu.r[5]=j&8?8:0x08000000;
            for(unsigned k=6;k<=12;k++)cpu.r[k]=(j>>1)*0x9e3779b9u*k;
            for(unsigned n=1;n<=((j&8)?28:64);n++)replay_run(cpu,n);
        }
        assert(bus.batched>before);
        puts("Draw coverage slices passed");
    }
    if(bus.bget_ok){
        // Writable SWI entry, including invalidated instructions, zero
        // services, a stack alias and the X bit saved before clearing.
        const u32 entry[]={0xe92d1c00,0xe3cec3ff,0xe51cb004,0xe3cbb4ff,
                           0xe92d0800,0xe3dbb802,0x0a63ff49,0xe38ea003};
        bus.map[0x01f033c0u>>15]=0;
        memcpy(ram+0x33c0/4,entry,sizeof entry);
        cpu.r[15]=0x01f033c0;cpu.r[13]=0x1800;
        for(unsigned j=0;j<6;j++){
            cpu.psr=0xf0000003;
            cpu.r[14]=(j==3?0x17f8:0x404)|0x60000003;
            ram[0x400/4]=j==2?0xef020000:0xef000022|(j&1?0x20000:0);
            if(j==4){ram[0x33dc/4]=0xe1a00000;code_write(&bus,0x33dc,4);}
            if(j==5){ram[0x33dc/4]=entry[7];code_write(&bus,0x33dc,4);}
            unsigned before=bus.batched;
            for(unsigned n=1;n<=8;n++)replay_run(cpu,n);
            if(j<2 || j==5)assert(bus.batched>before);
        }
        const u32 ops[]={0xe33af000,0xe35b0017,0x135b0034,0x13cee201,0xe35b0c01,0x379ff10b};
        const unsigned calls[]={23,52,38,255,256,38};
        bus.map[0x01f033e0u>>15]=0;
        memcpy(ram+0x33e0/4,ops,sizeof ops);
        cpu.r[15]=0x01f033e0;cpu.r[10]=0x60000003;cpu.r[14]=0xffffffff;
        for(unsigned j=0;j<6;j++){
            cpu.r[11]=calls[j];
            ram[0x33fc/4+calls[j]]=0x1000+4*j;
            unsigned before=bus.batched;
            for(unsigned n=1;n<=6;n++)replay_run(cpu,n);
            if(calls[j]<256)assert(bus.batched>before);
        }
        ram[0x33ec/4]=0xe1a00000;
        code_write(&bus,0x33ec,4);
        replay_run(cpu,6);
        memset(ram+0x3000/4,0,0x1000);
        puts("Writable SWI dispatch slices passed");
    }
    memset(ram,0,3072*4);
    puts("Desktop line, scheduler, search and copy slices passed");
}
