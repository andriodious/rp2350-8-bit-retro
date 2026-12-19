// Check the optimisation against the plain interpreter at every slice edge.
static void replay_run(Arm initial,unsigned count){
    fixture_writes();
    Arm slow=initial,fast=initial;
    static u32 saved[3072],expected[3072];
    memcpy(saved,ram,sizeof saved);
    Bus before=bus;
    execute_v3(&slow,count);
    memcpy(expected,ram,sizeof expected);
    unsigned dirty[8],cursor=bus.cursor_dirty;
    memcpy(dirty,bus.dirty,sizeof dirty);
    unsigned reads=bus.ramreads,writes=bus.ramwrites,logical=bus.logical;
    memcpy(ram,saved,sizeof saved);
    bus=before;
    execute(&fast,count);
    assert(!memcmp(slow.r,fast.r,sizeof slow.r)&&slow.psr==fast.psr);
    assert(!memcmp(expected,ram,sizeof expected));
    assert(cursor==bus.cursor_dirty && !memcmp(dirty,bus.dirty,sizeof dirty));
    assert(reads==bus.ramreads&&writes==bus.ramwrites&&logical==bus.logical);
}

static void check_service_budget(unsigned sound_offset,unsigned budget){
    // Cross the 64-step service boundary, with and without events.
    for(unsigned j=0;j<7;j++){
        Bus saved=bus;
        u32 original[3072],expected[3072];
        memcpy(original,ram,sizeof original);
        if(j==1){bus.timer[0]=16;bus.running=1;bus.ioc[24]=32;}
        if(j==2)bus.delay=64;
        if(j==3)bus.vsync=bus.ticks-159940;
        if(j==4 || j==5){
            bus.control=0x800;bus.vid[48]=0;bus.audio_time=64;
            bus.soundpos=bus.soundbase=j==4?0x1fe8:sound_offset;
            bus.soundend=bus.soundpos+32;
        }
        if(j==6)bus.learning=1;
        Arm ref=cpu,fast=cpu;
        Bus start=bus;
        bus.reference=1;advance(&ref,budget);
        memcpy(expected,ram,sizeof expected);
        Bus end=bus;
        memcpy(ram,original,sizeof original);
        bus=start;advance(&fast,budget);
        assert(!memcmp(&fast,&ref,sizeof fast));
        assert(!memcmp(expected,ram,sizeof expected));
        assert(!bus.ahead && !bus.lookahead);
        assert(bus.delay==end.delay && bus.vsync==end.vsync && bus.ticks==end.ticks);
        assert(bus.soundpos==end.soundpos && bus.samples==end.samples && bus.audible==end.audible);
        assert(bus.ramreads==end.ramreads && bus.ramwrites==end.ramwrites);
        assert(!memcmp(bus.timer,end.timer,sizeof end.timer));
        assert(!memcmp(bus.ioc,end.ioc,sizeof end.ioc));
        assert(!memcmp(bus.dirty,end.dirty,sizeof end.dirty));
        memcpy(ram,original,sizeof original);bus=saved;
    }
}

static void check_service_edges(unsigned sound_offset){
    check_service_budget(sound_offset,157);
}

