#pragma once
// Use only the assigned station address. A routed peer may appear as its gateway.
static unsigned station_suffix(const char *p){
 if(!p)return 0;
 for(int i=0;i<4;i++){
  unsigned n=0,digits=0;
  while(*p>='0'&&*p<='9'){
   n=n*10+(*p++-'0');
   if(++digits>3||n>255)return 0;
  }
  if(!digits)return 0;
  if(i==3)return *p?0:n;
  if(*p++!='.')return 0;
 }
 return 0;
}
