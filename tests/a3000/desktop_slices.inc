// Compare all service-slice lengths against the single-step ARM2 reference.
// The fixture uses the user's ROM, with all data writes in replay_run's
// saved range. Reset the bus before booting the real desktop.
static void desktop_slices(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    if(!bus.line_ok || !bus.search_ok)return;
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
    assert(bus.batched);
    cpu.r[15]=HIGH+0x71a64;cpu.r[5]=0x100;cpu.r[6]=128;cpu.r[7]=0x300;
    cpu.r[0]=100;
    for(int j=0;j<8;j++)ram[64+j]=j&1?0x80000000u:0x400;
    ram[0x400/4]=0x100000;ram[0x4fc/4]=101;
    for(unsigned n=1;n<=64;n++)replay_run(cpu,n);
    assert(bus.scansteps);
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
