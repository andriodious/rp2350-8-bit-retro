static const u32 edge[]={0xe053a001,0xe3a04d05,0x42644000,0x426aa000,
        0x53a07008,0x43e07007,0x551f561c,0x451f5624,0xe0855181,
        0xe51f6948,0xe0866401,0xe0866301,0xe3500000,0xba000039,
        0xe3520000,0xba000037,0xe3500d05,0xaa000035,0xe3520d05,
        0xaa000033,0xe1b00500,0xe35a0000,0x0a00008a};
// Compare a whole budget against the original device-service cadence.
static void check_budget(Arm initial,unsigned budget){
    fixture_writes();
    Bus start=bus;
    Arm a=initial,ref=initial;
    for(unsigned remaining=budget;remaining;){
        unsigned step=remaining>64?64:remaining;
        advance(&ref,step);
        remaining-=step;
    }
    Bus expected=bus;
    bus=start;
    advance(&a,budget);
    assert(!memcmp(&ref,&a,sizeof a));
    assert(!bus.ahead && !bus.lookahead);
    assert(bus.ticks==expected.ticks && bus.vsync==expected.vsync);
    assert(bus.delay==expected.delay && !memcmp(bus.ioc,expected.ioc,sizeof bus.ioc));
    assert(!memcmp(bus.timer,expected.timer,sizeof bus.timer));
    assert(bus.samples==expected.samples && bus.reloads==expected.reloads);
    assert(bus.soundpos==expected.soundpos && bus.audio_time==expected.audio_time);
    assert(bus.ramreads==expected.ramreads && bus.logical==expected.logical);
    assert(bus.slots==expected.slots && bus.romreads==expected.romreads);
    bus=start;
}
static void scheduler_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT;cpu.r[15]=0x10000;
    // Native edge setup with both directions and zero height.
    memcpy(ram+640,edge,sizeof edge);
    ram[57]=0x1111;ram[256]=0x2222;ram[257]=0x3333;
    for(unsigned j=0;j<4;j++){
        Arm a=cpu;
        a.r[15]+=2560;a.r[0]=319;a.r[1]=13;a.r[2]=5;a.r[3]=12+j;
        if(j==3)ram[10+640]=0xe2866001;
        for(unsigned n=1;n<=23;n++)replay_run(a,n);
    }
    // A lone screen fill must fall back to a normal block transfer.
    ram[0]=0xe8231fe0;ram[1]=0xe1a00000;
    cpu.r[3]=0x11040;cpu.r[5]=0xabba;
    replay_run(cpu,2);
    const u32 group[]={0xe1a08c24,0xe1a09c25,0xe0888409,0xe79ca108,
        0xe00d8a24,0xe00d9a25,0xe0888209,0xe7da8008,0xe04442c6,0xe04552c7,0xe1a00008};
    for(unsigned i=0;i<32;i++)memcpy(ram+11*i,group,sizeof group);
    ram[1024]=0x12000;ram[2048]=0x40302010;
    cpu.r[12]=0x11000;cpu.r[13]=15;
    Bus before=bus;
    for(unsigned n=63;n<=352;n++)check_budget(cpu,n);
    for(unsigned j=0;j<4;j++){
        bus=before;
        if(j==0){bus.running=1;bus.timer[0]=16;bus.ioc[24]=32;}
        if(j==1){bus.ticks=159960;bus.ioc[24]=8;}
        if(j==2){bus.delay=48;bus.ioc[40]=128;bus.ioc[32]=0;}
        if(j==3){bus.control=0x800;bus.soundend=8;bus.queued=1;
            bus.audio_time=64;bus.vid[48]=0;bus.ioc[40]=2;}
        check_budget(cpu,65);
        Arm a=cpu;
        advance(&a,65);
        assert(a.r[15]==24 && a.exceptions==cpu.exceptions+1);
    }
    bus=before;bus.poll_ok=1;cpu.r[15]=0x038225e0;cpu.psr=3;
    cpu.r[14]=3;cpu.r[0]=0;ram[1026]=0;
    bus.control=0x800;bus.soundend=256;bus.vid[48]=10;
    bus.running=3;bus.timer[0]=41;bus.timer[1]=139;bus.latch[0]=53;bus.latch[1]=231;
    bus.ticks=159689;bus.delay=322;
    for(unsigned n=64;n<=800;n+=8)check_budget(cpu,n);
    // Link the read-only block and its four-word output tail. Compare
    // every slice edge, including an aliased store back to the loop.
    bus=before;
    bus.code_end=0;
    ram[176]=0xe8ae000f;ram[177]=0xe25bb001;ram[178]=0x5affff4c;
    Arm writer=cpu;
    writer.r[11]=1;writer.r[14]=0x11100;
    for(unsigned n=174;n<=358;n++)replay_run(writer,n);
    for(unsigned n=176;n<=358;n+=7)check_budget(writer,n);
    bus.control=0x800;bus.soundbase=bus.soundpos=0x1100;bus.soundend=0x1200;
    check_budget(writer,358);
    bus=before;bus.code_end=0;writer.r[14]=0x10000;
    replay_run(writer,179);
    assert(!bus.code_end);
    const u32 loop[]={0xe15b0003,0x31a0b08b,0x31a0c08c,0x3afffffb,
        0xe3a00000,0xe153000b,0x2043300b,0x2080000c,0xe1b0c0ac,0x11a0b0ab,0x1afffff9};
    memcpy(ram,loop,sizeof loop);
    Arm divide=cpu;
    divide.r[12]=1;
    for(unsigned j=0;j<5;j++){
        divide.r[3]=j==0?0:j==1?0x7fffffff:3200;
        divide.r[11]=j==2?0:j==3?3200:7;
        for(unsigned n=1;n<=11;n++)replay_run(divide,n);
        if(j==1 || j==4){
            unsigned steps=j==1?301:101;
            replay_run(divide,steps);
            check_budget(divide,steps);
        }
    }
    puts("Native edges, texture windows, idle waits and IRQ boundaries passed");
}

