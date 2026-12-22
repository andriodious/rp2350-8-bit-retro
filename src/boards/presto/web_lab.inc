// SPDX-License-Identifier: GPL-3.0-only
// No browser credentials, persistence, CORS or query-string tokens.
// Plain HTTP for isolated test LANs only. Reuse the existing reply allocation.
#include "private_lab.h"
_Static_assert(sizeof LAB_TOKEN==33,"lab token length");
static void lab_request(conn_t *c){
    const char *s=c->body;
    unsigned diff=0;
    for(unsigned i=0;i<32;i++)diff|=(unsigned char)s[i]^LAB_TOKEN[i];
    if(diff || c->body_len<34 || c->body_len>91 || s[32]!=' ' ||
       memchr(s,0,c->body_len)){
        respond_error(c,403,"denied");return;
    }
    s+=33;
    bool preview=!strcmp(s,"preview");
    if(preview||!strcmp(s,"shot")){
        c->out=http_reply(c,960);
        if(!c->out){c->state=C_DONE;return;}
        c->out_len=snprintf(c->out,960,"HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
            "Content-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",preview?28800u:460800u);
        c->out_sent=c->list_n=0;
        c->route=preview?R_LAB_PREVIEW:R_LAB_FRAME;
        c->state=C_SEND;
        send_more(c);
    }else if(!strcmp(s,"stats")){
        size_t size;
        char *out=api_buffer(&size);
        int n=out?lab_stats(out,size):-1;
        if(n<1 || (size_t)n>=size)respond_error(c,500,"stats");
        else respond_json(c,200,out);
    }else if(lab_is_power(s)){
        if(lab_power(s))respond_json(c,200,"{\"ok\":true}");
        else respond_error(c,409,"invalid target or storage busy");
    }else if(lab_input(s))respond_json(c,200,"{\"ok\":true}");
    else respond_error(c,400,"invalid or busy");
}
