"""Import the player's local game data. No Windows programs are executed."""
import argparse
import hashlib
import io
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import tempfile
import zipfile

import libarchive
from tracker import bind_bank
from PIL import Image

HERE = Path(__file__).resolve().parent
SOUNDS = set('tank_fire_bullet tank_fire_double tank_fire_rocket click tank_explode bonus bonus_take upgrade tank_landing win loose tank2_engine tank_shield object_explode factory_explode'.split())
RAR_SHA = 'd01e484677a8192d3953192709a1b25d05a8b4d7b8d6be7506e17a6d6d19dc6f'


def extract(archive, tmp, music=True):
    with zipfile.ZipFile(archive) as z:
        data = z.read('Tank-o-Box/data_00.rar')
        icon = z.read('Tank-o-Box/game_icon.ico')
        bank={Path(n).name.lower():z.read(n) for n in z.namelist()
              if music and n.startswith("Tank-o-Box/Samples/") and n.lower().endswith(".wav")}
    if hashlib.sha256(data).hexdigest() != RAR_SHA:
        raise ValueError('This importer supports only the tested Tank-o-Box 2.0 data archive.')
    Image.open(io.BytesIO(icon)).convert('RGBA').resize((1024,1024),Image.Resampling.LANCZOS).save(tmp/'Tank.icns')
    (tmp/'Sounds').mkdir()
    with libarchive.memory_reader(data) as rar:
        for entry in rar:
            rel = PurePosixPath(entry.pathname.replace(chr(92), '/'))
            if not entry.isfile or '..' in rel.parts or rel.parts[:1]!=('Data',):
                continue
            if rel.parent==PurePosixPath("Data/Music") and rel.name in ("menu.xm","energy.xm","positive.xm"):
                dest=tmp/rel.name
            elif rel.suffix.lower()=='.wav' and rel.stem in SOUNDS:
                dest=tmp/'Sounds'/rel.name
            elif rel.suffix.lower() in {'.scene','.anim','.gif','.jpg','.model','.font','.level','.episode','.object'}:
                dest=tmp/rel
            else:
                continue
            dest.parent.mkdir(exist_ok=True,parents=True)
            dest.write_bytes(b''.join(entry.get_blocks()))
    if {f.stem for f in (tmp/'Sounds').glob('*.wav')}!=SOUNDS:
        raise ValueError('Missing sound effects')
    if not music:
        return
    if not bank or {f.stem for f in tmp.glob('*.xm')}!={'menu','energy','positive'}:
        raise ValueError('Missing music or Samples. Use --no-music to import sound effects only.')
    # Only transcode complete modules from the player's archive.
    for module in tmp.glob('*.xm'):
        bind_bank(module,bank)
        subprocess.run(['ffmpeg','-nostdin','-loglevel','error','-f','libopenmpt',
                        '-i',str(module),'-c:a','aac','-b:a','160k',
                        str(tmp/'Sounds'/(module.stem+'.m4a'))],check=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('--no-music',action='store_true',help='Skip music conversion and keep any existing tracks.')
    args=parser.parse_args()
    if not args.no_music:
        if not shutil.which('ffmpeg') or 'libopenmpt' not in subprocess.check_output(
                ['ffmpeg','-hide_banner','-demuxers'],text=True):
            parser.error('Install ffmpeg with libopenmpt, or pass --no-music to skip music conversion.')
    with tempfile.TemporaryDirectory() as d:
        tmp=Path(d)
        extract(args.archive,tmp,not args.no_music)
        subprocess.run([sys.executable,str(HERE/'bake.py'),str(tmp/'Data')],cwd=tmp,check=True)
        for item in ['Tank.icns','assets.bin','geometry.bin','campaign.h']:
            shutil.copyfile(tmp/item,HERE/item)
        shutil.copytree(tmp/'Sounds',HERE/'Sounds',dirs_exist_ok=True)