static void geometry_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=0;
    cpu.psr=VBIT;cpu.r[15]=0x10000;cpu.r[13]=0x11000;
    const u32 setup[]={0xe89d000f,0xe28dd008,0xe28000a0,0xe2811080,
        0xe28220a0,0xe2833080,0xe0426000,0xe3560000,0x03a0c000,0x0a000158,
        0xe1a06506,0xe0517003,0x42677000,0xe3a08001,0xe2174102,0x42677000,
        0xe0245006,0xe3560000,0x42666000,0xe3570000,0x03e0c102,0x0a00014a};
    memcpy(ram,setup,sizeof setup);
    unsigned k=22;
    for(unsigned i=0;i<33;i++){
        ram[k++]=0xe1570006;ram[k++]=0x31a07087;ram[k++]=0x31a08088;
        ram[k++]=0x2a000000|((127-4*i)&0xffffff);
    }
    ram[k++]=0xe3a0c000;
    for(unsigned i=0;i<33;i++){
        ram[k++]=0xe1560007;ram[k++]=0x20466007;ram[k++]=0x208cc008;
        ram[k++]=0xe1b080a8;ram[k++]=0x11a070a7;ram[k++]=0x0a000000|((191-6*i)&0xffffff);
    }
    assert(k*4==DIVIDE_BYTES);
    for(;k<700;k++)ram[k]=0xe1a00000;
    ram[1024]=21;ram[1025]=32;
    for(unsigned i=0;i<5;i++){
        ram[1026]=i==0?21:i==1?0:71;
        ram[1027]=i==2?32:i==3?0x80000020:87;
        for(unsigned n=1;n<=180;n++)replay_run(cpu,n);
    }
    // A long divide may cross several service boundaries, but a pending
    // timer event must still see the exact intermediate registers.
    ram[1026]=21+0x200000;ram[1027]=33;
    for(unsigned n=310;n<=350;n++)replay_run(cpu,n);
    for(unsigned n=64;n<=352;n+=32)check_budget(cpu,n);
    bus.running=1;bus.timer[0]=32;bus.latch[0]=4096;bus.ioc[24]=32;
    check_budget(cpu,350);
    bus.running=0;bus.ioc[24]=0;
    // Enter the vertex at every offset inside a service slice. Exercise
    // the short setup, both division ladders and the final partial slice.
    // Compare the full budget with independent 64-step calls.
    Bus before_divide=bus;
    bus.map[15]=2;
    for(unsigned i=3072-64;i<3072;i++)ram[i]=0xe1a00000;
    for(unsigned lead=0;lead<64;lead++){
        Arm v=cpu;v.r[15]-=4*lead;
        for(unsigned event=0;event<4;event++){
            Bus clean=bus;
            if(event==1){
                bus.running=1;bus.timer[0]=16*(1+lead%4);
                bus.latch[0]=4096;bus.ioc[24]=32;
            }else if(event==2){
                bus.ticks=160000-64*(1+lead%4);bus.vsync=0;bus.ioc[24]=8;
            }else if(event==3){
                bus.control=0x800;bus.soundbase=bus.soundpos=0x1000;
                bus.soundend=0x1010;bus.queued=1;bus.audio_time=64;
                bus.ioc[40]=2;
            }
            check_budget(v,lead+337);
            check_budget(v,lead+97);
            bus=clean;
        }
    }
    bus=before_divide;
    assert(bus.divide_end==DIVIDE_BYTES);
    bus_put(&cpu,0x12000+88,0xe1a00000,ram+22,false);
    assert(!bus.divide_end);
    replay_run(cpu,32);
    assert(!bus.divide_end);
    const u32 raster[]={0xe0868540,0xe6858007,0xe25aa001,0x4a000086,0xe080000c,0xe0866004};
    // Relocate the vertex code so its table loads address words 0 and 1.
    ram[22]=0xe1570006;
    memmove(ram+256,ram,DIVIDE_BYTES);
    u32 *tail=ram+256+DIVIDE_BYTES/4;
    const u32 bounds[]={0xe3550000,0xb26cc000,0xe35100ff,0xcafffe1e,
        0xe3510000,0xbafffe0e,0xe35300ff,0xcafffe22,0xe3530000,0xbafffe12,
        0xe8990050,0xe1510004,0xb1a04001,0xe1530004,0xb1a04003,
        0xe1510006,0xc1a06001,0xe1530006,0xc1a06003,0xe8890050};
    memcpy(tail,bounds,sizeof bounds);
    memcpy(tail+20,edge,sizeof edge);
    tail[26]=0x551f59f4;tail[27]=0x451f59f8;tail[29]=0xe51f69fc;
    for(unsigned i=0;i<8;i++){
        memcpy(tail+43+i*6,raster,sizeof raster);
        tail[46+i*6]-=6*i;
    }
    tail[91]=0xeaffffce;tail[182]=0xe25ee001;tail[183]=0x5afffde6;
    Arm trace=cpu;
    trace.r[15]+=1024;trace.r[9]=0x11040;trace.r[14]=1;
    ram[0]=0x11100;ram[1]=0x20000;
    ram[1024]=7;ram[1025]=1;ram[1026]=10;ram[1027]=12;
    ram[1028]=10;ram[1029]=2;
    bus.reg[0]=0x40000;
    for(unsigned n=1;n<=305;n++)replay_run(trace,n);
    assert(bus.linked);
    // Fully clipped last edge must resume AFTER the loop, including
    // a vertical line that bypasses the slope sign instructions.
    ram[256-138]=0xe3530000;ram[256-137]=0xba00029e;
    ram[256-124]=0xe35300ff;ram[256-123]=0xca000290;
    for(unsigned i=184;i<252;i++)tail[i]=0xe1a00000;
    Arm last=trace;last.r[14]=0;
    for(unsigned side=0;side<2;side++){
        ram[1025]=side?128u:-129u;ram[1027]=ram[1025]+(side?1u:-1u);
        for(unsigned vertical=0;vertical<2;vertical++){
            ram[1026]=vertical?7:10;
            for(unsigned n=1;n<= (vertical?26:170);n++)replay_run(last,n);
        }
    }
    ram[1025]=1;ram[1026]=10;ram[1027]=12;
    // The first DMA fetch occurs before the trace stores its first scan line.
    // Compare one long budget with the original 64-instruction cadence.
    Bus saved=bus;
    static u32 initial[3072],expected[3072];
    memset(ram+1024+64,0,2048);
    memcpy(initial,ram,sizeof initial);
    for(unsigned t=0;t<3;t++){
        bus=saved;
        bus.control=0x800;bus.audio_time=64;bus.vid[48]=0;
        bus.soundbase=bus.soundpos=t==0?0x1508:0x1c00;
        bus.soundend=bus.soundpos+256;
        if(t==2){bus.running=1;bus.timer[0]=32;bus.ioc[24]=32;}
        Bus start=bus;
        Arm ref=trace,fast=trace;
        for(unsigned i=0;i<4;i++)advance(&ref,64);
        Bus target=bus;
        memcpy(expected,ram,sizeof expected);
        memcpy(ram,initial,sizeof initial);
        bus=start;
        advance(&fast,256);
        assert(!memcmp(&fast,&ref,sizeof fast) && !memcmp(expected,ram,sizeof expected));
        assert(bus.samples==target.samples && bus.audible==target.audible);
        assert(bus.soundpos==target.soundpos && bus.ticks==target.ticks && !bus.ahead);
        memcpy(ram,initial,sizeof initial);
    }
    bus=saved;
    // A write through an alias into the loop branch must unlink immediately.
    ram[0]=0x12000+4*(256+353+183)-129*8;
    replay_run(trace,177);
    assert(!bus.linked);
    tail[183]=0x5afffde6;
    ram[0]=0x11100;
    replay_run(trace,180);
    assert(bus.linked);
    bus_put(&cpu,0x12000+1024+TRACE_BYTES-4,0xe1a00000,tail+183,false);
    assert(!bus.linked && !bus.divide_end);
    replay_run(trace,220);
    assert(!bus.linked);
    for(unsigned i=0;i<4;i++)memcpy(ram+6*i,raster,sizeof raster);
    cpu.r[0]=-12345u;cpu.r[4]=320;cpu.r[6]=0x22000;cpu.r[7]=8;cpu.r[12]=1033;
    for(unsigned i=0;i<5;i++){
        cpu.r[5]=i==4?0x12008:0x11000;cpu.r[10]=i;
        for(unsigned n=1;n<=24;n++)replay_run(cpu,n);
    }
    const u32 face[]={0xe8bc0215,0xe8900003,0xe892000c,0xe8940030,
        0xe0426000,0xe0448002,0xe0557003,0x42677000,0xe0070796,0x42677000,
        0xe0536001,0x42666000,0xe0060698,0x42666000,0xe0577006,0x4a00000e};
    memcpy(ram,face,sizeof face);
    cpu.r[12]=0x11000;
    ram[1024]=0x11010;ram[1025]=0x11018;ram[1026]=0x11020;ram[1027]=3;
    ram[1028]=50;ram[1029]=80;ram[1030]=10;ram[1031]=12;ram[1032]=17;
    const u32 heights[]={0,23,400,NBIT,~0u};
    for(unsigned i=0;i<5;i++){
        ram[1033]=heights[i];
        for(unsigned n=1;n<=16;n++)replay_run(cpu,n);
    }
    ram[1026]=0x11ffc;
    replay_run(cpu,16);
    ram[0]=0xe1a07917;ram[1]=0xe1a02552;ram[2]=0xe1a0e00f;ram[3]=0xe799f10a;
    cpu.r[2]=0x80001234;cpu.r[7]=0x12345678;cpu.r[10]=1;ram[1025]=0xf0010200;
    for(unsigned i=0;i<256;i++){
        cpu.r[5]=i;cpu.r[9]=i;
        replay_run(cpu,2);
    }
    cpu.r[9]=0x11000;
    replay_run(cpu,4);
    cpu.r[9]++;
    replay_run(cpu,4);
    puts("Vertex, divider, face, shifts, branch table and scanline boundaries passed");
}
