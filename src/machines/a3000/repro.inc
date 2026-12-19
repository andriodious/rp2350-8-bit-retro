if(getenv("CONFIG")){
 for(unsigned i=0;i<CONFIG_SLICES&&!b.reason;i++){
   config_input(&b,i);advance(&cpu,800);
 }
 printf("Configure %d,%d pc=%08x cam=%u faults=%u first=%08x stop=%u keys=%u mouse=%u ack=%u\n",pointer_x(&b),pointer_y(&b),cpu.r[15],b.camwrites,b.unmapped,b.firstfault,b.reason,b.keys,b.mouse,b.acks);
 assert(!b.reason&&!b.unmapped);
}
#ifdef DISKS
if(getenv("ELITE")){
 b.dx=46;b.dy=856;
 for(unsigned i=0;i<28000&&!b.reason;i++){
  if(i==600||i==760||i==900||i==1060)key(&b,112,i==600||i==900);
  advance(&cpu,800);
 }
 printf("Elite %d,%d stop %u faults %u pc %08x\n",pointer_x(&b),pointer_y(&b),b.reason,b.unmapped,cpu.r[15]);
}
#endif
#ifdef DISKS
if(getenv("JAMESON")){
 b.dx=922;b.dy=-854;
 for(unsigned i=0;i<50000&&!b.reason;i++){
  if(i==900||i==1080)key(&b,112,i==900);
  advance(&cpu,800);
  if(i%5000==0)printf("J %u %d,%d pc=%08x faults=%u stop=%u\n",i,pointer_x(&b),pointer_y(&b),cpu.r[15],b.unmapped,b.reason);
 }
}
#endif