static void native_runs_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT;cpu.r[15]=0x10000;
    const u32 clipped[]={0xe0868541,0xe6858007,0xe25aa001,0x4a000010,
        0xe090000c,0x51a01000,0x43a01000,0xe1510002,0xc1a01002,0xe0866004};
    memcpy(ram,clipped,sizeof clipped);memcpy(ram+10,clipped,sizeof clipped);
    for(unsigned j=20;j<64;j++)ram[j]=0xe1a00000;
    for(unsigned k=0;k<3;k++){
        Arm a=cpu;
        a.r[0]=1024;a.r[1]=1024;a.r[2]=319<<10;a.r[5]=0x11000;a.r[7]=8;
        a.r[10]=k;a.r[12]=k==2?-2048u:400u<<10;
        for(unsigned n=1;n<=20;n++)replay_run(a,n);
    }
    memset(ram,0,3072*sizeof *ram);
    // In-range pairs, signed limits, partial slices and modified guest code.
    const u32 clip[][8]={
        {0xe35100ff,0xca000006,0xe3510000,0xba000004,0xe35300ff,0xca000002,0xe3530000,0xba000000},
        {0xe3500000,0xba000006,0xe3520000,0xba000004,0xe3500d05,0xaa000002,0xe3520d05,0xaa000000}
    };
    const u32 edges[]={0,1,255,256,319,320,~0u,0x80000000};
    for(unsigned k=0;k<2;k++){
        memcpy(ram,clip[k],sizeof clip[k]);
        ram[8]=ram[9]=0xe1a00000;
        for(unsigned j=0;j<8;j++){
            Arm a=cpu;
            a.r[0]=a.r[1]=edges[j];a.r[2]=a.r[3]=edges[7-j];
            for(unsigned n=1;n<=9;n++)replay_run(a,n);
        }
        replay_run(cpu,8);
        ram[5]=0xe3a07001;
        replay_run(cpu,8);
    }
    // Bounding box update, including both signed extremes, interrupted
    // runs, a changed comparison and an output crossing a page boundary.
    const u32 bounds[]={0xe8990050,0xe1510004,0xb1a04001,0xe1530004,
        0xb1a04003,0xe1510006,0xc1a06001,0xe1530006,0xc1a06003,0xe8890050};
    memcpy(ram,bounds,sizeof bounds);
    for(unsigned j=0;j<8;j++){
        Arm a=cpu;
        a.r[1]=edges[j];a.r[3]=edges[7-j];a.r[9]=0x11000;
        for(unsigned n=1;n<=10;n++){
            ram[1024]=2;ram[1025]=0x7fffffff;
            replay_run(a,n);
        }
        a.r[9]=0x10ffc;
        replay_run(a,10);
        ram[8]=0xe3a06003;replay_run(a,10);ram[8]=bounds[8];
    }
    cpu.r[4]=0x00200000;cpu.r[5]=0x00300000;cpu.r[6]=32;cpu.r[7]=-64;
    cpu.r[12]=0x11000;cpu.r[13]=15;
    ram[1024]=0x12000;
    for(unsigned j=0;j<64;j++)ram[2048+j]=0xabcdef10+j;
    const u32 group[]={0xe1a08c24,0xe1a09c25,0xe0888409,0xe79ca108,
        0xe00d8a24,0xe00d9a25,0xe0888209,0xe7da8008,0xe04442c6,0xe04552c7,0xe1a00008};
    for(int j=0;j<8;j++)memcpy(ram+11*j,group,sizeof group);
    ram[21]=0xe0800408;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    assert(bus.indexed_steps);
    for(unsigned j=1;j<11;j++){
        Arm partial=cpu;
        execute_v3(&partial,j);
        replay_run(partial,64);
    }
    // Populate a 32 KiB translation, then change MEMC control and CAM.
    // Changing texture bytes must be visible even on a translation hit.
    bus.shift=15;bus.map[2]=0;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    assert(bus.texture_page[2]==1);
    // Complete a 16-pixel fetch, STMIA, SUBS and BPL on either side
    // of a service boundary. Include a second store and branch exit.
    {
        Arm saved=cpu;
        u32 original[180];
        memcpy(original,ram,sizeof original);
        for(unsigned j=8;j<16;j++)memcpy(ram+11*j,group,sizeof group);
        ram[176]=0xe8ae000f;ram[177]=0xe25bb001;ram[178]=0x5affff4c;
        ram[179]=0xeafffffe;
        cpu.r[11]=1;cpu.r[14]=0x12800;
        fixture_writes();
        const unsigned budgets[]={175,176,177,178,179,180,192,354,355,356,357,358,359,400};
        for(unsigned i=0;i<sizeof budgets/sizeof *budgets;i++)
            check_service_budget(0x2800,budgets[i]);
        // Reload texture bytes after writing through their mapping.
        cpu.r[11]=5;cpu.r[14]=0x12030;
        check_service_budget(0x2030,800);
        // A store through an alias of the code page must stop chaining.
        int old_page=bus.map[3];bus.map[3]=0;
        cpu.r[14]=0x18000;
        check_service_budget(0,358);
        // The fixture restores RAM outside the bus. Discard decoded
        // words made from the temporary self-modifying store.
        retire_ram(&bus,0,32);
        bus.map[3]=old_page;
        memcpy(ram,original,sizeof original);cpu=saved;fixture_writes();
        replay_run(cpu,64);
    }
    // Resume in the middle of an indexed group and stop at an IOC timer.
    {
        Bus before=bus;
        Arm a=cpu,ref=cpu;
        execute_v3(&ref,80);
        bus=before;bus.running=1;bus.timer[0]=20;bus.ioc[24]=32;
        advance(&a,80);
        assert(!memcmp(a.r,ref.r,sizeof a.r) && a.psr==ref.psr);
        assert((a.pending&IRQMASK) && bus.indexed_steps==before.indexed_steps+80);
        bus=before;
    }
    ram[2060]^=0xff0000;replay_run(cpu,44);
    bus_put(&cpu,0x036e000c,0,&bus.io,false);
    assert(!bus.texture_page[2]);
    replay_run(cpu,44);assert(bus.texture_page[2]);
    bus_put(&cpu,0x03810000,0,&bus.io,false);
    assert(!bus.texture_page[2]);
    bus.shift=12;
    // Write through a second logical mapping of the same physical page.
    bus.map[19]=0;
    bus_put(&cpu,0x13028,0xe3a00008,bus_ptr(&cpu,0x13028,true),false);
    assert(!bus.code_end);
    replay_run(cpu,11);
    bus_put(&cpu,0x10028,group[10],ram+10,false);
    replay_run(cpu,22);
    bus.perms[2]=2;
    replay_run(cpu,8);
    bus.perms[2]=0;
    cpu.r[15]=0x10200;
    ram[128]=0xe58fc050;ram[129]=0xe25cc001;ram[130]=0x5afffffc;
    cpu.r[12]=32;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    for(unsigned counter=0;counter<=3;counter++){
        cpu.r[12]=counter;
        for(unsigned n=1;n<=3*(counter+1);n++)replay_run(cpu,n);
    }
    ram[128]=0xe59ba000;ram[129]=0xe35a0000;ram[130]=0x1afffffc;
    cpu.r[11]=0x11000;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    ram[128]=0xe5903004;ram[129]=0xe1530001;ram[130]=0xc1a04000;
    ram[131]=0xc5900000;ram[132]=0xcafffffa;
    cpu.r[0]=ram[1024]=0x11000;cpu.r[1]=1;ram[1025]=3;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    // STMDA writes (base - 28) through base and leaves base - 32.
    // Cover nonuniform registers and the cross-page interpreter path.
    ram[128]=0xe8231fe0;ram[129]=0xe05002c0;ram[130]=0xe1a05465;
    for(unsigned j=5;j<=12;j++)cpu.r[j]=0x1020304u*j;
    for(unsigned j=0;j<12;j++){
        cpu.r[0]=0x80000000u+j;cpu.r[3]=0x11000+4*j;
        for(unsigned n=1;n<=3;n++)replay_run(cpu,n);
    }
    // Repeated screen stores, crossing both a 128-byte decode boundary
    // and a 4 KiB destination page. Use different values in all lanes.
    cpu.r[15]=0x101f0;
    for(unsigned i=0;i<10;i++)ram[124+i]=0xe8231fe0;
    for(unsigned n=1;n<=10;n++){
        cpu.r[3]=0x11400;replay_run(cpu,n);
        cpu.r[3]=0x11044;replay_run(cpu,n);
        for(unsigned k=1;k<=3;k++){
            cpu.r[3]=0x113fc+k;replay_run(cpu,n);
            cpu.r[3]=0x11004+k;replay_run(cpu,n);
        }
    }
    assert(bus.fill_steps);
    // Column setup, five masked stores and a backwards branch.
    const u32 setup[]={0xe4d5a001,0xe35a00fa,0xaa000046,0xe35e0000,0x0a000025,
        0xe0844106,0xe08c828a,0xe088a18a,0xe92d00c0,0xe5936030};
    const u32 finish[]={0xe3a0e001,0xe8bd00c0,0xe0444106,0xe2866001,0xe155000b,0xdaffffd1};
    u32 *ops=ram+192;
    memcpy(ops,setup,sizeof setup);
    for(unsigned j=0;j<5;j++){
        u32 part[]={0xe8ba4080,0xe5948000+320*j,0xe008800e,0xe0077006,0xe1877008,0xe5847000+320*j};
        memcpy(ops+10+6*j,part,sizeof part);
    }
    memcpy(ops+40,finish,sizeof finish);
    cpu.r[15]=0x10300;cpu.r[3]=0x11000;cpu.r[4]=0x12000;cpu.r[5]=0x11100;
    cpu.r[6]=0;cpu.r[11]=0x11103;cpu.r[12]=0x11200;cpu.r[13]=0x11ff0;cpu.r[14]=1;
    ram[1024+12]=0xffff00ff;ram[1024+64]=0x01010101;
    for(unsigned j=0;j<10;j++)ram[1024+128+10+j]=0x11223344u*j;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    assert(bus.column_steps && bus.column_end);
    check_service_edges(0x2004);
    Arm irq=cpu;irq.psr=IRQMASK|2;
    unsigned prior=bus.column_steps;
    for(unsigned n=1;n<=64;n++)replay_run(irq,n);
    assert(bus.column_steps>prior);
    for(unsigned j=1;j<46;j++){
        Arm partial=cpu;
        execute_v3(&partial,j);
        replay_run(partial,46-j);
    }
    bus_put(&cpu,0x13300+4*13,0xe1a00000,bus_ptr(&cpu,0x13300+4*13,true),false);
    assert(!bus.column_end);replay_run(cpu,46);
    // Check carry, overflow and branch targets during both slope phases.
    const u32 slope[]={0xe1570006,0x31a07087,0x31a08088,0x2affffff,
        0xe1560007,0x20466007,0x208cc008,0xe1b080a8,0x11a070a7,0x0affffff};
    memcpy(ops,slope,sizeof slope);
    cpu.r[7]=5;cpu.r[12]=0;
    for(unsigned j=0;j<4;j++){
        cpu.r[6]=j&1?0x80000000u:3;cpu.r[8]=j&2?0x80000001u:1;
        for(unsigned n=1;n<=10;n++)replay_run(cpu,n);
    }
    assert(bus.slope_steps);
    const u32 scan[]={0xe08b2004,0xe7d29385,0xe3590000,0x1a00000b,
        0xe2544001,0x42844080,0xe2500001,0x5afffff7};
    memcpy(ops,scan,sizeof scan);
    cpu.r[11]=0x11600;cpu.r[4]=1;cpu.r[0]=12;cpu.r[5]=0;
    memset(ram+1408,0,128);
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    ram[1408]=0x100;replay_run(cpu,8);
    // Rejected map entries take three different routes back to the
    // decrement. Cross a row boundary and stop at every instruction.
    const u32 rows[]={0xe3a0001f,0xe2844020,0xe204407f,0xe2555001,
        0x42855080,0xe2511001,0x5afffff0,0xe1a00000,
        0xe35900f8,0xaafffff1,0xe35900c8,0xba000003,
        0xe3140001,0x1affffed,0xe3150001,0x1affffeb};
    memcpy(ops+8,rows,sizeof rows);
    Arm map=cpu;
    map.r[0]=1;map.r[1]=1;map.r[5]=1;
    memset(ram+1408,248,256);
    ram[1440]=0xc8c8c8c8;
    for(unsigned n=1;n<=86;n++)replay_run(map,n);
    ops[23]=0xe1a00000;
    for(unsigned n=1;n<=30;n++)replay_run(map,n);
    // Interior sprite address calculation and both clipping boundaries.
    const u32 origin[]={0xe3520010,0xa3530010,0xd1b0f00e,0xe3520f4b,
        0xd35300ef,0xa1b0f00e,0xe0822004,0xe0822303,0xe0822403,0xe2422b05,
        0xe4c20002,0xe4c21002};
    memcpy(ops,origin,sizeof origin);
    const u32 coords[][2]={{17,17},{299,238},{16,17},{17,16},{300,17},{17,239},{~0u,17}};
    for(unsigned j=0;j<sizeof coords/sizeof coords[0];j++){
        Arm sprite=cpu;
        sprite.r[2]=coords[j][0];sprite.r[3]=coords[j][1];
        sprite.r[4]=0x12100+5120-320*sprite.r[3];sprite.r[14]=0x10330;
        for(unsigned n=1;n<=12;n++)replay_run(sprite,n);
    }
    const u32 sample[]={0xe0844002,0xe7d50424,0xe0500081,0x43a00000,0xe6cc000b};
    for(unsigned j=0;j<6;j++)memcpy(ops+5*j,sample,sizeof sample);
    cpu.r[4]=0;cpu.r[2]=256;cpu.r[1]=33;cpu.r[5]=0x11228;cpu.r[11]=1;cpu.r[12]=0x12000;
    for(unsigned n=1;n<=30;n++)replay_run(cpu,n);
    // Cover ordinary RAM, display and cursor boundaries, learning,
    // a page crossing and a live overlapping source at all slice edges.
    {
        Bus saved=bus;
        for(unsigned kind=0;kind<7;kind++){
            bus=saved;
            bus.reg[0]=0x40000;bus.reg[3]=0x70000;
            Arm test=cpu;
            test.r[12]=0x12002;
            if(kind==1)bus.reg[0]=8196;
            if(kind==2)bus.reg[3]=8196;
            if(kind==3)bus.learning=1;
            if(kind==4)test.r[12]=0x11ffe;
            if(kind==5)test.r[12]=0x1122a;
            if(kind==6){test.r[12]=0x12002;test.r[11]=~0u;}
            for(unsigned n=1;n<=30;n++)replay_run(test,n);
        }
        bus=saved;
        puts("Sample write boundaries passed");
    }
    // Signed shifts, negate, flags, shifted texture fetches and LDMIA
    // without writeback where the base appears in the loaded list.
    const u32 maths[]={0xe2666000,0xe1b02744,0xe1b02005,0xe79a1241,0xe8940030,
                       0xe3dbb802,0xe01ec61c};
    memcpy(ops,maths,sizeof maths);
    for(unsigned k=0;k<4;k++){
        cpu.r[4]=0x11100+k;cpu.r[5]=k?0x80000000:0;cpu.r[6]=k*0x40000000u;
        cpu.r[1]=-8;cpu.r[10]=0x11204+k;cpu.r[11]=~0u;cpu.r[12]=1;cpu.r[14]=~0u;
        ram[1089]=k*16;
        for(unsigned n=1;n<=7;n++)replay_run(cpu,n);
    }
    const u32 copy[]={0xe15c0004,0x43a0e000,0x55dce000,0xe7cbe000,
                      0xe28cc001,0xe2800001,0xe1500009,0x1afffff7};
    memcpy(ops,copy,sizeof copy);
    cpu.r[0]=0;cpu.r[9]=8;cpu.r[12]=0x11200;cpu.r[11]=0x11201;
    for(unsigned k=0;k<=8;k+=4){
        cpu.r[4]=cpu.r[12]+k;
        for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    }
    // A synthetic 71-step polling cycle. Verify every remainder and ensure
    // an IRQ or an external write exits replay before the next guest step.
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=bus.wimp=1;bus.overlay=0;
    unsigned pc=0x1f033c0,off=(pc&4095)/4;
    bus.map[pc>>12]=0;cpu.psr=3;cpu.r[0]=176;cpu.r[15]=pc;
    for(unsigned j=0;j<70;j++)ram[off+j]=0xe1a00000;
    ram[off+70]=0xeaffffb8;
    unsigned steps=0;
    for(unsigned n=1;n<=128;n++){
        advance(&cpu,n);steps+=n;
        assert(cpu.r[15]==pc+4*(steps%71));
    }
    assert(bus.poll_steps>7000);
    bus_put(&cpu,pc,0xe1a00000,ram+off,false);
    assert(!bus.poll_phase);
    advance(&cpu,1024);assert(bus.poll_phase);
    cpu.pending=IRQMASK;advance(&cpu,1);
    assert(!bus.poll_phase && cpu.r[15]==24);
    // Full-mask OS_Byte reads repeat every 80 steps. Test every phase,
    // multiple complete periods per call, then a timer IRQ during replay.
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=bus.wimp=1;bus.overlay=0;bus.map[pc>>12]=0;
    cpu.psr=3;cpu.r[0]=176;cpu.r[2]=255;cpu.r[15]=pc;
    for(unsigned j=0;j<79;j++)ram[off+j]=0xe1a00000;
    ram[off+79]=0xeaffffaf;
    advance(&cpu,800);
    assert(bus.poll_period==80 && bus.poll_steps==720 && cpu.r[15]==pc);
    steps=800;
    for(unsigned n=1;n<=80;n++){
        advance(&cpu,800+n);steps+=800+n;
        assert(cpu.r[15]==pc+4*(steps%80) && bus.poll_steps==steps-80);
    }
    // A learned replay can group steps only to the next device event.
    // Compare each case against the original 64-step service cadence.
    {
        Bus saved=bus;
        for(unsigned j=0;j<4;j++){
            bus=saved;
            if(j==0){bus.delay=189;bus.ioc[32]=0;bus.ioc[40]=128;}
            if(j==1){bus.timer[0]=63;bus.running=1;bus.ioc[24]=32;}
            if(j==2){bus.vsync=bus.ticks-159770;bus.ioc[24]=8;}
            if(j==3){bus.control=0x800;bus.soundend=256;bus.vid[48]=2;}
            Arm ref=cpu,batched=cpu;
            Bus initial=bus;
            for(unsigned n=0;n<4;n++)advance(&ref,64);
            Bus expected=bus;
            bus=initial;advance(&batched,256);
            assert(!memcmp(&ref,&batched,sizeof ref));
            assert(bus.ticks==expected.ticks && bus.poll_steps==expected.poll_steps);
            assert(bus.samples==expected.samples && bus.soundpos==expected.soundpos);
            assert(!memcmp(bus.timer,expected.timer,sizeof bus.timer));
            assert(!memcmp(bus.ioc,expected.ioc,sizeof bus.ioc));
        }
        bus=saved;
    }
    bus.running=1;bus.timer[0]=32;bus.ioc[24]=32;
    advance(&cpu,128);
    assert(cpu.pending&IRQMASK);
    advance(&cpu,1);
    assert(!bus.poll_phase && cpu.r[15]==24);
    puts("ARM2 native runs, slice boundaries, permissions and alias writes passed");
}

