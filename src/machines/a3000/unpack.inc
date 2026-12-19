// ARM2 unpacker. Each group takes a bit from the buffered byte in r6,
// normalises it and adds it to an accumulator. Never bypass a byte refill.
// Recheck all writable opcodes before using them, including conditional ones.
static __attribute__((noinline)) unsigned unpack_bits(u32 *r,u32 *psr,
        volatile u32 *v,unsigned slots,unsigned *distance){
    unsigned limit=(4096-(((unsigned)(v-active->ram)*4)&4095))/4;
    unsigned used=0,i=0;
    while(slots-used>=8 && i+8<=limit && (r[6]&255)<8){
        volatile u32 *s=v+i;
        u32 add=s[6];
        if(s[0]!=0xe3a0c001 || s[1]!=0xe1a0e426 || s[2]!=0xe20660ff ||
           s[3]!=0xe01ec61c || s[4]!=0xe086640e || s[5]!=0xc3a0c001 ||
           (add&~0xf80u)!=0xe089900c || s[7]!=0xe2866001)break;
        unsigned bit=r[6]&255;
        r[14]=r[6]>>8;
        // MOVGT normalises a set bit only when V is clear (N is zero).
        u32 masked=r[14]&(1u<<bit);
        r[12]=masked && !(*psr&VBIT)?1:masked;
        r[9]+=r[12]<<((add>>7)&31);
        r[6]++;
        *psr=(*psr&~(NBIT|ZBIT|(bit?CBIT:0)))|nz(r[12]);
        used+=8;i+=8;
        if(slots-used<3 || i+3>limit || s[8]!=0xe206e0ff ||
           s[9]!=0xe35e0008 || s[10]!=0x128ff008)break;
        r[14]=bit+1;
        *psr=arithmetic_flags(*psr,r[14],~8u,r[14]-8,r[14]>=8);
        used+=3;i+=3;
        if(r[14]==8)break;
        i+=3;
    }
    *distance=i*4;
    return used;
}
