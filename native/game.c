#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define COUNT(a) (int)(sizeof(a)/sizeof((a)[0]))
enum {SIDE=720, W=1024, H=768, FPS=60, MAX_TANKS=11, MISSIONS=55};
typedef struct {int w,h,offset;} SpriteImage;
enum {NORMAL,TREE,TRACK,HQ,BARREL,MINE,TURRET,FACTORY,RADAR,FENCE};
typedef struct {int x,y,w,h,hp,img,kind;} Obstacle;
typedef struct {int x,y;} SpawnPoint;
typedef struct {
    int terrain,rotation,title,first,count,players,spawns;
    SpawnPoint player[3],enemy[12];
    int waves[7],reserve[7],odds[6],music,card,figure,lighting,snow;
} Level;
typedef struct {int first,count,img;} Mesh;
#include "campaign.h"
enum {DESCENT=COUNT(landing)-1, INTRO=5*FPS/2, STRIKE_FRAMES=COUNT(missile)-1};
enum {CAM_STILL,CAM_ENEMY,CAM_PLAYER,CAM_STRIKE};
static int cameraEvent,cameraAge;
static float leadX,leadY;
static void shake(int event){
    if(event>=cameraEvent){cameraEvent=event;cameraAge=0;}
}
extern const uint32_t pixels[];
static uint32_t screen[H][W];
typedef struct {int x,y,dir,hp,type,reload,turn,move,rocket,hit,grace,frozen,fromFactory;} Tank;
typedef struct {int x,y,dir,team,active,power,speed;} Shot;
typedef struct {int x,y,time,r;} Flash;
typedef struct {int x,y,time,kind;} Pickup;
enum {UPGRADE,ARMOR,FAST,FREEZE,STRIKE,FORT};
enum {PLAY,PAUSE,WIN,LOST,TITLE};
enum {CANNON,DOUBLE,ROCKET,HIT,BOOM,DROP,TAKE,POWER,LAND,CLEAR,DEFEAT,MOTOR,SHIELD,CRASH,BLAST,SOUNDS};
static int sfx[SOUNDS],muted;
static void sound(int id){if(!muted)sfx[id]=1;}
static const int dx[]={0,1,0,-1},dy[]={-1,0,1,0};
static const Level *level;
static Obstacle map[160];
static Tank tank[MAX_TANKS];
static Shot shots[96];
static Flash flashes[64];
static Pickup drops[10];
static float camX,camY,heading[MAX_TANKS];
static int overview,noMusic,extraUnlocked,extraPower,extraScore,extraLives=3;
static int structures,radars,startScore,bonusScore,bonusLives;
enum {MISSION,HELP,HOME,HISCORE};
static int menuPage,menuChoice,returnPage,exitRequested;
static int fellAt[160],fallSide[160],printTime[SIDE][SIDE],resultTime;
enum {WRECK_FRAMES=234,FADE_TRACK=9*FPS};

