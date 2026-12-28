"""Pack supplied 3D meshes, images and maps. Run from native/ with a Data directory argument."""
from pathlib import Path
from motion import write_motion
import re,sys
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
D=Path(sys.argv[1])
objects=D/'objects'
sprites=[]
def sprite(im):
    sprites.append(im.convert('RGBA'))
    return len(sprites)-1


from functools import lru_cache
meshes=[]
vertices=[]
index={}
@lru_cache(None)
def texture(path):
    pic=Image.open(path).convert('RGBA')
    alpha=path.with_name(path.stem+'_a.gif')
    if alpha.exists():pic.putalpha(Image.open(alpha).convert('L').resize(pic.size))
    if path.stem.startswith('tree_'):
        pic=pic.filter(ImageFilter.GaussianBlur(.85))
    return sprite(pic)

def read_mesh(path):
    raw=path.read_bytes()
    def array(key,n):
        buf=re.search(rb'<Float Name="'+key+rb'" Type="Float">;(.*?)</Float>',raw,re.S)[1]
        return np.frombuffer(buf,'<f').reshape(-1,n).copy()
    xyz=array(b'Positions',3)
    normal=array(b'Normals',3)
    uv=array(b'UV0',2)
    uv[:,1]=1-uv[:,1]
    return np.hstack((xyz,normal,uv))

def batch(arr,tex):
    assert len(arr)%3==0
    meshes.append((sum(len(a) for a in vertices),len(arr),tex))
    vertices.append(arr)

@lru_cache(None)
def load_model(name):
    tank=name.startswith('tank')
    src=(objects/((name[:11] if name.startswith("tank_01_3x3_") else name).replace('tube_3x1','tube_1x3')+'.scene')).read_text('latin1')
    pairs=re.findall(r'Source="data/objects/models/([^"]+)"[^>]*>.*?Diffuse Image="data/objects/textures/([^"]+)"',src[src.find('Source="data/objects/models/'+name):] if name.startswith('tank_01_3x3_') else src,re.S|re.I)
    base=name.replace('_fast','').replace('_duel','')
    model,tex=next(((p,t) for p,t in pairs if p.lower().startswith(base+'_poly')),pairs[0]) if tank else pairs[0]
    if name=="fabrica_6x12":model,tex=pairs[2]
    if name=="shtab_6x6": model,tex=next((p,t) for p,t in pairs if '_body-' in p.lower())
    if name.startswith("tank_01_3x3_"):
        model,tex=next((p,t) for p,t in pairs if p.startswith(name))

    path=objects/'models'/model.lower()
    arr=read_mesh(path)
    folder=objects/'textures'
    img=next(p for p in folder.iterdir() if p.stem.lower()==tex.lower())
    if base in ('tank_02_3x3','tank_06_3x3'):
        for shift,file in re.findall(r'Position="([^"]+)" Source="data/objects/models/(tank_0[26]_3x3_pCylinder[^"]+)"',src):
            wheel=read_mesh(objects/'models'/file.lower())
            wheel[:,:3]+=np.fromstring(shift,sep=' ')
            arr=np.concatenate([arr,wheel])
    if name.startswith('tank_01_3x3_'):arr[:,1]-=arr[:,1].min()
    if name.startswith('tree'):arr[:,:3]*=1.5
    if name=='mine':arr[:,:3]*=.4
    batch(arr,texture(img))
    return len(meshes)-1

def scene(night=False):
    src=(D/('interface/_night.scene' if night else 'interface/_day.scene')).read_text()
    prefix='scene_n_2_' if night else 'scene_2_'
    for path,body in re.findall(r'Source="data/interface/models/(scene_(?:n_)?2_[^"]+)">(.*?)</ModelFixed>',src,re.S|re.I):
        if "pPlane" in path or not path.lower().startswith(prefix):continue
        arr=read_mesh(D/'interface/models'/path.lower())
        n=0
        for count,name in re.findall(r'TrianglesCount="(\d+)".*?<Emissive Image="data/interface/textures/([^"]+)"',body,re.S):
            end=n+3*int(count)
            batch(arr[n:end],texture(D/'interface/textures'/(name+'.jpg')))
            n=end
        assert n==len(arr)
    if not night:assert len(meshes)==17
def font(sz):
    path='/System/Library/Fonts/Supplemental/Arial Bold.ttf' if sys.platform=='darwin' else '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
    return ImageFont.truetype(path,sz)
def text(ctx,xy,s,size,color='#fcf4d8',anchor='lt'):
    ctx.text(xy,s,font=font(size),fill=color,anchor=anchor)
def tile(w,h,bg=None):
    im=Image.new('RGBA',(w,h),bg)
    return im,ImageDraw.Draw(im)
defs={}
def mark(name):defs[name]=len(sprites)

