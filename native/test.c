#include <assert.h>
#include "game.c"
static void preview(const char *name){
    draw();FILE *f=fopen(name,"wb");assert(f);fwrite(screen,sizeof screen,1,f);fclose(f);
}
static void checkLevels(void){
    for(int n=0;n<COUNT(levels);n++){
        prepare(n,0);
        if(n==0)preview("/tmp/solo.bgra");
        if(n==1)preview("/tmp/snow.bgra");
        key(49,1);key(49,0);
        assert(canMove(0,tank[0].x,tank[0].y));
        int good=0;
        for(int j=0;j<level->spawns;j++){
            SpawnPoint p=level->enemy[j];
            if(p.x>=21&&p.y>=21&&p.x<700&&p.y<700&&block(p.x,p.y,19,0)<0)good++;
        }
        assert(good);
        assert(left>0);
        if(structures){
            for(int i=0;i<level->count;i++)if(map[i].kind==FACTORY||map[i].kind==TURRET)
                damageObject(i,100,0);
            assert(!structures&&mode==PLAY);
        }
        for(int j=0;j<500&&mode==PLAY;j++){
            spawn();
            for(int k=1;k<MAX_TANKS;k++)if(tank[k].hp)hitTank(k,99,1);
        }
        assert(mode==WIN);assert(unlocked==minInt(54,n+1));if(extraMode())assert(extraUnlocked==minInt(54,n-54));
        draw();
    }
}
int main(void){
    setbuf(stdout,NULL);checkLevels();
    unlocked=record=savedScore=extraUnlocked=extraScore=0;
    prepare(0,0);key(125,1);assert(extraMode()&&left==125);
    key(126,1);assert(!extraMode()&&left==7);
    key(4,1);assert(menuPage);key(36,1);assert(!menuPage&&mode==TITLE);
    key(45,1);assert(noMusic);key(45,0);key(45,1);assert(!noMusic);
    int testedFactory=0,testedMine=0,testedTurret=0,testedRadar=0,cards=0;
    for(int n=0;n<MISSIONS;n++){
        prepare(n,0);mode=PLAY;if(level->card)cards++;
        for(int i=0;i<level->count;i++){
            Obstacle o=map[i];int before=left;
            if(o.kind==FACTORY){
                produce(o);if(left==before+1)testedFactory++;
            }else if(o.kind==TURRET){
                int targets=structures;damageObject(i,50,0);
                assert(structures==targets-1);testedTurret++;
            }else if(o.kind==RADAR){
                int old=radars;damageObject(i,50,0);assert(radars==old-1);testedRadar++;
            }else if(o.kind==MINE){
                damageObject(i,3,0);assert(map[i].hp==o.hp);testedMine++;
            }
        }
    }
    assert(testedFactory&&testedMine&&testedTurret&&testedRadar&&cards==13);
    savedLives=3; savedPower=0;
    prepare(26,0);assert(reward()==FREEZE);
    prepare(52,0);assert(reward()==STRIKE);
    prepare(0,0);mode=PLAY;collect(UPGRADE);victory();
    assert(unlocked==1);prepare(1,0);assert(upgrade==1&&score==1575);
    key(123,1);assert(levelId==0);key(124,1);assert(levelId==1);
    key(124,1);assert(levelId==1);
    key(46,1);assert(muted);key(46,0);key(46,1);assert(!muted);
    savedPower=0;savedScore=record=0;
    prepare(0,0);key(49,1);key(49,0);
    key(126,1);update();assert(tank[0].y<680);key(126,0);
    key(35,1);int t=tick;update();assert(tick==t);key(35,0);key(35,1);
    for(int i=0;i<3;i++){dropBonus(tank[0].x,tank[0].y,UPGRADE);update();assert(upgrade==i+1);}
    assert(maxHP()==3);
    key(49,1);update();assert(shots[0].active&&shots[0].power==2&&shots[1].power==3&&shots[2].active);
    memset(shots,0,sizeof shots);
    tank[0].rocket=0;fire(0);
    assert(shots[0].power==3&&shots[1].power==3&&!shots[2].active&&tank[0].reload==54);
    memset(shots,0,sizeof shots);
    collect(FREEZE);collect(FAST);collect(ARMOR);
    assert(effect[FREEZE]>=600&&effect[FREEZE]<=1200&&effect[FAST]==900&&effect[ARMOR]>1200);
    preview("/tmp/play.bgra");
    int before=left;collect(STRIKE);for(int i=0;i<55;i++)update();
    assert(left<before);
    prepare(1,0);mode=PLAY;int h=-1;
    for(int j=0;j<level->count;j++)if(map[j].kind==HQ)h=j;
    assert(h>=0);collect(FORT);damageObject(h,25,1);assert(map[h].hp==20);
    effect[FORT]=0;damageObject(h,25,1);assert(mode==LOST&&failedHQ);
    key(15,1);assert(mode==PLAY&&lives==3);
    for(int i=0;i<3;i++){effect[ARMOR]=0;hitTank(0,99,0);}assert(mode==LOST);
    prepare(0,0);mode=PLAY;
    memset(shots,0,sizeof shots);
    projectile(500,680,1,0,1,20,0);projectile(510,680,3,1,1,20,0);
    advance(shots);assert(!shots[0].active&&!shots[1].active);
    memset(tank+1,0,(MAX_TANKS-1)*sizeof(*tank));
    tank[1]=(Tank){.type=2,.hp=hp[2],.x=520,.y=680};
    score=19950;lives=3;
    projectile(500,680,1,0,1,20,0);advance(shots);
    assert(score==20025&&lives==4&&tank[1].hp==1);
    projectile(500,680,1,0,1,20,0);advance(shots);
    assert(score==20500&&!tank[1].hp);
    for(int n=0;n<COUNT(levels);n++){
        prepare(n,0);mode=PLAY;keys[49]=1;
        for(int frame=0;frame<1800&&mode==PLAY;frame++){
            if(frame%60==0){memset(keys,0,sizeof keys);keys[123+rand()%4]=keys[49]=1;}
            update();if(frame%300==0)draw();
        }
    }
    puts("Passed 110 spawn / victory checks, combat, bonuses, transitions and simulation");
}