typedef struct {int x,y,type,dir,ttl;} Wreck;
static Wreck debris[32];
static unsigned wreckIndex;
static int mode,lives,left,spawnDelay,tick,keys[128],levelId,score,record,unlocked;
static int extraMode(void){return levelId>=MISSIONS;}
static int upgrade,effect[6],message,messageTime,killCount,failedHQ,totalHQ,dirty;
static int savedPower,savedLives=3,savedScore;
static int pending[7],reserve[7],spawnPos,gateReady[12];
static int minInt(int x,int y){return x<y?x:y;}
static int maxInt(int x,int y){return x>y?x:y;}
static int maxHP(void){return upgrade>=2?3:2;}
static void flash(int x,int y,int r){
    for(int j=0;j<COUNT(flashes);j++)if(!flashes[j].time){
        flashes[j]=(Flash){x,y,18,r};return;
    }
}
static void addScore(int n){
    int old=score;
    score+=n;
    if(score/20000>old/20000&&lives<9){lives++;bonusLives++;}
    if(score>record){record=score;dirty=1;}
}
static void dropBonus(int x,int y,int kind){
    for(int i=0;i<COUNT(drops);i++)if(!drops[i].time){
        drops[i]=(Pickup){x,y,18*FPS,kind};
        sound(DROP);return;
    }
}
static void victory(void){
    if(mode!=PLAY)return;
    mode=WIN;resultTime=105;sound(CLEAR);
    bonusScore=500*lives;
    addScore(bonusScore);
    if(extraMode()){
        if(levelId+1-MISSIONS>extraUnlocked&&levelId+1<COUNT(levels)){
            extraUnlocked=levelId+1-MISSIONS;
            extraPower=upgrade;extraLives=maxInt(lives,3);extraScore=score;
        }
    }else if(levelId+1>unlocked&&levelId+1<MISSIONS){
        unlocked=levelId+1;
        savedPower=upgrade;savedLives=maxInt(lives,3);savedScore=score;
    }
    dirty=1;
}
static int reward(void){
    const int order[]={FAST,ARMOR,FORT,FREEZE,STRIKE,UPGRADE};
    for(int i=0;i<COUNT(order);i++){
        int k=order[i];
        if(k==FORT&&!totalHQ)continue;
        if(rand()%100000<level->odds[k])return k;
    }
    return -1;
}
static void hitTank(int id,int damage,int air){
    Tank *t=tank+id;
    if(!t->hp||(!id&&effect[ARMOR])||(t->grace&&!air))return;
    if(!id)shake(CAM_PLAYER);
    t->hit=9;
    t->hp=maxInt(0,t->hp-damage);
    if(t->hp){sound(HIT);return;}
    t->frozen=0;
    flash(t->x,t->y,40);sound(BOOM);
    debris[wreckIndex++%COUNT(debris)]=(Wreck){t->x,t->y,t->type,t->dir,WRECK_FRAMES};
    if(id){
        addScore(points[t->type]);
        killCount++;
        if(!air && left>1){
            int kind=reward();
            if(kind>=0)dropBonus(t->x,t->y,kind);
        }
        shake(CAM_ENEMY);
        int k=t->type-1;
        if(reserve[k]&&!t->fromFactory){reserve[k]--;pending[k]++;}
        if(--left==0&&!structures)victory();
    }else if(--lives==0){mode=LOST;resultTime=105;sound(DEFEAT);}
    else {
        upgrade=maxInt(0,upgrade-1);
        effect[ARMOR]=0;
        effect[FAST]=0;
        t->hp=maxHP();t->grace=DESCENT;t->dir=0;t->reload=t->rocket=0;
        // Move back to the safest free home position.
        for(int j=0;j<level->players;j++){
            SpawnPoint p=level->player[j];int free=1;
            for(int k=1;k<MAX_TANKS;k++)if(tank[k].hp&&abs(tank[k].x-p.x)<42&&abs(tank[k].y-p.y)<42)free=0;
            if(free){t->x=p.x;t->y=p.y;break;}
        }
    }
}
static void collect(int kind){
    sound(kind==UPGRADE?POWER:TAKE);
    message=kind;messageTime=105;
    addScore(75);
    switch(kind){
        case UPGRADE:upgrade=minInt(3,upgrade+1);tank[0].hp=maxHP();break;
        case ARMOR:sound(SHIELD);effect[kind]+=20*FPS;break;
        case FAST:effect[kind]+=15*FPS;break;
        case FREEZE:
            for(int j=1;j<MAX_TANKS;j++)if(tank[j].hp){
                tank[j].frozen=FPS*10+rand()%(FPS*10+1);
                effect[FREEZE]=maxInt(effect[FREEZE],tank[j].frozen);
            }
            break;
        case STRIKE:effect[kind]=STRIKE_FRAMES;break;
        case FORT:effect[kind]+=20*FPS;break;
    }
}
static void bonuses(void){
    int impact=effect[STRIKE]==1;
    for(int i=0;i<6;i++)if(effect[i])effect[i]--;
    effect[FREEZE]=0;
    for(int i=1;i<MAX_TANKS;i++)if(tank[i].hp&&tank[i].frozen)
        effect[FREEZE]=maxInt(effect[FREEZE],--tank[i].frozen);
    if(messageTime)messageTime--;
    if(impact){
        shake(CAM_STRIKE);
        for(int i=1;i<MAX_TANKS;i++)if(tank[i].hp)hitTank(i,99,1);
        for(int i=0;i<COUNT(shots);i++)if(shots[i].team)shots[i].active=0;
    }
    for(int i=0;i<COUNT(drops);i++){
        Pickup *p=drops+i;
        if(!p->time)continue;
        p->time--;
        if(!tank[0].grace&&abs(p->x-tank[0].x)<34&&abs(p->y-tank[0].y)<34){
            p->time=0;collect(p->kind);
        }else for(int j=1;j<MAX_TANKS;j++)
            if(tank[j].hp&&!tank[j].grace&&abs(tank[j].x-p->x)<25&&abs(tank[j].y-p->y)<32)p->time=0;
    }
}

