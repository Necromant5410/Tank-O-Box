// All distances are in board squares. Height is measured up from the terrain.
typedef struct {float x,h,z,nx,nh,nz,u,v;} Vertex;
extern const Vertex geometry[];
typedef struct {float x,y,q,u,v,light;} Projected;
static unsigned char shadow[H][W];
static float depth[H][W],cx,cy,scale;
static Projected project(float x,float y,float h){
    float dz=y-cy,q=1.f/(1.f-.0071f*dz-.01285f*h);
    return (Projected){W*.5f+(x-cx)*scale*q,H*.5f+(.8763f*dz-.4818f*h)*scale*q,q,0,0,1};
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
            if((sample>>24)<85)continue;
            screen[y][x]=lit(color,(int)(a.light*u+b.light*v+c.light*w));
            depth[y][x]=q;
        }
    }
}
static void model(int id,float x,float y,float h,float turn,float brightness){
    Mesh m=meshes[id];
    float co=cosf(turn*1.57079633f),si=sinf(turn*1.57079633f);
    for(int j=m.first;j<m.first+m.count;j+=3){
        Projected p[3];
        for(int i=0;i<3;i++){
            Vertex a=geometry[j+i];
            float vx=-co*a.x-si*a.z,vy=-si*a.x+co*a.z;
            float nx=-co*a.nx-si*a.nz,ny=-si*a.nx+co*a.nz;
            p[i]=brightness<0?project(x+vx+a.h*.39f,y+vy-a.h*.21f,0):project(x+vx,y+vy,h+a.h);
            p[i].u=a.u;p[i].v=a.v;
            p[i].light=(id<TANKS||id>=NIGHT)?260:brightness*(170+135*fmaxf(0,.79f*a.nh-.44f*nx+.36f*ny));
        }
        int lo=minInt(p[0].y,minInt(p[1].y,p[2].y)),hi=maxInt(p[0].y,maxInt(p[1].y,p[2].y));
        if(hi>=0&&lo<H&&faceCount<COUNT(faces))
            faces[faceCount++]=(Face){p[0],p[1],p[2],m.img,brightness<0,lo,hi};
    }
}
static void renderStrip(void *context,size_t index){
    (void)context;
    int low=index*H/STRIPS,high=low+H/STRIPS;
    for(int y=low;y<high;y++){
        float off=y-H*.5f;
        float dy=off/(.8763f*scale+.0071f*off);
        float q=1.f/(1.f-.0071f*dy),step=16.f/(q*scale);
        float u=cx*16.f-W*.5f*step;
        int v=(int)((cy+dy)*16.f);
        for(int x=0;x<W;x++,u+=step){
            if(mode<=PAUSE&&(unsigned)v<SIDE&&u>=0&&u<SIDE){
                depth[y][x]=q;
                screen[y][x]=ground[v][(int)u];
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
    digits(score,5,4,64);
    int count[5]={0};
    for(int j=0;j<7;j++)count[j<5?j:j==5?3:0]+=pending[j];
    for(int j=1;j<MAX_TANKS;j++)if(tank[j].hp)count[tank[j].type==6?3:tank[j].type==7?0:tank[j].type-1]++;
    for(int j=0;j<5;j++){
        int x=335+77*j;
        box(x,4,58,57,0x291c1a,86);
        overlay(ICONS+j,x+2,4,54,54,241,-1);
        digits(count[j],x+2,43,15);
    }
    overlay(METER,292,H-110,440,110,222,-1);
    int health=200*tank[0].hp/maxHP();
    box(292,724,200,9,0x130e06,136);
    box(292,724,health,9,0xb9dc5f,220);
    box(292,724,health,2,0xedfd9a,240);
    digits(lives,498,715,35);
    for(int i=0;i<upgrade;i++)overlay(METER+3,374+i*41,739,43,20,255,-1);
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
        float u=(130-e.ttl)/60.f;
        Projected p=project(e.x/16.f,e.y/16.f,1.6f+u*1.4f);
        overlay(FIRE+1,p.x-24+u*8,p.y-30,55,62,minInt(e.ttl*3,160),0x716965);
        if(u<1){
            for(int k=0;k<5;k++)for(int j=0;j<10;j++){
                float t=u-.009f*j;if(t<0)continue;
                float ang=k*2.4f+i;
                Projected q=project(e.x/16.f+t*5*cosf(ang),e.y/16.f+t*4*sinf(ang),1+(16+k*3)*t*(1-t));
                int r=(13-j)*scale/21+2;
                disk(q.x,q.y,r,0xff6818,225-j*9);
                disk(q.x,q.y,r*2/3,0xffe178,236-j*15);
            }
            digits(points[e.type],p.x-20,p.y-u*38,18);
        }
    }
    if(effect[STRIKE]){
        int y=870-effect[STRIKE]*11;
        for(int k=0;k<3;k++){
            int x=256*(k+1),v=y+(k==1?60:0);
            box(x-4,v-44,8,82,0x586369,256);
            for(int a=0;a<36;a++)box(x-a,v+5-a/2,2*a,3,0xc9cebe,256);
            box(x-14,v-32,28,6,0x9c3926,256);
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
    int w=size*42/64;
    int x=center-(int)strlen(str)*w/2;
    for(;*str;str++,x+=w){
        int id=glyph[(unsigned char)*str];
        if(id&&*str!=' '){
            overlay(id,x+2,y+3,w,size,220,0x090300);
            overlay(id,x,y,w,size,255,tint);
        }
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
    scale=16.2f;cx=22.5f;cy=23.1f;faceCount=0;
    for(int i=NIGHT;i<COUNT(meshes);i++)model(i,22.5,22.5,0,0,1);
    raster();
    box(0,0,W,H,0x080408,68);
    box(191,76,642,620,0x100b09,160);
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
    if(menuPage){
        titleLine("CONTROLS",512,headingY,51,-1);
        const char *controls[]={"ARROWS OR WASD  -  MOVE","SPACE  -  FIRE","V  -  CAMERA","P  -  PAUSE","R  -  RETRY","M  -  MUTE ALL","N  -  MUSIC","TAB  -  MISSIONS","ESC  -  EXIT"};
        for(int i=0;i<COUNT(controls);i++)titleLine(controls[i],512,190+44*i,26,0xffe6b3);
        titleLine("ENTER - BACK",512,618,32,-1);
        return;
    }
    titleLine("1 PLAYER",512,headingY,48,-1);
    titleLine(extraMode()?"EXTRA MODE":"ARCADE MODE",512,179,34,0xffdb90);
    titleLine("UP - DOWN   MODE",512,222,18,0xf2e8d3);
    snprintf(line,sizeof line,"MISSION %02d",levelId%MISSIONS+1);
    titleLine(line,417,265,28,-1);stamp(level->title,546,266);
    if(level->card){
        overlay(level->card,220,333,441,132,256,-1);
        showUnit(level->figure);
    }else{
        titleLine(totalHQ>1?"DEFEND BOTH BASES":totalHQ?"DEFEND YOUR HQ":"DESTROY ENEMY TANKS",512,349,29,0xffe6b3);
        if(structures)titleLine("DESTROY ENEMY BUILDINGS",512,393,27,0xffdb90);
        snprintf(line,sizeof line,"ENEMIES  %d",left);titleLine(line,512,454,26,-1);
    }
    titleLine("LEFT - RIGHT   MISSION",512,521,20,0xf2e8d3);
    titleLine("START",512,561,47,-1);
    titleLine("ENTER OR FIRE      H - CONTROLS",512,639,22,0xffdb90);
}
static void draw(void){
    if(mode>PAUSE){menu();return;}
    scale=overview?14.f:21.45f;
    cx=overview?22.5f:22.5f+fminf(9.5f,fmaxf(-9.5f,(camX-22.5f)*1.07f));
    cy=overview?24.f:23.6f+fminf(6,fmaxf(-6,(camY-22.5f)*.49f));
    floorPlane();
    for(int pass=0;pass<2;pass++){
        for(int i=0;i<level->count;i++){
            Obstacle o=map[i];
            float x=(o.x+o.w*.5f)/16,y=(o.y+o.h*.5f)/16;
            Projected p=project(x,y,0);
            if(p.x < -190||p.x>W+190||p.y< -180||p.y>H+250)continue;
            if(!o.hp)continue;
            if(!pass&&o.kind==TRACK)continue;
            model(o.img/4,x,y,.02f,2+o.img%4,pass?1:-1);
        }
        for(int i=0;i<MAX_TANKS;i++)if(tank[i].hp){
            Tank t=tank[i];float x=t.x/16.f,y=t.y/16.f,lift=t.grace*.13f;
            int id=variant(t.type);
            model(TANKS+id,x,y,.05f+lift,heading[i]+2,pass?(t.hit?1.6f:1.06f):-1);
            if(pass&&t.grace)model(CHUTE,x,y,2+lift,0,1);
        }
        if(pass)for(int i=0;i<COUNT(debris);i++){
            Wreck e=debris[i];if(!e.ttl)continue;
            model(TANKS+variant(e.type),e.x/16.f,e.y/16.f,-.32f,e.dir+2,.27f);
        }
    }
    raster();
    for(int i=0;i<level->count;i++){
        Obstacle o=map[i];
        if(o.hp&&o.kind!=HQ&&o.kind!=MINE)continue;
        Projected p=project((o.x+o.w*.5f)/16,(o.y+o.h*.5f)/16,0);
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
    effects();hud();
}
