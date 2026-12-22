"""Run the actual lwIP send loop and lab handler with short windows, retries and no board."""
from pathlib import Path
import subprocess, tempfile
board=Path('src/boards/presto')
net=(board/'presto_net.c').read_text()
send=net[net.index('static void send_more(conn_t *c) {'):net.index('// GET /api/discs: the header')]
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    (root/'private_lab.h').write_text('#define LAB_TOKEN "0123456789abcdef0123456789abcdef"\n')
    code=r"""
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <stdbool.h>
#include <string.h>
#define PRESTO_WEB_LAB 1
#define MIN(a,b) ((a)<(b)?(a):(b))
#define TCP_WRITE_FLAG_COPY 1
#define TCP_WRITE_FLAG_MORE 2
#define TCP_SND_BUF 3000
#define tcp_mss(p) 1460
#define ERR_OK 0
#define tcp_output(p) ((void)0)
#define list_refill(c) assert(false)
typedef uint16_t u16_t;
enum {C_SEND=1,C_DONE,R_LAB_FRAME,R_LAB_PREVIEW};
struct tcp_pcb { unsigned window; };
typedef struct {
    struct tcp_pcb *pcb;
    unsigned route,state,out_len,out_sent,list_n,flash_len,flash_sent,listing,body_len;
    char body[512],*out,*flash_body;
} conn_t;
static unsigned tcp_sndbuf(struct tcp_pcb *p){return p->window;}
static _Alignas(4) char storage[960];
static unsigned char wire[461100];
static unsigned used,calls,status,inputs;
static int tcp_write(struct tcp_pcb *p,const char *buf,unsigned n,unsigned flags){
    assert(n<=p->window && flags==3 && n>0);
    if(++calls%11==0)return -1;
    memcpy(wire+used,buf,n);used+=n;p->window-=n;return 0;
}
static void lab_row(unsigned y,uint16_t *row){
    assert(y<480);
    for(unsigned x=0;x<480;x++)row[x]=y*480+x;
}
static char *http_reply(conn_t *c,size_t n){assert(n==960);return storage;}
static void respond_error(conn_t *c,unsigned code,const char *s){status=code;}
#define respond_json respond_error
static char *api_buffer(size_t *size){*size=960;return storage;}
static int lab_stats(char *p,size_t size){return snprintf(p,size,"{}");}
static bool lab_is_power(const char *s){return false;}
static bool lab_power(const char *s){return false;}
static bool lab_input(const char *s){inputs++;return !strcmp(s,"release");}
"""+send+r"""
#include "web_lab.inc"
int main(void){
    struct tcp_pcb pcb={0};
    conn_t c={.pcb=&pcb};
    strcpy(c.body,"wrong");c.body_len=5;lab_request(&c);assert(status==403&&!inputs);
    strcpy(c.body,LAB_TOKEN " release");c.body_len=strlen(c.body);
    c.body[35]=0;lab_request(&c);assert(status==403&&!inputs);
    strcpy(c.body,LAB_TOKEN " release");lab_request(&c);assert(status==200&&inputs==1);
    strcpy(c.body,LAB_TOKEN " shot");c.body_len=strlen(c.body);lab_request(&c);
    for(int i=0;i<30000&&c.state==C_SEND;i++){pcb.window=(i*73)%1793;send_more(&c);}
    assert(c.state==C_DONE&&c.list_n==480);
    unsigned char *body=(unsigned char*)strstr((char*)wire,"\r\n\r\n")+4;
    assert(body+460800==wire+used);
    for(unsigned i=0;i<480*480;i++){
        assert(body[i*2]==(i&255)&&body[i*2+1]==((i>>8)&255));
    }
    used=0;
    strcpy(c.body,LAB_TOKEN " preview");c.body_len=strlen(c.body);lab_request(&c);
    for(int i=0;i<30000&&c.state==C_SEND;i++){pcb.window=(i*73)%1793;send_more(&c);}
    assert(c.state==C_DONE&&c.list_n==480);
    body=(unsigned char*)strstr((char*)wire,"\r\n\r\n")+4;
    assert(body+28800==wire+used && strstr((char*)wire,"Content-Length: 28800\r\n"));
    for(unsigned i=0;i<14400;i++){
        unsigned v=(i/120)*1920+(i%120)*4;
        assert(body[i*2]==(v&255)&&body[i*2+1]==((v>>8)&255));
    }
    printf("HTTP token, framing and 460800 bytes passed, %u writes including retries\n",calls);
}
"""
    (root/'web.c').write_text(code)
    for arc in (0,1):
        subprocess.run(['clang','-O2','-fsanitize=address,undefined','-I'+str(board),'-I'+d,
                        '-DMACHINE_A3000='+str(arc),str(root/'web.c'),'-o',str(root/'web')],check=True)
        subprocess.run([str(root/'web')],check=True)
