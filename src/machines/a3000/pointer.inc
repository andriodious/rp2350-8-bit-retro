// RISC OS 3.11 mouse workspace in this verified 2 MiB configuration.
// Read only. Send all movement via the emulated keyboard protocol.
static unsigned os_x(void){return machine.ram[0x805b4/4];}
static unsigned os_y(void){return machine.ram[0x805b8/4];}
typedef struct {unsigned short x,y,button;} Target;
static Target targets[5];
static unsigned front,back,phase,when,missed,peak,clicks;
static void aim(unsigned x,unsigned y,unsigned button){
    if(back-front>=5){missed++;return;}
    targets[back++%5]=(Target){(8*x+4)/3,1022-y*4,button};
}
static void pointer_step(void){
    if(front==back)return;
    Target t=targets[front%5];
    if(phase==2){
        if(machine.ticks-when<128000||machine.tail-machine.head>=128)return;
        panel_key(t.button,false);phase=0;front++;clicks++;return;
    }
    if(!phase){when=machine.ticks;phase=1;}
    if(machine.ticks-when>1600000){missed++;front++;phase=0;return;}
    if(machine.dx||machine.dy||machine.stage||machine.delay||machine.tail!=machine.head)return;
    unsigned x=os_x(),y=os_y(),sx=machine.ram[0x805c0/4],sy=machine.ram[0x805c4/4];
    if(x>=1280||y>=1024||!sx||!sy||sx>4||sy>4)return;
    int dx=((int)t.x-(int)x)/(int)sx,dy=((int)t.y-(int)y)/(int)sy;
    if(dx||dy){machine.dx=dx;machine.dy=dy;return;}
    if(!t.button){front++;phase=0;return;}
    panel_key(t.button,true);when=machine.ticks;phase=2;
}
static unsigned fingers,first_x,first_y,began;
static bool sliding;
static void gesture(unsigned n,unsigned x,unsigned y,unsigned now){
    if(!fingers){first_x=x;first_y=y;began=now;sliding=false;}
    if(n>fingers)fingers=n;
    if(fingers>peak)peak=fingers;
    if(!n){
        if(!sliding)aim(first_x,first_y,fingers==3||now-began>=550000?114:111+fingers);
        fingers=0;return;
    }
    if(fingers==1&&y<256){
        int dx=(int)x-first_x,dy=(int)y-first_y;
        if(dx*dx+dy*dy>100)sliding=true;
        if(sliding){
            if(back!=front&&!targets[(back-1)%5].button){
                targets[(back-1)%5]=(Target){(8*x+4)/3,1022-y*4,0};when=machine.ticks;
            }else aim(x,y,0);
        }
    }
}
