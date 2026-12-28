// All distances are in board squares. Height is measured up from the terrain.
typedef struct {float x,h,z,nx,nh,nz,u,v;} Vertex;
extern const Vertex geometry[];
typedef struct {float x,y,q,u,v,light;} Projected;
static unsigned char shadow[H][W];
static float depth[H][W],cx,cy,scale;
static float pitchSin,pitchCos,panSin,panCos,invDistance;
static void perspective(float distance,float pitch,float pan){
    invDistance=1.f/distance;
    pitchSin=sinf(pitch);pitchCos=cosf(pitch);
    panSin=sinf(pan);panCos=cosf(pan);
}
static void follow(void){
    const float *pos=NULL,*tilt=NULL;
    if(cameraEvent==CAM_PLAYER){pos=playerShake[cameraAge];tilt=playerTilt[cameraAge];}
    if(cameraEvent==CAM_ENEMY)tilt=enemyTilt[minInt(cameraAge,COUNT(enemyTilt)-1)];
    if(cameraEvent==CAM_STRIKE){pos=strikeZoom[cameraAge];tilt=strikeTilt[minInt(cameraAge,COUNT(strikeTilt)-1)];}
    float distance=75.f,pitch=CAMERA_TILT,pan=0;
    cx=22.5f+fminf(9.5f,fmaxf(-9.5f,(camX-22.5f)*1.07f));
    cy=23.6f+fminf(5.f,fmaxf(-5.f,(camY-22.5f)*.49f));
    if(pos){
        cx-=pos[0];cy+=pos[2]-pos[1]*.55f;
        distance+=pos[1]*.8763f+pos[2]*.4818f;
    }
    if(tilt){
        pitch-=tilt[0];pan=tilt[2];
        cy-=distance*tilt[0];cx+=distance*tilt[1];
    }
    scale=W*.5f/(tanf(CAMERA_FOV*.5f)*distance);
    if(overview){cx=22.5f;cy=24.f;scale=14.f;distance=96;pitch=CAMERA_TILT;pan=0;}
    perspective(distance,pitch,pan);
}
static Projected project(float x,float y,float h){
    float dx=x-cx,dy=y-cy,dz=panSin*dx+panCos*dy;
    float q=1.f/(1.f-(pitchCos*dz+pitchSin*h)*invDistance);
    return (Projected){W*.5f+(panCos*dx-panSin*dy)*scale*q,H*.5f+(pitchSin*dz-pitchCos*h)*scale*q,q,0,0,1};
}
static inline uint32_t mixColor(uint32_t a,uint32_t b,int t){
    unsigned m=0xff00ff;
    return ((((a&m)*(256-t)+(b&m)*t)>>8)&m) | ((((a&0xff00)*(256-t)+(b&0xff00)*t)>>8)&0xff00);
}
static inline uint32_t lit(uint32_t c,int f){
    if(f<=256)return mixColor(0,c,f);
    return (minInt(255,((c>>16)&255)*f>>8)<<16)|(minInt(255,((c>>8)&255)*f>>8)<<8)|minInt(255,(c&255)*f>>8);
}
// Prepare the geometry once and render disjoint rows in parallel.
enum {STRIPS=8};
typedef struct {Projected a,b,c;int img,shade,lo,hi;} Face;
static Face faces[90000];
static int faceCount;
static void triangle(Projected a,Projected b,Projected c,int img,int shade,int lo,int hi){
    SpriteImage tex=images[img];
    float bx=b.x-a.x,by=b.y-a.y,ux=c.x-a.x,uy=c.y-a.y;
    float det=bx*uy-by*ux;
    if(fabsf(det)<.018f)return;
    int l=maxInt(0,minInt(a.x,minInt(b.x,c.x))),r=minInt(W-1,maxInt(a.x,maxInt(b.x,c.x)));
    int t=maxInt(lo,minInt(a.y,minInt(b.y,c.y))),bottom=minInt(hi-1,maxInt(a.y,maxInt(b.y,c.y)));
    if(l>r||t>bottom)return;
    float dv=uy/det,dw=-by/det;
    for(int y=t;y<=bottom;y++){
        float v=((l+.5f-a.x)*uy-(y+.5f-a.y)*ux)/det;
        float w=(bx*(y+.5f-a.y)-by*(l+.5f-a.x))/det;
        for(int x=l;x<=r;x++,v+=dv,w+=dw){
            float u=1-v-w;
            if(u<-.00001f||v<-.00001f||w<-.00001f)continue;
            if(shade){
                if(!shadow[y][x]){
                    screen[y][x]=mixColor(screen[y][x],0x181120,98);
                    shadow[y][x]=1;
                }
                continue;
            }
            float p0=u*a.q,p1=v*b.q,p2=w*c.q;
            float q=p0+p1+p2;
            if(q<=depth[y][x])continue;
            float inv=1.f/q;
            float tx=(a.u*p0+b.u*p1+c.u*p2)*inv;
            float ty=(a.v*p0+b.v*p1+c.v*p2)*inv;
            float fx=tx*tex.w+tex.w*8-.5f,fy=ty*tex.h+tex.h*8-.5f;
            int ix=(int)fx&(tex.w-1),iy=(int)fy&(tex.h-1);
            int nx=(ix+1)&(tex.w-1),ny=(iy+1)&(tex.h-1);
            const uint32_t *src=pixels+tex.offset;
            int mx=(fx-(int)fx)*256,my=(fy-(int)fy)*256;
            uint32_t sample=src[iy*tex.w+ix];
            uint32_t color=mixColor(mixColor(sample,src[iy*tex.w+nx],mx),
                mixColor(src[ny*tex.w+ix],src[ny*tex.w+nx],mx),my);
            if((sample>>24)!=255){
                int opacity=((sample>>24)*(256-mx)+(src[iy*tex.w+nx]>>24)*mx)*(256-my)
                           +((src[ny*tex.w+ix]>>24)*(256-mx)+(src[ny*tex.w+nx]>>24)*mx)*my;
                if(opacity<83*65536)continue;
            }
            if(level->lighting==2&&mode<=PAUSE){
                color=(mixColor(0,color,152)&0xffff00)|(color&255);
            }
            screen[y][x]=lit(color,(int)(a.light*u+b.light*v+c.light*w));
            depth[y][x]=q;
        }
    }
}
static void modelPitch(int id,float x,float y,float h,float turn,float brightness,float tilt){
    float cp=cosf(tilt),sp=sinf(tilt);
    Mesh m=meshes[id];
    float co=cosf(turn*1.57079633f),si=sinf(turn*1.57079633f);
    for(int j=m.first;j<m.first+m.count;j+=3){
        Projected p[3];
        for(int i=0;i<3;i++){
            Vertex a=geometry[j+i];
            if(tilt){
                float z=a.z,c=a.nz;
                a.z=z*cp+a.h*sp;a.h=a.h*cp-z*sp;
                a.nz=c*cp+a.nh*sp;a.nh=a.nh*cp-c*sp;
            }
            float vx=-co*a.x-si*a.z,vy=-si*a.x+co*a.z;
            float nx=-co*a.nx-si*a.nz,ny=-si*a.nx+co*a.nz;
            p[i]=brightness<0?project(x+vx+a.h*.39f,y+vy-a.h*.21f,0):project(x+vx,y+vy,h+a.h);
            p[i].u=a.u;p[i].v=a.v;
            float light=170+135*fmaxf(0,.79f*a.nh-.44f*nx+.36f*ny);
            if(level->lighting==1&&id>=TANKS){
                float lx=-.7413f-x-vx,ly=35.753f-y-vy,lh=34.852f-a.h;
                float dot=nx*lx+ny*ly+a.nh*lh;
                light=144+11600*fmaxf(0,dot)/(lx*lx+ly*ly+lh*lh);
            }
            p[i].light=(id<TANKS||id>=NIGHT)?260:brightness*light;
        }
        int lo=minInt(p[0].y,minInt(p[1].y,p[2].y)),hi=maxInt(p[0].y,maxInt(p[1].y,p[2].y));
        if(hi>=0&&lo<H&&faceCount<COUNT(faces))
            faces[faceCount++]=(Face){p[0],p[1],p[2],m.img,brightness<0,lo,hi};
    }
}
static void model(int id,float x,float y,float h,float turn,float brightness){
    modelPitch(id,x,y,h,turn,brightness,0);
}
static void renderStrip(void *context,size_t index){
    (void)context;
    int low=index*H/STRIPS,high=low+H/STRIPS;
    for(int y=low;y<high;y++){
        float off=y-H*.5f;
        // Invert the same camera ray for the floor, including the hit animation.
        float dz=off/(pitchSin*scale+pitchCos*invDistance*off);
        float q=1.f/(1.f-pitchCos*invDistance*dz),step=16.f/(q*scale);
        float du=step*panCos,dv=-step*panSin;
        float u=(cx+dz*panSin)*16.f-W*.5f*du;
        float v=(cy+dz*panCos)*16.f-W*.5f*dv;
        for(int x=0;x<W;x++,u+=du,v+=dv){
            if((mode<=PAUSE||resultTime)&&v>=0&&v<SIDE&&u>=0&&u<SIDE){
                depth[y][x]=q;
                int a=(int)u,b=(int)v,mx=(u-a)*256,my=(v-b)*256;
                screen[y][x]=mixColor(mixColor(ground[b][a],ground[b][a+1],mx),
                    mixColor(ground[b+1][a],ground[b+1][a+1],mx),my);
                int remains=printTime[b][a]-tick;
                if(remains>0){
                    int strength=((a+b)%5?99:47)*minInt(remains,3*FPS)/(3*FPS);
                    screen[y][x]=mixColor(screen[y][x],0x231e13,strength);
                }
            }else{
                depth[y][x]=0;
                screen[y][x]=0x755347;
            }
        }
    }
    for(int i=0;i<faceCount;i++){
        const Face *f=faces+i;
        if(f->lo<high&&f->hi>=low)triangle(f->a,f->b,f->c,f->img,f->shade,low,high);
    }
}
#ifdef __APPLE__
#ifdef CROSS
extern void dispatch_apply_f(size_t,void *,void *,void (*)(void *,size_t));
#else
#include <dispatch/dispatch.h>
#endif
#endif
static void floorPlane(void){
    memset(shadow,0,sizeof shadow);faceCount=0;
    for(int i=0;i<TANKS;i++)model(i,22.5f,22.5f,-.14f,0,1);
}
static int variant(int type){return type?type+3:upgrade;}

