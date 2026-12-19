// Compare complete geometry paths and every partial instruction budget.
static void large_geometry_test(void){
    static const u32 packet[]={
        0xe59b0000,0xe3500010,0xe1a0000e,0xd2891801,0xc2891a0e,0xe3c9603f,
        0xe3560c02,0xb3a06c02,0xe59f7054,0xe7977246,0xe0080897,0xe00a0a97,
        0xe1a088c8,0xe1a0a8ca,0xe28880a0,0xe28aa080,0xe3a02003,0xe59b901c,
        0xe3590000,0xd3a09001,0xe3590004,0xc3a09001,0xe1a07917,0xe8ae0d84,
        0xe1a02000
    };
    static const u32 prefix[]={0xe89b0060,0xe3550010,0xba00000b};
    static const u32 scale[]={
        0xe3550000,0xb1a02102,0xd28f70fc,0x01a020c2,0xc28f7f41,0xc1a02082,
        0xe3550003,0xa1a02182,0xa28f7f46,0xe3550005,0xa28f70fc,0xe2555005,
        0x43a05000,0xe1a02552,0xe7d70006,0xe2866001,0xe7d71006,0xe51f9058,
        0xe1b0a4c2,0x43a0a000,0xe35a000f,0xca000007
    };
    static const u32 face[]={
        0xe8bc0215,0xe8900003,0xe892000c,0xe8940030,0xe0426000,
        0xe0448002,0xe0557003,0x42677000,0xe0070796,0x42677000,
        0xe0536001,0x42666000,0xe0060698,0x42666000,0xe0577006
    };
    static const u32 reject[]={0xe08cc109,0xe24cc008,0xe25bb001,0x5affffdc};
    static const u32 tri[]={0xca00001d,0xe49ce004,0xe92d1c00,0xe8aa003f,
        0xe88a0003,0xe1a00009,0xe28f1e1d,0xe7d1100e,0xeb0017bb};
    static const u32 quad[]={0xe8bc4040,0xe89600c0,0xe92d1c00,0xe8aa00ff,
        0xe88a0003,0xe1a00009,0xe28f1f62,0xe7d1100e,0xeb0017a9};

    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=0;
    memset(ram,0,3072*sizeof *ram);
    memcpy(ram,rotation_ops,sizeof rotation_ops);
    memcpy(ram+71,packet,sizeof packet);
    ram[0x1e8/4]=0x11010;ram[0x1ec/4]=0x11018;
    ram[1028]=ram[1030]=128;
    ram[0x198/4]=0x11100;
    cpu.psr=0;cpu.r[15]=0x10000;cpu.r[1]=0x11000;
    cpu.r[11]=0x11040;cpu.r[14]=0x11800;
    cpu.r[4]=123<<14;cpu.r[6]=0u-(28<<14);
    for(unsigned n=1;n<=96;n++)replay_run(cpu,n);
    assert(bus.packet_end==384);
    for(unsigned i=0;i<256;i++){
        ram[1040]=i;ram[1047]=i%7-1;ram[1024+0x120/4]=0x9876543u*i;
        replay_run(cpu,96);
    }
    for(unsigned i=71;i<96;i++){
        bus_put(&cpu,0x12000+i*4,ram[i],ram+i,false);
        assert(!bus.packet_end);
        replay_run(cpu,96);assert(bus.packet_end);
    }
    for(unsigned j=0;j<4;j++){
        Bus saved=bus;
        if(j==0){bus.running=1;bus.timer[0]=16;bus.ioc[24]=32;}
        if(j==1)bus.delay=64;
        if(j==2){bus.control=0x800;bus.soundpos=bus.soundbase=0x1800;bus.soundend=0x1810;}
        Arm a=cpu;
        bus.lookahead=32;execute(&a,64);
        assert(bus.ahead==(j<2?0:j==2?7:32));
        bus=saved;
    }
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=0;
    memcpy(ram,prefix,sizeof prefix);memcpy(ram+15,scale,sizeof scale);
    ram[12]=0x11060;
    cpu.psr=0;cpu.r[15]=0x10000;cpu.r[11]=0x11000;
    for(unsigned i=78;i<115;i++)ram[i]=0x12345678u*i;
    for(unsigned j=0;j<256;j++){
        ram[1024]=j%18-2;ram[1025]=j%9;
        cpu.r[2]=j*0x86421u;
        for(unsigned n=1;n<=25;n++)replay_run(cpu,n);
    }
    assert(bus.scale_end==148);
    bus_put(&cpu,0x12040,0xe1a00000,ram+16,false);
    assert(!bus.scale_end);replay_run(cpu,25);assert(!bus.scale_end);
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=0;
    memcpy(ram,face,sizeof face);ram[15]=0x4a00000e;
    ram[16]=0xe3590004;ram[17]=0x0a000011;
    memcpy(ram+18,tri,sizeof tri);memcpy(ram+31,reject,sizeof reject);
    memcpy(ram+36,quad,sizeof quad);
    cpu.psr=0;cpu.r[15]=0x10000;cpu.r[12]=0x11000;
    cpu.r[10]=0x11400;cpu.r[13]=0x11800;
    for(unsigned j=0;j<3;j++){
        for(unsigned k=0;k<3;k++)ram[1024+k]=0x11080+8*k;
        ram[1027]=j==1?4:3;ram[1028]=j==1?0x11098:3;ram[1029]=4;
        ram[1056]=ram[1057]=ram[1059]=0;ram[1058]=10;
        ram[1060]=10;ram[1061]=j==2?~3u:4;
        for(unsigned n=1;n<=(j==2?20:27);n++)replay_run(cpu,n);
    }
    // Consecutive rejected triangles may advance across service slices.
    // Each next record begins five words after the previous one.
    cpu.r[11]=8;
    for(unsigned j=0;j<9;j++){
        for(unsigned k=0;k<3;k++)ram[1024+j*5+k]=0x11200+8*k;
        ram[1024+j*5+3]=3;
    }
    ram[1152]=ram[1153]=ram[1155]=0;
    ram[1154]=10;ram[1156]=10;ram[1157]=~3u;
    for(unsigned n=1;n<=180;n++)replay_run(cpu,n);
    check_service_edges(0x1800);
    assert(bus.face_end==64);
    bus_put(&cpu,0x12004,ram[1],ram+1,false);
    assert(!bus.face_end);
    memset(ram,0,3072*sizeof *ram);
    puts("Large geometry paths and alias invalidation passed");
}
