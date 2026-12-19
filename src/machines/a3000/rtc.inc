// IOC control bits 1 and 0 drive the emulated open-drain SCL and SDA.
static void rtc_edge(Bus*b,unsigned v){
    unsigned old=b->ioc[0]&3;v&=3;
    if(old==3&&v==2){b->phase=1;b->bit=0;b->pull=0;b->data=0;return;}
    if(old==2&&v==3){b->phase=0;b->pull=0;return;}
    if(!b->phase)return;
    if(!(old&2)&&(v&2)){
        if(b->bit<8)b->data=(b->data<<1)|(v&1);
        else if(b->phase==4)b->nack=v&1;
        b->bit++;
    }
    if((old&2)&&!(v&2)){
        if(b->bit==8){
            b->pull=b->phase==1?((b->data&254)==160):b->phase!=4;
        }else if(b->bit==9){
            unsigned d=b->data;
            switch(b->phase){
            case 1:b->phase=(d&254)!=160?0:(d&1)?4:2;break;
            case 2:b->index=d;b->phase=3;break;
            case 3:b->nv[b->index++]=d;b->nvwrites++;break;
            case 4:b->index++;b->nvreads++;if(b->nack)b->phase=0;break;
            }
            b->pull=0;b->bit=0;b->data=0;
        }
        if(b->phase==4&&b->bit<8)b->pull=!(b->nv[b->index]&(128>>b->bit));
    }
}