static void loader_runs_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;
    const u32 group[]={0xe3a0c001,0xe1a0e426,0xe20660ff,0xe01ec61c,
        0xe086640e,0xc3a0c001,0xe089920c,0xe2866001,0xe206e0ff,
        0xe35e0008,0x128ff008,0xef00000a,0x2a000134,0xe1a06400};
    for(unsigned i=0;i<8;i++)memcpy(ram+14*i,group,sizeof group);
    cpu.r[15]=0x10000;cpu.psr=CBIT|VBIT;cpu.r[9]=~5u;
    for(unsigned i=0;i<8;i++){
        cpu.r[6]=0xad00+i;
        for(unsigned n=1;n<=11*(8-i) && n<=64;n++)replay_run(cpu,n);
    }
    assert(bus.unpack_steps);
    ram[6]^=1;
    unsigned before=bus.unpack_steps;
    replay_run(cpu,8);
    assert(bus.unpack_steps==before);
    memset(ram,0,112*sizeof *ram);
}

static void buffered_get_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    if(!bus.bget_ok)return;
    bus.live=1;bus.overlay=0;bus.map[0]=0;
    cpu.r[15]=0x03803290;cpu.psr=NBIT|3;
    cpu.r[13]=0xf00;cpu.r[14]=0x60010003;cpu.r[1]=0xfe;
    ram[0x800/4]=0x900;ram[0x900/4]=0x380a3f0;
    ram[0x904/4]=0xa00;ram[0x908/4]=0x03831c04;
    ram[0xa00/4]=0;ram[0xa04/4]=0xc00;ram[0xa08/4]=0xb00;
    ram[0xa0c/4]=10;ram[0xa10/4]=0xfe;ram[0xb04/4]=1;
    ram[0xc00/4]=0xabcdef12;
    for(unsigned n=1;n<=25;n++){ram[0xb04/4]=1;replay_run(cpu,n);}
    assert(bus.bget_steps==25 && ram[0xb04/4]==2);
    memset(ram,0,4096);
}


