"""Sample three-component game animation channels on the simulation clock."""
import math
import re

import numpy as np


def sample(source, target, param, fps=60):
    expr = r'<PrimitiveAnimation Target="' + re.escape(target) + '" Param="' + param + r'">(.*?)</PrimitiveAnimation>'
    channel = re.search(expr, source, re.S)[1]
    keys = [dict(re.findall(r'(\w+)="([^"]*)"', attrs))
            for attrs in re.findall(r'<Key (.*?)/>', channel, re.S)]
    times = np.array([float(key['Time']) for key in keys])
    assert times[0] == 0 and np.all(np.diff(times) > 0)
    t = np.minimum(np.arange(math.ceil(times[-1]*fps)+1)/fps, times[-1])
    k = np.searchsorted(times, t, side='right')-1
    dt = (t-times[k])[:, None]
    result = np.zeros((len(t), 3))
    for name in ('Cubic', 'Quadratic', 'Linear', 'Value'):
        values = np.array([np.fromstring(key.get(name, '0 0 0'), sep=' ') for key in keys])
        result = result*dt + values[k]
    return result


def write_motion(out, objects):
    channels = [
        ('wreckPos','tank_02_ashes','locator1','Position'),
        ('wreckTilt','tank_02_ashes','locator1','Rotation'),
        ('killText','tank_02_ashes','locator1|score|bill|model','Position'),
        ('landing', 'tank_landing', 'locator1', 'Position'),
        ('missile', 'tank_air_strike', 'airstrikeanim|group1', 'Position'),
        ('missileAngle', 'tank_air_strike', 'airstrikeanim|group1', 'Rotation'),
        ('playerShake', 'camera_tank_hit', 'Camera', 'Position'),
        ('playerTilt', 'camera_tank_hit', 'Camera', 'Rotation'),
        ('enemyTilt', 'camera_enemy_hit', 'Camera', 'Rotation'),
        ('strikeZoom', 'camera_air_strike', 'Camera', 'Position'),
        ('strikeTilt', 'camera_air_strike', 'Camera', 'Rotation'),
    ]
    for name, file, target, param in channels:
        frames = sample((objects/(file+'.anim')).read_text(), target, param)
        if target == 'Camera' and param == 'Rotation':
            frames -= frames[-1].copy()
        print('static const float '+name+'[][3]={', file=out)
        for v in frames:
            print('    {% .7ff,% .7ff,% .7ff},' % tuple(v), file=out)
        print('};', file=out)
    for param, name in [('Position','fragmentPos'),('Rotation','fragmentTurn')]:
        source=(objects/'explode_particles_6.anim').read_text()
        print('static const float '+name+'[4][235][3]={', file=out)
        for i in range(1,5):
            frames=sample(source,'explode_particles_6|locator1|pCube'+str(i),param)
            print('    {', file=out)
            for t in range(235):
                print('        {% .6ff,% .6ff,% .6ff},' % tuple(frames[min(t,len(frames)-1)]),file=out)
            print('    },',file=out)
        print('};',file=out)
