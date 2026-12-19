#pragma once
typedef struct {const char *label; unsigned char hid,code,x,y,w,colour;} Keycap;
static const Keycap caps[]={
#include "keyboard.inc"
};
static inline int matrix(unsigned u){
    if(u==50)u=49;
    for(unsigned i=0;i<sizeof caps/sizeof caps[0];i++)if(caps[i].hid==u)return caps[i].code;
    return -1;
}
