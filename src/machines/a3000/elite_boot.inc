// SPDX-License-Identifier: GPL-3.0-only
// Boot only. Verify the actual Mode 12 pixels at both Select targets.
// Commander saves change the catalogue and whole-disc CRC, not the application.
#ifdef __ARM_ARCH_8M_MAIN__
#define BOOT_ONLY __attribute__((noinline,section(".flashdata.elite_boot")))
#else
#define BOOT_ONLY
#endif
static BOOT_ONLY bool elite_icon(unsigned x,unsigned y,u32 expected){
    if(machine.vid[56]!=0xe000007a || machine.reg[0] || machine.reason ||
       machine.unmapped || drive_errors || machine.head!=machine.tail ||
       machine.dx || machine.dy)return false;
    volatile const uint8_t *pixels=(volatile const uint8_t*)machine.ram;
    u32 hash=2166136261u;
    for(unsigned row=y-6;row<y+6;row++)
        for(unsigned col=x/2-5;col<x/2+5;col++)
            hash=(hash^pixels[row*320+col])*16777619u;
    return hash==expected;
}
static BOOT_ONLY void elite_boot_wait(unsigned count){
    while(count-- && !machine.reason){
        advance(&cpu,800);
        if(!(count%5)){service();boot_connections();}
    }
}
// With drive 4 present the first icon is the hard disc. Only open the
// adjacent floppy for a verified Elite application, with or without a plugin.
// Leave the original floppy-only desktop sequence unchanged.
static BOOT_ONLY bool open_boot_floppy(bool hard_disc){
    if(hard_disc && (!elite_crc || strcasecmp(mounted,"Elite.adf") ||
                     !elite_icon(112,240,0x379f4c4bu)))return false;
    line(216,"OPENING DRIVE 0",7);
    for(unsigned stage=0;stage<3;stage++){
        if(hard_disc && stage==0){
            machine.dx=2*(112-pointer_x(&machine));
            machine.dy=4*(pointer_y(&machine)-238)+2; // Preserve the desktop half-pixel phase.
        }else{
            if(hard_disc && stage==1 &&
               (pointer_x(&machine)<92 || pointer_x(&machine)>133 ||
                pointer_y(&machine)<235 || pointer_y(&machine)>244 ||
                !elite_icon(112,240,0x379f4c4bu)))return false;
            trial(&machine,stage);
        }
        for(unsigned i=0;i<TEST_STEPS;i+=4000){
            advance(&cpu,4000);service();boot_connections();
        }
    }
    return true;
}
static BOOT_ONLY void boot_elite(void){
    if(!elite_crc || strcasecmp(mounted,"Elite.adf") ||
       !elite_icon(48,24,0x5ab5b25du))return;
    line(216,"STARTING ELITE...",7);
    machine.elite_media=1;
    machine.dx=2*(48-pointer_x(&machine));machine.dy=4*(pointer_y(&machine)-24);
    elite_boot_wait(600);
    if(pointer_x(&machine)!=48 || pointer_y(&machine)!=24 ||
       !elite_icon(48,24,0x5ab5b25du))return;
    key(&machine,112,true);elite_boot_wait(160);
    key(&machine,112,false);elite_boot_wait(140);
    if(machine.head!=machine.tail || machine.reason)return;
    key(&machine,112,true);elite_boot_wait(160);
    key(&machine,112,false);
    // The first double-click installs the icon. Wait at most three guest
    // seconds and never retry a click or load a commander here.
    for(unsigned n=0;n<75 && !machine.reason;n++){
        elite_boot_wait(400);
        if(!elite_icon(509,237,0x940003cbu))continue;
        machine.dx=2*(509-pointer_x(&machine));machine.dy=4*(pointer_y(&machine)-237)-2;
        elite_boot_wait(900);
        if(pointer_x(&machine)!=509 || pointer_y(&machine)!=237 ||
           !elite_icon(509,237,0x940003cbu))return;
        key(&machine,112,true);elite_boot_wait(180);
        key(&machine,112,false);elite_boot_wait(220);
        return;
    }
}
#undef BOOT_ONLY