static int overlaps(Obstacle b,int x,int y,int r){
    return x+r>b.x&&x-r<b.x+b.w&&y+r>b.y&&y-r<b.y+b.h;
}
static int block(int x,int y,int r,int bullet){

    for(int i=0;i<level->count;i++){
        Obstacle b=map[i];
        if(!b.hp||b.kind==TRACK||b.kind==MINE||(!bullet&&b.kind==FENCE))continue;
        if(overlaps(b,x,y,r))return i;
    }
    return -1;
}
static int canMove(int id,int x,int y){
    if(x<21||x>SIDE-21||y<21||y>SIDE-21||block(x,y,19,0)>=0)return 0;
    for(int j=0;j<MAX_TANKS;j++)
        if(id!=j&&tank[j].hp&&abs(tank[j].x-x)<39&&abs(tank[j].y-y)<39)return 0;
    return 1;
}
static void damageObject(int i,int power,int enemy){
    Obstacle *b=map+i;
    if(!b->hp||b->kind==TRACK)return;
    if(b->kind==MINE&&power!=99)return;
    if(b->kind==HQ&&(!enemy||effect[FORT]))return;
    b->hp=maxInt(0,b->hp-power);
    if(b->hp)return;
    int x=b->x+b->w/2,y=b->y+b->h/2;
    if(b->kind==FENCE){
        fellAt[i]=tick;
        if(!fallSide[i])fallSide[i]=1;
        sound(CRASH);return;
    }
    flash(x,y,26);
    if(b->kind==HQ){mode=LOST;resultTime=105;failedHQ=1;sound(DEFEAT);return;}
    if(b->kind==FACTORY||b->kind==TURRET){
        sound(BLAST);
        addScore(b->kind==FACTORY?5000:2000);
        if(--structures==0&&!left)victory();
    }else if(b->kind==RADAR){radars--;addScore(700);sound(CRASH);}
    else if(b->kind==NORMAL)sound(CRASH);
    if(b->kind==BARREL||b->kind==MINE){
        sound(BOOM);flash(x,y,64);
        for(int j=0;j<MAX_TANKS;j++)
            if(tank[j].hp&&abs(tank[j].x-x)<66&&abs(tank[j].y-y)<66&&mode==PLAY)hitTank(j,2,0);
        for(int j=0;j<level->count&&mode==PLAY;j++)
            if(map[j].hp&&map[j].kind!=HQ&&overlaps(map[j],x,y,40))damageObject(j,3,enemy);
    }
}
static void bendFence(int i,int d){
    int axis=map[i].img%4;
    fallSide[i]=(dx[axis]*dx[d]+dy[axis]*dy[d])>=0?1:-1;
    damageObject(i,1,0);
}
// Stamp both contact patches only after a successful move, in board coordinates.
static int driveTo(Tank *t,int x,int y){
    t->x=x;t->y=y;
    int d=t->dir;
    for(int sign=-1;sign<=1;sign+=2){
        int a=x-12*dx[d]+sign*11*dy[d],b=y-12*dy[d]-sign*11*dx[d];
        for(int k=-3;k<=3;k++){
            int u=a+k*dy[d],v=b-k*dx[d];
            if((unsigned)u<SIDE&&(unsigned)v<SIDE)printTime[v][u]=tick+FADE_TRACK;
        }
    }
    for(int i=0;i<level->count;i++)if(map[i].kind==FENCE&&map[i].hp&&overlaps(map[i],x,y,15))bendFence(i,d);
    return 1;
}
static int moveTank(int id,int dir){
    Tank *t=tank+id;
    t->dir=dir;
    int x=t->x+dx[dir],y=t->y+dy[dir];
    if(!canMove(id,x,y)){
        // Ease around a corner when the tread misses a three-cell lane by a few pixels.
        for(int n=1;n<=6;n++)for(int sign=-1;sign<=1;sign+=2){
            int a=dy[dir]*sign,b=dx[dir]*sign;
            if(canMove(id,x+n*a,y+n*b)&&canMove(id,t->x+a,t->y+b)){
                return driveTo(t,t->x+a,t->y+b);
            }
        }
        return 0;
    }
    return driveTo(t,x,y);
}
static void projectile(int x,int y,int d,int team,int power,int pace,int offset){
    for(int j=0;j<COUNT(shots);j++)if(!shots[j].active){
        shots[j]=(Shot){x+dy[d]*offset,y-dx[d]*offset,d,team,1,power,pace};
        return;
    }
}
static void fire(int id){
    Tank *t=tank+id;
    int kind=t->type;
    int rockets=!id&&upgrade==3&&!t->rocket;
    if(rockets){
        for(int j=0;j<COUNT(shots);j++)
            if(shots[j].active&&!shots[j].team&&shots[j].speed==10)rockets=0;
    }
    if(!t->reload){
        int power=id?(kind==5?3:kind==4||kind==6?2:1):upgrade>=2?2:1;
        projectile(t->x,t->y,t->dir,!!id,power,kind==5?10:20,0);
        if(kind==5)rockets=1;
        else if(!id)sound(power==2?DOUBLE:CANNON);
        else if(!sfx[CANNON])sound(HIT);
        t->reload=id?(kind==6?48+rand()%13:60+rand()%61):upgrade==0?42:upgrade==3?54:30;
    }
    if(rockets){
        for(int side=-1;side<=1;side+=2)
            projectile(t->x,t->y,t->dir,!!id,3,10,side*16);
        t->rocket=120;sound(ROCKET);
    }
}
static void advance(Shot *s){
    int distance=((tick%3+1)*s->speed*16)/FPS-((tick%3)*s->speed*16)/FPS;
    for(int step=0;step<distance&&s->active;step++){
        s->x+=dx[s->dir];s->y+=dy[s->dir];
        if((unsigned)s->x>=SIDE||(unsigned)s->y>=SIDE){s->active=0;return;}
        int b=block(s->x,s->y,2,1);
        if(b>=0){
            if(map[b].kind==FENCE)bendFence(b,s->dir);
            else {damageObject(b,s->power,s->team);flash(s->x,s->y,13);}
            s->active=0;return;
        }
        for(int j=0;j<MAX_TANKS;j++)if((!!j)!=s->team&&tank[j].hp&&!tank[j].grace&&
             abs(tank[j].x-s->x)<21&&abs(tank[j].y-s->y)<21){
            if(j)addScore(hitScore[tank[j].type]);
            s->active=0;flash(s->x,s->y,14);hitTank(j,s->power,0);return;
        }
        for(int j=0;j<COUNT(shots);j++){
            Shot *other=shots+j;
            if(other->active&&other->team!=s->team&&abs(other->x-s->x)<7&&abs(other->y-s->y)<7){
                flash(s->x,s->y,12);other->active=s->active=0;return;
            }
        }
    }
}
static int direction(int x,int y){
    return abs(x)>abs(y)?(x>0?1:3):(y>0?2:0);
}
static void enemyAI(int id){
    Tank *t=tank+id;
    int x=tank[0].x-t->x,y=tank[0].y-t->y;
    int radius=tank[0].grace?0:17;
    int tracking=t->type==5||t->type==6||(radars&&(t->type==2||t->type==4))||((t->type==1||t->type==3)&&((tick+id*70)/240)%2);
    if(totalHQ&&(t->type==2||t->type==3||(t->type==5&&!radars))&&tracking&&(abs(x)+abs(y)>145)){
        int best=2000;
        for(int j=0;j<level->count;j++)if(map[j].kind==HQ){
            int a=map[j].x+map[j].w/2-t->x,b=map[j].y+map[j].h/2-t->y;
            if(abs(a)+abs(b)<best){best=abs(a)+abs(b);x=a;y=b;radius=44;}
        }
    }
    int aim=direction(x,y);
    if(abs(x)<radius||abs(y)<radius){
        t->dir=aim;fire(id);
    }else if(--t->turn<=0){
        int best=-10000,chosen=aim;
        for(int d=0;d<4;d++){
            int ok=canMove(id,t->x+dx[d]*3,t->y+dy[d]*3);
            int value=rand()%70+(d==t->dir?10:0)+(ok?55:0);
            int toward=tracking?x*dx[d]+y*dy[d]:0;
            value+=toward>0?45:toward<0?-10:0;
            if(value>best){chosen=d;best=value;}
        }
        t->dir=chosen;
        t->turn=t->type==7?24+rand()%25:t->type==6?48+rand()%25:60+rand()%61;
    }
    t->move+=speed[t->type]*16;
    while(t->move>=600){
        t->move-=600;
        if(!moveTank(id,t->dir)){
            fire(id);
            t->turn=0;t->move=0;break;
        }
    }
    if(rand()%160==0)fire(id);
}
// A factory deploys next to its gate, trying the other sides when obstructed.
static void produce(Obstacle factory){
    int id=1;
    while(id<MAX_TANKS&&tank[id].hp)id++;
    if(id==MAX_TANKS)return;
    for(int n=0;n<4;n++){
        int d=(factory.img%4+2+n)%4;
        for(int offset=0;offset<=64;offset+=16)for(int sign=-1;sign<=1;sign+=2){
            int x=factory.x+factory.w/2+dx[d]*(factory.w/2+24)+dy[d]*sign*offset;
            int y=factory.y+factory.h/2+dy[d]*(factory.h/2+24)+dx[d]*sign*offset;
            if(!canMove(id,x,y))continue;
            tank[id]=(Tank){.x=x,.y=y,.dir=d,.hp=hp[2],.type=2,.reload=60,.fromFactory=1};
            heading[id]=d;left++;sound(LAND);return;
        }
    }
}
static void spawn(void){
    int id=MAX_TANKS-1;
    while(id&&tank[id].hp)id--;
    if(!id)return;
    int type=-1,start=rand()%7;
    for(int j=0;j<7;j++){
        int k=(start+j)%7;
        if(pending[k]){type=k;break;}
    }
    if(type<0){spawnDelay=12;return;}
    for(int j=0;j<level->spawns;j++){
        int gate=spawnPos++%level->spawns;
        if(tick<gateReady[gate])continue;
        SpawnPoint p=level->enemy[gate];
        if(!canMove(id,p.x,p.y))continue;
        int dir=direction(tank[0].x-p.x,tank[0].y-p.y);
        tank[id]=(Tank){.x=p.x,.y=p.y,.dir=dir,.hp=hp[type+1],.type=type+1,
                       .reload=60+rand()%50,.grace=DESCENT};
        heading[id]=dir;
        pending[type]--;gateReady[gate]=tick+5*FPS;return;
    }
    spawnDelay=15;
}
static void update(void){
    if(mode!=PLAY&&!resultTime)return;
    tick++;
    if(cameraEvent&&++cameraAge>=(cameraEvent==CAM_STRIKE?COUNT(strikeZoom):COUNT(playerShake)))cameraEvent=CAM_STILL;
    for(int i=0;i<COUNT(debris);i++)if(debris[i].ttl)debris[i].ttl--;
    for(int j=0;j<COUNT(flashes);j++)if(flashes[j].time)flashes[j].time--;
    if(resultTime){resultTime--;return;}
    bonuses();
    if(mode!=PLAY)return;
    if(spawnDelay)spawnDelay--;
    if(!spawnDelay&&!effect[STRIKE])spawn();
    for(int i=0;i<MAX_TANKS;i++){
        Tank *t=&tank[i];if(!t->hp)continue;
        if(t->hit)t->hit--;
        if(t->grace){
            if(--t->grace==FPS/10)sound(LAND);
            if(!i&&!t->grace)effect[ARMOR]=5*FPS;
            continue;
        }
        if(i&&t->frozen)continue;
        if(t->reload)t->reload--;
        if(t->rocket)t->rocket--;
        if(i){if(!effect[STRIKE])enemyAI(i);continue;}
        int dirs[]={keys[126]||keys[13],keys[124]||keys[2],keys[125]||keys[1],keys[123]||keys[0]};
        for(int d=0;d<4;d++)if(dirs[d]){
            t->move+=upgrade==3?(effect[FAST]?1440:960):(effect[FAST]?1600:1040);
            while(t->move>=600){moveTank(0,d);t->move-=600;}
            break;
        }
        if(keys[49])fire(0);
    }
    for(int i=0;i<level->count&&mode==PLAY;i++){
        Obstacle b=map[i];
        if(!b.hp)continue;
        if(b.kind==MINE&&!tank[0].grace&&overlaps(b,tank[0].x,tank[0].y,17))damageObject(i,99,0);
        if(b.kind==FACTORY&&tick%(10*FPS)==0)produce(b);
        if(b.kind==TURRET&&(tick+i*17)%90==0){
            int x=b.x+b.w/2,y=b.y+b.h/2;
            int d=direction(tank[0].x-x,tank[0].y-y);
            projectile(x+27*dx[d],y+27*dy[d],d,1,1,20,0);
        }
    }
    int drive=!tank[0].grace&&(keys[0]||keys[1]||keys[2]||keys[13]||keys[123]||keys[124]||keys[125]||keys[126]);
    float ahead=drive?CAMERA_SHIFT:0;
    leadX+=(ahead*dx[tank[0].dir]-leadX)*CAMERA_SHIFT_SPEED/FPS;
    leadY+=(ahead*dy[tank[0].dir]-leadY)*CAMERA_SHIFT_SPEED/FPS;
    camX+=(tank[0].x/16.f+leadX-camX)*CAMERA_SPEED/FPS;
    camY+=(tank[0].y/16.f+leadY-camY)*CAMERA_SPEED/FPS;
    for(int i=0;i<MAX_TANKS;i++){
        float delta=tank[i].dir-heading[i];
        while(delta>2)delta-=4;
        while(delta< -2)delta+=4;
        heading[i]+=fminf(.19f,fmaxf(-.19f,delta));
    }
    for(int j=0;j<COUNT(shots)&&mode==PLAY;j++)
        if(shots[j].active)advance(&shots[j]);
}
static inline uint32_t lit(uint32_t,int);
static uint32_t ground[SIDE+1][SIDE+1];
// Light position is in the scene's coordinate system, with X running left.
static uint32_t groundColor(uint32_t c,float x,float y){
    float d2=(x+.7413f)*(x+.7413f)+(y-35.753f)*(y-35.753f)+34.852f*34.852f;
    if(level->lighting==0)return lit(c,295);
    float light=level->lighting==2?34852.f/(sqrtf(d2)*d2):1742.6f/d2;
    int warm=level->lighting==2?(int)(256*(.4f+.5f*light)):(int)(256*(.5f+.98f*light));
    int blue=level->lighting==2?(int)(256*(1+light)):(int)(256*(.5f+.875f*light));
    return (lit(c,warm)&0xffff00)|(lit(c,blue)&255);
}
static void prepare(int n,int carry){
    levelId=n;level=levels+n;
    resultTime=wreckIndex=0;
    memset(printTime,0,sizeof printTime);memset(fallSide,0,sizeof fallSide);
    leadX=leadY=0;cameraAge=cameraEvent=0;
    memset(gateReady,0,sizeof gateReady);
    menuPage=0;structures=radars=bonusScore=bonusLives=0;
    if(!carry&&extraMode()){
        int saved=n==MISSIONS+extraUnlocked;
        score=saved?extraScore:0;upgrade=saved?extraPower:0;lives=saved?extraLives:3;
    }else if(!carry){
        score=n==unlocked?savedScore:0;
        upgrade=n==unlocked?savedPower:0;
        lives=n==unlocked?savedLives:3;
    }
    else lives=maxInt(3,lives);
    startScore=score;
    mode=TITLE;spawnPos=spawnDelay=tick=left=totalHQ=failedHQ=messageTime=killCount=0;
    memset(shots,0,sizeof shots);memset(keys,0,sizeof keys);
    memset(flashes,0,sizeof flashes);memset(drops,0,sizeof drops);
    memset(effect,0,sizeof effect);memset(tank,0,sizeof tank);
    memset(sfx,0,sizeof sfx);
    memcpy(map,objects+level->first,sizeof(*map)*level->count);
    for(int j=0;j<level->count;j++){
        int k=map[j].kind;
        if(k==HQ)totalHQ++;
        if(k==FACTORY||k==TURRET)structures++;
        if(k==RADAR)radars++;
    }
    for(int j=0;j<7;j++){
        pending[j]=level->waves[j];
        reserve[j]=level->reserve[j];
        left+=pending[j]+reserve[j];
    }
    const uint32_t *src=pixels+images[level->terrain].offset;
    for(int y=0;y<SIDE;y++)for(int x=0;x<SIDE;x++){
        int a=x,b=y;
        for(int j=0;j<level->rotation;j++){int temp=a;a=b;b=SIDE-1-temp;}
        ground[y][x]=groundColor(src[b*SIDE+a],x/16.f,y/16.f);
    }
    for(int i=0;i<SIDE;i++)ground[i][SIDE]=ground[i][SIDE-1];
    memcpy(ground[SIDE],ground[SIDE-1],sizeof ground[0]);
    SpawnPoint p=level->player[0];
    tank[0]=(Tank){.x=p.x,.y=p.y,.hp=maxHP(),.dir=direction(360-p.x,360-p.y)};
    memset(debris,0,sizeof debris);
    camX=p.x/16.f;camY=p.y/16.f;heading[0]=tank[0].dir;
    tank[0].grace=DESCENT+INTRO;
    for(int j=0;j<level->spawns;j++)spawn();
    memset(sfx,0,sizeof sfx);
}
static void key(int k,int down){
    if(k<0||k>=128)return;
    if(!down){keys[k]=0;return;}
    if(keys[k])return;
    if(k==46){muted=!muted;dirty=1;}
    if(k==45){noMusic=!noMusic;dirty=1;}
    if(resultTime&&(k==36||k==49)){resultTime=0;return;}
    if(mode==TITLE&&menuPage==HOME){
        if(k==125||k==126){menuChoice=(menuChoice+(k==125?1:4))%5;sound(HIT);}
        if(k==49||k==36){
            if(menuChoice<2)prepare(menuChoice?MISSIONS+extraUnlocked:unlocked,0);
            else if(menuChoice==4)exitRequested=1;
            else {returnPage=HOME;menuPage=menuChoice==2?HELP:HISCORE;}
            sound(HIT);
        }
        if(k==4){returnPage=HOME;menuPage=HELP;}
        return;
    }
    if(mode==TITLE&&menuPage!=MISSION){
        if(k==4||k==48||k==36||k==49)menuPage=returnPage;
        return;
    }
    if(mode==TITLE&&k==48){menuPage=HOME;menuChoice=extraMode();return;}
    if(mode==TITLE&&(k==125||k==126)){
        prepare(extraMode()?unlocked:MISSIONS+extraUnlocked,0);sound(HIT);return;
    }
    if(mode==TITLE&&k==4){returnPage=MISSION;menuPage=HELP;sound(HIT);return;}
    if(k==9)overview=!overview;

    if(k==48){prepare(levelId,0);return;}
    if(k==15){prepare(levelId,0);mode=PLAY;return;}
    if(k==35&&mode<=PAUSE){mode=1-mode;return;}
    if(mode==TITLE&&(k==123||k==124)){
        int next=levelId+(k==124?1:-1);
        if(extraMode()?(next>=MISSIONS&&next<=MISSIONS+extraUnlocked):(next>=0&&next<=unlocked))prepare(next,0);
        return;
    }
    if(k==36&&mode==PLAY&&tick<INTRO+DESCENT){
        while(mode==PLAY&&tick<INTRO+DESCENT)update();
        return;
    }
    if(k==49||k==36){
        if(mode==WIN){
            if(levelId%MISSIONS==MISSIONS-1)prepare(levelId,0);
            else prepare(levelId+1,1);
            return;
        }
        if(mode==TITLE){mode=PLAY;keys[k]=1;return;}
    }
    keys[k]=1;
}

#include "view.h"
