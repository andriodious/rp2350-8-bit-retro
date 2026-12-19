// SPDX-License-Identifier: GPL-3.0-only
#include "rotation.inc"

static void reject_chain_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=2;
    memset(ram,0,3072*sizeof *ram);
    const u32 prefix[]={0xe59b2008,0xe3520001,0x18bd8000,0xe92d0870,0xe28bb00c,0xe28b1008};
    memcpy(ram,prefix,sizeof prefix);
    u32 *v=ram+6;
    memcpy(v,rotation_ops,sizeof rotation_ops);
    v[99]=0xe8bd0870;v[100]=0xe59bb004;v[101]=0xeaffff93;
    v[0x1e8/4]=0x11010;v[0x1ec/4]=0x11018;
    ram[1028]=ram[1030]=128;
    cpu.psr=0;cpu.r[15]=0x10018;cpu.r[1]=0x11000;
    cpu.r[13]=0x12000;cpu.r[4]=4097u<<14;
    ram[2048]=cpu.r[4];
    ram[1089]=0x11140;ram[1090]=1;
    ram[1105]=0x11100;ram[1106]=1;
    for(unsigned n=1;n<=227;n++){
        ram[2051]=0x11100;
        replay_run(cpu,n);
    }
    ram[2051]=0x11100;
    check_service_edges(0x2000);
    ram[1106]=0;ram[2052]=0x10018;
    replay_run(cpu,65);
    v[101]=0xe1a00000;replay_run(cpu,61);
    memset(ram,0,3072*sizeof *ram);
}

static void rotation_test(void){
    reject_chain_test();
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;
    bus.map[16]=0;bus.map[17]=1;bus.map[18]=0;
    for(unsigned i=0;i<256;i++)ram[i]=0xe1a00000;
    memcpy(ram,rotation_ops,sizeof rotation_ops);
    ram[0x1e8/4]=0x11010;ram[0x1ec/4]=0x11018;
    cpu.psr=0;cpu.r[15]=0x10000;cpu.r[1]=0x11000;
    memset(ram+1024,0,32);
    ram[1028]=ram[1030]=128;
    for(unsigned n=1;n<=ROTATION_OPS;n++)replay_run(cpu,n);
    assert(bus.rotation_end==sizeof rotation_ops);
    // The first clip takes a shorter path and must leave r10 untouched
    // after subtraction. The second clip must publish the rotated height.
    for(unsigned j=0;j<3;j++){
        Arm a=cpu;
        if(j==1)a.r[4]=4097u<<14;
        if(j==2)a.r[6]=4097u<<14;
        check_budget(a,ROTATION_OPS);
        advance(&a,ROTATION_OPS);
        assert(a.r[15]==0x10000+(j==0?284:j==1?0x18c+60:0x18c));
    }
    Bus saved=bus;
    for(unsigned j=0;j<4;j++){
        bus=saved;
        if(j==0){bus.timer[0]=16;bus.running=1;bus.ioc[24]=32;}
        if(j==1){bus.vsync=bus.ticks-159940;bus.ioc[24]=8;}
        if(j==2){bus.delay=64;bus.ioc[40]=128;bus.ioc[32]=0;}
        if(j==3){bus.control=0x800;bus.soundend=8;bus.queued=1;
                 bus.audio_time=64;bus.vid[48]=0;bus.ioc[40]=2;}
        check_budget(cpu,ROTATION_OPS);
    }
    bus=saved;
    // Exercise both signs, wrapped products, exact bounds and side exits.
    u32 state=0x781f45b3;
    for(unsigned j=0;j<2048;j++){
        Arm a=cpu;
        for(unsigned i=0;i<8;i++){
            state=1664525u*state+1013904223u;
            ram[1024+i]=state;
        }
        for(unsigned i=0;i<3;i++){
            state=1664525u*state+1013904223u;
            u32 delta=(state&0x3fffffff)-0x20000000;
            if(j<12 && i==j/4)delta=(j&2?0xd0000000u-(j&1):0x30000000u+(j&1));
            a.r[i+4]=ram[1024+i]+delta;
        }
        a.psr=state&0xf0000000;
        replay_run(a,ROTATION_OPS);
    }
    // An aliased write anywhere in the sequence must invalidate it.
    for(unsigned i=0;i<ROTATION_OPS;i++){
        bus_put(&cpu,0x12000+4*i,0xe1a00000,ram+i,false);
        assert(!bus.rotation_end);
        bus_put(&cpu,0x12000+4*i,rotation_ops[i],ram+i,false);
        replay_run(cpu,ROTATION_OPS);
        assert(bus.rotation_end==sizeof rotation_ops);
    }
    // A modified arithmetic instruction must take the ordinary path.
    bus_put(&cpu,0x12004,0xe0844001,ram+1,false);
    replay_run(cpu,ROTATION_OPS);
    assert(!bus.rotation_end);
    memset(ram,0,3072*sizeof *ram);
    puts("Rotation, clipping, event boundaries and aliased code writes passed");
}

// Verify the broadcast, short service slices and changed source words.
static void broadcast_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=0;bus.map[17]=1;bus.map[18]=0;
    cpu.psr=0;cpu.r[15]=0x10000;cpu.r[3]=0x1113f;
    cpu.r[5]=0xa5a55a5a;
    for(unsigned i=0;i<7;i++)ram[i]=0xe1a06005u+(i<<12);
    for(unsigned i=7;i<17;i++)ram[i]=0xe8231fe0;
    for(unsigned n=1;n<=17;n++){
        memset(ram+1024,0,320);
        replay_run(cpu,n);
    }
    assert(bus.fill_steps);
    for(unsigned i=0;i<7;i++){
        u32 saved=ram[i];
        bus_put(&cpu,0x12000+i*4,saved+1,ram+i,false);
        replay_run(cpu,17);
        bus_put(&cpu,0x12000+i*4,saved,ram+i,false);
    }
    memset(ram,0,3072*sizeof *ram);
}