// Compare native graphics blocks with the reference at every instruction,
// including short budgets, negative coordinates and modified guest code.
static void span_rows_test(void){
    // Chain rows via the guest table. Mix unaligned byte stores with
    // aligned word and multiple-register stores, including negative widths.
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    bus.reg[0]=8192;bus.reg[3]=16384;
    cpu.psr=VBIT;cpu.r[15]=0x10000;
    const u32 rows[]={0xe8be1800,0xe05cc00b,0x43a0c000,0xe089c10c,
                      0xe20ba003,0xe79ca58a,0xe25dd001,0x51a0f00a};
    const u32 stores[]={0xe4cb0001,0xe4cb0001,0xe48b0004,0xe8ab0007};
    memcpy(ram,rows,sizeof rows);
    memcpy(ram+32,stores,sizeof stores);
    memcpy(ram+36,rows,sizeof rows);
    ram[44]=0xeafffffe;
    ram[1024]=ram[1042]=0x10080;
    for(unsigned j=0;j<18;j++){
        u32 x=0x12002+j*32;
        ram[1152+2*j]=x;ram[1153+2*j]=j&1?x-1:x+18;
    }
    cpu.r[0]=0x10203040;cpu.r[1]=0xabc123;cpu.r[2]=0x456789;
    cpu.r[9]=0x10000;cpu.r[13]=13;cpu.r[14]=0x11200;
    for(unsigned n=1;n<=168;n++)replay_run(cpu,n);
    check_service_edges(0x20a4);
}

static void mesh_stream_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    bus.reg[0]=8192;bus.reg[3]=16384;
    cpu.psr=CBIT|VBIT;cpu.r[15]=0x10000;
    for(unsigned j=0;j<12;j++)cpu.r[j]=(0x9e3779b9u*(j+1))^0xa5a5a5a5;
    cpu.r[12]=0x12000;
    // Mixed signed and unsigned shifts. Every fourth operation is a
    // three-register store. Compare every possible service boundary.
    for(unsigned j=0;j<40;j++){
        unsigned k=4*j;
        ram[k]=0xe8ac0e00;
        u32 op=(j&1?0xe0499000:0xe0899000) | ((j%7+1)<<7) |
               (j&2?64:0) | (j%3)*3;
        for(unsigned i=0;i<3;i++)ram[k+1+i]=op+i*0x11001;
    }
    for(unsigned n=1;n<=160;n++)replay_run(cpu,n);
    check_service_edges(0x20cc);
    bus.reg[0]=0x40000;
    check_service_edges(0x20cc);
    bus.reg[0]=8192;
    // Break a triple. Preserve its neighbours, and test a store across
    // the MEMC boundary as well as a store into the instruction page.
    ram[6]=0xe1a00000;
    replay_run(cpu,24);
    cpu.r[12]=0x11ff8;replay_run(cpu,17);
    cpu.r[12]=0x10300;replay_run(cpu,12);

    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    bus.reg[0]=8192;bus.reg[3]=16384;
    cpu.psr=VBIT;cpu.r[15]=0x10000;
    cpu.r[0]=0x77;cpu.r[1]=0xaa;cpu.r[2]=0x12002;
    // Positive and negative post-indexed byte stores, including repeated
    // writes to the same address, display rows and sound DMA.
    const u32 ops[]={0xe4c20140,0xe4420001,0xe4c21001,0xe4c21000,0xe4421140};
    for(unsigned j=0;j<160;j++)ram[j]=ops[j%5];
    for(unsigned n=1;n<=160;n++)replay_run(cpu,n);
    check_service_edges(0x2140);
    cpu.r[2]=0x11fff;replay_run(cpu,16);
    cpu.r[2]=0x12002;bus.reg[3]=8192;replay_run(cpu,12);
    bus.reg[3]=16384;bus.perms[2]=2;replay_run(cpu,1);
    bus.perms[2]=0;bus.map[18]=0;cpu.r[2]=0x12300;replay_run(cpu,4);
    puts("Mesh updates, byte plotting and service boundaries passed");
}

