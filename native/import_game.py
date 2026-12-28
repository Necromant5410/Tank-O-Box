"""Import the player's local game data. No Windows programs are executed."""
import hashlib
import io
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import tempfile
import zipfile

import libarchive
from PIL import Image

HERE = Path(__file__).resolve().parent
SOUNDS = set('tank_fire_bullet tank_fire_double tank_fire_rocket click tank_explode bonus bonus_take upgrade tank_landing'.split())
RAR_SHA = 'd01e484677a8192d3953192709a1b25d05a8b4d7b8d6be7506e17a6d6d19dc6f'


def extract(archive, tmp):
    with zipfile.ZipFile(archive) as z:
        data = z.read('Tank-o-Box/data_00.rar')
        icon = z.read('Tank-o-Box/game_icon.ico')
    if hashlib.sha256(data).hexdigest() != RAR_SHA:
        raise ValueError('This importer supports only the tested Tank-o-Box 2.0 data archive.')
    Image.open(io.BytesIO(icon)).convert('RGBA').resize((1024,1024),Image.Resampling.LANCZOS).save(tmp/'Tank.icns')
    (tmp/'Sounds').mkdir()
    with libarchive.memory_reader(data) as rar:
        for entry in rar:
            rel = PurePosixPath(entry.pathname.replace(chr(92), '/'))
            if not entry.isfile or '..' in rel.parts or rel.parts[:1]!=('Data',):
                continue
            if rel.suffix.lower()=='.wav' and rel.stem in SOUNDS:
                dest=tmp/'Sounds'/rel.name
            elif rel.suffix.lower() in {'.scene','.gif','.jpg','.model','.font','.level','.episode','.object'}:
                dest=tmp/rel
            else:
                continue
            dest.parent.mkdir(exist_ok=True,parents=True)
            dest.write_bytes(b''.join(entry.get_blocks()))
    assert len(list((tmp/'Sounds').glob('*.wav')))==len(SOUNDS)


if __name__=='__main__':
    if len(sys.argv)!=2:
        raise SystemExit('Usage: python3 import_game.py path/to/Tank-o-Box.zip')
    with tempfile.TemporaryDirectory() as d:
        tmp=Path(d)
        extract(sys.argv[1],tmp)
        subprocess.run([sys.executable,str(HERE/'bake.py'),str(tmp/'Data')],cwd=tmp,check=True)
        for item in ['Tank.icns','assets.bin','geometry.bin','campaign.h']:
            shutil.copyfile(tmp/item,HERE/item)
        shutil.copytree(tmp/'Sounds',HERE/'Sounds',dirs_exist_ok=True)
