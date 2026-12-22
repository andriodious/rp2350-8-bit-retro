#include "boot_colours.h"
// Same 480 x 240 packed rows and doubled 5 x 7 glyphs as boot_banner.c.
// The LCD repeats each row twice. Only the desktop uses 256 source rows.
static void panel_text(uint32_t pixels[][BOARD_DISPLAY_ROW_WORDS],unsigned x,unsigned y,const char *s,unsigned ink){
    for(;*s && x+10<=464;s++,x+=12){
        char ch=*s;
        if(ch>='a' && ch<='z')ch-='a'-'A';
        const char *g=strchr(alphabet,ch);
        if(!g)continue;
        for(unsigned j=0;j<7;j++)for(unsigned i=0;i<5;i++){
            if(!(glyphs[g-alphabet][j]&(16>>i)))continue;
            unsigned col=x+2*i;
            pixels[y+j][col/8]|=(ink*17u)<<((col%8)*4);
        }
    }
}
static void boot_text(unsigned x,unsigned y,const char *s,unsigned ink){
    panel_text(fb,x,y,s,ink);
}
static void line(unsigned y,const char *text,unsigned ink){
    for(unsigned j=0;j<7;j++)memset(fb[y+j],0,240);
    boot_text(20,y,text,ink);
}
static void boot_header(void){
    boot_text(132,20,"RP2350",7);
    boot_text(132,34,"8-BIT RETRO",7);
    boot_text(132,48,"ACORN A3000",7);
    char build[40];
    snprintf(build,sizeof build,"BUILD " DIAG_VERSION " / %u MHZ / ARM2",
             (unsigned)(clock_get_hz(clk_sys)/1000000u));
    line(63,build,7);
    line(202,"WEB: 8BITRETRO.LOCAL",7);
}
static void __attribute__((noinline,section(".flashdata.boot_gauge")))
boot_gauge(unsigned done,unsigned total){
    for(unsigned y=89;y<93;y++)for(unsigned x=20;x<460;x+=2){
        unsigned shift=(x%8)*4;
        unsigned colour=(x-20)*total<done*440?0x22:0x11;
        fb[y][x/8]=(fb[y][x/8]&~(255u<<shift))|(colour<<shift);
    }
}
static void boot_progress(unsigned done,u32 pc,u32 base){
    char label[40];
    snprintf(label,sizeof label,"BASE %08X   PC %08X   %3uM",base,pc,done);
    line(99,label,7);
    boot_gauge(done,140);
}
static void boot_status_rows(const char *wifi,const char *joystick,const char *keyboard,const char *mouse,bool online){
    enum { NSTATUS=4 };
    static char previous[NSTATUS][40];
    static unsigned previous_ink[NSTATUS];
    const char *values[NSTATUS]={wifi,boot_device_label(joystick),
        boot_device_label(keyboard),boot_device_label(mouse)};
    const char *names[NSTATUS]={"","JOYSTICK: ","KEYBOARD: ","MOUSE   : "};
    const unsigned rows[NSTATUS]={127,155,168,181};
    char label[40];
    for(unsigned i=0;i<NSTATUS;i++){
        snprintf(label,sizeof label,"%s%s",names[i],values[i]);
        unsigned ink=boot_status_ink(i,values[i],online);
        if(ink!=previous_ink[i] || strcmp(previous[i],label)){
            strcpy(previous[i],label);
            previous_ink[i]=ink;
            line(rows[i],label,ink);
        }
    }
}
