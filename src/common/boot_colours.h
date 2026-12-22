#pragma once
#include <stdbool.h>
#include <string.h>

// Display only. A connection attempt does not establish device presence.
// Keep explicit disconnects, pairing prompts and Wi-Fi waits distinct.
static inline const char *boot_device_label(const char *state){
    if(!strcmp(state,"CONNECTING"))return "SEARCHING";
    if(!strcmp(state,"WAITING TO CONNECT"))return "OFFLINE";
    return state;
}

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
