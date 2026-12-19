#pragma once
#include <stdbool.h>
#include <string.h>

// Logical banner inks. Both packed BBC pixels and RGB565 use these indices.
static inline unsigned boot_status_ink(bool device,const char *value,bool online){
    if(device){
        const char *label=strstr(value,": ");
        if(label)value=label+2;
        if(!strcmp(value,"CONNECTED"))return 2;
        if(!strcmp(value,"FAILED") || !strcmp(value,"TIMED OUT"))return 4;
    }else{
        if(online)return 2;
        if(!strcmp(value,"failed") || !strcmp(value,"wrong password") ||
           !strcmp(value,"network not found") || !strcmp(value,"off"))return 4;
    }
    return 7;
}
