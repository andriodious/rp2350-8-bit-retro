#include "pixel_convert.h"
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
    alignas(4) uint16_t palette[16],expected[486],actual[486];
    alignas(4) uint8_t src[384];
    unsigned seed=428;
    auto next=[&](){seed=seed*1664525u+1013904223u;return seed>>24;};
    auto check=[&](){
        memset(expected,0xac,sizeof expected);
        memset(actual,0xac,sizeof actual);
        for(unsigned x=0;x<96;x++) c64_convert_four<false>(src+x*4,expected+2+x*5,palette);
        c64_convert_vic_row(src,actual+2,palette);
        assert(!memcmp(actual,expected,sizeof actual));
    };
    for(int i=0;i<65536;i++){
        for(auto &v:palette)v=(next()<<8)|next();
        memset(src,next(),sizeof src);
        for(int x=32;x<352;x++)src[x]=next();
        for(int j=0;j<4;j++)src[32+j]=(i>>(4*j))&15;
        check();
    }
    for(unsigned i=0;i<16;i++)for(int l=0;l<40;l++)for(int r=l;r<40;r++){
        memset(src,15-i,384);
        memset(src+32+l*8,i,(r+1-l)*8);
        check();
    }
    puts("65,536 random rows and 13,120 uniform run cases match, including padding");
}