static void late_geometry_test(void){
    // Conditional same-line branch, linked call, and stack return.
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;
    cpu.r[15]=0x10000;cpu.r[13]=0x11000;ram[1024]=0x10020|VBIT;
    const u32 near_ops[]={0x1a000000,0xe2800001,0xeb000001,0xe8bd8000,
        0xeafffffe,0xe2811001,0xe1a0f00e,0xeafffffe,0xeafffffe};
    memcpy(ram,near_ops,sizeof near_ops);
    for(unsigned i=0;i<2;i++){
        cpu.psr=i?ZBIT:0;
        for(unsigned k=1;k<=10;k++)replay_run(cpu,k);
    }
    ram[2]=0xe2822001;replay_run(cpu,5);
    puts("Local and linked branches, target invalidation and return passed");

    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT|CBIT;cpu.r[15]=0x10844;
    const u32 offset_ops[]={
        0xe89601c0,0xe0430006,0xe0441007,0xe0452008,0xe51fa22c,
        0xe89a1400,0xe1b06740,0x42666000,0xe006069a,0x42666000,
        0xe1b07741,0x42677000,0xe007079c,0x42677000,0xe1a083c6,
        0xe1b06740,0x42666000,0xe006069c,0x42666000,0xe04803c7,
        0xe1b07741,0x42677000,0xe007079a,0x42677000,0xe1a06546,
        0xe0861547,0xe51fa280,0xe89a1400,0xe1b06001,0x42666000,
        0xe006069a,0x42666000,0xe1b07742,0x42677000,0xe007079c,
        0x42677000,0xe1a083c6,0xe1b06001,0x42666000,0xe006069c,
        0x42666000,0xe05813c7,0xe3500000,0xa1a07000,0xb2607000,
        0xe1510007,0xba00005a,0xe1b07742,0x42677000,0xe007079a,
        0x42677000,0xe1a063c6,0xe08623c7,0xe3520000,0xa1a07002,
        0xb2627000,0xe1510007,0xba00004f,
        0xe51fa304,0xe89a1400,0xe1b06743,0x42666000,0xe006069a,
        0x42666000,0xe1b07744,0x42677000,0xe007079c,0x42677000,
        0xe1a083c6,0xe1b06743,0x42666000,0xe006069c,0x42666000,
        0xe04833c7,0xe1b07744,0x42677000,0xe007079a,0x42677000,
        0xe1a06546,0xe0864547,0xe51fa358,0xe89a1400,0xe1b06004,
        0x42666000,0xe006069a,0x42666000,0xe1b07745,0x42677000,
        0xe007079c,0x42677000,0xe1a083c6,0xe1b06004,0x42666000,
        0xe006069c,0x42666000,0xe05843c7,0xe3530000,0xa1a07003,
        0xb2637000,0xe1540007,0xba000024,0xe1b07745,0x42677000,
        0xe007079a,0x42677000,0xe1a063c6,0xe08653c7,0xe3550000,
        0xa1a07005,0xb2657000,0xe1540007,0xba000019,
    };
    memcpy(ram+0x844/4,offset_ops,sizeof offset_ops);
    ram[0x630/4]=0x11000;ram[0x634/4]=0x11008;
    ram[(0x844+sizeof offset_ops)/4]=ram[0xa6c/4]=0xe28bb001;
    for(unsigned j=0;j<68;j++)ram[0xa6c/4+j]=0xe28bb001;
    cpu.r[6]=0x11100;
    for(unsigned i=0;i<64;i++){
        u32 seed=i+1;
        for(unsigned j=3;j<6;j++)cpu.r[j]=(seed=seed*1664525u+1013904223u);
        for(unsigned j=0;j<4;j++)ram[1024+j]=(seed=seed*1664525u+1013904223u);
        for(unsigned k=1;k<=sizeof offset_ops/4+1;k++)replay_run(cpu,k);
    }
    // Explicitly exercise both horizontal and vertical clipping for each
    // endpoint. An ADD after rejection detects a one-slot count error.
    ram[1024]=1024;ram[1025]=0;ram[1026]=128;ram[1027]=0;
    for(unsigned i=0;i<5;i++){
        cpu.r[3]=(i==2)?16384:0;cpu.r[4]=0;cpu.r[5]=(i==3)?16384:0;
        ram[1088]=cpu.r[3]-(i==0?16384:0);ram[1089]=0;
        ram[1090]=cpu.r[5]-(i==1?16384:0);
        for(unsigned k=1;k<=sizeof offset_ops/4+1;k++)replay_run(cpu,k);
    }
    assert(bus.offset_end==0x844+sizeof offset_ops);
    bus.map[19]=0;
    bus_put(&cpu,0x13868,0xe1a00000,bus_ptr(&cpu,0x13868,true),false);
    assert(!bus.offset_end);
    replay_run(cpu,58);
    puts("Offset rotation, clipping, alias writes and slices passed");
    // Compare register/immediate CMP and the four-step signed product
    // with the interpreter, including slices ending inside the sequence.
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[19]=0;
    const u32 arithmetic_ops[]={0xe1b08000,0x42688000,0xe0080896,0x42688000,
        0xe1580006,0xe3580102,0xeafffffe};
    const u32 edge_values[]={0,1,~0u,0x80000000u,0x7fffffffu,0x40000001u};
    memcpy(ram+4,arithmetic_ops,sizeof arithmetic_ops);
    cpu.r[15]=0x10010;
    for(unsigned i=0;i<6;i++)for(unsigned j=0;j<6;j++){
        cpu.r[0]=edge_values[i];cpu.r[6]=edge_values[j];
        cpu.psr=((i*6+j)&15u)<<28;
        for(unsigned k=1;k<=7;k++)replay_run(cpu,k);
    }
    // Change each follower via another mapping after a warm dispatch.
    cpu.r[0]=0xfffffffdu;cpu.r[6]=7;
    for(unsigned i=1;i<4;i++){
        u32 a=0x13010+4*i;
        bus_put(&cpu,a,0xe1a00000,bus_ptr(&cpu,a,true),false);
        replay_run(cpu,4);
        bus_put(&cpu,a,arithmetic_ops[i],bus_ptr(&cpu,a,true),false);
        replay_run(cpu,4);
    }
    puts("Arithmetic flags, product slice boundaries and alias writes passed");

    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT|CBIT;cpu.r[15]=0x10010;
    const u32 extent_ops[]={
        0xe89c0003,0xe1b02744,0x42622000,0xe0020290,0x42622000,
        0xe1b03745,0x42633000,0xe0030391,0x42633000,0xe1a023c2,
        0xe05283c3,0xe1b02744,0x42622000,0xe0020291,0x42622000,
        0xe1b03745,0x42633000,0xe0030390,0x42633000,0xe1a02542,
        0xe0825543,0xe59fc6d4,0xe89c0003,0xe1b02005,0x42622000,
        0xe0020290,0x42622000,0xe1b0374a,0x42633000,0xe0030391,
        0x42633000,0xe1a023c2,0xe05293c3,0xe59bc030,0xe1a0c14c,
        0xe089c50c,0xe28ccb01,0xe3580000,0xa1a02008,0xb2682000,
        0xe15c0002,0xba000016,0xe1b02005,0x42622000,0xe0020291,
        0x42622000,0xe1b0374a,0x42633000,0xe0030390,0x42633000,
        0xe1a023c2,0xe082a3c3,0xe35a0000,0xa1a0200a,0xb26a2000,
        0xe15c0002,0xba000007
    };
    memcpy(ram+4,extent_ops,sizeof extent_ops);
    ram[4+57]=ram[4+65]=0xeafffffe;
    ram[4+0x730/4]=0x11008;
    cpu.r[12]=0x11000;cpu.r[11]=0x11100;
    for(unsigned i=0;i<64;i++){
        u32 seed=i+1;
        for(unsigned j=0;j<11;j++)cpu.r[j]=(seed=seed*1664525u+1013904223u);
        for(unsigned j=0;j<4;j++)ram[1024+j]=(seed=seed*1664525u+1013904223u);
        ram[1088+12]=i%2?0:0x400000;
        for(unsigned k=1;k<=57+1;k++)replay_run(cpu,k);
    }
    assert(bus.extent_end==16+sizeof extent_ops);
    bus.map[19]=0;
    bus_put(&cpu,0x13028,0xe1a00000,bus_ptr(&cpu,0x13028,true),false);
    assert(!bus.extent_end);
    replay_run(cpu,57);
    puts("extent slice boundaries and physical alias invalidation passed");

    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT|CBIT;cpu.r[15]=0x10010;
    const u32 basis_ops[]={
        0xe1a0080b,0xe1a00820,0xe1a0882b,0xe2488c02,0xe0000092,
        0xe0010298,0xe1a00340,0xe1a012c1,0xe0060193,0xe0070094,
        0xe08a5107,0xe0855007,0xe0455106,0xe0060093,0xe0080194,
        0xe0894106,0xe0844006,0xe0844108,0xe3a0b013,0xe1a00000
    };
    memcpy(ram+4,basis_ops,sizeof basis_ops);
    ram[4+20]=ram[4+65]=0xeafffffe;
    ram[4+0x730/4]=0x11008;
    cpu.r[12]=0x11000;cpu.r[11]=0x11100;
    for(unsigned i=0;i<64;i++){
        u32 seed=i+1;
        for(unsigned j=0;j<11;j++)cpu.r[j]=(seed=seed*1664525u+1013904223u);
        for(unsigned j=0;j<4;j++)ram[1024+j]=(seed=seed*1664525u+1013904223u);
        ram[1088+12]=i%2?0:0x400000;
        for(unsigned k=1;k<=20+1;k++)replay_run(cpu,k);
    }
    assert(bus.basis_end==16+sizeof basis_ops);
    bus.map[19]=0;
    bus_put(&cpu,0x13028,0xe1a00000,bus_ptr(&cpu,0x13028,true),false);
    assert(!bus.basis_end);
    replay_run(cpu,20);
    puts("basis slice boundaries and physical alias invalidation passed");

    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT|CBIT;cpu.r[15]=0x10010;
    const u32 rotate[]={
        0xe89c0018,0xe1b05000,0x42655000,0xe0050593,0x42655000,
        0xe1b0c001,0x426cc000,0xe00c0c94,0x426cc000,0xe1a053c5,
        0xe05563cc,0xe1b05000,0x42655000,0xe0050594,0x42655000,
        0xe1b0c001,0x426cc000,0xe00c0c93,0x426cc000,0xe1a05545,
        0xe085154c,0xe51fc068,0xe89c0018,0xe1b05001,0x42655000,
        0xe0050593,0x42655000,0xe1b0c002,0x426cc000,0xe00c0c94,
        0x426cc000,0xe1a053c5,0xe05573cc,0xe1b05001,0x42655000,
        0xe0050594,0x42655000,0xe1b0c002,0x426cc000,0xe00c0c93,
        0x426cc000,0xe1a053c5,0xe08583cc,0xe51f50bc,0xe3c7003f,
        0xe7955240,0xe0000596,0xe1a008c0,0xe0020598,0xe1a028c2,
    };
    memcpy(ram+4,rotate,sizeof rotate);
    ram[54]=0xeafffffe;ram[1]=0x11008;ram[2]=0x11100;
    cpu.r[12]=0x11000;ram[1024]=1024;ram[1025]=1024;
    ram[1026]=128;ram[1027]=0;
    for(unsigned j=0;j<32;j++)ram[1088+j]=0xfffa4321+j;
    for(unsigned i=0;i<6;i++){
        cpu.r[0]=i==4?NBIT:110;cpu.r[1]=i==5?-200u:32;
        cpu.r[2]=i==0?0:i==1?NBIT:i==2?-11u:13;
        for(unsigned n=1;n<=51;n++)replay_run(cpu,n);
        if(i==1)check_service_edges(0x1100);
    }
    // Force the slow table read after the folded rotation.
    ram[2]=0x11101;
    for(unsigned n=43;n<=51;n++)replay_run(cpu,n);
    ram[2]=0x11100;
    // Projection literals are live even with a verified instruction run.
    assert(bus.point_end==16+sizeof rotate);
    ram[1]=0x11000;replay_run(cpu,50);
    ram[1]=0x11008;

    // Caller on a separate page. Check the linked target, live stack
    // writes, both clipping exits and every service boundary.
    {
        Arm start=cpu;
        bus.map[26]=2;
        cpu.r[15]=0x1a418;cpu.r[10]=0x11200;cpu.r[13]=0x11400;
        ram[0]=0x11000;ram[3]=0xe51fc014;ram[54]=0xe1a0f00e;
        const u32 caller[]={0xe8ba0027,0xe92d0c20,0xebffd6f9,
            0xe8bd0c20,0xe3570902,0xba000006,0xeafffffe};
        memcpy(ram+2048+0x418/4,caller,sizeof caller);
        ram[2048+0x44c/4]=0xeafffffe;
        ram[1153]=0;ram[1154]=3;ram[1155]=123;
        bus.point_end=0;
        for(unsigned j=0;j<3;j++){
            ram[1152]=j==0?64:j==1?33000:~0u;
            for(unsigned k=1;k<=59;k++)replay_run(cpu,k);
        }
        assert(bus.point_end==16+sizeof rotate);
        // Shift the 58-step call across each 64-step service boundary.
        for(unsigned i=1;i<=63;i++)ram[2048+0x418/4-i]=0xe1a00000;
        for(unsigned lead=1;lead<=63;lead++){
            cpu.r[15]=0x1a418-4*lead;
            ram[1152]=64;
            check_service_budget(0x13f4,lead+58);
            check_service_budget(0x13f4,lead+57);
        }
        puts("Projection service boundaries passed");
        ram[54]=0xeafffffe;cpu=start;
        puts("Projection call and stack restore passed");
    }
    // Patch the projection through a different virtual mapping.
    bus.map[19]=0;
    bus_put(&cpu,0x13088,0xe1a00000,bus_ptr(&cpu,0x13088,true),false);
    assert(!bus.point_end);
    replay_run(cpu,50);
    assert(!bus.point_end);
    bus.map[19]=-1;
    const u32 spin[]={
        0xe89e003f,0xe59e6030,0xe3560004,0xb2455802,0xa2455701,
        0xe3560008,0xa2455701,0xe0800003,0xe0811004,0xe0922005,
        0x4a00002f,0xe0433343,0xe0444344,0xe0455345,0xe8ae003f,
        0xe89e0fc0,0xe0966009,0x42866602,0xe3560602,0xc2466602,
        0xe097700a,0x42877602,0xe3570602,0xc2477602,0xe098800b,
        0x42888602,0xe3580602,0xc2488602,0xe0499449,0xe04aa44a,
        0xe04bb44b,0xe88e0fc0,0xe24ee018,
    };
    memcpy(ram,spin,sizeof spin);ram[33]=ram[59]=0xeafffffe;
    cpu.r[15]=0x10000;cpu.r[14]=0x12000;
    for(unsigned i=0;i<5;i++){
        for(unsigned n=1;n<=34;n++){
            u32 values[]={1,~0u,i==4?0:0x100000,100,-72u,200,
                0,0x200000,0x1ffffe,-15u,260,i==0?2:3,i*3};
            memcpy(ram+2048,values,sizeof values);
            replay_run(cpu,n);
        }
        if(i==1)check_service_edges(0x2000);
    }
    ram[30]=0xe1a00000;replay_run(cpu,33);
    const u32 select[]={
        0xe51f3058,0xe3530d12,0xb2833001,0xb50f3064,0xe3510a12,0xda000049,
        0xe3510905,0xda00002e,0xe3510906,0xda000013,0xe51f00ac,0xe1a04000
    };
    memcpy(ram+32,select,sizeof select);cpu.r[15]=0x10080;
    ram[1]=0x11000;ram[44]=ram[62]=ram[87]=ram[112]=0xeafffffe;
    const u32 depths[]={0x12000,0x12001,0x14000,0x14001,0x18000,0x18001,NBIT};
    for(unsigned j=0;j<sizeof depths/sizeof *depths;j++){
        cpu.r[1]=depths[j];
        for(unsigned n=1;n<=13;n++){
            ram[12]=j&1?1151:1152;
            replay_run(cpu,n);
        }
    }
    ram[39]=0xe1a00000;ram[12]=1;replay_run(cpu,12);
    // Shifted arithmetic, overlapping operands, signed overflow and
    // immediate ADD into the 26-bit PC with status bits in the base.
    const u32 shifted[]={0xe1540c25,0xe0577424,0xe09583cc,0xe285f020};
    memcpy(ram+96,shifted,sizeof shifted);
    for(unsigned j=0;j<4;j++){
        cpu.r[15]=0x10180;cpu.r[4]=j?0x80000000:255;
        cpu.r[5]=j==1?0x7fffffff:0xfc010000;
        cpu.r[7]=j==2?0x80000000:0;cpu.r[12]=j==3?0x80000000:128;
        for(unsigned n=1;n<=4;n++)replay_run(cpu,n);
    }
    memset(ram,0,3072*sizeof *ram);
}

