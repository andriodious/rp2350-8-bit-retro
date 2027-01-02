// Redraw from guest memory on every frame, including dismissal.
static void alert_banner(uint8_t *dst,const uint8_t *src,const uint16_t *lut){
 unsigned left=remaining(local_guard,shield_until);
 bool incoming=opponent.active&&!isolated;
 char label[32];
 if(left)snprintf(label,sizeof label,"ECM ACTIVE  %u.%u S",(left+99)/1000,((left+99)/100)%10);
 else strcpy(label,"INCOMING MISSILE");
 int ink=0,accent=0,best=-1,bright=-1;
 if(left||incoming)for(int i=0;i<256;i++){
  unsigned c=pin_order(lut[i]);int r=c>>11,g=(c>>6)&31,b=c&31;
  int score=left?g+b-2*r:2*r-g-b;
  if(score>best){best=score;accent=i;}
  if(r+g+b>bright){bright=r+g+b;ink=i;}
 }
 int len=strlen(label),x0=(320-12*len)/2;
 for(int y=5;y<29;y++){
  uint8_t *line=dst+320*y;
  memcpy(line+36,src+320*y+36,248);
  if((!left&&!incoming)||isolated)continue;
  memset(line+36,y<8||y>=26?accent:0,248);
  if(y<10||y>=24)continue;
  for(int n=0;n<len;n++){
   const char *p=strchr(alphabet,label[n]);if(!p)continue;
   for(int i=0;i<5;i++)if(glyphs[p-alphabet][(y-10)/2]&(16>>i))
    memset(line+x0+12*n+2*i,ink,2);
  }
 }
}
