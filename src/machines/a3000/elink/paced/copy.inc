// Keep countdown or the active defeat overlay visible through the copy.
// No guest execution, screen refresh or checkpoint completion inside the poll.
static uint32_t paced_restore(struct udp_pcb *pcb,bool up,uint32_t *tx,bool respawn){
 enum {piece=RAM_SIZE/64};
 _Static_assert(RAM_SIZE%64==0,"checkpoint size");
 uint8_t *dst=(uint8_t*)checkpoint->bus.ram;
 for(unsigned offset=0;offset<RAM_SIZE;offset+=piece){
  memcpy(dst+offset,checkpoint->ram+offset,piece);
#ifdef HOST_PAIR
#ifdef PACED_TEST
  paced_poll();
#endif
#else
  cyw43_arch_poll();
#endif
  uint32_t t=to_ms_since_boot(get_absolute_time());
  if(up&&(int32_t)(t-*tx)>=0){
   if(!respawn)local.net.phase=COUNTDOWN;
#ifdef LINK_FINISH
   else local.showing=1;
#endif
   local.net.ack=peer.seq;local.net.echo=bound_boot;
   local.net.age=t-ack_time;local.net.rx_age=t-received;
   local.stats[0]=t;
   local.seq++;
   send_packet(pcb,&other,peer_port);
   *tx=t+33;
  }
 }
 finish_restore();
 return to_ms_since_boot(get_absolute_time());
}