static void branch_hint_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=0;cpu.r[15]=0x10000;
    // Cross a decoder line in both directions, change the target, then
    // reuse the same virtual addresses after swapping physical pages.
    for(unsigned page=0;page<2;page++){
        u32 *v=ram+1024*page;
        v[0]=0xea00001e;v[32]=0xe2800001+page;v[33]=0xeaffffdd;
        bus.map[16]=page;bus.map[17]=1-page;
        for(unsigned n=1;n<32;n++)replay_run(cpu,n);
        v[32]=0xe2400001;
        replay_run(cpu,31);
    }
    // Cross a page boundary. The second page now maps below the first.
    ram[1024]=0xea0003fe;ram[0]=0xe2800003;ram[1]=0xeafffbfd;
    replay_run(cpu,31);
    memset(ram,0,3072*sizeof *ram);
}

static void point_and_quotient_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT;cpu.r[15]=0x10000;
    const u32 point[]={0xe093a148,0x5094b149,0x4a000006,0xe35a0f4f,0xb35b00fe,
                       0xb087a00a,0xb08aa30b,0xb7eae40b,0xb5cae001,0xb5cae140};
    cpu.r[14]=0xa5;
    for(unsigned src=8;src<=10;src+=2)for(unsigned len=8;len<=10;len++){
        memcpy(ram,point,sizeof point);
        ram[0]+=src-8;ram[1]+=src-8;ram[2]+=len-10;
        ram[len]=0xeafffffe;
        cpu.r[src]=-4u;cpu.r[src+1]=3;
        for(unsigned i=0;i<7;i++){
            cpu.r[7]=i==6?0x11ff8:0x12000;
            cpu.r[3]=i==0?0:i==1?317:i==2?316:4;
            cpu.r[4]=i==3?~0u:i==4?254:0;
            for(unsigned n=1;n<=len;n++){
                memset(ram+1024,0,8192);
                replay_run(cpu,n);
            }
        }
        ram[6]=0xe1a00000;replay_run(cpu,len);
    }
    for(unsigned i=0;i<33;i++){
        u32 *a=ram+4*i,*b=ram+133+6*i;
        a[0]=0xe1510000;a[1]=0x31a01081;a[2]=0x31a02082;a[3]=0x2a00007f-4*i;
        b[0]=0xe1500001;b[1]=0x20400001;b[2]=0x20833002;
        b[3]=0xe1b020a2;b[4]=0x11a010a1;b[5]=0x0a0000bf-6*i;
    }
    ram[132]=0xe3a03000;ram[331]=0xeafffffe;
    const u32 pairs[][2]={{0,1},{8,8},{13,3},{4095,1},{0x7fffffff,3},{17,0},{9,0x80000000}};
    for(unsigned i=0;i<sizeof pairs/sizeof *pairs;i++){
        cpu.r[0]=pairs[i][0];cpu.r[1]=pairs[i][1];cpu.r[2]=1;
        for(unsigned n=1;n<=322;n++)replay_run(cpu,n);
        if(i==3)check_service_edges(0x2000);
    }
    cpu.r[0]=19;cpu.r[1]=3;
    ram[140]=0xe1a00000;replay_run(cpu,51);
    memset(ram,0,3072*sizeof *ram);
}