gold='#ffc865'
white='#fff5dc'
aqua='#71dfcb'
muted='#a5bfc1'
bg='#132429'
labels=['Модернизация','Броня','Ускорение','Стоп-время','Авиаудар','Защита штаба']
mark('PICKUPS')
for bn in ['upgrade','tankshield','speedup','timestop','blowup','shield_shtab']:
    texture(objects/'textures'/('bonus_'+bn+'.gif'))
mark('ICONS')
for i in range(5):texture(D/('levels/textures/enemy_%d.gif'%i))
mark('METER')
for bn in ['indikator_bg','indikator_green','indikator_red','upgrade_green']:
    texture(D/'levels/textures'/(bn+'.gif'))
mark('DIGITS')
sheet=sprites[texture(D/'fonts/white_border.gif')]
for x,y,w in re.findall(r'X="(\d+)" Y="(\d+)" Height="64" Width="(\d+)"',(D/'fonts/white_border.font').read_text())[:10]:
    x,y,w=map(int,(x,y,w))
    sprite(sheet.crop((x,y,x+w,y+64)))
# The font sheet itself is not a digit.
defs['DIGITS']+=1
mark('FIRE')
for n in ['fire','smoke','shot_hole']:texture(D/'textures'/(n+'.gif'))
scene()
defs['TANKS']=len(meshes)
for name in ['tank_01_3x3','tank_01_3x3_0','tank_01_3x3_1','tank_01_3x3_2']+['tank_0%d_3x3'%i for i in range(2,7)]:
    load_model(name)
load_model('tank_05_duel_3x3')
load_model('tank_02_fast_3x3')
defs['CHUTE']=len(meshes)
chute=read_mesh(objects/'models/parashute_polysurface1.model')
chute[:,:3]*=1.13895
batch(chute,texture(objects/'textures/parashute.jpg'))
defs['MISSILE']=len(meshes)
batch(read_mesh(objects/'models/rocket_pcylinder1.model'),texture(objects/'textures/rocket.gif'))
defs['FALLEN']=len(meshes)
batch(read_mesh(objects/'models/wall_1x3_polysurface2-wall_1x3_death0.model'),texture(objects/'textures/wall_l.jpg'))
defs['FRAGMENTS']=len(meshes)
for n,scale in enumerate([(1,1,.163709),(.126246,1,1),(1,1,.219467),(.180537,1,1)],1):
    part=read_mesh(objects/('models/exp6_fin_pcube%d-exp6_fin_locator1.model'%n))
    part[:,:3]*=np.array(scale)*.756525
    batch(part,texture(objects/'textures/dot_l.jpg'))
for n in [1,2]:
    mark('BURST'+str(n))
    for i in range(16):texture(objects/('textures/bmp%d/exp_%02d.gif'%(n,i)))
mark('SCOREPOP')
for amount in (200,400,700,1200,2200,5000,2500):
    texture(D/('textures/%d.gif'%amount))
mark('SNOW')
texture(D/'textures/snow.gif')
# A single texture per terrain. Rotate once on entering the level.
mark('GROUND')
for i in range(12):
    sprite(Image.open(D/('levels/Terrains/terrain_%02d.jpg'%i)).crop((0,0,960,960)).resize((720,720)))
def init(row):
    if isinstance(row,(list,tuple)):return '{'+','.join(map(init,row))+'}'
    return str(row)
