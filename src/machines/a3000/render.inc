static unsigned rendered,frames,moves;
static void desktop(uint8_t *ram){
    unsigned base=machine.reg[0];
    bool game=machine.vid[56]==0xe000007c;
    if(base>RAM_SIZE-81920||(!game&&machine.vid[56]!=0xe000007a))return;
    // MEMC VideoEnd specifies the last 16-byte DMA burst, inclusive.
    // RISC OS scrolls the CLI by advancing VideoInit within this ring.
    unsigned start=machine.reg[1],end=machine.reg[2]+16,split=81920;
    if(!game && start<=base && base<end && end<=RAM_SIZE &&
       end-start>=81920 && end-base<81920 && !((start|end|base)&15))
        split=end-base;
    if(!game)update_desktop_palette(machine.vid);
    static uint32_t lastpal[16];
    if(game&&memcmp(lastpal,machine.vid,sizeof lastpal)){
        memcpy(lastpal,machine.vid,sizeof lastpal);update_game_palette(lastpal);
    }
    if(game!=atomic_load(&game_mode)){
        memset(machine.dirty,255,sizeof machine.dirty);
        atomic_store(&game_mode,game);
    }
    int x=pointer_x(&machine),y=pointer_y(&machine);
    int h=(int)((machine.vid[47]>>14)&1023)-((int)(machine.vid[46]>>14)&1023);
    unsigned cursor=machine.reg[3];
    static unsigned oldbase=~0u,oldcursor;
    static int oldx,oldy,oldh;
    static unsigned oldsplit,oldstart;
    if(base!=oldbase || split!=oldsplit || (split<81920 && oldstart!=start)){
        memset(machine.dirty,255,sizeof machine.dirty);
        oldbase=base;oldsplit=split;oldstart=start;
    }
    if(x!=oldx||y!=oldy||h!=oldh||cursor!=oldcursor||machine.cursor_dirty){
        oldx=x;oldy=y;oldh=h;oldcursor=cursor;machine.cursor_dirty=0;moves++;
    }
    // Filter only the standard RISC OS grey ramp. Other palettes use indices directly.
    static unsigned last_filter;
    unsigned filter=0;
    if(!game){
        filter=1;
        for(unsigned k=0;k<8;k++)
            if((machine.vid[k]&4095)!=(k==7?0:(15-2*k)*273)){filter=0;break;}
    }
    bool ink=(machine.vid[7]&4095)==0;
    unsigned mode=game?0:filter?1:ink?2:3;
    if(mode!=last_filter){memset(machine.dirty,255,sizeof machine.dirty);last_filter=mode;}
    frames++;
    // Dirty bits cover linear writes from VideoInit. Refresh the wrapped
    // tail as well, including the one row that can straddle VideoEnd.
    unsigned first_wrap=split/320;
    for(unsigned group=0;group<8;group++){
      unsigned mask=machine.dirty[group];machine.dirty[group]=0;
      if(first_wrap<(group+1)*32)
          mask|=~0u<<(first_wrap>group*32?first_wrap-group*32:0);
      for(;mask;mask&=mask-1){
        unsigned y=32*group+__builtin_ctz(mask);
        rendered++;
        uint8_t *src=ram+base+320*y;
        if(game){
            memcpy(fb[y],src,240);memcpy(extra_pixels[y],src+240,80);
            continue;
        }
        // Each group of four DMA words produces three LCD words.
        // A burst cannot straddle the ring boundary.
        for(unsigned block=0;block<20;block++){
          unsigned off=y*320+block*16;
          src=ram+(off<split?base+off:start+(off-split));
          uint32_t *out=&fb[y][block*3];
          uint32_t a0,a1,a2,a3;
          memcpy(&a0,src,4);memcpy(&a1,src+4,4);
          memcpy(&a2,src+8,4);memcpy(&a3,src+12,4);
          if(a0==a1 && a0==a2 && a0==a3 && a0==(a0&15)*0x11111111u){
              out[0]=out[1]=out[2]=a0;
              continue;
          }
          unsigned bits=0,pos=0;
          for(unsigned i=0;i<8;i++){
              unsigned a=src[2*i],b=src[2*i+1];
              unsigned mid=ink && (b&15)==7?7:a>>4;
              unsigned v=(a&15)|(mid<<4)|((b&240)<<4);
              if(filter && !((a|b)&0x88)){
                  // Four source columns cover three pixels. Preserve solid black edges.
                  unsigned l=a&15,m=a>>4,n=b&15,r=b>>4;
                  // Keep thin black rules and light gaps at full contrast on
                  // every desktop grey, including mixed window bevels.
                  if(m==7 && n==7){
                      v=l|0x70|(r<<8);
                  }else if(l==7 && r==7){
                      v=0x707|((m<n?m:n)<<4);
                  }else if((m==7 && r==7)||(l==7 && n==7)){
                      // Two separated strokes compete for three output pixels.
                      v=0x707|((m==7?n:m)<<4);
                  }else if((m==7 || n==7) && l!=7 && r!=7){
                      v=l|0x70|(r<<8);
                  }else{
                      unsigned left=l==7?7:(3*l+m+2)/4;
                      unsigned right=r==7?7:(3*r+n+2)/4;
                      v=left|(((m+n+1)/2)<<4)|(right<<8);
                  }
              }
              bits|=v<<pos;
              pos+=12;
              if(pos>=32){pos-=32;out[i*3/8]=bits;bits=pos?v>>(12-pos):0;}
          }
        }
      }
      service();
    }
    publish_cursor(game,ram,cursor,x,y,h,machine.vid);
}