static void overlay(int img,int x,int y,int w,int h,int alpha,int tint){
    SpriteImage a=images[img];
    for(int v=maxInt(0,-y);v<minInt(h,H-y);v++){
        const uint32_t *src=pixels+a.offset+(v*a.h/h)*a.w;
        for(int u=maxInt(0,-x);u<minInt(w,W-x);u++){
            uint32_t c=src[u*a.w/w];
            int opacity=(c>>24)*alpha>>8;
            if(!opacity)continue;
            uint32_t *dest=&screen[y+v][x+u];
            *dest=mixColor(*dest,tint<0?c:(uint32_t)tint,opacity);
        }
    }
}
static void stamp(int id,int x,int y){
    overlay(id,x,y,images[id].w,images[id].h,256,-1);
}
static void disk(int x,int y,int r,int color,int alpha){
    for(int j=maxInt(0,y-r);j<=minInt(H-1,y+r);j++)
        for(int i=maxInt(0,x-r);i<=minInt(W-1,x+r);i++){
            int d=(j-y)*(j-y)+(i-x)*(i-x);
            if(d<=r*r)screen[j][i]=mixColor(screen[j][i],color,alpha*(r*r-d)/(r*r+1));
        }
}
static void box(int x,int y,int w,int h,int color,int alpha){
    for(int j=maxInt(0,y);j<minInt(H,y+h);j++)for(int i=maxInt(0,x);i<minInt(W,x+w);i++)
        screen[j][i]=mixColor(screen[j][i],color,alpha);
}
static void digits(int n,int x,int y,int h){
    char buf[16];snprintf(buf,sizeof buf,"%d",n);
    for(int j=0;buf[j];j++){
        int i=DIGITS+buf[j]-'0',w=images[i].w*h/64;
        overlay(i,x,y,w,h,255,-1);x+=w;
    }
}
static void hud(void){
    digits(score,2,score>=1000000?-5:-13,score>=1000000?61:82);
    for(int j=0;j<5;j++){
        int x=335+77*j;
        box(x,4,58,57,0x291c1a,86);
        overlay(ICONS+j,x+2,4,54,54,241,-1);
        digits(reserve[hudOrder[j]],x+2,43,15);
    }
    // One common anchor for the background, health bar, lives and upgrade slots.
    const int middle=W/2,base=H-38;
    overlay(METER,middle-165,base-47,330,82,240,-1);
    int health=198*tank[0].hp/maxHP();
    box(middle-224,base-3,198,8,0x130e06,130);
    box(middle-224,base-3,health,8,0xb9dc5f,230);
    box(middle-224,base-3,health,2,0xedfd9a,240);
    int size=41;
    digits(lives,middle-images[DIGITS+lives].w*size/128,base-23,size);
    for(int i=0;i<upgrade;i++)overlay(METER+3,middle-134+i*39,base+8,39,18,255,-1);
    if(muted){box(952,6,59,22,0x152424,200);stamp(MUTE,958,8);}
    int row=72;
    for(int i=1;i<6;i++)if(effect[i]){
        box(842,row,170,28,0x101f22,178);stamp(TIMERS+i,849,row+1);
        digits((effect[i]+59)/60,979,row+5,18);row+=30;
    }
    if(messageTime&&message==UPGRADE){
        box(808,row,204,30,0x101f22,185);stamp(WEAPONS+upgrade,816,row+2);
    }
    if(noMusic){
        box(847,6,95,22,0x152424,200);
        for(int j=0;j<3;j++)box(861+6*j,11+2*j,3,12-2*j,0xffc865,230);
        stamp(MUTE,885,8);
    }
    if(structures){
        box(10,H-56,172,42,0x100e08,190);
        int col=0;
        for(int i=0;i<level->count;i++)if(map[i].hp&&(map[i].kind==TURRET||map[i].kind==FACTORY)){
            if(col<5){
                box(19+col*31,H-41,24,14,0xd8a25a,230);
                box(24+col*31,H-47,14,6,0xd8a25a,230);
                col++;
            }
        }
    }
    if(mode==PAUSE)stamp(MODALS,291,289);
}
static Projected piece(Wreck e,int i,int frame,float *wx,float *wy,float *wh){
    const float *f=fragmentPos[i][frame];
    *wx=(e.x/16.f)+.756525f*(-f[0]*dy[e.dir]+f[2]*dx[e.dir]);
    *wy=(e.y/16.f)+.756525f*( f[0]*dx[e.dir]+f[2]*dy[e.dir]);
    *wh=.756525f*f[1];
    return project(*wx,*wy,*wh);
}
static void effects(void){
    for(int i=0;i<COUNT(shots);i++){
        Shot s=shots[i];if(!s.active)continue;
        for(int k=8;k>=0;k--){
            Projected p=project((s.x-3*k*dx[s.dir])/16.f,(s.y-3*k*dy[s.dir])/16.f,.95f);
            disk(p.x,p.y,4+s.power,s.team?0xfc5729:0xffab26,225-23*k);
            if(k<3)disk(p.x,p.y,3,0xffffdb,250);
        }
    }
    for(int i=0;i<COUNT(flashes);i++){
        Flash f=flashes[i];if(!f.time)continue;
        float u=(18-f.time)/18.f;
        Projected p=project(f.x/16.f,f.y/16.f,.3f+u);
        int r=f.r*(.6f+u)*scale/20;
        disk(p.x,p.y,r,0xff600f,f.time*14);
        overlay(FIRE,p.x-r/2,p.y-r/2,r,r,14*f.time,-1);
        disk(p.x,p.y,r/2,0xfff7ab,f.time*14);
        overlay(FIRE+1,p.x-r/2,p.y-r,r,r,120*u,0x776a62);
    }
    for(int i=0;i<COUNT(debris);i++){
        Wreck e=debris[i];if(!e.ttl)continue;
        int frame=WRECK_FRAMES-e.ttl;
        float x=e.x/16.f,y=e.y/16.f;
        Projected p=project(x,y,1);
        if(frame<48){
            int first=(e.type==1||e.type==4||e.type>=6)?BURST2:BURST1;
            int r=scale*3.1f*p.q;
            overlay(first+frame/3,p.x-r,p.y-r,2*r,2*r,252,-1);
        }
        for(int k=0;k<4;k++){
            float a,b,h;
            for(int j=22;j>=0;j--){
                int t=frame-j;
                if(t<0||t>125)continue;
                Projected q=piece(e,k,t,&a,&b,&h);
                int radius=(int)((.73f-.025f*j)*scale*q.q);
                if(j%3==0){
                    int r=radius+j;
                    overlay(FIRE+1,q.x-r,q.y-r-j,2*r,2*r,90-j*3,0xb1a090);
                }
                int alpha=(240-j*9)*minInt(30,125-t)/30;
                disk(q.x,q.y,radius+2,0xff5811,alpha);
                overlay(FIRE,q.x-radius,q.y-radius,2*radius,2*radius,alpha,0xffbb40);
                disk(q.x,q.y,radius/2,0xffed92,alpha);
            }
        }
        if(frame<COUNT(killText)&&e.type){
            const float *f=killText[frame];
            Projected q=project(x-f[0],y,2+f[1]);
            int w=e.type<=3?44:57;
            overlay(SCOREPOP+e.type-1,q.x-w/2,q.y-13,w,22,minInt(236,5*(120-frame)),-1);
        }
    }
    if(effect[STRIKE]){
        int frame=STRIKE_FRAMES-effect[STRIKE];
        for(int i=1;i<MAX_TANKS;i++)if(tank[i].hp){
            for(int j=1;j<=22&&j<=frame;j++){
                const float *m=missile[frame-j];
                Projected p=project(tank[i].x/16.f-m[0],tank[i].y/16.f+m[2],m[1]);
                disk(p.x,p.y,5+j/2,j<5?0xffb53c:0x9c9b94,220-9*j);
            }
        }
    }
    if(level->snow){
        // Keep weather independent of the gameplay random sequence.
        uint32_t seed=1987;
        for(int i=0;i<600;i++){
            seed=1664525u*seed+1013904223u;
            float age=((tick%360+i*47)%360)/60.f;
            float x=(seed&1023)*.044f-.5f*age;
            float y=((seed>>10)&1023)*.044f;
            float h=40.f-((seed>>20)*.0004883f+4.f)*age-.5f*age*age;
            if(h<0||h>31)continue;
            Projected p=project(x,y,h);
            int r=2+(int)(p.q*(6-age)*.5f);
            overlay(SNOW,p.x-r,p.y-r,2*r,2*r,90+(i%100),-1);
        }
    }
}
static void raster(void){
#ifdef __APPLE__
    dispatch_apply_f(STRIPS,NULL,NULL,renderStrip);
#else
#ifdef _OPENMP
#pragma omp parallel for
#endif
    for(int band=0;band<STRIPS;band++)renderStrip(NULL,band);
#endif
}
// Layout uses the menu's own font, night desk, mission notes and models.
static void titleLine(const char *str,int center,int y,int size,int tint){
    int width=0;
    for(const char *c=str;*c;c++){
        int id=glyph[(unsigned char)*c];
        width+=id?images[id].w*size/64+1:size/3;
    }
    int x=center-width/2;
    for(;*str;str++){
        int id=glyph[(unsigned char)*str];
        int w=id?images[id].w*size/64:size/3-1;
        if(id&&*str!=' '){
            overlay(id,x+2,y+3,w,size,220,0x090300);
            overlay(id,x,y,w,size,255,tint);
        }
        x+=w+1;
    }
}
static void showUnit(int mesh){
    // Reuse the combat model for the inspection view on briefing cards.
    faceCount=0;
    model(mesh,cx,cy,0,1.55f,1.2f);
    float l=W,r=0,t=H,b=0;
    for(int i=0;i<faceCount;i++){
        Projected v[]={faces[i].a,faces[i].b,faces[i].c};
        for(int j=0;j<3;j++){
            l=fminf(l,v[j].x);r=fmaxf(r,v[j].x);
            t=fminf(t,v[j].y);b=fmaxf(b,v[j].y);
        }
    }
    if(r<=l||b<=t)return;
    float factor=126/fmaxf(r-l,b-t);
    for(int y=322;y<478;y++)memset(depth[y]+652,0,162*sizeof(float));
    disk(735,410,80,0x100c08,245);
    for(int i=0;i<faceCount;i++){
        Face f=faces[i];
        Projected v[]={f.a,f.b,f.c};
        for(int j=0;j<3;j++){
            v[j].x=733+(v[j].x-(r+l)/2)*factor;
            v[j].y=400+(v[j].y-(t+b)/2)*factor;
        }
        triangle(v[0],v[1],v[2],f.img,0,322,478);
    }
}
static void menu(void){
    perspective(68.f,CAMERA_TILT,0);
    scale=16.2f;cx=22.5f;cy=23.1f;faceCount=0;
    for(int i=NIGHT;i<COUNT(meshes);i++)model(i,22.5,22.5,0,0,1);
    raster();
    box(0,0,W,H,0x080408,68);
    box(191,76,642,620,0x100b09,196);
    box(191,76,642,2,0xdcb673,160);
    box(191,694,642,2,0xdcb673,160);
    int headingY=105;
    char line[64];
    if(mode==WIN||mode==LOST){
        titleLine(mode==WIN?"MISSION SUMMARY":"MISSION FAILED",512,headingY,46,-1);
        const char *labels[]={"SCORE","BONUS SCORE","TOTAL","BONUS LIVES","HISCORE"};
        int values[]={score-startScore-bonusScore,bonusScore,score,bonusLives,record};
        for(int i=0;i<5;i++){
            titleLine(labels[i],374,224+61*i,29,0xffe6b3);
            digits(values[i],588,218+61*i,36);
        }
        titleLine(failedHQ?"HQ DESTROYED":mode==LOST?"R - RETRY":
            levelId%MISSIONS==MISSIONS-1?"CAMPAIGN COMPLETE":"ENTER - NEXT",512,556,35,-1);
        titleLine("TAB - MENU",512,638,23,0xffe6b3);
        return;
    }
    if(menuPage==HOME){
        titleLine("MAIN MENU",512,116,56,-1);
        const char *choices[]={"1 PLAYER","EXTRA MODE","CONTROLS","HISCORE","EXIT"};
        for(int i=0;i<5;i++){
            int y=230+70*i;
            if(menuChoice==i){
                box(291,y-5,442,56,0xb57726,78);
                overlay(PICKUPS,306,y+5,34,34,250,0xffc957);
                overlay(PICKUPS,684,y+5,34,34,250,0xffc957);
            }
            titleLine(choices[i],512,y,41,menuChoice==i?0xffe3a4:-1);
        }
        titleLine("UP   DOWN      ENTER",512,622,21,0xe4c08e);
        return;
    }
    if(menuPage==HISCORE){
        titleLine("HISCORE",512,158,58,-1);
        char buf[16];snprintf(buf,sizeof buf,"%d",record);
        titleLine(buf,512,337,59,0xffe7ad);
        titleLine("ENTER - BACK",512,610,30,-1);return;
    }
    if(menuPage==HELP){
        titleLine("CONTROLS",512,headingY,51,-1);
        const char *controls[]={"ARROWS OR WASD  -  MOVE","SPACE  -  FIRE","V  -  CAMERA","P  -  PAUSE","R  -  RETRY","M  -  MUTE ALL","N  -  MUSIC","TAB  -  MISSIONS","ESC  -  EXIT"};
        for(int i=0;i<COUNT(controls);i++)titleLine(controls[i],512,190+44*i,26,0xffe6b3);
        titleLine("ENTER - BACK",512,618,32,-1);
        return;
    }
    titleLine(extraMode()?"EXTRA MODE":"ARCADE MODE",512,103,48,-1);
    snprintf(line,sizeof line,"MISSION %02d",levelId%MISSIONS+1);
    titleLine(line,512,183,27,0xffdf9e);
    titleLine(missionNames[levelId%MISSIONS],512,225,32,0xffefc9);
    box(235,294,554,1,0xb19060,145);
    if(level->card){
        overlay(level->card,220,333,441,132,256,-1);
        showUnit(level->figure);
    }else{
        titleLine(totalHQ>1?"DEFEND BOTH BASES":totalHQ?"DEFEND YOUR HQ":"DESTROY ENEMY TANKS",512,349,29,0xffe6b3);
        if(structures)titleLine("DESTROY ENEMY BUILDINGS",512,393,27,0xffdb90);
        snprintf(line,sizeof line,"ENEMIES  %d",left);titleLine(line,512,454,26,-1);
    }
    titleLine("LEFT - RIGHT   MISSION",512,508,21,0xf2e8d3);
    titleLine("START",512,561,47,-1);
    titleLine("ENTER - START      TAB - MENU",512,639,21,0xffdb90);
}
static void draw(void){
    if(mode>PAUSE&&!resultTime){menu();return;}
    follow();
    floorPlane();
    for(int pass=0;pass<2;pass++){
        for(int i=0;i<level->count;i++){
            Obstacle o=map[i];
            float x=(o.x+o.w*.5f)/16,y=(o.y+o.h*.5f)/16;
            Projected p=project(x,y,0);
            if(p.x < -190||p.x>W+190||p.y< -180||p.y>H+250)continue;
            if(!o.hp&&o.kind==FENCE){
                if(pass){
                    int age=tick-fellAt[i];
                    if(age<12)modelPitch(o.img/4,x,y,.05f,2+o.img%4,1,-fallSide[i]*1.54f*(age+1)/12);
                    else model(FALLEN,x,y,.045f,2+o.img%4,.94f);
                }
                continue;
            }
            if(!o.hp)continue;
            if(!pass&&o.kind==TRACK)continue;
            model(o.img/4,x,y,.02f,2+o.img%4,pass?(o.kind==TREE?.94f:.95f):-1);
        }
        for(int i=0;i<MAX_TANKS;i++)if(tank[i].hp){
            Tank t=tank[i];
            if(t.grace>DESCENT)continue;
            float x=t.x/16.f,y=t.y/16.f,lift=landing[DESCENT-t.grace][1];
            int id=variant(t.type);
            model(TANKS+id,x,y,.05f+lift,heading[i]+2,pass?(t.hit?1.6f:1.06f):-1);
            if(pass&&t.grace)model(CHUTE,x,y,lift,0,1);
            if(pass&&i&&effect[STRIKE]){
                int f=STRIKE_FRAMES-effect[STRIKE];
                const float *m=missile[f];
                modelPitch(MISSILE,x-m[0],y+m[2],m[1],-.5f,1.25f,missileAngle[f][0]);
            }
        }
        if(pass)for(int i=0;i<COUNT(debris);i++){
            Wreck e=debris[i];if(!e.ttl)continue;
            int age=WRECK_FRAMES-e.ttl;
            const float *pos=wreckPos[minInt(age,COUNT(wreckPos)-1)],*rot=wreckTilt[minInt(age,COUNT(wreckTilt)-1)];
            modelPitch(TANKS+variant(e.type),e.x/16.f,e.y/16.f,pos[1]-.48f-.022f*maxInt(0,age-180),
                       e.dir+2+rot[1]*.63662f,.25f+maxInt(0,18-age)*.04f,rot[0]);
            for(int k=0;k<4;k++){
                float x,y,h;piece(e,k,age,&x,&y,&h);
                const float *r=fragmentTurn[k][age];
                modelPitch(FRAGMENTS+k,x,y,h,e.dir+2+r[1]*.63662f,.47f,r[0]);
            }
        }
    }
    raster();
    for(int i=0;i<level->count;i++){
        Obstacle o=map[i];
        if(o.hp&&o.kind!=HQ&&o.kind!=MINE)continue;
        Projected p=project((o.x+o.w*.5f)/16,(o.y+o.h*.5f)/16,0);
        if(!o.hp&&o.kind==FENCE){
            int age=tick-fellAt[i];
            if(age<36)overlay(FIRE+1,p.x-26,p.y-28-age,52,42,175-age*4,0xcfc5ad);
            continue;
        }
        if(!o.hp)overlay(FIRE+2,p.x-12,p.y-9,24,18,170,-1);
        else if(o.kind==MINE)disk(p.x,p.y,10,0xfe4711,110+tick%36*3);
        else {
            box(p.x-23,p.y-43,46,5,0x38291c,210);
            box(p.x-23,p.y-43,46*o.hp/objects[level->first+i].hp,5,effect[FORT]?0x41cce6:0x7fde73,240);
        }
    }
    for(int i=1;i<MAX_TANKS;i++)if(tank[i].hp){
        Projected p=project(tank[i].x/16.f,tank[i].y/16.f,1);
        if(tank[i].frozen)disk(p.x,p.y,38,0x83cdfe,103);
        if(p.x<0||p.x>=W||p.y<0||p.y>=H){
            int a=maxInt(9,minInt(W-10,p.x)),b=maxInt(9,minInt(H-10,p.y));
            disk(a,b,10,0x421d0c,230);disk(a,b,7,0xff632b,255);
        }
    }
    for(int i=0;i<COUNT(drops);i++){
        Pickup b=drops[i];if(!b.time||(b.time<150&&b.time%20<6))continue;
        Projected p=project(b.x/16.f,b.y/16.f,1+.17f*sinf(tick*.12f));
        int r=scale*1.5f;
        disk(p.x,p.y,r+5,0x0fec0f,104);
        overlay(PICKUPS+b.kind,p.x-r,p.y-r,2*r,2*r,246,0x1cfe22);
    }
    effects();
    if(tick<5*FPS&&!resultTime)titleLine(missionNames[levelId%MISSIONS],512,154,40,-1);
    hud();
}