def label(s,sz,w=194,h=28,col=white):
    im,p=tile(w,h)
    while p.textlength(s,font=font(sz))>w-4:sz-=1
    text(p,(1,h//2),s,sz,col,'lm')
    return sprite(im)
defs['NUMBERS']=len(sprites)
for size in [17,24]:
    for i in range(10):
        im,p=tile(17,30)
        text(p,(8,14),str(i),size,white,'mm')
        sprite(im)
mark('TIMERS')
for s in labels:label(s,14,128,26,gold)
mark('WEAPONS')
for s in ['Обычный снаряд','Скорострельность','Двойной урон','Двойной + ракеты']:label(s,15,194,26,aqua)
mark('PANEL')
panel,p=tile(216,720,bg)
p.rectangle((0,0,215,4),gold)
text(p,(14,19),'TANK-O-BOX',25)
for y in [109,254,375,530]:p.line((14,y,202,y),'#33494d',2)
for x,y,s in [(14,59,'МИССИЯ'),(14,128,'СЧЁТ'),(113,128,'РЕКОРД'),(14,188,'ЖИЗНИ'),(112,188,'ВРАГИ'),(14,271,'БРОНЯ'),(14,315,'ОРУЖИЕ'),(14,393,'БОНУСЫ')]:
    text(p,(x,y),s,13,muted)
for i,(a,b) in enumerate([('WASD / ↑↓←→','Ход'),('Пробел','Огонь'),('P','Пауза'),('R','Заново'),('Tab','Миссии'),('M','Звук'),('Esc','Выход')]):
    text(p,(14,548+23*i),a,14,white)
    text(p,(201,548+23*i),b,14,muted,'rt')
sprite(panel)
mark('MODALS')
for title,hint,sub in [
    ('Пауза','P   •   Продолжить','Tab   /   К выбору миссии'),
    ('Победа','Пробел   •   Дальше','Следующая миссия открыта'),
    ('Танк уничтожен','R   •   Повторить','Tab   /   К выбору миссии'),
    ('Одиночная игра','Пробел   •   Начать','←   /   →     Открытые миссии'),
    ('Штаб потерян','R   •   Повторить','Уничтожайте врагов на подходе'),
    ('Кампания пройдена','Tab   •   Выбор миссии','Все 55 миссий завершены')]:
    box,p=tile(442,177)
    p.rounded_rectangle((0,0,441,176),16,bg,'#c6a668',2)
    text(p,(221,43),title,30,white,'mm')
    text(p,(221,89),hint,21,gold,'mm')
    text(p,(221,135),sub,15,muted,'mm')
    sprite(box)
mark('OBJECTIVES')
for s in ['Уничтожь все танки противника','Защити штаб и уничтожь врагов','Защити оба штаба и уничтожь врагов']:
    im,p=tile(442,40,bg)
    text(p,(221,20),s,17,aqua,'mm')
    sprite(im)
mark('MUTE')
label('выкл.',12,50,18,gold)
mark('HQTAG')
label('ШТАБ',12,44,18,aqua)
files={f.name.lower():f for f in (D/'levels').glob('*.level')}
names=re.findall(r'levels[\\/]([^"]+.level)"',(D/'levels/episode1.episode').read_text(),re.I)
episode=(D/'levels/episode1.episode').read_text()
common=dict(re.findall('Property Name="(.*?)" Value="(.*?)"',(D/'levels/common_tutorial.level').read_text()))
extra={f.name.lower():f for f in (D/'levels/surv').glob('*.level')}
info={}
scenes={f.stem.lower():f for f in (D/'levels').glob('*.scene')}
brief=None
for node in re.findall(r'ScreenName="([^"]+)"',episode):
    n=node.replace(chr(92),'/').split('/')[-1].lower()
    if n.startswith('briefing'):brief=scenes[n.split('.')[0]]
    if n.endswith('.level') and brief:
        info[n]=brief
        brief=None
campaign=[]
items=[]
extra_episode=(D/'levels/episode1_extra.episode').read_text()
extra_names=re.findall(r'surv[\\/]([^"]+.level)"',extra_episode,re.I)
assert len(names)==len(extra_names)==55
for idx,file in enumerate(names+extra_names):
    level=(files if idx<55 else extra)[file.lower()].read_text('latin1')
    props=dict(re.findall('Property Name="(.*?)" Value="(.*?)"',level))
    scene_file=re.search(r'terrain_\w+\.scene',level,re.I)[0].lower()
    terrain_scene=(D/'levels/Terrains'/scene_file).read_text()
    terrain=re.search(r'Diffuse Image=".*?terrain_(\d+)',terrain_scene,re.I)[1]
    orientation=re.search(r'<ModelFixed[^>]*Rotation="0 (.*?) 0"',terrain_scene)
    rot=round(-float(orientation[1])/(np.pi/2))%4 if orientation else 0
    lighting=2 if '_evening' in terrain_scene else int('Type="POINT"' in terrain_scene)
    snow=int('_snow.scene' in terrain_scene)

    start=len(items)
    players=[];enemies=[]
    for name,x,y,d in re.findall(r'objects/(\w+).object">\s*<Position X="(\d+)" Y="(\d+)" Direction="(\d) ',level):
        x,y,d=int(x)*16,int(y)*16,int(d)
        if name.startswith('generator'):
            (players if name.endswith('player') else enemies).append((x+24,y+24))
            continue
        obj=(objects/(name+'.object')).read_text('latin1')
        mask=re.search(r'StrategyMask\s+Mask\s*=\s*"([01 ]+)"',obj)[1].split()
        w,h=len(mask[0])*16,len(mask)*16
        if d%2:w,h=h,w
        health=re.search('Name="HitPoints" Value="(\\d+)"',obj)
        hp=int(health[1]) if health else 1
        kind={'tree':'TREE','rail':'TRACK','shtab':'HQ','mine':'MINE','dot':'TURRET','fabrica':'FACTORY','radar':'RADAR','bochka':'BARREL','ammo':'BARREL'}.get(name.split('_')[0],'NORMAL')
        if name=='wall_1x3':kind='FENCE'
        if name=='secret_object':kind='HQ';name='house_1x1'
        img=load_model(name)*4+d
        items.append((x,y,w,h,hp,img,kind))
    keys=['GenerateTank'+k for k in ['2','3','4','5','6','5Duel','2CatchMe']]
    waves=[int(props.get(k) or 0) for k in keys]
    extraCounts=[int(props.get(k+'Total') or 0) for k in keys]
    title=label(props['LevelName'],22,350,34,gold)
    assert 0<len(players)<=3 and 0<len(enemies)<=12 and len(items)-start<=160 and sum(waves)
    odds=[round(100000*float(props.get('ProbBonus'+k) or common['ProbBonus'+k])) for k in ['Upgrade','Armor','Fast','TimeStop','AirStrike','ShtabArmor']]
    music=int('music/energy' in level.lower())
    card=figure=0
    if idx<55 and file.lower() in info:
        scene_text=info[file.lower()].read_text('latin1')
        lines=re.findall(r'\bText="([^"]*)"',scene_text)
        artname=re.search(r'Name="Picture".*?Children="data/objects/([^"]+).scene"',scene_text,re.I)[1].lower()
        figure=load_model(artname)
        im,p=tile(530,158)
        for i,line in enumerate(lines[1:6]):
            p.text((2,30*i),line,font=font(20),fill=white)
        card=sprite(im)
    campaign.append((defs['GROUND']+int(terrain),rot,title,start,len(items)-start,len(players),len(enemies),players,enemies,waves,extraCounts,odds,music,card,figure,lighting,snow))
assert len(campaign)==110
defs['NIGHT']=len(meshes)
scene(True)
assert len(meshes)==defs['NIGHT']+18
sheet=sprites[texture(D/'fonts/bc.gif')]
glyph=[0]*128
for code,x,y,w in re.findall(r'Code="(\d+)" X="(\d+)" Y="(\d+)" Height="64" Width="(\d+)"',(D/'fonts/bc.font').read_text()):
    x,y,w=map(int,(x,y,w))
    if int(code)<128:glyph[int(code)]=sprite(sheet.crop((x,y,x+w,y+64)))
with open('assets.bin','wb') as out:
    layout=[]
    for img in sprites:
        layout.append((img.width,img.height,out.tell()//4))
        out.write(img.tobytes('raw','BGRA'))
with open('geometry.bin','wb') as out:np.vstack(vertices).astype('<f4').tofile(out)
with open('campaign.h','w') as hdr:
    print('// Generated from the single-player campaign by bake.py',file=hdr)
    print('static const char *const missionNames[]='+init(['"'+dict(re.findall('Property Name="(.*?)" Value="(.*?)"',files[n.lower()].read_text('latin1')))['LevelName'].replace('"','')+'"' for n in names])+';',file=hdr)
    print('static const int glyph[128]='+init(glyph)+';',file=hdr)
    write_motion(hdr,objects)
    base=(D/'levels/level_base.scene').read_text()
    cam=(objects/'level_camera.object').read_text()
    defs['CAMERA_TILT']=abs(float(re.search('CameraPerspective.*Rotation="(.*?) 0 0"',base)[1]))
    defs['CAMERA_FOV']=float(re.search('Fov="(.*?)"',base)[1])
    defs['CAMERA_SHIFT']=float(re.search('MovementShift="(.*?)"',cam)[1])
    defs['CAMERA_SHIFT_SPEED']=float(re.search('MovementShiftSpeed="(.*?)"',cam)[1])
    defs['CAMERA_SPEED']=float(re.search(' Speed="(.*?)"',cam)[1])
    mapping=[0]*5
    for unit,slot in re.findall('PropertyName="GenerateTank([2-6])Total" NodeName="txtEnemyCount([0-4])"',(D/'levels/common_tutorial.level').read_text()):
        mapping[int(slot)]=int(unit)-2
    assert sorted(mapping)==list(range(5))
    print('static const int hudOrder[]='+init(mapping)+';',file=hdr)
    stats=[]
    for unit in ['2','3','4','5','6','5_duel','2_catch_me']:
        src=(objects/('tank_'+unit+'.object')).read_text('latin1')
        stats.append(dict(re.findall('Property Name="(.*?)" Value="(.*?)"',src)))
    for key,name in [('Speed','speed'),('HitPoints','hp'),('HitScore','hitScore'),('ExplodeScore','points')]:
        values=[0]+[round(float(t[key])*(10 if key=='Speed' else 1)) for t in stats]
        print('static const int '+name+'[]='+init(values)+';',file=hdr)
    for k,v in defs.items():print('#define',k,v,file=hdr)
    for typ,name,rows in [('Mesh','meshes',meshes),('SpriteImage','images',layout),('Obstacle','objects',items),('Level','levels',campaign)]:
        print('static const',typ,name+'[]={',file=hdr)
        for row in rows:print(init(row)+',',file=hdr)
        print('};',file=hdr)
print(len(sprites),'images,',len(items),'objects,',len(campaign),'missions')