// Cross a 4 KiB boundary inside a 32 KiB mapping. The second page
// must remain observable to display, DMA and code invalidation.
static void mapped_plot_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.shift=15;bus.map[2]=0;
    bus.reg[0]=8192;bus.reg[3]=16384;
    cpu.psr=VBIT;cpu.r[15]=0x10000;
    cpu.r[0]=0x77;cpu.r[1]=0xaa;cpu.r[2]=0x11ffc;
    for(unsigned i=0;i<80;i++)ram[i]=i&1?0xe4c21001:0xe4c20001;
    ram[80]=0xeafffffe;
    for(unsigned n=1;n<=81;n++){
        memset(ram+2047,0,84);
        replay_run(cpu,n);
    }
    check_service_edges(0x2000);
    bus.reg[3]=8192;replay_run(cpu,80);
    bus.reg[3]=16384;bus.code_pages[2]=1;replay_run(cpu,80);
    // Signed mask shift, then an immediate PC load across a line.
    cpu.r[9]=0x11000;cpu.r[6]=0xff000000;
    ram[0]=0xe0093546;ram[1]=0xe599f03c;
    ram[1024+15]=0xf0010083;ram[32]=0xe2800001;ram[33]=0xeafffffe;
    for(unsigned n=1;n<=6;n++)replay_run(cpu,n);
    cpu.r[9]++;replay_run(cpu,2);
    memset(ram,0,3072*sizeof *ram);
}

