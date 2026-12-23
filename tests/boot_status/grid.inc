// Check rendered buttons and input dispatch in each machine's own menu build.
static unsigned grid_pixel(const uint32_t *row,unsigned x){
#if MACHINE_C64 || MACHINE_SPECTRUM
 return ((const uint16_t*)row)[x];
#else
 return (row[x/8]>>((x%8)*4))&15;
#endif
}
// The Spectrum model control occupies the middle of the second row.
static unsigned grid_cell(unsigned machine){
#if MACHINE_SPECTRUM
 if(machine==4)return 5;
#endif
 return machine;
}
static void check_grid(unsigned selected){
 assert(status_visible && machine_chooser && machine_selected==selected);
 const uint32_t *staged=(const uint32_t*)(ram+sizeof ram-BOARD_STATUS_BYTES)+BANNER_ROWS*BOARD_DISPLAY_ROW_WORDS;
#if MACHINE_A3000
 assert(arc_overlay==staged);
#endif
 for(unsigned i=0;i<5;i++){
  unsigned cell=grid_cell(i),x=12+(cell%3)*154,y=28+(cell/3)*34;
  const uint32_t *row=staged+y*BOARD_DISPLAY_ROW_WORDS;
  assert(grid_pixel(row,x) && grid_pixel(row+29*BOARD_DISPLAY_ROW_WORDS,x+147));
  unsigned fill=grid_pixel(row+2*BOARD_DISPLAY_ROW_WORDS,x+2);
  assert(!!fill==(i==selected));
  unsigned ink=0;
  for(unsigned dy=11;dy<18;dy++)for(unsigned dx=1;dx<147;dx++)
    ink+=grid_pixel(row+dy*BOARD_DISPLAY_ROW_WORDS,x+dx)!=fill;
  assert(ink>50);
 }
}
static void test_machine_grid(unsigned initial){
 const char *names[]={"master","beeb","c64","spectrum","a3000"};
 mock_machine=names[initial];
 for(unsigned method=0;method<3;method++)for(unsigned i=0;i<5;i++){
  page_start(0);last_command[0]=0;
  page_tap(240,450);check_grid(initial); // NEXT from SD titles
#if MACHINE_SPECTRUM
  mock_128=method==1;mock_rom_pair=method==2;mock_preferred=method==2?128:48;
  page_tap(240,154);assert(model_choice==mock_preferred);
  page_tap(350,220);assert(model_choice==128);
  page_tap(100,220);assert(model_choice==48);
  page_tap(100,360);assert(!model_choice); // Cancel without a restart.
#else
  page_tap(392,154); // Empty sixth cell.
#endif
  page_tap(162,74);page_tap(60,120);
  check_grid(initial);assert(!last_command[0]); // gutters
  if(!method)page_tap(86+(grid_cell(i)%3)*154,86+(grid_cell(i)/3)*68);
  else {
   joystick_online=method==1;keyboard_online=method==2;
   unsigned *d=method==1?&joystick_directions:&keyboard_directions;
   bool *fire=method==1?&joystick_fire:&keyboard_fire;
   for(unsigned j=initial;j!=i;){
    *d=j<i?2:1;j=j<i?j+1:j-1;page_frame(40);*d=0;page_frame(40);check_grid(j);
   }
   if(i==0||i==4){*d=i?2:1;page_frame(40);*d=0;page_frame(40);check_grid(i);}
   *fire=true;page_frame(40);*fire=false;
  }
  assert(!status_visible&&!strcmp(last_command,"machine")&&!strcmp(last_args,names[i]));
 }
 printf("%s grid, touch, joystick, keyboard to all five passed\n",mock_machine);
}
