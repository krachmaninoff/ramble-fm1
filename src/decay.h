#pragma once
/* Gesture phosphor. Draw calls nominate the actual physical edge that
   changed. Snapshot it once for all three LCD passes. Neither particle
   allocation nor display time is involved in scheduling sound. */
typedef struct {short x,y,w,h;int id;} Aperture;
enum { RAIL,FOCUS,VALUE,CURSOR,TRIGGER,SURFACE,ZONE_COUNT };
typedef struct {
    Aperture before,after;
    unsigned born,seed;
    int direction,zone;
} Fracture;
static struct {
    unsigned seen,page,emitted,frame;
    int change;
    Aperture active[ZONE_COUNT];
    Fracture trail[9];
} phosphor;
static void shed(Aperture old,Aperture target,int zone){
    if(ui.reduce)return;
    unsigned n=phosphor.emitted++;
    phosphor.trail[n%9]=(Fracture){old,target,phosphor.frame,dust(n*73u+phosphor.seen),ui.direction,zone};
}
static void begin_exposure(unsigned ms,unsigned page){
    if(!ms||ui.gesture<phosphor.seen||ui.reduce){
        phosphor.emitted=0;phosphor.seen=ui.gesture;phosphor.page=page;
        for(int i=0;i<ZONE_COUNT;i++)phosphor.active[i]=(Aperture){0};
    }
    phosphor.frame=ms;
    phosphor.change=phosphor.seen!=ui.gesture;
    phosphor.seen=ui.gesture;
    if(phosphor.page!=page){
        if(ui.skip||audio.run)shed((Aperture){0},(Aperture){8,24,222,2,0},SURFACE);
        for(int i=0;i<ZONE_COUNT;i++)phosphor.active[i]=(Aperture){0};
        phosphor.page=page;
    }
}
static void contact(int zone,int ref,int x,int y,int w,int h){
    if(top||ui.reduce)return;
    Aperture before=phosphor.active[zone],after={x,y,w,h,ref};
    int moved=before.id!=ref||x!=before.x||y!=before.y;
    if((phosphor.change&&(moved||zone==TRIGGER||zone==VALUE))||
       (zone==FOCUS&&before.w&&moved))shed(before,after,zone);
    phosphor.active[zone]=after;
}
static void grain_of_light(int x,int y,int k,int core){
    if((unsigned)x>=240||(unsigned)(y-top)>=H||k<1)return;
    uint16_t *p=&pixels[(y-top)*240+x];
    /* Never break the silhouette of a label or an inverted focus. */
    if((*p&0x7e0)>0x2a0)return;
    *p=color(*p,core?PAPER:FIRE,low(16,k));
}
static void residue(void){
    if(ui.reduce)return;
    for(unsigned n=0;n<phosphor.emitted&&n<9;n++){
        const Fracture *e=phosphor.trail+n;
        unsigned elapsed=phosphor.frame-e->born;
        if(elapsed>=280)continue;
        /* Travel under the control, never across its text. A switch is
           immediate; the departing edge catches up in one short glide. */
        if(e->zone==FOCUS||e->zone==RAIL){
            Aperture a=e->before,b=e->after;
            if(!b.w||elapsed>=185)continue;
            int t=(int)elapsed*256/185,u=t*t*(768-2*t)>>16;
            if(a.w&&a.y==b.y&&a.x!=b.x){
                int start=a.x+a.w/2,end=b.x+b.w/2;
                int at=start+((end-start)*u>>8);
                int w=low(18,mag(end-at)+1);
                box(at-w/2,b.y+b.h+1,w,1,color(0,FIRE,16-(t>>4)));
            }else{
                int w=high(1,b.w*(256-u)>>8);
                box(b.x+(b.w-w)/2,b.y+b.h+1,w,1,color(0,FIRE,16-(t>>4)));
            }
            continue;
        }
        int moving=e->zone==VALUE;
        if(moving&&e->before.w&&mag(e->before.y-e->after.y)<5&&elapsed<180){
            int x=e->after.x-e->before.x;
            if(mag(x)<56)for(int j=0;j<mag(x);j++){
                int k=(180-(int)elapsed)*(4+12*j/high(1,mag(x)))/180;
                grain_of_light(e->before.x+(x<0?-j:j),e->after.y-2,k,1);
            }
        }
        for(int pass=0;pass<2;pass++){
            Aperture r=pass?e->after:e->before;
            if(!r.w||r.y+r.h+21<top||r.y-21>=top+H)continue;
            int count=e->zone==SURFACE?9:moving?5:low(7,2+r.w/18);
            for(int j=0;j<count;j++){
                unsigned s=dust(e->seed+127u*j+429u*pass);
                int life=(pass?108:168)+(int)(s&63),t=(int)elapsed-(int)((s>>7)&31);
                if(t<0||t>=life)continue;
                int age=256*t/life,q=pass?256-age:age;
                int sign=s&128?1:-1;
                int sx=r.x+(int)((s>>16)%r.w),sy=r.y+(sign>0?r.h:0);
                int bend=sinq((int)(s&511)+age)/256;
                int dx=(e->direction*(2+(int)(s>>29))+bend)*q/256;
                int dy=sign*((q*(2+((s>>12)&7)))>>8)+bend;
                int brightness=10-(q*10>>8);
                int x=sx+dx,y=sy+dy;
                grain_of_light(x,y,brightness,j%4==0);
                if(j%5==1)grain_of_light(x-e->direction,y,brightness/2,0);
            }
        }
    }
}