static void graphics_runs_test(void){
    mapped_plot_test();
    late_geometry_test();
    branch_hint_test();
    point_and_quotient_test();
    mesh_stream_test();
    span_rows_test();
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    cpu.psr=VBIT;cpu.r[15]=0x10000;
    const u32 loops[][6]={
        {0xe25aa001,0x41b0f00e,0xe7dc900a,0xe08b9409,0xe78c910a,0xeafffff9},
        {0xe2522001,0x41b0f00e,0xe7d13002,0xe35300ff,0x17c03002,0xeafffff9}
    };
    for(unsigned k=0;k<2;k++){
        memcpy(ram,loops[k],24);
        cpu.r[10]=cpu.r[2]=12;cpu.r[12]=cpu.r[1]=0x11000;
        cpu.r[0]=0x11ffd;cpu.r[11]=0xff0000;
        for(unsigned n=1;n<=72;n++){
            ram[1024]=0xff806020;ram[1025]=0x1234ff00;ram[1026]=0xaabbccdd;
            replay_run(cpu,n);
        }
        ram[5]=0xe1a00000;replay_run(cpu,6);
    }
    const u32 project[]={
        0xe8bc01ff,0xe3c1103f,0xe79a1241,0xe0090190,0xe1a008c9,0xe0090192,0xe1a028c9,
        0xe25bb001,0x4a000011,0xe3c4403f,0xe79a4244,0xe0090493,0xe1a038c9,0xe0090495,
        0xe1a058c9,0xe25bb001,0x4a00000b,0xe3c7703f,0xe79a7247,0xe0090796,0xe1a068c9,
        0xe0090798,0xe1a088c9,0xe8ae016d,0xe25bb001,0x5affffe5
    };
    memcpy(ram,project,sizeof project);
    cpu.r[10]=0x11000;cpu.r[12]=0x11100;cpu.r[14]=0x12000;cpu.r[11]=5;
    ram[1024]=0x12345;ram[1025]=0x8765;
    for(unsigned j=0;j<6;j++){
        ram[1088+j*3]=~(j*111u);ram[1089+j*3]=j*16;ram[1090+j*3]=j*5678;
    }
    for(unsigned n=1;n<=52;n++)replay_run(cpu,n);
    ram[26]=0xeafffffe;fixture_writes();check_service_edges(0x2000);
    // Exercise the same 24-byte STM off screen, within a row, across
    // two rows, across screen start and overlapping the cursor.
    Bus original=bus;
    const unsigned bases[]={0x40000,8192,8192-304,8192+16,0x40000};
    for(unsigned j=0;j<5;j++){
        bus=original;
        memset(bus.dirty,0,sizeof bus.dirty);bus.cursor_dirty=0;
        bus.reg[0]=bases[j];bus.reg[3]=j==4?8192+16:0;
        replay_run(cpu,26);
        assert(bus.dirty[0]==(j==1 || j==3?1u:j==2?3u:0u));
        assert(bus.cursor_dirty==(j==4));
    }
    bus=original;
    ram[20]=0xe1a00000;replay_run(cpu,26);
    memset(ram,0,3072*sizeof *ram);
}

// Short budgets around the linked 15-instruction tail and 36-instruction
// object update must be indistinguishable from ordinary ARM2 stepping.
static void motion_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;
    static const u32 body[]={
        0xe8935f00,0xe04bb34b,0xe04cc34c,0xe04ee34e,0xe088800b,0xe089900c,
        0xe09aa00e,0x43a0a000,0x426ee000,0xe8835f00,0xe3570010,0xa1a01005,
        0xabfff7d9,0xe1a00006,0xeaffffd1
    };
    static const u32 head[]={
        0xe5902008,0xe3520001,0x1affff55,0xe5906004,0xe5903020,0xe590400c,
        0xe3540014,0xba000009
    };
    static const u32 middle[]={
        0xe3540004,0xe5907010,0xb2877001,0x02877003,0xc2877002,0xe5807010,
        0xe3570010,0xaa00000e,0xe3540002,0x13540004,0x092d0001,0x0a00000a,0xe2803014
    };

    memcpy(ram,head,sizeof head);
    memcpy(ram+18,middle,sizeof middle);
    memcpy(ram+31,body,sizeof body);
    cpu.psr=VBIT;cpu.r[15]=0x10000+124;
    cpu.r[3]=0x11014;cpu.r[6]=0x11080;cpu.r[7]=3;
    for(unsigned n=1;n<=51;n++){
        for(unsigned j=0;j<2;j++){
            u32 *obj=ram+1024+32*j;
            obj[1]=0x11080;obj[2]=1;obj[3]=3;obj[4]=0;
            obj[5]=4;obj[6]=9;obj[7]=1;
            obj[8]=~400u;obj[9]=129;obj[10]=~90u;
        }
        replay_run(cpu,n);
    }
    // Look past a service boundary only if inputs, timers, and sample
    // buffers stay clear. Compare the first 87 steps with the interpreter.
    for(unsigned j=0;j<5;j++){
        Bus saved=bus;
        u32 original[64],expected[64];
        memcpy(original,ram+1024,sizeof original);
        if(j==1){bus.timer[0]=16;bus.running=1;}
        if(j==2)bus.delay=64;
        if(j==3){bus.control=0x800;bus.soundpos=bus.soundbase=0x1090;bus.soundend=0x10b0;}
        if(j==4)bus.vsync=bus.ticks-159940;
        Bus start=bus;
        Arm ref=cpu,fast=cpu;
        bus.reference=1;advance(&ref,87);
        memcpy(expected,ram+1024,sizeof expected);
        Bus end=bus;
        memcpy(ram+1024,original,sizeof original);
        bus=start;advance(&fast,87);
        assert(!memcmp(&fast,&ref,sizeof fast));
        assert(!memcmp(ram+1024,expected,sizeof expected));
        assert(!bus.ahead && !bus.lookahead);
        assert(bus.ticks==end.ticks && bus.vsync==end.vsync && bus.delay==end.delay);
        assert(bus.soundpos==end.soundpos && bus.samples==end.samples);
        assert(!memcmp(bus.timer,end.timer,sizeof end.timer));
        assert(!memcmp(bus.ioc,end.ioc,sizeof end.ioc));
        assert(bus.ramreads==end.ramreads && bus.ramwrites==end.ramwrites);
        assert(bus.motion_steps-start.motion_steps==(j?66u:87u));
        memcpy(ram+1024,original,sizeof original);
        bus=saved;
    }
    assert(bus.motion_steps);
    ram[32]=0xe1a00000;
    replay_run(cpu,15);
    memset(ram,0,3072*sizeof *ram);
}
