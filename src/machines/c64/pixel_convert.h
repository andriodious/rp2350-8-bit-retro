#pragma once
#include <stdint.h>
#include <cstring>
#include <bit>

// Source groups start at a four-byte-aligned PSRAM address. Four input pixels
// expand to five LCD pixels, preserving the existing 4:5 nearest-neighbour map.
template<bool packed>
inline void c64_convert_four(const uint8_t *in, uint16_t *out, const uint16_t *palette) {
    if constexpr(packed) {
        static_assert(std::endian::native == std::endian::little);
        uint32_t indices;
        // memcpy avoids type-aliasing UB; the alignment lets Arm emit one LDR.
        std::memcpy(&indices, __builtin_assume_aligned(in,4), sizeof indices);
        out[0]=out[1]=palette[indices&15];
        out[2]=palette[(indices>>8)&15];
        out[3]=palette[(indices>>16)&15];
        out[4]=palette[(indices>>24)&15];
    } else {
        out[0]=out[1]=palette[in[0]&15];out[2]=palette[in[1]&15];
        out[3]=palette[in[2]&15];out[4]=palette[in[3]&15];
    }
}

// The VIC paints the outer 32 pixels on each side with the same border
// colour after sprites. Each RGB565 destination row begins on a word boundary.
// The two padding pixels at the end belong to the panel driver.
__attribute__((always_inline)) inline void c64_convert_vic_row(
    const uint8_t *src, uint16_t *dst, const uint16_t *pin_palette) {
    static_assert(std::endian::native == std::endian::little);
    // Two 4:5 groups start and end on word boundaries (482-pixel stride).

    uint32_t border=uint32_t(pin_palette[src[0]&15])*0x10001u;
    #pragma GCC unroll 20
    for(unsigned i=0;i<40;i+=2){
       __builtin_memcpy(dst+i,&border,4);
       __builtin_memcpy(dst+440+i,&border,4);
    }
    dst+=40;
    for(unsigned x=32;x<352;x+=8,dst+=10){
        uint32_t a,b;
        __builtin_memcpy(&a,src+x,4);
        __builtin_memcpy(&b,src+x+4,4);
        const uint32_t c=pin_palette[a&15];
        uint32_t w[5];
        w[0]=c*0x10001u;
        if(a==b && a==(a&255)*0x01010101u){
            w[1]=w[2]=w[3]=w[4]=w[0];
            while(x+8<352){
                uint32_t next[2];
                __builtin_memcpy(next,src+x+8,8);
                if(next[0]!=a || next[1]!=a)break;
                __builtin_memcpy(__builtin_assume_aligned(dst,4),w,sizeof w);
                x+=8;dst+=10;
            }
        }else{
            auto color=[pin_palette](uint32_t v){return uint32_t(pin_palette[v&15]);};
            w[1]=color(a>>8)|(color(a>>16)<<16);
            w[2]=color(a>>24)|(color(b)<<16);
            w[3]=color(b)|(color(b>>8)<<16);
            w[4]=color(b>>16)|(color(b>>24)<<16);
        }
        __builtin_memcpy(__builtin_assume_aligned(dst,4),w,sizeof w);
    }
}
