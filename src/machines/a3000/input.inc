static void send_byte(Bus*b,unsigned x){b->rx=x;b->delay=2048;}
static void command(Bus*b,unsigned v){
    b->tx++;
    if(v>=253){b->stage=b->mode=0;send_byte(b,v);}
    else if(v==32)send_byte(b,0x81);
    else if(v==34)b->poll=1;
    else if((v&240)==64)send_byte(b,0xe0|(v&15));
    else if(v==63&&b->stage==1){send_byte(b,b->second);b->stage=2;}
    else if((v&252)==48){b->mode=v&3;if(b->stage==2)b->acks++;b->stage=0;}
}
void key(Bus*b,unsigned code,bool down){
    if(b->tail-b->head<128)b->queue[b->tail++&127]=code|(down?0:128);
}
static int limit(int n){return n>63?63:n< -63?-63:n;}
static void service_input(Bus*b,unsigned dt){
    if(b->delay){
        if(b->delay>dt)b->delay-=dt;
        else{b->delay=0;b->ioc[32]|=128;}
    }else if(!(b->ioc[32]&128)&&!b->stage){
        if((b->mode&1)&&b->tail!=b->head){
            unsigned k=b->queue[b->head&127],code=k&128?208:192;
            if((k&127)<112&&(int32_t)(b->release_at-b->ticks)>0&&b->release_at-b->ticks<=180000)return;
            if((k&127)<112)b->release_at=b->ticks+180000;
            b->head++;
            send_byte(b,code|((k>>4)&7));b->second=code|(k&15);b->stage=1;b->keys++;
        }else if(b->poll||((b->mode&2)&&(b->dx||b->dy))){
            int x=limit(b->dx),y=limit(b->dy);
            b->dx-=x;b->dy-=y;send_byte(b,x&127);b->second=y&127;b->stage=1;b->poll=0;b->mouse++;
        }
    }
}
