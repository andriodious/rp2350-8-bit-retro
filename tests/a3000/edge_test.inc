// SPDX-License-Identifier: GPL-3.0-only
// One synthetic store per reset. Exercise the same guest instruction on
// the direct and reference paths, including the edges of the allowed row.
static void edge_tests(void){
    for(unsigned ref=0;ref<2;ref++){
        for(unsigned test=0;test<17;test++){
            reset_bus(&machine,&cpu,ram,rom,ROM_SIZE);
            machine.live=1;machine.overlay=0;machine.shift=15;
            machine.vid[56]=0xe000007c;
            machine.elite_media=1;
            machine.map[5]=2;machine.map[9]=3;machine.map[0x1fd8000>>15]=0;
            unsigned pc=0x2809c,x=117;
            u32 insn=0xe4c61000,base=0x1fd8000;
            u32 *r=cpu.r;
            set_status(&cpu,0);
            r[0]=r[10]=120;r[7]=121;r[1]=19;r[5]=r[9]=~0u;r[12]=-320u;
            ram[0]=0;ram[3*8192+0x5b44/4]=base;
            switch(test){
            case 0:case 1:case 2:case 3:pc+=44*test;break;
            case 4:x=0;break;
            case 5:x=319;break;
            case 6:machine.elite_media=0;break;
            case 7:machine.vid[56]=0;break;
            case 8:pc+=4;break;
            case 9:insn=0xe4961000;break; // load
            case 10:insn=0xe4861000;break; // word store
            case 11:r[7]--;break;
            case 12:r[9]=0;break;
            case 13:ram[3*8192+0x5b44/4]=base+320;break;
            case 14:x=~0u;break;
            case 15:r[10]--;break;
            case 16:x=320;break; // valid first pixel
            }
            r[6]=base-320+x;r[8]=x;r[15]=pc;
            ram[2*8192+(pc&32767)/4]=insn;
            if(ref)execute_v3(&cpu,1);else execute(&cpu,1);
            if(test<6||test==16){
                assert(!machine.unmapped&&!cpu.exceptions&&r[15]==pc+4);
                assert(machine.elite_clips==(test<6));
                assert(r[6]==base-320+x&&ram[0]==(test==16?19:0));
            }else{
                assert(machine.unmapped==1&&machine.firstfault==base-320+x);
                assert(!machine.elite_clips&&cpu.last_vector==16&&r[15]==16);
            }
        }
    }
    memset(ram,0,sizeof ram);
    reset_bus(&machine,&cpu,ram,rom,ROM_SIZE);
}
