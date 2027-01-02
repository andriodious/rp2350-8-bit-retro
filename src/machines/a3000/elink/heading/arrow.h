// X and projected forward are hundredths of a unit. Two physical LCD rows
// per framebuffer line. Clip vectors at the edge of the plot.
static void vector(int x,int y,int a,int b,int c){
 int dx=a-x,dy=b-y;
 int n=1+(dx<0?-dx:dx)+(dy<0?-dy:dy);
 for(int j=0;j<=n;j++){
  int u=x+j*dx/n,w=y+j*dy/n;
  if(u>1&&u<477&&w>30&&w<154)box(u-1,w,3,1,c);
 }
}
static void arrow(int x,int y,int dx,int dy,int c){
 if(!dx&&!dy){
  ring(x,y,9,5,c);
 }else{
  int nx=x+dx*11/100,ny=y+dy*11/200;
  vector(x,y,x+dx*23/100,y+dy*23/200,c);
  for(int s=-1;s<=1;s+=2){
   int u=x+(-8*dx+s*8*dy)/100,w=y+(-8*dy-s*8*dx)/200;
   vector(nx,ny,u,w,c);
   vector(x,y,u,w,c);
  }
 }
 box(x-2,y-1,5,3,c);
}
